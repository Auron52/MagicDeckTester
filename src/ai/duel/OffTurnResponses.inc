// ---- 7. W3-OFF: OFF-TURN INSTANT REMOVAL AND ACTIVATIONS (the "other response sites") -------------------------------
// Included ONCE by OpponentResponses.cpp, inside namespace opresp after its anonymous namespace (so every helper above --
// Def, BfIndex, Unusable, Gone, CanPayLive, PayMana, TakeFromHand, TapsOf, TapProjections, SacProjection, SacrificeOwn,
// NameOf, CreatureTargets, SpellThreatens -- is in scope). docs/design/duel-control-response-architecture.md 3.9,
// docs/design/duel-stack-priority.md S4 / G6, docs/design/control-decks-integration-plan.md section 6 (the W3 rows
// "Off-turn instant removal / activations" and "Active-side priority in its own combat").
//
// WHAT. The responder's menus (the other side's turn; Y is player 1 of the active state X, player 0 of its own state):
//   * instants from hand: typed destroy (P1a: Abrupt Decay, Smash, Ancient Grudge), creature destroy (W1-3: Go for the
//     Throat, Rend Flesh), Consuming Corruption (W1-3), Boomerang (W1-1), Psychic Puppetry (P19);
//   * activations of our permanents: tap pingers (W1-2: Razorfin Hunter, Goblin Sharpshooter -- the PG4 ping responder
//     menu), Gorilla Shaman, Helldozer, Strip Mine / Wasteland (P1b), Ratchet Bomb tick / detonate and Tormod's Crypt (W1-4), Liquimetal Torque composed
//     with an artifact answer (P15), Jaya Ballard, Task Mage (P18), Karakas (W1-1), Maze of Ith (this package);
// and the ACTIVE side's own after-blockers priority (CR 117.3b; the Q9 route, ActiveAfterBlockersPut in DuelRunner.cpp):
// Maze of Ith on its own attacker, and an instant removal / a tap pinger at the responder's blockers.
//
// HOW (DuelResponse.h). Every option is SEARCHED by the driver beside "pass" (always offered, wins ties); this file only
// lists legal options (and, behind the default-OFF lever below, restricts them by window). Costs: `pay` (our own state: the card to the graveyard, the caster-aware cost EffectiveSpellCostFor -- R1,
// a tap, a sacrifice, a discard) + `pay_active` (the same permanents' projections tapped / sacrificed in X's state).
// Effects: `resolve` in X's state through the card's SHARED resolver (no re-implementation), `resolve_own` (R0) for the
// part that lands in our own state (Smash's draw, Ratchet's charge counter, Puppetry's untap of our creature) -- run
// only when the option was not countered.
//
// THE REMOVAL WINDOW RULE -- A DEFAULT-OFF LEVER (MTG_DUEL_REMOVAL_WINDOW_RULE=1 turns it on; W3-OFF review 2026-12-25).
// It mirrors the burn precedent the USER accepted for damage, but for removal it is a NEW lossy narrowing (no data, no
// USER agreement yet: CLAUDE.md "a prune may remove lines when the data shows it safe AND the USER agrees"), so by
// DEFAULT every legal target of a non-damage answer is offered in EVERY window that opens, and a non-damage activation
// is offered after any cast. With the lever ON (and never for a HUMAN responder -- MenuCtx::human -- who always keeps
// every legal option): end step: every legal target; after attackers / after blockers: an attacking creature, or a
// noncreature permanent attached to an attacker (its equipment / aura); draw step / beginning of combat: a noncreature
// permanent (before X's main phase / combat uses it; a creature can wait for the attack); after a cast: a permanent
// the spell targets (it then fizzles or loses that target, CR 608.2b), and a non-damage activation only when the spell
// threatens its SOURCE; Psychic Puppetry: tap a creature at beginning of combat, a land at the draw step, untap ours
// after attackers; Tormod's Crypt after a cast; Consuming Corruption at a planeswalker at the end step. The same lever
// scopes the active side's own after-blockers removal / pinger (section 7c) to the responder's BLOCKERS (off: any of the
// responder's legal permanents).
// DAMAGE options (pingers, Consuming Corruption at a creature, Jaya's damage modes) keep the burn precedent the USER
// accepted, unconditionally: CreatureTargets' prunes (kill now / blocked attacker), face at the end step (and after a
// cast), an activation after a cast only when the spell threatens its source (the Lavamancer precedent), and an
// each-creature-and-player sweep after blockers / at the end step (the Pyrohemia precedent).
//
// RATCHET BOMB'S TICK -- ALSO A DEFAULT-OFF LEVER (MTG_DUEL_RATCHET_TICK_END_STEP=1). The write-ahead claimed "tick at
// X's end step only" was a sound fold (the counter arrives before our turn either way, and the bomb keeps its
// detonation open all turn). It is not provably sound: when X's spell would TAP the bomb (a tapper) or switch off its
// activated abilities (Null Rod / Stony Silence / Pithing Needle) before the end step, ticking in response at the
// after-cast window is strictly better (the counter is kept; at the end step the tick is gone), and an "end the turn"
// effect (Time Stop, Sundial) skips the end-step window entirely. So by default the tick is offered in every window
// that opens (the search prices the early tap: no detonation for the rest of X's turn); the lever restores the
// end-step-only shape.
//
// LANDED MACROS. The goldfish resolvers live on other write-ahead branches; each family below compiles only once its
// branch has landed. The integrator sets the macro to 1 in the SAME commit that lands the branch, and deletes every
// macro (making the code unconditional) once all have landed: they are not levers.
#include "OffTurnLanded.h"

namespace offturn
{
using duelresp::MenuCtx;

// THE TWO LEVERS (header comment above). Read once per process; the in-process and split routes build their menus with
// this same code from the same environment, and the window scorer reuses the menu the driver built.
// DEFAULT OFF: every legal target in every window. =1: THE REMOVAL WINDOW RULE (a lossy narrowing awaiting the USER).
bool RemovalWindowRuleOn()
{
    static const bool on = EnvOn("MTG_DUEL_REMOVAL_WINDOW_RULE");
    return on;
}
// DEFAULT OFF: Ratchet Bomb's tick offered in every window. =1: X's end step only (the write-ahead's unproven fold).
bool RatchetTickEndStepOnly()
{
    static const bool on = EnvOn("MTG_DUEL_RATCHET_TICK_END_STEP");
    return on;
}

// WK-C3 (docs/design/duel-stage2-wknights.md): Swords to Plowshares and Unexpectedly Absent (X = 0) on the other side's
// turn. DEFAULT OFF (a widening that adds windows: the parent's A/B and the USER's call); =1 offers them. A test seam
// (t_force_offturn_exile: -1 = env, 0 / 1 = forced; declared in OpponentResponses.h) lets a unit test pin it.
int t_force_offturn_exile = -1;
bool OffTurnExileRemovalOn()
{
    if (t_force_offturn_exile >= 0) { return t_force_offturn_exile != 0; }
    static const bool on = EnvOn("MTG_DUEL_OFFTURN_EXILE_REMOVAL");
    return on;
}

// Every window an off-turn answer may use (the bits are a cheap over-approximation; each window re-checks).
unsigned AllOffWindows()
{
    return WindowBit(Window::DrawStep) | WindowBit(Window::BeginCombat) | WindowBit(Window::AfterAttackers)
         | WindowBit(Window::AfterBlockers) | WindowBit(Window::EndStep) | WindowBit(Window::AfterCast);
}

bool In(const std::vector<int>& v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); }
bool IsCreatureNow(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }

// X's attacking creatures (card numbers) at this window.
std::vector<int> AttackerNums(const GameState& X, const duelhook::PrioritySite* site)
{
    std::vector<int> out;
    if (site == nullptr || site->atk_idx == nullptr) { return out; }
    for (int i : *site->atk_idx)
    { if (i >= 0 && i < static_cast<int>(X.battlefield.size())) { out.push_back(X.battlefield[static_cast<std::size_t>(i)].card.m_number); } }
    return out;
}
// The permanents (card numbers) the pending spell targets (AfterCast / EtbTrigger).
std::vector<int> SpellTargetNums(const GameState& X, const duelhook::PrioritySite* site)
{
    std::vector<int> out;
    if (site == nullptr || site->spell == nullptr) { return out; }
    for (const Target& t : site->spell->targets)
    {
        if (t.type == Target::Type::Permanent && t.permanent_index >= 0
            && t.permanent_index < static_cast<int>(X.battlefield.size()))
        { out.push_back(X.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number); }
    }
    return out;
}
// Is THE REMOVAL WINDOW RULE applied at this menu? (Off by default; never for a human responder.)
bool Narrow(const MenuCtx& c) { return !c.human && RemovalWindowRuleOn(); }
// THE REMOVAL WINDOW RULE (above) for one of X's permanents; every legal target passes while the lever is off.
bool AdmitTarget(const MenuCtx& c, const GameState& X, const Permanent& p)
{
    if (!Narrow(c) || c.window == Window::EndStep) { return true; }
    switch (c.window)
    {
    case Window::AfterAttackers:
    case Window::AfterBlockers:
    {
        const std::vector<int> atk = AttackerNums(X, c.site);
        if (IsCreatureNow(p)) { return In(atk, p.card.m_number); }
        return (p.equipped_to != 0 && In(atk, p.equipped_to)) || (p.aura_attached_to != 0 && In(atk, p.aura_attached_to));
    }
    case Window::DrawStep:
    case Window::BeginCombat: return !IsCreatureNow(p);
    case Window::AfterCast: return In(SpellTargetNums(X, c.site), p.card.m_number);
    default: return false;
    }
}
// A DAMAGE activation of our permanent `own_num` at an after-cast window: only when the spell threatens it (the burn /
// Lavamancer precedent the USER accepted; PingOptions). Always applied (a human excepted).
bool BurnSourceOk(const MenuCtx& c, int own_num) { return c.window != Window::AfterCast || c.human || SpellThreatens(c, own_num); }
// A NON-DAMAGE activation at an after-cast window: any (the default), or, under THE REMOVAL WINDOW RULE, only when the
// spell threatens its source (Gorilla Shaman also admits a target the spell itself targets, checked per target).
bool RemovalSourceOk(const MenuCtx& c, int own_num) { return !Narrow(c) || BurnSourceOk(c, own_num); }
// Our permanent's projection is still on X's battlefield under our control.
bool Live(const MenuCtx& c, int own_num) { return !In(Gone(*c.active, *c.owner), own_num); }
// Targeting from a source of colours `colors` (a colourless land: Maze, Karakas; `is_spell` for Psychic Puppetry):
// shroud, an opponent's hexproof, protection from those colours.
bool AbilityCanTarget(const GameState& X, const Permanent& q, int controller, std::uint32_t colors, bool is_spell = false)
{
    return !PermanentHasShroud(q, X) && !OpposingHexproof(X, q, controller) && !ProtectedFromSource(q, colors, is_spell);
}
// One target per identity class (LegendCopiesInterchangeable: a sound identity fold), card numbers.
std::vector<int> Fold(const GameState& X, const std::vector<int>& nums)
{
    std::vector<int> kept_idx, out;
    for (int n : nums)
    {
        const int i = BfIndex(X, n);
        if (i < 0) { continue; }
        bool dup = false;
        for (int k : kept_idx)
        {
            if (X.battlefield[static_cast<std::size_t>(k)].card.m_name != X.battlefield[static_cast<std::size_t>(i)].card.m_name) { continue; }
            if (LegendCopiesInterchangeable(X, std::vector<int>{ k, i })) { dup = true; break; }
        }
        if (dup) { continue; }
        kept_idx.push_back(i);
        out.push_back(n);
    }
    return out;
}
// X's permanents (controller 0 there) passing `legal` and the window rule, folded.
template <class L>
std::vector<int> XTargets(const MenuCtx& c, L&& legal)
{
    const GameState& X = *c.active;
    std::vector<int> nums;
    for (const Permanent& q : X.battlefield)
    { if (q.controller_index == 0 && legal(q) && AdmitTarget(c, X, q)) { nums.push_back(q.card.m_number); } }
    return Fold(X, nums);
}
// Destroy `nums` in `g` together (the shared destroy: indestructible stays, dies / LTB triggers fire).
void DestroyNums(GameState& g, int controller, const std::vector<int>& nums, const std::string& src)
{
    std::vector<DestroyedTogether> gone;
    std::vector<Permanent> unearth_left;
    DestroyRemoveTogether(g, nums, src, gone, unearth_left);
    DestroyFireTogether(g, controller, gone, unearth_left);
}
std::string TargetLabel(const GameState& X, int t) { return t == 0 ? std::string("face") : NameOf(X, t); }

// STAGE-2 MILL M-C4: MillRemovalTargetLegal for a spell cast by a side that is NOT the state's active player. Fatal
// Push's revolt ("if a permanent left the battlefield under your control this turn") reads the STATE's
// permanent_left_under_control_this_turn, which in X's state is X's, not the caster's -- so a non-active caster is held
// to the base cap (destroy_target_creature_max_mv). Conservative (a revolt Push off-turn is not offered), stated in the
// design doc; every other card is MillRemovalTargetLegal exactly.
bool OffTurnRemovalLegal(const GameState& s, int caster, const CardDefinition& d, const Permanent& q)
{
    if (!MillRemovalTargetLegal(s, caster, d, q)) { return false; }
    if (caster == s.active_player_index || d.params.revolt_destroy_max_mv <= 0 || d.params.destroy_target_creature_max_mv <= 0)
    { return true; }
    const CardDefinition* td = CardDatabase::Instance().LookupCached(q.card);
    const int mv = td != nullptr ? td->card.m_mana_cost.ManaValue() : q.card.m_mana_cost.ManaValue();
    return mv <= d.params.destroy_target_creature_max_mv;
}

// A SPELL from our hand at X's target `t` (0 = X's face). Removal options re-find the pending spell's targets
// (remap_spell_targets: a permanent leaving shifts battlefield indices).
void PushSpell(const MenuCtx& c, const std::vector<int>& unusable, const Card& h, const CardDefinition* d, int t,
               std::function<void(GameState&)> resolve, std::function<void(GameState&)> resolve_own,
               std::vector<Option>& out)
{
    const GameState& own = *c.owner;
    const int hn = h.m_number;
    const ManaCost full = EffectiveSpellCostFor(*d, own, 0);   // R1: the caster-aware cost
    const CardDefinition* dd = d;
    // 8 Rack R8-H: PHYREXIAN pips ({B/P}: {B} or 2 life, CR 107.4f) -- one option per life-paid pip count k (0..pips), a
    // SEARCHED choice like the own-turn PHYREXIAN post-pass (TurnSolver CollectActions): paying life frees a source. The
    // life variant must leave us alive (life > 2k) and needs "can pay life" (CR 119.8). The life leaves our own state in
    // `pay` and our projected life in X's state in `pay_active`. phyrexian_count 0 (every other card): k = 0 only, so
    // the menu is byte-identical.
    const int pips = full.phyrexian_count;
    const int life_now = (pips > 0 && CanPayLifeNow(own, 0, 2)) ? own.players[0].life : 0;
    for (int k = 0; k <= pips; ++k)
    {
        if (k > 0 && life_now <= 2 * k) { break; }
        ManaCost cost = full;
        if (k > 0) { cost.StripPhyrexianForLife(k); }
        if (!CanPayLive(own, unusable, cost)) { continue; }
        const int life_paid = 2 * k;
        Option o;
        o.label = h.m_name.str() + " -> " + TargetLabel(*c.active, t)
                + (life_paid > 0 ? " (paid " + std::to_string(life_paid) + " life)" : std::string());
        o.spell_def = d;   // a spell: X's counters may answer it (FactsOf reads cant_be_countered: Abrupt Decay)
        o.spell_number = hn;
        o.order_target = t > 0 ? t : 0;
        o.remap_spell_targets = true;
        o.pay = [hn, cost, unusable, dd, life_paid](GameState& g)
        {
            std::vector<Card> gy;
            if (!TakeFromHand(g, hn, gy)) { return; }
            (void)PayMana(g, unusable, cost);
            if (life_paid > 0) { (void)LoseLife(g, 0, life_paid); }
            for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
            FireOnCastTriggers(g, *dd, cost.ManaValue());
        };
        GameState after = own;
        o.pay(after);
        std::function<void(GameState&)> taps = TapProjections(TapsOf(own, after));
        if (life_paid > 0)
        {
            o.pay_active = [taps, life_paid](GameState& g)
            {
                if (taps) { taps(g); }
                (void)LoseLife(g, 1, life_paid);   // our projected life in X's state
            };
        }
        else { o.pay_active = std::move(taps); }
        o.resolve = resolve;
        o.resolve_own = resolve_own;
        out.push_back(std::move(o));
    }
}

// An ACTIVATION of our permanent `src`: tap it (`tap`), pay `cost`, sacrifice it (`sac`), discard hand card `discard`
// (0 = none). The ability uses the stack (answerable), it is not a spell (no spell_def).
void PushAbility(const MenuCtx& c, const std::vector<int>& unusable, int src, bool tap, bool sac, const ManaCost& cost,
                 int discard, const std::string& label, std::function<void(GameState&)> resolve,
                 std::function<void(GameState&)> resolve_own, std::vector<Option>& out, int order_target = 0)
{
    const GameState& own = *c.owner;
    std::vector<int> un = unusable;
    un.push_back(src);   // the source never pays its own cost
    if (cost.ManaValue() > 0 && !CanPayLive(own, un, cost)) { return; }
    Option o;
    o.label = label;
    o.order_target = order_target;
    o.remap_spell_targets = true;
    o.pay = [src, tap, sac, cost, un, discard](GameState& g)
    {
        const int si = BfIndex(g, src);
        if (si < 0) { return; }
        if (tap) { g.battlefield[static_cast<std::size_t>(si)].tapped = true; }
        if (cost.ManaValue() > 0) { (void)PayMana(g, un, cost); }
        if (discard != 0)
        {
            // The discard is a COST (CR 602.2b): to our graveyard. A madness card discarded here is not cast for its
            // madness cost (GAP jaya_madness_in_window, reported): the decline is a legal line, the cast is not offered.
            std::vector<Card> gy;
            if (TakeFromHand(g, discard, gy)) { for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); } }
        }
        if (sac) { SacrificeOwn(g, src); }
    };
    GameState after = own;
    o.pay(after);
    auto taps = TapProjections(TapsOf(own, after));
    if (sac)
    {
        auto sacp = SacProjection(own, src);
        o.pay_active = [taps, sacp](GameState& g) { if (taps) { taps(g); } if (sacp) { sacp(g); } };
    }
    else { o.pay_active = taps; }
    o.resolve = std::move(resolve);
    o.resolve_own = std::move(resolve_own);
    out.push_back(std::move(o));
}

// ---- 7a. Instants from hand ------------------------------------------------------------------------------------------
void SpellOptions(const MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr || !d->card.IsInstant()) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // copies: identical
        const CardParams& pp = d->params;
        const CardDefinition* dd = d;
        const std::size_t before = out.size();
        (void)pp; (void)dd; (void)X;
#if MTG_W3OFF_HAVE_P1A
        // Typed destroy (Abrupt Decay "nonland, MV <= 3", Smash / Ancient Grudge "artifact"). The non-buyback cast only
        // (a buyback face, kicker_is_buyback, would return the card to OUR hand on resolution: not offered here, GAP).
        if (HasExactDestroyTarget(pp) && !pp.kicker_is_buyback)
        {
            const DestroyTargetSpec spec = DestroyTargetSpecOf(pp);
            const std::uint32_t col = d->card.m_color_mask;
            for (int t : XTargets(c, [&](const Permanent& q) { return DestroyTargetLegal(X, 1, q, spec, col); }))
            {
                const int draw = pp.destroy_then_draw;
                PushSpell(c, unusable, h, d, t,
                          [dd, t](GameState& g)
                          {
                              (void)ResolveDestroyTargetSpec(g, 1, *dd, DestroyTargetSpecOf(dd->params), dd->card.m_color_mask,
                                                             dd->params.destroy_same_name_as_target,
                                                             DestroyUpToArtEnchPin(std::vector<int>{ t }));
                          },
                          // Smash's "Draw a card." lands in OUR state (R0: only when not countered). The 608.2b fizzle
                          // of the target is not visible here; inside this one-level window nothing can remove the
                          // target between cast and resolution (X's answers are counters), so the two agree.
                          draw > 0 ? std::function<void(GameState&)>([draw](GameState& g) { TrickDraw(g, 0, draw); })
                                   : std::function<void(GameState&)>(),
                          out);
            }
        }
#endif
#if MTG_W3OFF_HAVE_W1_3
        // Go for the Throat ("nonartifact creature") / Rend Flesh ("non-Spirit creature"): W1-3's legality predicate
        // and resolver. Only the W1-3 params arm it (Fatal Push / Swords keep their pre-W3 duel behaviour: not offered).
        // 8 Rack R8-H: Dismember's -5/-5 rides the same family (ResolveCreatureRemovalAt shrinks instead of destroying).
        // STAGE-2 MILL M-C4 (MTG_DUEL_OFFTURN_PUSH_DROWN, DEFAULT ON; OpponentResponses.h): Fatal Push and Drown in the
        // Loch's destroy mode ride the same family (MillRemovalTargetLegal and ResolveCreatureRemovalAt already carry
        // both). Drown's cap reads the TARGET controller's graveyard in X's state -- X's real graveyard, this turn's mills
        // included. Push off-turn reads its base cap (OffTurnRemovalLegal: revolt not credited).
        if (pp.destroy_target_nonartifact || !pp.destroy_target_non_subtype.empty() || pp.spell_target_minus_tough > 0
            || (OffTurnPushDrownOn() && (pp.destroy_target_creature_max_mv > 0 || pp.modal_counter_or_destroy_by_controller_graveyard)))
        {
            for (int t : XTargets(c, [&](const Permanent& q) { return IsCreatureNow(q) && OffTurnRemovalLegal(X, 1, *d, q); }))
            {
                PushSpell(c, unusable, h, d, t,
                          [dd, t](GameState& g)
                          {
                              const int bi = BfIndex(g, t);
                              if (bi < 0 || !OffTurnRemovalLegal(g, 1, *dd, g.battlefield[static_cast<std::size_t>(bi)])) { return; }
                              ResolveCreatureRemovalAt(g, bi, *dd, 1, -1);
                          },
                          {}, out);
            }
        }
        // Consuming Corruption: X = the Swamps we control (our projected lands, controller 1 of X's state), read at
        // resolution; damage to a creature or planeswalker, and we gain X. Creature targets per the burn precedent; a
        // planeswalker in every window (killing it before X's main phase activates it can only be better), at the end
        // step only under THE REMOVAL WINDOW RULE.
        if (pp.cast_lifegain_equals_x && !pp.damage_x_per_land_subtype.empty())
        {
            const int amount = DynamicBurnAmount(*d, X, 1);
            std::vector<int> targets = CreatureTargets(c, amount, false);
            if (c.window == Window::EndStep || !Narrow(c))
            {
                for (const Permanent& q : X.battlefield)
                {
                    if (q.controller_index == 0 && q.card.HasType(CardType::Planeswalker) && BurnPermanentTargetLegal(X, 1, q))
                    { targets.push_back(q.card.m_number); }
                }
            }
            for (int t : targets)
            {
                PushSpell(c, unusable, h, d, t,
                          [dd, t](GameState& g)
                          {
                              if (BfIndex(g, t) < 0) { return; }   // the target left: no damage, no life (CR 608.2b)
                              const int x = DynamicBurnAmount(*dd, g, 1);
                              (void)DealPermanentAbilityDamage(g, 1, *dd, x, t, /*ask_human=*/false);
                              if (!g.players_cant_gain_life_this_turn) { g.players[1].life += x; }
                          },
                          {}, out);
            }
        }
#endif
#if MTG_W3OFF_HAVE_W1
        // Boomerang: X's permanent to its owner's hand. Our OWN permanent (saving it) is not offered: its move lands in
        // our state's hand, which needs a resolve_own path for the projection (GAP own_bounce_in_window, reported).
        if (pp.bounce_target_permanent)
        {
            const BounceScope sc = BounceScopeOf(pp);
            for (int t : XTargets(c, [&](const Permanent& q) { return BounceTargetLegal(X, 1, q, sc); }))
            {
                const std::string nm = h.m_name.str();
                PushSpell(c, unusable, h, d, t,
                          [t, sc, nm](GameState& g) { (void)BounceTargetByNumber(g, 1, t, sc, nm); }, {}, out);
            }
        }
#endif
        // WK-C3 (docs/design/duel-stage2-wknights.md; MTG_DUEL_OFFTURN_EXILE_REMOVAL, DEFAULT OFF until the parent's A/B
        // and the USER's call -- a widening, not a prune, but it adds windows every opposing turn): Swords to Plowshares
        // ("Exile target creature. Its controller gains life equal to its power.") and Unexpectedly Absent at X = 0
        // ("Put target nonland permanent into its owner's library just beneath the top X cards"), the two instants the
        // W1-3 note above left "not offered". Targets: X's creatures (Swords) / X's nonland permanents (Absent) that a
        // white spell may target (shroud, hexproof, protection: Emrakul's "protection from colored spells"), folded per
        // identity class, through THE REMOVAL WINDOW RULE (AdmitTarget: every legal target while that lever is off).
        // Resolution: the SHARED resolvers the own-turn cast uses -- ResolveCreatureRemovalAt (exile + the controller's
        // life, CR 608.2b re-check) and TuckPermanentIntoLibrary (a token ceases, a card goes on top at X = 0, leave
        // triggers fire: a tucked Parallax Wave returns what it exiled) -- in X's state, where the target is X's own
        // permanent (no channel message needed). Absent's X above 0 is not offered here (PushSpell prices a fixed cost;
        // the X axis is W3-X's XSpellWindow shape: GAP ua_x_in_window).
        if (OffTurnExileRemovalOn() && d->tmpl == CardTemplate::Removal && pp.targeting == Targeting::Creature
            && pp.controller_lifegain_equals_power && !pp.tuck_to_library)
        {
            const std::uint32_t col = d->card.m_color_mask;
            for (int t : XTargets(c, [&](const Permanent& q)
                                  { return IsCreatureNow(q) && SpellCanTargetPermanent(X, 1, q)
                                           && AbilityCanTarget(X, q, 1, col, /*is_spell=*/true); }))
            {
                PushSpell(c, unusable, h, d, t,
                          [dd, t, col](GameState& g)
                          {
                              const int bi = BfIndex(g, t);
                              if (bi < 0) { return; }
                              const Permanent& q = g.battlefield[static_cast<std::size_t>(bi)];
                              if (!IsCreatureNow(q) || !SpellCanTargetPermanent(g, 1, q)
                                  || !AbilityCanTarget(g, q, 1, col, /*is_spell=*/true)) { return; }   // CR 608.2b
                              ResolveCreatureRemovalAt(g, bi, *dd, 1, -1);
                          },
                          {}, out);
            }
        }
        if (OffTurnExileRemovalOn() && d->tmpl == CardTemplate::Removal && pp.tuck_to_library && pp.tuck_fixed_depth <= 0
            && pp.targeting == Targeting::NonlandPermanent)
        {
            const std::uint32_t col = d->card.m_color_mask;
            for (int t : XTargets(c, [&](const Permanent& q)
                                  { return !q.card.IsLand() && SpellCanTargetPermanent(X, 1, q)
                                           && AbilityCanTarget(X, q, 1, col, /*is_spell=*/true); }))
            {
                PushSpell(c, unusable, h, d, t,
                          [t, col](GameState& g)
                          {
                              const int bi = BfIndex(g, t);
                              if (bi < 0) { return; }
                              const Permanent& q = g.battlefield[static_cast<std::size_t>(bi)];
                              if (q.card.IsLand() || !SpellCanTargetPermanent(g, 1, q)
                                  || !AbilityCanTarget(g, q, 1, col, /*is_spell=*/true)) { return; }   // CR 608.2b
                              if (PermanentBecomesTarget(g, t)) { return; }   // a sacrificed Image copy
                              if (UnearthExileInstead(g, static_cast<std::size_t>(bi), "put into its owner's library")) { return; }
                              (void)TuckPermanentIntoLibrary(g, bi, 0);
                              (void)SweepOrphanedAuras(g);   // the caller's CR 704.5m sweep (TuckPermanentIntoLibrary's note)
                          },
                          {}, out);
            }
        }
#if MTG_W3OFF_HAVE_P19
        // Psychic Puppetry: tap X's untapped creature or land, untap OUR tapped creature, in every window that opens (the
        // default). Under THE REMOVAL WINDOW RULE: a creature at beginning of combat (it cannot attack), a land at the
        // draw step (mana denial), ours after attackers (a blocker). Tapping X's other untapped permanents (an
        // artifact's tap ability) and untapping X's / our other permanents are not offered (GAP puppetry_other_targets).
        // Splicing onto an Arcane spell in a window is not offered (GAP splice_in_window).
        if (pp.tap_or_untap_target_permanent)
        {
            const std::uint32_t col = d->card.m_color_mask;
            const bool wide = !Narrow(c);
            for (const Permanent& q : X.battlefield)
            {
                if (q.tapped || !AbilityCanTarget(X, q, 1, col, /*is_spell=*/true)) { continue; }
                const bool tap_creature = q.controller_index == 0 && IsCreatureNow(q) && (c.window == Window::BeginCombat || wide);
                const bool tap_land = q.controller_index == 0 && q.card.IsLand() && (c.window == Window::DrawStep || wide);
                if (!tap_creature && !tap_land) { continue; }
                const int t = q.card.m_number;
                PushSpell(c, unusable, h, d, t,
                          [t](GameState& g) { const int i = BfIndex(g, t); if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].tapped = true; } },
                          {}, out);
            }
            if (c.window == Window::AfterAttackers || wide)
            {
                for (const Permanent& p : own.battlefield)
                {
                    if (p.controller_index != 0 || !p.tapped || !IsCreatureNow(p) || !Live(c, p.card.m_number)) { continue; }
                    const int pn = p.card.m_number;
                    const int proj = kProjBase + pn;
                    // Untapping does not pay mana: the projection and our own permanent simply untap (a mana creature's
                    // float is not modelled here -- it would be our mana on X's turn, spendable only in this window).
                    PushSpell(c, unusable, h, d, proj,
                              [proj](GameState& g) { const int i = BfIndex(g, proj); if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].tapped = false; } },
                              [pn](GameState& g) { const int i = BfIndex(g, pn); if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].tapped = false; } },
                              out);
                }
            }
        }
#endif
        if (out.size() != before) { names.push_back(h.m_name.str()); }
    }
}

// ---- 7b. Activations of our permanents ------------------------------------------------------------------------------
void AbilityOptions(const MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    std::vector<std::string> done;   // two copies of one source: identical options (an identity fold)
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0 || !Live(c, p.card.m_number)) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        const CardParams& pp = d->params;
        const int src = p.card.m_number;
        const bool tap_ok = !p.tapped && !In(unusable, src) && CanTapNow(p, own.battlefield);
        const std::string nm = p.card.m_name.str();
        const CardDefinition* dd = d;
        if (std::find(done.begin(), done.end(), nm + (p.tapped ? "#t" : "#u")) != done.end()) { continue; }
        const std::size_t before = out.size();
        (void)pp; (void)dd; (void)tap_ok; (void)X;
        // MAZE OF ITH (this package): after attackers and after blockers, one of X's attacking creatures (not already
        // shielded). After attackers informs our blocks; after blockers saves a blocker we committed: both offered.
        if (pp.maze_untap_prevent_attacker && tap_ok
            && (c.window == Window::AfterAttackers || c.window == Window::AfterBlockers))
        {
            std::vector<int> cand;
            for (int n : AttackerNums(X, c.site))
            {
                const int i = BfIndex(X, n);
                if (i < 0) { continue; }
                const Permanent& q = X.battlefield[static_cast<std::size_t>(i)];
                if (!q.maze_shield_eot && AbilityCanTarget(X, q, 1, p.card.m_color_mask)) { cand.push_back(n); }
            }
            for (int t : Fold(X, cand))
            {
                PushAbility(c, unusable, src, true, false, ManaCost{}, 0, nm + " -> " + NameOf(X, t),
                            [t](GameState& g) { (void)ResolveMazeOfIth(g, t); }, {}, out, t);
            }
        }
        // GORGONS: MONSTROSITY (Keepsake Gorgon / Hythonia the Cruel; SpellEffects.h "GORGONS: MONSTROSITY"). No {T}:
        // usable while tapped or summoning-sick, in every off-turn window (AllOffWindows, like every non-damage removal
        // activation: after attackers / after blockers to kill an attacker before damage, the end step, in response to
        // a spell -- removal at the Gorgon resolves AFTER the activation, so the counters and the trigger still happen).
        // Keepsake: one option per legal target of its trigger (XTargets: the removal window rule, default OFF, and the
        // identity fold), or ONE no-target option (counters only; the trigger is removed, CR 603.3d). Hythonia: one
        // option (both sides' non-Gorgon creatures, OUR projections included -- their deaths cross back through the
        // channel). THE COUNTERS go on our projection here (X's combat sees the bigger Gorgon) and cross to our real
        // permanent as the channel's COUNTERS message (DuelChannel Diff), so resolve_own must NOT add them again; it sets
        // only the MONSTROUS designation on our real permanent. A projection already monstrous (a second window this turn
        // before resolve_own reached our state) is not offered.
        if (pp.monstrosity_cost.has_value() && MonstrosityActivatable(p, *d) && !RespActBlocked(c, p) && RemovalSourceOk(c, src))
        {
            const int proj = kProjBase + src;
            const int pxi = BfIndex(X, proj);
            if (pxi >= 0 && !X.battlefield[static_cast<std::size_t>(pxi)].monstrous)
            {
                const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.monstrosity_cost);
                const int n = pp.monstrosity_counters;
                // The activation's resolution in X's state up to the trigger: the Gorgon must still be there (it left:
                // it never becomes monstrous, no trigger) and not monstrous (CR 701.37a).
                auto grow = [proj, n](GameState& g) -> bool
                {
                    const int si = BfIndex(g, proj);
                    if (si < 0 || g.battlefield[static_cast<std::size_t>(si)].monstrous) { return false; }
                    Permanent& gp = g.battlefield[static_cast<std::size_t>(si)];
                    PutPlusCounters(g, gp, n);   // crosses as MsgKind::Counters
                    gp.monstrous = true;
                    return true;
                };
                auto own_flag = [src](GameState& g)
                {
                    const int i = BfIndex(g, src);
                    if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].monstrous = true; }
                };
                if (MonstrousTriggerTargeted(pp))
                {
                    const DestroyTargetSpec spec = MonstrousTriggerSpecOf(*d);
                    const std::uint32_t col = p.card.m_color_mask;
                    const std::vector<int> ts = XTargets(c, [&](const Permanent& q) { return DestroyTargetLegal(X, 1, q, spec, col); });
                    for (int t : ts)
                    {
                        if (c.window == Window::AfterCast && Narrow(c) && !SpellThreatens(c, src) && !In(SpellTargetNums(X, c.site), t)) { continue; }
                        PushAbility(c, unusable, src, false, false, cost, 0, nm + " (monstrosity) -> " + NameOf(X, t),
                                    [dd, spec, col, t, grow](GameState& g)
                                    {
                                        if (!grow(g)) { return; }
                                        // The trigger, targeting `t` as it goes on the stack: a Phantasmal Image copy is
                                        // sacrificed then; re-checked on resolution (CR 608.2b) by the shared core.
                                        if (BfIndex(g, t) < 0 || SacrificeTargetedImageCopy(g, t)) { return; }
                                        (void)ResolveDestroyTargetSpec(g, 1, *dd, spec, col, false, DestroyUpToArtEnchPin(std::vector<int>{ t }));
                                    },
                                    own_flag, out, t);
                    }
                    // No legal target at all (not merely none admitted by the window rule): the counters-only option.
                    bool any_legal = false;
                    for (const Permanent& q : X.battlefield)
                    { if (q.controller_index == 0 && DestroyTargetLegal(X, 1, q, spec, col)) { any_legal = true; break; } }
                    if (!any_legal)
                    {
                        PushAbility(c, unusable, src, false, false, cost, 0, nm + " (monstrosity, no target)",
                                    [grow](GameState& g) { (void)grow(g); }, own_flag, out);
                    }
                }
                else if (!pp.monstrous_destroy_all_non_subtype.empty())
                {
                    const std::string sub = pp.monstrous_destroy_all_non_subtype;
                    PushAbility(c, unusable, src, false, false, cost, 0,
                                nm + " (monstrosity: destroy all non-" + sub + " creatures)",
                                [grow, sub, nm](GameState& g)
                                {
                                    // Untargeted: it resolves once triggered, whatever happens to Hythonia meanwhile.
                                    if (!grow(g)) { return; }
                                    const std::vector<int> nums = MonstrousDestroyAllVictims(g, sub);
                                    if (!nums.empty()) { (void)DestroyAllTogether(g, 1, nums, nm, /*cant_regenerate=*/false, "creature(s)"); }
                                },
                                own_flag, out);
                }
            }
        }
        // GORGONS: REAPER OF THE WILDS (implementer 3) -- "{B}: This creature gains deathtouch until end of turn." and
        // "{1}{G}: This creature gains hexproof until end of turn." No {T}: usable tapped or sick. Both effects act on OUR
        // PROJECTION in X's state only (X's combat / X's spell resolution read them there; X's cleanup ends them), so
        // resolve_own is empty: setting the bit on our real permanent would wrongly last into our own turn.
        //   DEATHTOUCH after blockers, for each attacker our Reaper's projection blocks: offered unless it cannot change
        //   the kill -- the attacker is indestructible, or our Reaper blocks it alone and its combat power already
        //   covers the attacker's remaining toughness (a sound dominance: deathtouch only makes nonzero damage lethal,
        //   CR 702.2b; a blocker's deathtouch never changes ASSIGNMENT). A shared row is always offered.
        //   HEXPROOF in response to X's spell that targets our Reaper's projection (AfterCast): every permanent target is
        //   the Reaper and no player target -> the spell does not resolve (its only target is illegal, CR 608.2b; the EE
        //   Loop precedent: Option::Counter::Graveyard); a fixed-burn pin with a player target too -> the Reaper is
        //   dropped from the pin and it resolves at the player; other permanent targets beside the Reaper by index ->
        //   not offered (the EE precedent: index targets cannot be dropped). Searched against pass; no other prune.
        if ((pp.activate_self_deathtouch_cost.has_value() || pp.activate_self_hexproof_cost.has_value())
            && !RespActBlocked(c, p))
        {
            const int proj = kProjBase + src;
            const int pxi = BfIndex(X, proj);
            if (pxi >= 0 && pp.activate_self_deathtouch_cost.has_value() && c.window == Window::AfterBlockers
                && c.site != nullptr && c.site->blocks != nullptr && c.site->atk_idx != nullptr
                && !X.battlefield[static_cast<std::size_t>(pxi)].temp_deathtouch
                && !CreatureHasDeathtouch(X.battlefield[static_cast<std::size_t>(pxi)], X))
            {
                const Permanent& rq = X.battlefield[static_cast<std::size_t>(pxi)];
                const int rpow = std::max(0, CombatPowerOf(rq, X));
                bool useful = false;
                const std::vector<std::vector<int>>& rows = *c.site->blocks;
                for (std::size_t k = 0; k < rows.size() && k < c.site->atk_idx->size() && !useful; ++k)
                {
                    if (!In(rows[k], proj)) { continue; }
                    const int ai = (*c.site->atk_idx)[k];
                    if (ai < 0 || ai >= static_cast<int>(X.battlefield.size())) { continue; }
                    const Permanent& aq = X.battlefield[static_cast<std::size_t>(ai)];
                    if (aq.HasKeyword(Keyword::Indestructible)) { continue; }
                    if (rows[k].size() > 1 || rpow < LethalToughness(aq, X) - aq.damage) { useful = true; }
                }
                if (useful)
                {
                    const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.activate_self_deathtouch_cost);
                    PushAbility(c, unusable, src, false, false, cost, 0, nm + " gains deathtouch",
                                [proj](GameState& g)
                                {
                                    const int i = BfIndex(g, proj);
                                    if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].temp_deathtouch = true; }
                                },
                                {}, out);
                }
            }
            if (pxi >= 0 && pp.activate_self_hexproof_cost.has_value() && c.window == Window::AfterCast
                && c.site != nullptr && c.site->spell != nullptr
                && !X.battlefield[static_cast<std::size_t>(pxi)].HasKeyword(Keyword::Hexproof))
            {
                // The spell's permanent targets: its StackEntry targets, or a fixed-burn pin (the EE SpellTargetsOf
                // reader, inlined here to keep this package self-contained).
                const StackEntry& e = *c.site->spell;
                std::vector<int> perm;
                bool player = false, pin = false, bad = false;
                auto add = [&](int n) { if (!In(perm, n)) { perm.push_back(n); } };
                for (const Target& t : e.targets)
                {
                    if (t.type != Target::Type::Permanent) { player = true; continue; }
                    if (t.permanent_index < 0 || t.permanent_index >= static_cast<int>(X.battlefield.size())) { bad = true; continue; }
                    add(X.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number);
                }
                const CardDefinition* sd = CardDatabase::Instance().LookupCached(e.source);
                FixedBurnPin fb;
                if (sd != nullptr && FixedTargetedBurn(*sd) && DecodeFixedBurnPin(e.tutor_target, fb))
                {
                    pin = true;
                    if (fb.first > 0) { add(fb.first); } else if (fb.first == 0 || fb.first == -1) { player = true; }
                    if (fb.second > 0) { add(fb.second); }
                }
                const bool only_reaper = perm.size() == 1 && perm.front() == proj;
                if (!bad && In(perm, proj) && (only_reaper ? (!player || pin) : false))
                {
                    const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.activate_self_hexproof_cost);
                    const std::size_t at = out.size();
                    PushAbility(c, unusable, src, false, false, cost, 0, nm + " gains hexproof (in response to "
                                + e.source.m_name.str() + ")",
                                [proj](GameState& g)
                                {
                                    const int i = BfIndex(g, proj);
                                    if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].temp_hexproof = true; }
                                },
                                {}, out, proj);
                    if (out.size() > at)
                    {
                        Option& o = out.back();
                        o.remap_spell_targets = false;
                        if (!player) { o.counter = Option::Counter::Graveyard; }   // every target illegal: no resolution
                        else         { o.drop_spell_targets = std::vector<int>{ proj }; }   // pinned: still hits the player
                    }
                }
            }
        }
        // GORGONS: XATHRID GORGON'S PETRIFY (implementer i4; SpellEffects.h "GORGONS: PETRIFY"). "{2}{B}, {T}: ... target
        // creature ... gains defender and becomes a colorless artifact ... Its activated abilities can't be activated."
        // Instant speed, so offered in every off-turn window (AllOffWindows: the non-damage removal default): before
        // attacks (the draw step / beginning of combat) Defender stops the attack; any time it stops a creature's
        // activated abilities (mana abilities too: a mana elf). One option per legal creature of X's (XTargets: the
        // removal window rule, default OFF, and the identity fold); resolved in X's state, where the creature is X's REAL
        // permanent (its petrify projects back to us at the next handoff). DISCLOSED: our own creatures are not offered
        // here (petrifying our own creature on X's turn only costs us). Defender after attackers are declared does not
        // remove an attacker (offered anyway: it still stops the creature's activations and future attacks).
        if (pp.tap_petrify_target_cost.has_value() && tap_ok && !RespActBlocked(c, p) && RemovalSourceOk(c, src))
        {
            const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.tap_petrify_target_cost);
            const std::uint32_t col = p.card.m_color_mask;
            for (int t : XTargets(c, [&](const Permanent& q) { return TapPetrifyTargetLegal(X, 1, col, q); }))
            {
                if (c.window == Window::AfterCast && Narrow(c) && !SpellThreatens(c, src) && !In(SpellTargetNums(X, c.site), t)) { continue; }
                PushAbility(c, unusable, src, /*tap=*/true, false, cost, 0, nm + " (petrify) -> " + NameOf(X, t),
                            [t, col, nm](GameState& g) { (void)ResolveTapPetrify(g, 1, nm, col, t); }, {}, out, t);
            }
        }
        // GORGONS: SISTERS OF STONE DEATH (implementer i4; SpellEffects.h "GORGONS: SISTERS OF STONE DEATH"). No {T}, so
        // usable tapped or blocking. Three activations on X's turn:
        //  (i) "{B}{G}: Exile target creature blocking or blocked by Sisters" -- AFTER BLOCKERS, one option per attacker of
        //      X's that our Sisters (its projection in X's state) BLOCKS and that it can target. RESOLVE (X's state): the
        //      attacker is exiled there for good (FadeExilePermanent unlinked: X owns it; an Image copy is sacrificed, a
        //      ward settled, a token ceases to exist). RESOLVE_OWN (our state): the attacker's card is parked in OUR exile
        //      linked to our real Sisters (kExiledWithBase; the projection number) -- the {2}{B} return's source, kept
        //      across projections (DuelChannel OwnExiledWith). DISCLOSED: a token / Image copy / our own (lent) card is
        //      not linked; a ward the attacker carries is settled in X's state only.
        // (ii) "{2}{B}: Put a creature card exiled with Sisters onto the battlefield under your control" -- every window
        //      (instant speed: a surprise blocker after attackers, dodging sorcery-speed removal at the end step), one
        //      option per linked card (ReturnExiledWithOptions; human: every copy). RESOLVE_OWN puts it onto our
        //      battlefield (ResolveReturnExiledWith: a new object, ours, owner unchanged). RESOLVE (X's state): X lends the
        //      real card out of ITS exile (duel_lent, the steal machinery) and gets our new permanent's view (PutResolve).
        // (iii) "{G}: Target creature blocks Sisters this turn if able" -- Sisters does not attack on X's turn, so the
        //      requirement is void; the only effect is the targeting itself: offered at X's creatures with a
        //      becomes-the-target trigger (a Phantasmal Image copy: sacrificed), every window.
        if ((pp.exile_combat_partner_cost.has_value() || pp.return_exiled_with_self_cost.has_value()
             || pp.target_must_block_self_cost.has_value()) && !RespActBlocked(c, p))
        {
            const int proj = kProjBase + src;
            const std::uint32_t col = p.card.m_color_mask;
            if (pp.exile_combat_partner_cost.has_value() && c.window == Window::AfterBlockers && c.site != nullptr
                && c.site->atk_idx != nullptr && c.site->blocks != nullptr
                && c.site->blocks->size() == c.site->atk_idx->size() && BfIndex(X, proj) >= 0 && RemovalSourceOk(c, src))
            {
                const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.exile_combat_partner_cost);
                for (std::size_t k = 0; k < c.site->atk_idx->size(); ++k)
                {
                    const std::vector<int>& row = (*c.site->blocks)[k];
                    if (std::find(row.begin(), row.end(), proj) == row.end()) { continue; }
                    const int ai = (*c.site->atk_idx)[k];
                    if (ai < 0 || ai >= static_cast<int>(X.battlefield.size())) { continue; }
                    const Permanent& q = X.battlefield[static_cast<std::size_t>(ai)];
                    if (q.controller_index != 0 || !SistersExileTargetable(X, 1, col, q)) { continue; }
                    const int t = q.card.m_number;
                    const bool link = !q.is_token && !GameState::IsSpawnNumber(t) && !duel::IsProjection(t)
                                   && !HasBecomesTargetTrigger(q);
                    Card pc = RevealedCard(q);
                    pc.m_number = kProjBase + t;
                    pc.m_is_staged = false;
                    pc.m_staged_expiry = ExiledWithMarker(src, 1);
                    PushAbility(c, unusable, src, false, false, cost, 0, nm + " (exile) -> " + NameOf(X, t),
                                [t, proj, nm](GameState& g) { (void)FadeExilePermanent(g, 1, proj, nm, t, /*linked=*/false); },
                                [link, pc, src](GameState& g)
                                {
                                    if (!link || BfIndex(g, src) < 0) { return; }
                                    for (const Card& e : g.exile) { if (e.m_number == pc.m_number) { return; } }
                                    g.exile.push_back(pc);
                                    RestampExiledWithLinks(g, src);
                                },
                                out, t);
                }
            }
            if (pp.return_exiled_with_self_cost.has_value())
            {
                const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.return_exiled_with_self_cost);
                for (int num : ReturnExiledWithOptions(own, src, /*fold=*/!c.human))
                {
                    std::string what;
                    for (const Card& e : own.exile) { if (e.m_number == num) { what = e.m_name.str(); break; } }
                    auto put_own = [src, nm, num](GameState& g) { (void)ResolveReturnExiledWith(g, 0, src, nm, num); };
                    GameState after = own;
                    put_own(after);
                    const std::function<void(GameState&)> view = PutResolve(own, after, num, false);
                    const int xnum = duel::IsProjection(num) ? num - kProjBase : 0;   // the card's number in its owner's state
                    PushAbility(c, unusable, src, false, false, cost, 0, nm + " (return) -> " + what,
                                [xnum, view](GameState& g)
                                {
                                    // X's state: X lends its real card out of its exile (the owner's half of the return),
                                    // then sees our new permanent (its view carries X's own number, as a lent card's does).
                                    if (xnum > 0)
                                    {
                                        for (std::size_t i = 0; i < g.exile.size(); ++i)
                                        {
                                            if (g.exile[i].m_number != xnum) { continue; }
                                            Permanent lent;
                                            lent.card = g.exile[i];
                                            lent.card.m_staged_expiry = 0;
                                            lent.controller_index = 1;
                                            lent.owner_index = 0;
                                            g.exile.erase(g.exile.begin() + static_cast<std::ptrdiff_t>(i));
                                            g.duel_lent.push_back(std::move(lent));
                                            break;
                                        }
                                    }
                                    if (view) { view(g); }
                                },
                                put_own, out);
                }
            }
            if (pp.target_must_block_self_cost.has_value())
            {
                const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.target_must_block_self_cost);
                for (const Permanent& q : X.battlefield)
                {
                    if (q.controller_index != 0 || !HasBecomesTargetTrigger(q) || !SistersExileTargetable(X, 1, col, q)) { continue; }
                    const int t = q.card.m_number;
                    PushAbility(c, unusable, src, false, false, cost, 0, nm + " (must block) -> " + NameOf(X, t),
                                [t](GameState& g) { (void)PermanentBecomesTarget(g, t); }, {}, out, t);
                }
            }
        }
#if MTG_W3OFF_HAVE_W1_2
        // TAP PINGERS (PG4: Razorfin Hunter, Goblin Sharpshooter): the Lavamancer shape. Goblin Sharpshooter's "whenever
        // a creature dies, untap" does not fire for our projection during X's turn (G8: our triggers resolve after the
        // turn), so it pings once per turn here (GAP sharpshooter_untap_on_death, reported).
        if (pp.tap_ping_damage > 0 && tap_ok && BurnSourceOk(c, src))
        {
            const int amount = pp.tap_ping_damage;
            std::vector<int> targets;
            if (pp.tap_ping_any_target)
            {
                if (c.window == Window::EndStep || c.window == Window::AfterCast || c.human) { targets.push_back(0); }
                for (int n : CreatureTargets(c, amount, false)) { targets.push_back(n); }
            }
            for (int t : targets)
            {
                PushAbility(c, unusable, src, true, false, ManaCost{}, 0, nm + " -> " + TargetLabel(X, t),
                            [dd, amount, t](GameState& g)
                            {
                                if (t != 0 && BfIndex(g, t) < 0) { return; }
                                (void)DealPermanentAbilityDamage(g, 1, *dd, amount, t, /*ask_human=*/false);
                            },
                            {}, out, t);
            }
        }
#endif
#if MTG_W3OFF_HAVE_P1A && MTG_W3OFF_HAVE_P1B
        // GORILLA SHAMAN: {X}{X}{1}, no {T} (usable while summoning sick): destroy target noncreature artifact with mana
        // value X -- X is the target's MV (one option per target). One activation per window (G5).
        if (pp.destroy_noncreature_artifact_mv_x_cost.has_value())
        {
            DestroyTargetSpec spec;
            spec.type_mask = kDestroyTypeArtifact;
            spec.noncreature = true;
            spec.n_max = 1;
            const std::uint32_t col = p.card.m_color_mask;
            for (int t : XTargets(c, [&](const Permanent& q) { return DestroyTargetLegal(X, 1, q, spec, col); }))
            {
                if (c.window == Window::AfterCast && Narrow(c) && !SpellThreatens(c, src) && !In(SpellTargetNums(X, c.site), t)) { continue; }
                const int mv = X.battlefield[static_cast<std::size_t>(BfIndex(X, t))].card.m_mana_cost.ManaValue();
                PushAbility(c, unusable, src, false, false, GorillaShamanCostFor(*d, mv), 0,
                            nm + " (X=" + std::to_string(mv) + ") -> " + NameOf(X, t),
                            [dd, spec, col, t, mv](GameState& g)
                            {
                                DestroyTargetSpec at = spec;
                                at.exact_mv = mv;   // X was fixed at activation as the target's MV (P1b's exact_mv)
                                (void)ResolveDestroyTargetSpec(g, 1, *dd, at, col, false, DestroyUpToArtEnchPin(std::vector<int>{ t }));
                            },
                            {}, out, t);
            }
        }
        // HELLDOZER (Discard Land Destruction, 2026-12-28): {B}{B}{B}, {T}: destroy target land (X's); "if that land was
        // nonbasic, untap this creature". Removal (THE REMOVAL WINDOW RULE, default off: every X land in every window).
        // The destroy is P1a's shared core in X's state; the untap lands in BOTH states only when the ability resolves:
        // X's projection in `resolve` (the target's last known information, a fizzle leaves it tapped) and our own
        // permanent in `resolve_own` (the target's basic-ness read at the menu; an option is one target, and its target
        // leaving before resolution is the one disclosed approximation). One activation per window (G5, as Gorilla
        // Shaman): after a nonbasic untap the NEXT window offers it again, two in one window are not offered.
        if (pp.tap_destroy_land_cost.has_value() && tap_ok && RemovalSourceOk(c, src))
        {
            DestroyTargetSpec spec;
            spec.type_mask = kDestroyTypeLand;
            spec.n_max     = 1;
            spec.ability   = true;
            const std::uint32_t col = p.card.m_color_mask;
            const ManaCost cost = EffectiveActivationCost(own, 0, p.card, *pp.tap_destroy_land_cost);
            const bool untap_rule = pp.tap_destroy_land_untap_if_nonbasic;
            const int proj = kProjBase + src;
            for (int t : XTargets(c, [&](const Permanent& q) { return DestroyTargetLegal(X, 1, q, spec, col); }))
            {
                if (c.window == Window::AfterCast && Narrow(c) && !SpellThreatens(c, src) && !In(SpellTargetNums(X, c.site), t)) { continue; }
                const bool untap = untap_rule
                    && !IsBasicLandCard(X.battlefield[static_cast<std::size_t>(BfIndex(X, t))].card);
                PushAbility(c, unusable, src, /*tap=*/true, /*sac=*/false, cost, 0, nm + " -> " + NameOf(X, t),
                            [dd, spec, col, t, untap_rule, proj](GameState& g)
                            {
                                DestroyTargetLki lki;
                                const bool resolved = ResolveDestroyTargetSpec(g, 1, *dd, spec, col, false,
                                                                               DestroyUpToArtEnchPin(std::vector<int>{ t }),
                                                                               nullptr, &lki);
                                if (resolved && untap_rule && lki.land && !lki.basic)
                                {
                                    const int i = BfIndex(g, proj);
                                    if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].tapped = false; }
                                }
                            },
                            [src, untap](GameState& g)
                            {
                                if (!untap) { return; }
                                const int i = BfIndex(g, src);
                                if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].tapped = false; }
                            },
                            out, t);
            }
        }
        // STRIP MINE / WASTELAND: {T}, sacrifice this land: destroy target (nonbasic) land (X's). Their oracle brackets
        // deferred the opponent-turn windows; the same shape as Helldozer with the sacrifice as a cost and no mana (the
        // source never pays its own cost). Removal (THE REMOVAL WINDOW RULE, default off). One per window.
        if (pp.tap_sac_destroy_land && tap_ok && RemovalSourceOk(c, src) && !(p.card.IsLand() && LandTypeChangedToIsland(own, p)))
        {
            DestroyTargetSpec spec;
            spec.type_mask     = kDestroyTypeLand;
            spec.n_max         = 1;
            spec.ability       = true;
            spec.nonbasic_only = pp.tap_sac_destroy_land_nonbasic_only;
            const std::uint32_t col = p.card.m_color_mask;
            for (int t : XTargets(c, [&](const Permanent& q) { return DestroyTargetLegal(X, 1, q, spec, col); }))
            {
                if (c.window == Window::AfterCast && Narrow(c) && !SpellThreatens(c, src) && !In(SpellTargetNums(X, c.site), t)) { continue; }
                PushAbility(c, unusable, src, /*tap=*/true, /*sac=*/true, ManaCost{}, 0, nm + " -> " + NameOf(X, t),
                            [dd, spec, col, t](GameState& g)
                            { (void)ResolveDestroyTargetSpec(g, 1, *dd, spec, col, false, DestroyUpToArtEnchPin(std::vector<int>{ t })); },
                            {}, out, t);
            }
        }
#endif
#if MTG_W3OFF_HAVE_W1_4
        // RATCHET BOMB tick: in every window (the default; the header's lever note: the end-step-only shape is NOT a
        // proven fold -- a tapper or an ability-shutoff before the end step makes an earlier tick strictly better), at X's
        // end step only with MTG_DUEL_RATCHET_TICK_END_STEP=1. The counter is OUR state's.
        if (pp.tap_add_charge_self && tap_ok && (c.window == Window::EndStep || c.human || !RatchetTickEndStepOnly()))
        {
            PushAbility(c, unusable, src, true, false, ManaCost{}, 0, nm + " (tick)", {},
                        [src](GameState& g)
                        { const int i = BfIndex(g, src); if (i >= 0) { ++g.battlefield[static_cast<std::size_t>(i)].charge_counters; } },
                        out);
        }
        // RATCHET BOMB detonate: destroy each nonland permanent (both sides) with MV = its charge counters. Offered when
        // some affected permanent of X's passes the window rule.
        if (pp.tap_sac_destroy_nonland_mv_eq_charge && tap_ok && RemovalSourceOk(c, src))
        {
            const int n = p.charge_counters;
            bool any = false;
            for (const Permanent& q : X.battlefield)
            {
                if (q.controller_index == 0 && !q.card.IsLand() && W14PermanentManaValue(q) == n && AdmitTarget(c, X, q))
                { any = true; break; }
            }
            if (any || (c.window == Window::AfterCast && SpellThreatens(c, src)))
            {
                const int self_proj = kProjBase + src;
                PushAbility(c, unusable, src, true, true, ManaCost{}, 0, nm + " (detonate " + std::to_string(n) + ")",
                            [n, self_proj, nm](GameState& g)
                            {
                                std::vector<int> nums;
                                W14RatchetDestroySet(g, self_proj, n, nums);   // W1-4's set, read on resolution (608.2h)
                                if (!nums.empty()) { DestroyNums(g, 1, nums, nm); }
                            },
                            {}, out);
            }
        }
        // TORMOD'S CRYPT: exile X's graveyard while it is not empty, in every window (the default); after a cast only (the
        // spell may use it: a reanimation, a flashback follow-up, delve) under THE REMOVAL WINDOW RULE. Exiling OUR
        // graveyard is not offered (GAP crypt_own_graveyard).
        if (pp.tap_sac_exile_target_player_graveyard && tap_ok && !X.players[0].graveyard.empty()
            && (c.window == Window::AfterCast || !Narrow(c)))
        {
            PushAbility(c, unusable, src, true, true, ManaCost{}, 0, nm + " -> opponent's graveyard",
                        [](GameState& g)
                        {
                            for (Card& gc : g.players[0].graveyard) { g.exile.push_back(gc); }
                            g.players[0].graveyard.clear();
                        },
                        {}, out);
        }
#endif
#if MTG_W3OFF_HAVE_W1
        // KARAKAS: X's legendary creature to its owner's hand. Bouncing OUR legend (saving it) is not offered (GAP
        // own_bounce_in_window).
        if (pp.tap_bounce_legendary_creature && tap_ok && RemovalSourceOk(c, src))
        {
            for (int t : XTargets(c, [&](const Permanent& q) { return BounceTargetLegal(X, 1, q, BounceScope::LegendaryCreature); }))
            {
                PushAbility(c, unusable, src, true, false, ManaCost{}, 0, nm + " -> " + NameOf(X, t),
                            [t, nm](GameState& g) { (void)BounceTargetByNumber(g, 1, t, BounceScope::LegendaryCreature, nm); },
                            {}, out, t);
            }
        }
#endif
#if MTG_W3OFF_HAVE_P18
        // JAYA BALLARD, TASK MAGE: {T} + discard a card + the mode's mana. Fan = mode x target x DISTINCT discarded name.
        // Legality and resolution are P18's shared TapDiscardTargetLegal / ResolveTapDiscardEffect (608.2b re-check
        // included). The destroy mode is removal (THE REMOVAL WINDOW RULE, default off); the damage modes keep the burn
        // precedent (CreatureTargets, face at the end step / after a cast, the sweep after blockers / at the end step,
        // after a cast only when the spell threatens Jaya). A planeswalker target of the damage mode and the "draw" mode
        // are not offered here (GAP tap_discard_walker_draw).
        // 8 Rack R8-G / G5 (Pack Rat: "{2}{B}, Discard a card: Create a token that's a copy of this creature." -- no {T},
        // instant speed): offered at the OTHER side's END STEP, one option per distinct discarded name (the discard is a
        // COST; pass is always offered beside it). The token enters OUR state (resolve_own: a copy of the source's
        // copiable values; the projection crosses with the next sync). ONE activation per window (the window gives the
        // responder one action, G5); a second at the same end step is a GAP (pack_rat_end_step_repeat). Every source of
        // the name makes the same token, so the first source in battlefield order carries it (identity fold).
        if (TapDiscardAllNoTap(d) && !In(unusable, src) && c.window == Window::EndStep)
        {
            bool canonical = true;
            for (const Permanent& q : own.battlefield)
            {
                if (q.controller_index != 0 || q.card.m_name != p.card.m_name) { continue; }
                canonical = q.card.m_number == src;
                break;
            }
            for (const CardParams::TapDiscardAbilityParam& ab : pp.tap_discard_abilities)
            {
                if (!canonical || ab.effect != "token_copy_self") { continue; }
                std::vector<std::string> seen;
                for (const Card& hc : own.players[0].hand)
                {
                    if (hc.m_is_staged || std::find(seen.begin(), seen.end(), hc.m_name.str()) != seen.end()) { continue; }
                    seen.push_back(hc.m_name.str());
                    const Card src_card = p.card;   // LKI: the token copies these values even if the Rat leaves first
                    PushAbility(c, unusable, src, /*tap=*/false, false, ab.cost, hc.m_number,
                                nm + " (token copy, discard " + hc.m_name.str() + ")",
                                {},
                                [src_card](GameState& g) { CreateTokenCopyOfCard(g, 0, src_card); }, out);
                }
            }
        }
        if (!pp.tap_discard_abilities.empty() && tap_ok)
        {
            std::vector<int> discards;   // one hand card per distinct name
            std::vector<std::string> dn;
            for (const Card& hc : own.players[0].hand)
            {
                if (std::find(dn.begin(), dn.end(), hc.m_name.str()) != dn.end()) { continue; }
                dn.push_back(hc.m_name.str());
                discards.push_back(hc.m_number);
            }
            for (const CardParams::TapDiscardAbilityParam& ab : pp.tap_discard_abilities)
            {
                // Gorgons (Visara the Dreadful): a NO-DISCARD row needs no card -- one pseudo-discard (0 = none) below.
                if (ab.discard && discards.empty()) { continue; }
                std::vector<int> targets;   // 0 = X's face; -2 = no target (each creature and player)
                if (ab.effect == "destroy_target_color_permanent")
                {
                    if (!RemovalSourceOk(c, src)) { continue; }
                    targets = XTargets(c, [&](const Permanent& q) { return TapDiscardTargetLegal(X, 1, ab, q.card.m_number); });
                }
                else if (ab.effect == "destroy_target_creature")
                {
                    // Gorgons (Visara): removal (THE REMOVAL WINDOW RULE, default off: every legal creature of X's in
                    // every window -- after attackers it removes an attacker from combat, at the end step it is the
                    // untap-for-our-turn rhythm, after a cast it answers an aura / pump target). OUR OWN creatures are
                    // not offered off-turn (GAP own_destroy_in_window, the Karakas precedent).
                    if (!RemovalSourceOk(c, src)) { continue; }
                    targets = XTargets(c, [&](const Permanent& q) { return TapDiscardTargetLegal(X, 1, ab, q.card.m_number); });
                }
                else if (ab.effect == "damage_any_target")
                {
                    if (!BurnSourceOk(c, src)) { continue; }
                    if (c.window == Window::EndStep || c.window == Window::AfterCast || c.human) { targets.push_back(0); }
                    for (int n : CreatureTargets(c, ab.amount, false)) { targets.push_back(n); }
                }
                else if (ab.effect == "damage_each_creature_and_player")
                {
                    if (!BurnSourceOk(c, src)) { continue; }
                    if (c.window == Window::AfterBlockers || c.window == Window::EndStep || c.human) { targets.push_back(-2); }
                }
                const CardParams::TapDiscardAbilityParam abv = ab;   // captured by value (the closure outlives the menu)
                const std::size_t ndisc = abv.discard ? discards.size() : 1;   // Gorgons: one pseudo-discard (none)
                for (int t : targets)
                {
                    for (std::size_t di = 0; di < ndisc; ++di)
                    {
                        const int disc = abv.discard ? discards[di] : 0;
                        std::string lbl = abv.discard ? nm + " (" + abv.effect + ", discard " + dn[di] + ")"
                                        : abv.effect == "destroy_target_creature" ? nm + " (destroy)"   // Gorgons: Visara
                                        : nm + " (" + abv.effect + ")";
                        if (t != -2) { lbl += " -> " + TargetLabel(X, t); }
                        PushAbility(c, unusable, src, true, false, abv.cost, disc, lbl,
                                    [dd, abv, t, nm](GameState& g) { ResolveTapDiscardEffect(g, 1, *dd, abv, t < 0 ? 0 : t, nm); },
                                    {}, out, t > 0 ? t : 0);
                    }
                }
            }
        }
#endif
#if MTG_W3OFF_HAVE_P15 && MTG_W3OFF_HAVE_P1A && MTG_W3OFF_HAVE_P1B
        // LIQUIMETAL TORQUE + an artifact answer as ONE option (we hold priority across both: CR 117.3c; the window gives
        // the responder one action, G5, so the pair is composed): Torque makes X's nonland permanent an artifact until end
        // of turn, then our Gorilla Shaman destroys it (X = its MV). Torque + a Smash-type instant is the same shape and is
        // owed with R3's stacking (G5), reported.
        if (!pp.tap_grant_artifact_type_target.empty() && tap_ok && RemovalSourceOk(c, src))
        {
            for (const Permanent& sh : own.battlefield)
            {
                const CardDefinition* sd = Def(sh.card);
                if (sh.controller_index != 0 || sd == nullptr || !sd->params.destroy_noncreature_artifact_mv_x_cost.has_value()
                    || !Live(c, sh.card.m_number))
                { continue; }
                const int shn = sh.card.m_number;
                const std::uint32_t scol = sh.card.m_color_mask;
                for (int t : XTargets(c, [&](const Permanent& q)
                                      { return !IsCreatureNow(q) && TapGrantArtifactTargetLegal(X, 1, *d, q); }))
                {
                    const int mv = X.battlefield[static_cast<std::size_t>(BfIndex(X, t))].card.m_mana_cost.ManaValue();
                    const ManaCost scost = GorillaShamanCostFor(*sd, mv);
                    const std::size_t at = out.size();
                    PushAbility(c, unusable, src, true, false, scost, 0,
                                nm + " + " + sh.card.m_name.str() + " (X=" + std::to_string(mv) + ") -> " + NameOf(X, t),
                                [dd, sd, scol, t, nm](GameState& g)
                                {
                                    if (!ResolveTapGrantArtifact(g, 1, *dd, nm, t)) { return; }
                                    DestroyTargetSpec spec;
                                    spec.type_mask = kDestroyTypeArtifact;
                                    spec.noncreature = true;
                                    spec.n_max = 1;
                                    (void)ResolveDestroyTargetSpec(g, 1, *sd, spec, scol, false, DestroyUpToArtEnchPin(std::vector<int>{ t }));
                                },
                                {}, out, t);
                    (void)at;
                    (void)shn;
                }
                break;   // one Shaman: identical
            }
        }
#endif
        if (out.size() != before) { done.push_back(nm + (p.tapped ? "#t" : "#u")); }
    }
}
}  // namespace offturn

unsigned OffTurnWindows(const GameState& own)
{
    using namespace offturn;
    unsigned m = 0;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        const CardParams& pp = d->params;
        if (pp.maze_untap_prevent_attacker && !p.tapped)
        { m |= WindowBit(Window::AfterAttackers) | WindowBit(Window::AfterBlockers); }
        if (pp.monstrosity_cost.has_value() && !p.monstrous) { m |= AllOffWindows(); }   // Gorgons: monstrosity
        // Gorgons: Reaper of the Wilds -- deathtouch after blockers, hexproof in response to a spell (no {T}).
        if (pp.activate_self_deathtouch_cost.has_value()) { m |= WindowBit(Window::AfterBlockers); }
        if (pp.activate_self_hexproof_cost.has_value())   { m |= WindowBit(Window::AfterCast); }
        if (pp.tap_petrify_target_cost.has_value() && !p.tapped) { m |= AllOffWindows(); }   // Gorgons: Xathrid's petrify
        if (pp.return_exiled_with_self_cost.has_value() || pp.target_must_block_self_cost.has_value())
        { m |= AllOffWindows(); }   // Gorgons: Sisters' {2}{B} return / {G} at an Image copy (instant speed)
        if (pp.exile_combat_partner_cost.has_value()) { m |= WindowBit(Window::AfterBlockers); }   // Gorgons: Sisters' exile
#if MTG_W3OFF_HAVE_W1_2
        if (pp.tap_ping_damage > 0 && pp.tap_ping_any_target)
        { m |= WindowBit(Window::AfterAttackers) | WindowBit(Window::AfterBlockers) | WindowBit(Window::EndStep) | WindowBit(Window::AfterCast); }
#endif
#if MTG_W3OFF_HAVE_P1B
        if (pp.destroy_noncreature_artifact_mv_x_cost.has_value()) { m |= AllOffWindows(); }
        if (pp.tap_destroy_land_cost.has_value() || pp.tap_sac_destroy_land) { m |= AllOffWindows(); }   // Helldozer, Strip Mine
#endif
#if MTG_W3OFF_HAVE_W1_4
        if (pp.tap_add_charge_self) { m |= RatchetTickEndStepOnly() ? WindowBit(Window::EndStep) : AllOffWindows(); }
        if (pp.tap_sac_destroy_nonland_mv_eq_charge) { m |= AllOffWindows(); }
        if (pp.tap_sac_exile_target_player_graveyard)
        { m |= RemovalWindowRuleOn() ? WindowBit(Window::AfterCast) : AllOffWindows(); }
#endif
#if MTG_W3OFF_HAVE_W1
        if (pp.tap_bounce_legendary_creature) { m |= AllOffWindows(); }
#endif
#if MTG_W3OFF_HAVE_P18
        if (!pp.tap_discard_abilities.empty()) { m |= AllOffWindows(); }
#endif
#if MTG_W3OFF_HAVE_P15
        if (!pp.tap_grant_artifact_type_target.empty()) { m |= AllOffWindows(); }
#endif
        (void)pp;
    }
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr || !d->card.IsInstant()) { continue; }
        const CardParams& pp = d->params;
        bool hit = false;
#if MTG_W3OFF_HAVE_P1A
        hit = hit || HasExactDestroyTarget(pp);
#endif
#if MTG_W3OFF_HAVE_W1_3
        hit = hit || pp.destroy_target_nonartifact || !pp.destroy_target_non_subtype.empty()
                  || (pp.cast_lifegain_equals_x && !pp.damage_x_per_land_subtype.empty())
                  || (OffTurnPushDrownOn()   // STAGE-2 MILL M-C4: Fatal Push, Drown in the Loch's destroy mode
                      && (pp.destroy_target_creature_max_mv > 0 || pp.modal_counter_or_destroy_by_controller_graveyard));
#endif
#if MTG_W3OFF_HAVE_W1
        hit = hit || pp.bounce_target_permanent;
#endif
        // WK-C3: Swords to Plowshares / Unexpectedly Absent (lever above).
        hit = hit || (OffTurnExileRemovalOn() && d->tmpl == CardTemplate::Removal
                      && ((pp.targeting == Targeting::Creature && pp.controller_lifegain_equals_power && !pp.tuck_to_library)
                          || (pp.tuck_to_library && pp.tuck_fixed_depth <= 0 && pp.targeting == Targeting::NonlandPermanent)));
#if MTG_W3OFF_HAVE_P19
        if (pp.tap_or_untap_target_permanent)
        {
            m |= RemovalWindowRuleOn()
                     ? (WindowBit(Window::DrawStep) | WindowBit(Window::BeginCombat) | WindowBit(Window::AfterAttackers))
                     : AllOffWindows();
        }
#endif
        (void)pp;
        if (hit) { m |= AllOffWindows(); }
    }
    return m;
}

void OffTurnMenu(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    if (c.active == nullptr || c.owner == nullptr) { return; }
    offturn::SpellOptions(c, unusable, out);
    offturn::AbilityOptions(c, unusable, out);
}

// ---- 7c. THE ACTIVE SIDE'S OWN COMBAT (after blockers, CR 117.3b; USER Q9's route; integration plan Q19) ----------
// X (player 0 of `active`) acts in its own state; Y's blockers are projections (controller 1). Every option's
// `pay_active` is the WHOLE action (cost + effect): the route applies it to the scorer's copies and then for real, and Y's
// counter-response to it is the window that follows (not modelled in X's leaf: the route's stated approximation; a
// counter war over it is R3/R5's exchange).
namespace offturn
{
// The exact payment (duel sweep 2 N1/N2: PayMana -- the shared payer, else the direct one; `g` untouched on failure),
// extended to W3-OFF's active-side options at integration.
bool PayActiveMana(GameState& g, const ManaCost& cost)
{
    if (cost.ManaValue() <= 0) { return true; }
    return PayMana(g, {}, cost);
}
// Y's blockers (card numbers) at this after-blockers site.
std::vector<int> BlockerNums(const GameState& X, const duelhook::PrioritySite& site)
{
    std::vector<int> out;
    if (site.blocks == nullptr) { return out; }
    for (const std::vector<int>& row : *site.blocks)
    { for (int n : row) { if (BfIndex(X, n) >= 0 && !In(out, n)) { out.push_back(n); } } }
    return out;
}
// The responder's permanents (card numbers) the active side's own removal / pinger may aim at after blockers: every
// permanent it controls (the default; each family checks legality), only its BLOCKERS under THE REMOVAL WINDOW RULE.
std::vector<int> ActiveTargetNums(const GameState& X, const duelhook::PrioritySite& site)
{
    if (RemovalWindowRuleOn()) { return BlockerNums(X, site); }
    std::vector<int> out;
    for (const Permanent& q : X.battlefield) { if (q.controller_index == 1) { out.push_back(q.card.m_number); } }
    return out;
}
void PushActiveSpell(GameState const& active, const Card& h, const CardDefinition* d, int t,
                     std::function<void(GameState&)> effect, std::vector<Option>& out)
{
    const ManaCost full = EffectiveSpellCostFor(*d, active, 0);
    const int hn = h.m_number;
    const CardDefinition* dd = d;
    // 8 Rack R8-H: Phyrexian pips -- one option per life-paid pip count (PushSpell's rule; k = 0 only for every other
    // card, byte-identical).
    const int pips = full.phyrexian_count;
    const int life_now = (pips > 0 && CanPayLifeNow(active, 0, 2)) ? active.players[0].life : 0;
    for (int k = 0; k <= pips; ++k)
    {
        if (k > 0 && life_now <= 2 * k) { break; }
        ManaCost cost = full;
        if (k > 0) { cost.StripPhyrexianForLife(k); }
        if (!CanPayLive(active, {}, cost)) { continue; }   // the exact payment (sweep 2 N1, extended at integration)
        const int life_paid = 2 * k;
        Option o;
        o.label = h.m_name.str() + " -> " + NameOf(active, t)
                + (life_paid > 0 ? " (paid " + std::to_string(life_paid) + " life)" : std::string());
        o.spell_def = d;
        o.spell_number = hn;
        o.pay_active = [hn, cost, dd, effect, life_paid](GameState& g)
        {
            std::vector<Card> gy;
            if (!TakeFromHand(g, hn, gy)) { return; }
            (void)PayActiveMana(g, cost);
            if (life_paid > 0) { (void)LoseLife(g, 0, life_paid); }
            for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
            FireOnCastTriggers(g, *dd, cost.ManaValue());
            if (effect) { effect(g); }
        };
        out.push_back(std::move(o));
    }
}
// Gorgons (Visara the Dreadful): the index of the source's NO-DISCARD "destroy target creature" tap row (the P18 family,
// TapDiscardAbilityParam::discard false), or -1. Only such a row is offered at the active side's own after-blockers
// priority (Jaya's discard rows stay responder-only, as before).
int ActiveTapDestroyRow(const CardDefinition& d)
{
    for (int i = 0; i < static_cast<int>(d.params.tap_discard_abilities.size()); ++i)
    {
        const CardParams::TapDiscardAbilityParam& ab = d.params.tap_discard_abilities[static_cast<std::size_t>(i)];
        if (!ab.discard && ab.effect == "destroy_target_creature") { return i; }
    }
    return -1;
}
}  // namespace offturn

// Read BEFORE X's turn (DuelRunner's x_own_windows, on X's state at the end of the other side's turn), so a cheap
// over-approximation over X's OWN cards: a Maze or a pinger tapped now untaps in X's untap step (no tapped test), and a
// Maze (a land: it taps the turn it is played) or an instant may be drawn and played this turn -- hence X's battlefield,
// hand AND library. X's own zones only; the library is read for this cost gate alone, never for a choice: the options
// are rebuilt from the live board and hand when the after-blockers step comes (OffTurnActiveOptions).
unsigned OffTurnActiveWindows(const GameState& active)
{
    using namespace offturn;
    bool any = false;
    for (const Permanent& p : active.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        any = any || d->params.maze_untap_prevent_attacker;
        any = any || (d->params.monstrosity_cost.has_value() && !p.monstrous);   // Gorgons: monstrosity after blockers
        any = any || ActiveTapDestroyRow(*d) >= 0;   // Gorgons: Visara's {T} destroy after blockers
#if MTG_W3OFF_HAVE_W1_2
        any = any || (d->params.tap_ping_damage > 0 && d->params.tap_ping_any_target);
#endif
    }
    auto from_zone = [&any](const auto& zone)   // hand (std::vector<Card>) and library (Library)
    {
        for (const Card& h : zone)
        {
            if (any) { return; }
            const CardDefinition* d = Def(h);
            if (d == nullptr) { continue; }
            any = any || d->params.maze_untap_prevent_attacker;
            any = any || d->params.monstrosity_cost.has_value();   // Gorgons: a Gorgon cast this turn may activate it
            any = any || ActiveTapDestroyRow(*d) >= 0;   // Gorgons: a hasted / next-turn Visara (cheap over-approximation)
            if (!d->card.IsInstant()) { continue; }
#if MTG_W3OFF_HAVE_P1A
            any = any || HasExactDestroyTarget(d->params);
#endif
#if MTG_W3OFF_HAVE_W1_3
            any = any || d->params.destroy_target_nonartifact || !d->params.destroy_target_non_subtype.empty()
                      || (d->params.cast_lifegain_equals_x && !d->params.damage_x_per_land_subtype.empty());
#endif
        }
    };
    from_zone(active.players[0].hand);
    from_zone(active.players[0].library);
    return any ? WindowBit(Window::AfterBlockers) : 0u;
}

void OffTurnActiveOptions(const GameState& active, const duelhook::PrioritySite& site, std::vector<Option>& out)
{
    using namespace offturn;
    if (site.window != Window::AfterBlockers || site.atk_idx == nullptr || site.atk_idx->empty()) { return; }
    const GameState& X = active;
    // MAZE OF ITH on our own attacker: it deals and takes no combat damage and stays untapped (a blocked attacker saved,
    // or pseudo-vigilance). Searched against pass; no prune.
    std::vector<int> atk;
    for (int i : *site.atk_idx)
    { if (i >= 0 && i < static_cast<int>(X.battlefield.size())) { atk.push_back(X.battlefield[static_cast<std::size_t>(i)].card.m_number); } }
    std::vector<std::string> done;
    for (const Permanent& p : X.battlefield)
    {
        if (p.controller_index != 0 || p.tapped) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        const int src = p.card.m_number;
        const std::string nm = p.card.m_name.str();
        if (std::find(done.begin(), done.end(), nm) != done.end()) { continue; }
        const std::size_t before = out.size();
        if (d->params.maze_untap_prevent_attacker)
        {
            std::vector<int> cand;
            for (int n : atk)
            {
                const int i = BfIndex(X, n);
                if (i >= 0 && !X.battlefield[static_cast<std::size_t>(i)].maze_shield_eot
                    && AbilityCanTarget(X, X.battlefield[static_cast<std::size_t>(i)], 0, p.card.m_color_mask))
                { cand.push_back(n); }
            }
            for (int t : Fold(X, cand))
            {
                Option o;
                o.label = nm + " -> own " + NameOf(X, t);
                o.pay_active = [src, t](GameState& g)
                {
                    const int si = BfIndex(g, src);
                    if (si < 0) { return; }
                    g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                    (void)ResolveMazeOfIth(g, t);
                };
                out.push_back(std::move(o));
            }
        }
#if MTG_W3OFF_HAVE_W1_2
        // A tap pinger of ours at a blocker (kill it before damage) -- or, by default, any legal creature of theirs.
        if (d->params.tap_ping_damage > 0 && d->params.tap_ping_any_target && CanTapNow(p, X.battlefield))
        {
            const int amount = d->params.tap_ping_damage;
            const CardDefinition* dd = d;
            for (int t : ActiveTargetNums(X, site))
            {
                const int i = BfIndex(X, t);
                if (i < 0 || !BurnPermanentTargetLegal(X, 0, X.battlefield[static_cast<std::size_t>(i)])) { continue; }
                Option o;
                o.label = nm + " -> " + NameOf(X, t);
                o.pay_active = [src, t, dd, amount](GameState& g)
                {
                    const int si = BfIndex(g, src);
                    if (si < 0 || BfIndex(g, t) < 0) { return; }
                    g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                    (void)DealPermanentAbilityDamage(g, 0, *dd, amount, t, /*ask_human=*/false);
                };
                out.push_back(std::move(o));
            }
        }
#endif
        // GORGONS: VISARA THE DREADFUL's "{T}: Destroy target creature. It can't be regenerated." at our own after-blockers
        // priority: kill a BLOCKER (our blocked attacker stays blocked, CR 509.1h, and survives) -- or, by default, any
        // legal creature of theirs (ActiveTargetNums; THE REMOVAL WINDOW RULE narrows to the blockers). Visara must be
        // untapped (it did not attack: no vigilance) and able to tap. The whole action is `pay_active`: the {T} (and a
        // row's mana, if any), then the shared resolver ResolveTapDiscardEffect. Searched against pass; no prune.
        // Gorgons review: the P16 chokepoint (a petrified / Needled Visara can't activate), as the Reaper / petrify options do.
        if (const int row = ActiveTapDestroyRow(*d); row >= 0 && CanTapNow(p, X.battlefield)
            && !ActivationBlocked(X, p.card, &p, 0, ActKind::Other))
        {
            const CardParams::TapDiscardAbilityParam abv = d->params.tap_discard_abilities[static_cast<std::size_t>(row)];
            const ManaCost cost = EffectiveActivationCost(X, 0, p.card, abv.cost);
            std::vector<int> un{ src };
            const CardDefinition* dd = d;
            if (cost.ManaValue() <= 0 || CanPayLive(X, un, cost))
            {
                for (int t : ActiveTargetNums(X, site))
                {
                    if (!TapDiscardTargetLegal(X, 0, abv, t)) { continue; }
                    Option o;
                    o.label = nm + " (destroy) -> " + NameOf(X, t);
                    o.order_target = t;
                    o.pay_active = [src, t, dd, abv, cost, nm](GameState& g)
                    {
                        const int si = BfIndex(g, src);
                        if (si < 0 || BfIndex(g, t) < 0) { return; }
                        g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                        if (!PayActiveMana(g, cost)) { return; }
                        ResolveTapDiscardEffect(g, 0, *dd, abv, t, nm);
                    };
                    out.push_back(std::move(o));
                }
            }
        }
        if (out.size() != before) { done.push_back(nm); }
    }
    // GORGONS: MONSTROSITY of our own (Keepsake Gorgon / Hythonia the Cruel) after blockers: no {T}, so an ATTACKING
    // (tapped) Gorgon may activate it -- the counters land before combat damage, Keepsake's trigger kills a blocker (or,
    // by default, any legal creature of theirs: ActiveTargetNums), Hythonia's wipes every non-Gorgon creature. The whole
    // action is `pay_active` (the mana, then the shared resolver ResolveMonstrosity with no nested priority point).
    // Keepsake with no legal target: the counters-only option. Searched against pass; no prune.
    {
        std::vector<std::string> mdone;
        for (const Permanent& p : X.battlefield)
        {
            if (p.controller_index != 0) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d == nullptr || !MonstrosityActivatable(p, *d)) { continue; }
            if (ActivationBlocked(X, p.card, &p, 0, ActKind::Other)) { continue; }   // Gorgons review: P16 (petrified / Needle)
            const std::string nm = p.card.m_name.str();
            const std::string key = nm + (p.tapped ? "#t" : "#u");
            if (std::find(mdone.begin(), mdone.end(), key) != mdone.end()) { continue; }
            const ManaCost cost = EffectiveActivationCost(X, 0, p.card, *d->params.monstrosity_cost);
            std::vector<int> un{ p.card.m_number };
            if (!CanPayLive(X, un, cost)) { continue; }
            const int src = p.card.m_number;
            const CardDefinition* dd = d;
            const std::size_t before = out.size();
            auto push = [&](int t, const std::string& label)
            {
                Option o;
                o.label = label;
                o.order_target = t > 0 ? t : 0;
                o.pay_active = [src, dd, cost, t](GameState& g)
                {
                    if (BfIndex(g, src) < 0) { return; }
                    std::vector<int> unp{ src };
                    if (!PayMana(g, unp, cost)) { return; }
                    const int si = BfIndex(g, src);   // re-found: a payment may erase entries (a cracked Treasure)
                    if (si < 0) { return; }
                    (void)ResolveMonstrosity(g, 0, si, *dd, t, /*flt=*/2, /*inline_point=*/false);
                };
                out.push_back(std::move(o));
            };
            if (MonstrousTriggerTargeted(d->params))
            {
                const DestroyTargetSpec spec = MonstrousTriggerSpecOf(*d);
                bool any_legal = false;
                for (const Permanent& q : X.battlefield)
                { if (DestroyTargetLegal(X, 0, q, spec, p.card.m_color_mask)) { any_legal = true; break; } }
                if (!any_legal) { push(0, nm + " (monstrosity, no target)"); }
                else
                {
                    std::vector<int> cand;
                    for (int t : ActiveTargetNums(X, site))
                    {
                        const int i = BfIndex(X, t);
                        if (i >= 0 && DestroyTargetLegal(X, 0, X.battlefield[static_cast<std::size_t>(i)], spec, p.card.m_color_mask))
                        { cand.push_back(t); }
                    }
                    for (int t : Fold(X, cand)) { push(t, nm + " (monstrosity) -> " + NameOf(X, t)); }
                }
            }
            else if (!d->params.monstrous_destroy_all_non_subtype.empty())
            { push(0, nm + " (monstrosity: destroy all non-" + d->params.monstrous_destroy_all_non_subtype + " creatures)"); }
            if (out.size() != before) { mdone.push_back(key); }
        }
    }
    // Instants from our hand at the responder's blockers (any of its legal permanents by default: ActiveTargetNums).
    std::vector<std::string> names;
    for (const Card& h : X.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr || !d->card.IsInstant()) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const CardDefinition* dd = d;
        (void)dd;
        for (int t : ActiveTargetNums(X, site))
        {
            const int i = BfIndex(X, t);
            if (i < 0) { continue; }
            const Permanent& q = X.battlefield[static_cast<std::size_t>(i)];
            (void)q;
#if MTG_W3OFF_HAVE_P1A
            if (HasExactDestroyTarget(d->params) && !d->params.kicker_is_buyback
                && DestroyTargetLegal(X, 0, q, DestroyTargetSpecOf(d->params), d->card.m_color_mask))
            {
                const int draw = d->params.destroy_then_draw;
                PushActiveSpell(X, h, d, t, [dd, t, draw](GameState& g)
                {
                    if (ResolveDestroyTargetSpec(g, 0, *dd, DestroyTargetSpecOf(dd->params), dd->card.m_color_mask,
                                                 dd->params.destroy_same_name_as_target, DestroyUpToArtEnchPin(std::vector<int>{ t }))
                        && draw > 0)
                    { TrickDraw(g, 0, draw); }   // our own library, in our own state (the split route skips: a GAP)
                }, out);
                continue;
            }
#endif
#if MTG_W3OFF_HAVE_W1_3
            if ((d->params.destroy_target_nonartifact || !d->params.destroy_target_non_subtype.empty()
                 || d->params.spell_target_minus_tough > 0)   // 8 Rack R8-H (Dismember)
                && MillRemovalTargetLegal(X, 0, *d, q))
            {
                PushActiveSpell(X, h, d, t, [dd, t](GameState& g)
                {
                    const int bi = BfIndex(g, t);
                    if (bi < 0 || !MillRemovalTargetLegal(g, 0, *dd, g.battlefield[static_cast<std::size_t>(bi)])) { return; }
                    ResolveCreatureRemovalAt(g, bi, *dd, 0, -1);
                }, out);
                continue;
            }
            if (d->params.cast_lifegain_equals_x && !d->params.damage_x_per_land_subtype.empty() && BurnPermanentTargetLegal(X, 0, q))
            {
                PushActiveSpell(X, h, d, t, [dd, t](GameState& g)
                {
                    if (BfIndex(g, t) < 0) { return; }
                    const int x = DynamicBurnAmount(*dd, g, 0);
                    (void)DealPermanentAbilityDamage(g, 0, *dd, x, t, false);
                    if (!g.players_cant_gain_life_this_turn) { g.players[0].life += x; }
                }, out);
                continue;
            }
#endif
        }
    }
}

// ---- 7d. GORGONS: Reaper of the Wilds at the ACTIVE side's own after-blockers priority (implementer 3) ---------------
// Kept out of OffTurnActiveOptions on purpose: that menu is AI-only (DuelRunner ActiveAfterBlockersPut's human gate,
// PREMERGE-INT), and a human Gorgons player must be asked too. DuelRunner calls these OUTSIDE the gate, for both kinds
// of active side. ReaperActiveWindows: the after-blockers bit while we control a Reaper or a Xathrid Gorgon (read at the
// turn's start; a Reaper / Xathrid cast this turn cannot attack or tap: summoning sick -- a hand copy is not read).
unsigned ReaperActiveWindows(const GameState& active)
{
    for (const Permanent& p : active.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        if (d->params.activate_self_deathtouch_cost.has_value()) { return WindowBit(Window::AfterBlockers); }
        if (d->params.tap_petrify_target_cost.has_value()) { return WindowBit(Window::AfterBlockers); }   // Xathrid
    }
    return 0u;
}
void ReaperActiveOptions(const GameState& active, const duelhook::PrioritySite& site, std::vector<Option>& out)
{
    using namespace offturn;
    // GORGONS: REAPER OF THE WILDS (implementer 3) -- "{B}: This creature gains deathtouch until end of turn." at our own
    // after-blockers priority, for our ATTACKING Reaper that is blocked: offered when it can change a kill -- several
    // blockers (deathtouch also lets it assign just 1 lethal damage to each, CR 702.2c / 510.1c), or a lone blocker that
    // is not indestructible and whose remaining toughness its combat power does not cover (a sound dominance). The bit is
    // set on our own permanent (our state; our cleanup ends it). Searched against pass. One option per blocked Reaper (no
    // name fold: two Reapers blocked by different creatures are different choices). Hexproof on our turn is the ANSWER to
    // the responder's targeted action (OpponentResponses.cpp ReaperHexproofAnswerOptions), not an option here.
    if (site.window != Window::AfterBlockers || site.atk_idx == nullptr || site.blocks == nullptr) { return; }
    const GameState& X = active;
    {
        const std::vector<std::vector<int>>& rows = *site.blocks;
        for (std::size_t k = 0; k < site.atk_idx->size() && k < rows.size(); ++k)
        {
            const int ai = (*site.atk_idx)[k];
            if (ai < 0 || ai >= static_cast<int>(X.battlefield.size()) || rows[k].empty()) { continue; }
            const Permanent& p = X.battlefield[static_cast<std::size_t>(ai)];
            if (p.controller_index != 0 || p.temp_deathtouch || CreatureHasDeathtouch(p, X)) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d == nullptr || !d->params.activate_self_deathtouch_cost.has_value()) { continue; }
            if (ActivationBlocked(X, p.card, &p, 0, ActKind::Other)) { continue; }
            const int rpow = std::max(0, CombatPowerOf(p, X));
            bool useful = rows[k].size() > 1;
            for (int b : rows[k])
            {
                const int bi = BfIndex(X, b);
                if (bi < 0) { continue; }
                const Permanent& bq = X.battlefield[static_cast<std::size_t>(bi)];
                if (!bq.HasKeyword(Keyword::Indestructible) && rpow < LethalToughness(bq, X) - bq.damage) { useful = true; }
            }
            if (!useful) { continue; }
            const std::string nm = p.card.m_name.str();
            const ManaCost cost = EffectiveActivationCost(X, 0, p.card, *d->params.activate_self_deathtouch_cost);
            std::vector<int> un{ p.card.m_number };
            if (!CanPayLive(X, un, cost)) { continue; }
            const int src = p.card.m_number;
            Option o;
            o.label = nm + " gains deathtouch (blocked)";
            o.pay_active = [src, cost](GameState& g)
            {
                if (BfIndex(g, src) < 0) { return; }
                std::vector<int> unp{ src };
                if (!PayMana(g, unp, cost)) { return; }
                const int si = BfIndex(g, src);   // re-found: a payment may erase entries (a cracked Treasure)
                if (si >= 0) { g.battlefield[static_cast<std::size_t>(si)].temp_deathtouch = true; }
            };
            out.push_back(std::move(o));
        }
    }
    // GORGONS: XATHRID GORGON'S PETRIFY at our own after-blockers priority ("{2}{B}, {T}: Put a petrification counter on
    // target creature. It gains defender and becomes a colorless artifact in addition to its other types. Its activated
    // abilities can't be activated."): an untapped Xathrid (it did not attack) able to tap, aimed at a legal creature of
    // the responder's -- by default any (ActiveTargetNums; THE REMOVAL WINDOW RULE narrows to the blockers): a blocker
    // stays blocking (defender does not remove it from combat), but it loses its activated abilities before damage (a
    // regeneration, a pump, a sacrifice outlet) and every later attack. One option per identity class (Fold). The whole
    // action is `pay_active`: the {T}, the mana, then the shared resolver ResolveTapPetrify (both worlds' resolver; the
    // responder's permanent is a projection here, so its petrify crosses to its owner as MsgKind::Petrify). Searched
    // against pass; no prune. Here (not in the AI-only OffTurnActiveOptions) so a human Gorgons player is asked too.
    {
        for (const Permanent& p : X.battlefield)
        {
            if (p.controller_index != 0 || p.tapped) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d == nullptr || !d->params.tap_petrify_target_cost.has_value()) { continue; }
            if (!CanTapNow(p, X.battlefield) || ActivationBlocked(X, p.card, &p, 0, ActKind::Other)) { continue; }
            const ManaCost cost = EffectiveActivationCost(X, 0, p.card, *d->params.tap_petrify_target_cost);
            std::vector<int> un{ p.card.m_number };
            if (!CanPayLive(X, un, cost)) { continue; }
            const int src = p.card.m_number;
            const std::uint32_t col = p.card.m_color_mask;
            const std::string nm = p.card.m_name.str();
            std::vector<int> cand;
            for (int t : ActiveTargetNums(X, site))
            {
                const int i = BfIndex(X, t);
                if (i >= 0 && TapPetrifyTargetLegal(X, 0, col, X.battlefield[static_cast<std::size_t>(i)])) { cand.push_back(t); }
            }
            for (int t : Fold(X, cand))
            {
                Option o;
                o.label = nm + " (petrify) -> " + NameOf(X, t);
                o.order_target = t;
                o.pay_active = [src, cost, col, nm, t](GameState& g)
                {
                    const int si = BfIndex(g, src);
                    if (si < 0 || BfIndex(g, t) < 0) { return; }
                    g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                    std::vector<int> unp{ src };
                    if (!PayMana(g, unp, cost)) { return; }
                    (void)ResolveTapPetrify(g, 0, nm, col, t);
                };
                out.push_back(std::move(o));
            }
        }
    }
}
