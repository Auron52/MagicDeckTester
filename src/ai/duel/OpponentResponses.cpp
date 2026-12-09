#include "OpponentResponses.h"
// The opponents' response menus (WP10c): see OpponentResponses.h for what is offered and why each prune is sound.
//
// HOW AN ACTION IS WRITTEN (duelresp::Option, DuelResponse.h). `pay` is the action in OUR own state (player 0): the
// card leaving the hand, the mana, the tap, a creature put onto our battlefield with its enter cascade. It is a pure
// function of the state it is handed and of the window's facts captured by value, so the menu SIMULATES it on a copy of
// our state now to learn what it taps or sacrifices (those permanents' projections are tapped in X's state by
// `pay_active`, so a later window and X's own decisions see the mana as spent) and, for a put, what the new creature
// looks like to the other side (Snapshot, the channel's own projection). `resolve` is the effect in X's state: damage
// through the shared ability-damage primitive (DealPermanentAbilityDamage: shroud, hexproof, the damage events, the
// lethal check), Pyrohemia's activation through PerformDamageEachCreatureAndPlayer, a put as the new projection.
// What it does to our projections (a death, a sacrifice) and to our life crosses back through the channel's Diff; the
// driver adds a put's new projection to X's baseline (RespCtx::added_perms) so it is tracked like any other.
#include "../../cards/CardDatabase.h"
#include "../../core/SpellEffects.h"
#include "../../duel/DuelChannel.h"
#include "../DecisionProviders.h"
#include "../ManaPayment.h"

#include <algorithm>
#include <functional>
#include <string>
#include <utility>

namespace opresp
{
namespace
{
using duel::kProjBase;
using duelhook::Window;
using duelhook::WindowBit;
using duelresp::Option;

const CardDefinition* Def(const Card& c) { return CardDatabase::Instance().LookupCached(c); }

int BfIndex(const GameState& s, int number)
{
    for (std::size_t i = 0; i < s.battlefield.size(); ++i)
    { if (s.battlefield[i].card.m_number == number) { return static_cast<int>(i); } }
    return -1;
}

bool IsVial(const Permanent& p, const CardDefinition* d)
{ return d != nullptr && d->params.upkeep_adds_charge && p.card.m_name == "Aether Vial"; }

// Soulstoke's put (tap_put_from_hand_*, a CREATURE card: "an Elemental creature card"). Stoneforge Mystic's Equipment
// put rides the same params without the creature rider; it is not offered here.
bool IsCreaturePutter(const CardDefinition* d)
{ return d != nullptr && d->params.tap_put_from_hand_cost.has_value() && d->params.tap_put_from_hand_creature_only; }

bool PutterTakes(const CardDefinition& putter, const Card& c)
{
    if (!c.IsCreature()) { return false; }
    for (const std::string& t : putter.params.tap_put_from_hand_types) { if (CardMatchesTypeName(c, t)) { return true; } }
    return false;
}

// Instant burn this menu offers: template direct_damage (no X, not divided, no Searing Blaze's paired target), or Boros
// Charm's damage mode.
bool IsInstantBurn(const CardDefinition* d)
{
    if (d == nullptr || !d->card.IsInstant()) { return false; }
    if (d->params.boros_charm_modal) { return true; }
    if (d->tmpl != CardTemplate::DirectDamage || d->card.m_mana_cost.has_x || d->params.damage_divided) { return false; }
    if (d->params.damage <= 0) { return false; }
    const Targeting t = d->params.targeting;
    return t == Targeting::Any || t == Targeting::Creature || t == Targeting::Player;
}

// A creature whose enter trigger acts on the OTHER side (its targets live in X's state, which our own state's enter
// cascade cannot reach) or that copies on entering. Not put by this menu yet (OpponentResponses.h, NOT OFFERED YET).
bool PutUnsupported(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return p.etb_exile_opp_nonland_nontoken_max_mv > 0 || p.etb_destroy_nonbasic_land_optional
        || p.etb_destroy_artifact_enchantment_optional || p.etb_damage_divided_creatures > 0
        || p.enter_as_copy_of_creature || p.enter_as_copy_of_entrant;
}

// Does this creature pump another creature of ours (a lord)? Then a put after blockers can change the combat.
bool IsLord(const CardDefinition& d) { return !d.params.subtypes_affected.empty(); }

// Our permanents (player 0 of `own`) that cannot be used at this window: their projection has left X's battlefield
// (destroyed, exiled, bounced on X's turn), or X's state has them tapped (an earlier window of ours paid with them, or
// X tapped them). LiveCanPay's reduction (DuelChannel.h), by number.
std::vector<int> Unusable(const GameState& X, const GameState& own)
{
    std::vector<int> out;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const int i = BfIndex(X, kProjBase + p.card.m_number);
        if (i < 0 || X.battlefield[static_cast<std::size_t>(i)].controller_index != 1
            || X.battlefield[static_cast<std::size_t>(i)].tapped)
        { out.push_back(p.card.m_number); }
    }
    return out;
}

// Our permanents whose projection has left X's battlefield this turn.
std::vector<int> Gone(const GameState& X, const GameState& own)
{
    std::vector<int> out;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const int i = BfIndex(X, kProjBase + p.card.m_number);
        if (i < 0 || X.battlefield[static_cast<std::size_t>(i)].controller_index != 1) { out.push_back(p.card.m_number); }
    }
    return out;
}

// Run `f` on `g` with every unusable permanent of ours held tapped (so a payment cannot use it), then release the hold
// on those that were untapped before.
template <class F>
auto WithHeld(GameState& g, const std::vector<int>& unusable, F&& f)
{
    std::vector<int> held;
    for (Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0 || p.tapped) { continue; }
        if (std::find(unusable.begin(), unusable.end(), p.card.m_number) == unusable.end()) { continue; }
        p.tapped = true;
        held.push_back(p.card.m_number);
    }
    auto r = f();
    for (Permanent& p : g.battlefield)
    {
        if (p.controller_index == 0 && std::find(held.begin(), held.end(), p.card.m_number) != held.end())
        { p.tapped = false; }
    }
    return r;
}

bool CanPayLive(const GameState& own, const std::vector<int>& unusable, const ManaCost& cost)
{
    GameState g = own;
    return WithHeld(g, unusable, [&] { return AvailableManaPool(g).CanPay(cost); });
}

// Pay `cost` from our usable sources (the shared payment: which sources is the standing mana-payment exemption).
bool PayMana(GameState& g, const std::vector<int>& unusable, const ManaCost& cost)
{
    return WithHeld(g, unusable, [&]
    {
        ManaPool pool = AvailableManaPool(g);
        if (!pool.CanPay(cost)) { return false; }
        return TapForCostSharedOnce(g, cost, /*for_creature=*/false, 0, &pool, /*honor_legacy_cco=*/false);
    });
}

bool TakeFromHand(GameState& g, int number, std::vector<Card>& to)
{
    Player& me = g.players[0];
    for (std::size_t i = 0; i < me.hand.size(); ++i)
    {
        if (me.hand[i].m_number != number) { continue; }
        to.push_back(me.hand[i]);
        me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

// A creature card of our hand put onto our battlefield (AIEngine's deploy_via_vial body, the put path: the enter
// cascade fires, CR 603.6a; it is not cast, so no cast trigger).
void PutFromHand(GameState& g, int number, bool haste, const std::string& tutor = std::string())
{
    Player& me = g.players[0];
    auto it = std::find_if(me.hand.begin(), me.hand.end(), [&](const Card& c) { return c.m_number == number; });
    if (it == me.hand.end()) { return; }
    const CardDefinition* d = Def(*it);
    if (d == nullptr) { return; }
    Permanent perm;
    perm.card = d->card;
    perm.card.m_number = number;
    perm.controller_index = 0;
    perm.owner_index = 0;
    perm.entered_this_turn = true;
    if (haste) { perm.temp_haste = true; }
    if (d->params.enters_tapped) { perm.tapped = true; }
    g.battlefield.push_back(perm);
    me.hand.erase(it);
    const int slot = static_cast<int>(g.battlefield.size()) - 1;
    FireEtbWatchers(g, 0, slot);
    FireOwnEtbTriggers(g, 0, slot, tutor);
    if (d->params.etb_dig_count > 0)
    {
        const Permanent* self_p = (slot < static_cast<int>(g.battlefield.size())
                                   && g.battlefield[static_cast<std::size_t>(slot)].card.m_name == d->card.m_name)
                                      ? &g.battlefield[static_cast<std::size_t>(slot)] : nullptr;
        PerformEtbDig(g, 0, d->params, self_p);
    }
    if (perm.card.HasSupertype(Supertype::Legendary)) { EnforceLegendRule(g, 0); }
}

// The ETB tutor axis of a put creature (Flamekin Harbinger: "search your library for an Elemental card ... put it on
// top"). NO GREEDY in the window: the menu branches over it exactly as the main-phase tutor axis does -- one option
// per distinct name the deck's provider ranks (RankedTutorCandidates; the provider restricts and orders, it does not
// pick), plus the decline when the search is optional. The FovForecast scorer cannot tell the names apart within
// X's turn, so ties go to the first (the provider's front, = the unpinned default); Y's real state still carries the
// fetched card. {""} for a put with no single-card ETB tutor (nothing to choose).
std::vector<std::string> PutTutorTargets(const GameState& own, const CardDefinition& d)
{
    const CardParams& p = d.params;
    if (!(p.tutor_to_hand || p.tutor_to_top) || p.tutor_types.empty() || p.etb_reveal_count != 0
        || p.etb_tutor_hand_count > 1) { return {std::string()}; }
    std::vector<std::string> out;
    for (const std::string& c : RankedTutorCandidates(ResolveProvider(own), own, 0, p))
    { if (std::find(out.begin(), out.end(), c) == out.end()) { out.push_back(c); } }
    if (p.tutor_optional) { out.push_back(kTutorDeclineTarget); }
    if (out.empty()) { out.push_back(std::string()); }
    return out;
}

// What a `pay` does that X's state must mirror at once: our permanents it tapped or removed (their projections are
// tapped in X's state), learned by running it on a copy of our state now. Also returns that copy.
std::vector<int> TapsOf(const GameState& own, const GameState& after)
{
    std::vector<int> out;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const int i = BfIndex(after, p.card.m_number);
        if (i < 0 || (after.battlefield[static_cast<std::size_t>(i)].tapped && !p.tapped)) { out.push_back(p.card.m_number); }
    }
    return out;
}

std::function<void(GameState&)> TapProjections(std::vector<int> taps)
{
    return [taps](GameState& X)
    {
        for (int n : taps)
        {
            const int i = BfIndex(X, kProjBase + n);
            if (i >= 0 && X.battlefield[static_cast<std::size_t>(i)].controller_index == 1)
            { X.battlefield[static_cast<std::size_t>(i)].tapped = true; }
        }
    };
}

bool SameBaked(const Card& a, const Card& b)
{
    return a.m_power == b.m_power && a.m_toughness == b.m_toughness && a.m_keyword_mask == b.m_keyword_mask
        && a.m_type_mask == b.m_type_mask;
}

// A put's effect in X's state: the new projections (the put creature, anything its enter cascade made), and every
// existing projection of ours whose baked characteristics the put changed (a lord's pump), from our Snapshot before
// and after the put. `sac_new` = the put creature is sacrificed at the beginning of the next end step (Soulstoke).
std::function<void(GameState&)> PutResolve(const GameState& own, const GameState& after, int put_number, bool sac_new)
{
    const duel::PublicView v0 = duel::Snapshot(own);
    const duel::PublicView v1 = duel::Snapshot(after);
    std::vector<Permanent> fresh, changed;
    for (const duel::PubPerm& pp : v1.perms)
    {
        const duel::PubPerm* old = nullptr;
        for (const duel::PubPerm& q : v0.perms) { if (q.perm.card.m_number == pp.perm.card.m_number) { old = &q; break; } }
        if (old == nullptr)
        {
            Permanent p = pp.perm;
            if (sac_new && p.card.m_number == kProjBase + put_number) { p.sac_at_end_step = true; }
            fresh.push_back(std::move(p));
        }
        else if (!SameBaked(old->perm.card, pp.perm.card) || old->perm.temp_power_bonus != pp.perm.temp_power_bonus
                 || old->perm.temp_tough_bonus != pp.perm.temp_tough_bonus)
        { changed.push_back(pp.perm); }
    }
    return [fresh, changed](GameState& X)
    {
        for (const Permanent& p : changed)
        {
            const int i = BfIndex(X, p.card.m_number);
            if (i < 0 || X.battlefield[static_cast<std::size_t>(i)].controller_index != 1) { continue; }
            Permanent& q = X.battlefield[static_cast<std::size_t>(i)];
            q.card = p.card;   // the receiving board re-applies its own type statics below
            q.temp_power_bonus = p.temp_power_bonus;
            q.temp_tough_bonus = p.temp_tough_bonus;
        }
        for (const Permanent& p : fresh) { if (BfIndex(X, p.card.m_number) < 0) { X.battlefield.push_back(p); } }
        if (X.deck_has_type_statics) { (void)RefreshTypeStatics(X); }
    };
}

bool Lethal(const GameState& X, const Permanent& p, int amount)
{
    return !p.HasKeyword(Keyword::Indestructible) && p.damage + amount >= LethalToughness(p, X);
}

// The creatures of X's a burn / ping of `amount` may target at this window (OpponentResponses.h, THE PRUNES): legal
// (BurnPermanentTargetLegal from our side, player 1 of X's state), and killed now, or -- after blockers -- a blocked
// attacker. Identical candidates folded (LegendCopiesInterchangeable). Card numbers.
std::vector<int> CreatureTargets(const duelresp::MenuCtx& c, int amount, bool needs_damaged)
{
    const GameState& X = *c.active;
    std::vector<int> attackers, blocked;
    if (c.site != nullptr && c.site->atk_idx != nullptr)
    {
        const std::vector<int>& atk = *c.site->atk_idx;
        for (std::size_t k = 0; k < atk.size(); ++k)
        {
            const int i = atk[k];
            if (i < 0 || i >= static_cast<int>(X.battlefield.size())) { continue; }
            const int num = X.battlefield[static_cast<std::size_t>(i)].card.m_number;
            attackers.push_back(num);
            if (c.site->blocks != nullptr && k < c.site->blocks->size() && !(*c.site->blocks)[k].empty())
            { blocked.push_back(num); }
        }
    }
    const bool combat = c.window == Window::AfterAttackers || c.window == Window::AfterBlockers;
    std::vector<int> kept_idx, out;
    for (std::size_t i = 0; i < X.battlefield.size(); ++i)
    {
        const Permanent& p = X.battlefield[i];
        if (p.controller_index != 0 || !(p.card.IsCreature() || p.is_animated)) { continue; }
        if (!BurnPermanentTargetLegal(X, 1, p)) { continue; }
        if (needs_damaged && p.damage <= 0) { continue; }
        const int num = p.card.m_number;
        const bool attacking = std::find(attackers.begin(), attackers.end(), num) != attackers.end();
        if (combat && !attacking) { continue; }   // in combat: only an attacker (a non-attacker can wait for the end step)
        const bool is_blocked = std::find(blocked.begin(), blocked.end(), num) != blocked.end();
        if (!Lethal(X, p, amount) && !(c.window == Window::AfterBlockers && is_blocked)) { continue; }
        bool dup = false;
        for (int k : kept_idx)
        {
            const Permanent& q = X.battlefield[static_cast<std::size_t>(k)];
            if (q.card.m_name != p.card.m_name) { continue; }
            if (LegendCopiesInterchangeable(X, std::vector<int>{ k, static_cast<int>(i) })) { dup = true; break; }
        }
        if (dup) { continue; }
        kept_idx.push_back(static_cast<int>(i));
        out.push_back(num);
    }
    return out;
}

bool FaceDamagedThisTurn(const GameState& X)
{ return (X.player_dealt_damage_this_turn[0] & GameState::kDealtDamage) != 0; }

std::string NameOf(const GameState& X, int num)
{
    const int i = BfIndex(X, num);
    return i < 0 ? std::string("?") : X.battlefield[static_cast<std::size_t>(i)].card.m_name.str();
}

// The lands a sacrifice may take, a tapped one (or one already spent at this window) before an untapped one (THE
// PRUNES: among lands of one name the tapped one is dominated-free to give up; across names the order is battlefield
// order -- every deck holding Shard Volley or Fireblast runs basic Mountains only, so no cross-name choice arises in
// the shipped lists). `gone`: lands whose projection X's turn removed (not ours to sacrifice any more). `mountains`:
// only Mountains (Fireblast). Card numbers.
std::vector<int> SacLandOrder(const GameState& own, const std::vector<int>& unusable, const std::vector<int>& gone,
                              bool mountains)
{
    std::vector<int> out;
    auto in = [](const std::vector<int>& v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    for (int pass = 0; pass < 2; ++pass)
    {
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || !p.card.IsLand() || in(gone, p.card.m_number)) { continue; }
            if (mountains && !CardMatchesTypeName(p.card, "Mountain")) { continue; }
            const bool spent = p.tapped || in(unusable, p.card.m_number);
            if ((pass == 0) != spent) { continue; }   // pass 0: the spent ones first
            out.push_back(p.card.m_number);
        }
    }
    return out;
}

void SacrificeOwn(GameState& g, int number)
{
    const int i = BfIndex(g, number);
    if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 0) { SacrificePermanentAt(g, 0, i); }
}

// ---- 1. Aether Vial / Soulstoke puts --------------------------------------------------------------------------------
void PutOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool attacked = c.site != nullptr && c.site->atk_idx != nullptr && !c.site->atk_idx->empty();
    bool we_blocked = false;
    if (c.site != nullptr && c.site->blocks != nullptr)
    { for (const auto& row : *c.site->blocks) { if (!row.empty()) { we_blocked = true; } } }
    // Which windows a put is offered in (OpponentResponses.h): after attackers only as a blocker (X attacked); after
    // blockers only a lord, when we blocked; always at the end step. Never at begin-combat or after a cast.
    const bool vial_window = (c.window == Window::AfterAttackers && attacked)
                          || (c.window == Window::AfterBlockers && we_blocked) || c.window == Window::EndStep;
    std::vector<int> vial_levels;   // charge counter levels already offered (two untapped Vials at one level: identical)
    for (const Permanent& v : own.battlefield)
    {
        if (v.controller_index != 0 || v.tapped) { continue; }
        if (std::find(unusable.begin(), unusable.end(), v.card.m_number) != unusable.end()) { continue; }
        const CardDefinition* vd = Def(v.card);
        if (IsVial(v, vd) && vial_window)
        {
            const int k = v.charge_counters;
            if (k < 0 || std::find(vial_levels.begin(), vial_levels.end(), k) != vial_levels.end()) { continue; }
            vial_levels.push_back(k);
            std::vector<std::string> names;
            for (const Card& h : own.players[0].hand)
            {
                const CardDefinition* hd = Def(h);
                if (hd == nullptr || !hd->card.IsCreature() || hd->card.m_mana_cost.ManaValue() != k) { continue; }
                if (PutUnsupported(*hd)) { continue; }
                if (c.window == Window::AfterBlockers && !IsLord(*hd)) { continue; }
                if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // same card
                names.push_back(h.m_name.str());
                const int vial = v.card.m_number, hn = h.m_number;
                for (const std::string& tut : PutTutorTargets(own, *hd))
                {
                    Option o;
                    o.label = "Aether Vial -> " + h.m_name.str() + (tut.empty() ? std::string() : " (tutor " + tut + ")");
                    o.pay = [vial, hn, tut](GameState& g)
                    {
                        const int vi = BfIndex(g, vial);
                        if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                        g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                        PutFromHand(g, hn, /*haste=*/false, tut);
                    };
                    GameState after = own;
                    o.pay(after);
                    o.pay_active = TapProjections(TapsOf(own, after));
                    o.resolve = PutResolve(own, after, hn, /*sac_new=*/false);
                    out.push_back(std::move(o));
                }
            }
        }
        if (IsCreaturePutter(vd) && c.window == Window::AfterAttackers && attacked && CanTapNow(v, own.battlefield))
        {
            const ManaCost cost = *vd->params.tap_put_from_hand_cost;
            if (!CanPayLive(own, unusable, cost)) { continue; }
            std::vector<std::string> names;
            for (const Card& h : own.players[0].hand)
            {
                const CardDefinition* hd = Def(h);
                if (hd == nullptr || !PutterTakes(*vd, hd->card) || PutUnsupported(*hd)) { continue; }
                if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
                names.push_back(h.m_name.str());
                const int src = v.card.m_number, hn = h.m_number;
                const bool haste = vd->params.tap_put_grants_haste;
                for (const std::string& tut : PutTutorTargets(own, *hd))
                {
                    Option o;
                    o.label = v.card.m_name.str() + " -> " + h.m_name.str() + (tut.empty() ? std::string() : " (tutor " + tut + ")");
                    o.pay = [src, hn, cost, unusable, haste, tut](GameState& g)
                    {
                        const int si = BfIndex(g, src);
                        if (si < 0 || g.battlefield[static_cast<std::size_t>(si)].tapped) { return; }
                        g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                        std::vector<int> un = unusable;
                        un.push_back(src);
                        if (!PayMana(g, un, cost)) { return; }
                        PutFromHand(g, hn, haste, tut);
                    };
                    GameState after = own;
                    o.pay(after);
                    o.pay_active = TapProjections(TapsOf(own, after));
                    // "Sacrifice it at the beginning of the next end step" -- this turn's (X's): the projection carries the
                    // delayed trigger, the engine's end-step sweep sacrifices it in X's state, and the Sacrifice crosses.
                    o.resolve = PutResolve(own, after, hn, vd->params.tap_put_sac_at_end_step);
                    out.push_back(std::move(o));
                }
            }
        }
    }
    (void)X;
}

// ---- 2. Instant burn ------------------------------------------------------------------------------------------------
void BurnOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, const std::vector<int>& gone,
                 std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (c.window == Window::BeginCombat || c.window == Window::AfterCast) { return; }
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsInstantBurn(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // two copies: identical
        names.push_back(h.m_name.str());
        const CardParams& pp = d->params;
        const bool charm = pp.boros_charm_modal;
        const int amount = charm ? 4 : pp.damage;
        const Targeting tg = charm ? Targeting::Player : pp.targeting;
        // The ways to pay: the mana cost; Fireblast's two Mountains; Shard Volley's mana plus a land.
        struct Way { bool mana = true; std::vector<int> sac; std::string tag; };
        std::vector<Way> ways;
        const std::vector<int> mtn = pp.sacrifice_mountains_alternative ? SacLandOrder(own, unusable, gone, true)
                                                                        : std::vector<int>{};
        if (pp.sacrifice_land)
        {
            if (CanPayLive(own, unusable, d->card.m_mana_cost))
            {
                // The sacrificed land is chosen after the mana (it may be one the mana just tapped): first of the order
                // on the state after paying, a tapped land before an untapped one.
                ways.push_back(Way{ true, { -1 }, "" });
            }
        }
        else if (CanPayLive(own, unusable, d->card.m_mana_cost)) { ways.push_back(Way{ true, {}, "" }); }
        if (mtn.size() >= 2) { ways.push_back(Way{ false, { mtn[0], mtn[1] }, " (sacrificing two Mountains)" }); }
        if (ways.empty()) { continue; }
        // Targets: X's face at the end step only; X's creatures per CreatureTargets.
        std::vector<int> targets;   // 0 = X's face
        const bool face_ok = tg == Targeting::Any || tg == Targeting::Player;
        if (face_ok && c.window == Window::EndStep && (!pp.target_dealt_damage_this_turn || FaceDamagedThisTurn(X)))
        { targets.push_back(0); }
        if (tg == Targeting::Any || tg == Targeting::Creature)
        {
            for (int n : CreatureTargets(c, amount, pp.target_dealt_damage_this_turn)) { targets.push_back(n); }
        }
        for (const Way& w : ways)
        {
            for (int t : targets)
            {
                // A LAND sacrificed for FACE damage that does not kill X (Shard Volley; Fireblast's two Mountains) is not
                // offered. The deck's own-turn rule says so (BurnProvider::HoldsSacLandBurn, "3 damage now is worth 3
                // later while the land costs a mana every turn", measured), and the window's scorer cannot price it: it
                // forecasts X's turn only, so the land's cost on our later turns is invisible and every such shot would
                // read as free damage (the WP10c A/B: two Burn wins became losses to a round-2/3 end-step Volley). A
                // provider restriction; the lethal shot stays, and a creature target (removal) is never held.
                if (t == 0 && !w.sac.empty() && X.players[0].life > amount) { continue; }
                const int hn = h.m_number;
                const ManaCost cost = d->card.m_mana_cost;
                const int cast_draw = pp.cast_draw;
                const CardDefinition* dd = d;
                Option o;
                o.label = h.m_name.str() + w.tag + " -> " + (t == 0 ? std::string("face") : NameOf(X, t));
                o.pay = [hn, cost, w, unusable, gone, cast_draw, dd](GameState& g)
                {
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy)) { return; }
                    if (w.mana) { (void)PayMana(g, unusable, cost); }   // payable: checked on this window's live sources
                    for (int s : w.sac)
                    {
                        if (s >= 0) { SacrificeOwn(g, s); continue; }
                        const std::vector<int> order = SacLandOrder(g, unusable, gone, false);
                        if (!order.empty()) { SacrificeOwn(g, order.front()); }
                    }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    FireOnCastTriggers(g, *dd, w.mana ? cost.ManaValue() : 0);   // our own Eidolon sees our cast
                    if (cast_draw > 0) { TrickDraw(g, 0, cast_draw); }
                };
                GameState after = own;
                o.pay(after);
                o.pay_active = TapProjections(TapsOf(own, after));
                const int lifegain = pp.cast_lifegain;
                const int death_dmg = pp.death_trigger_damage;
                const bool skull = pp.players_cant_gain_life_this_turn || pp.damage_cant_be_prevented_this_turn;
                o.resolve = [dd, amount, t, lifegain, death_dmg, skull](GameState& g)
                {
                    if (skull)
                    {
                        g.players_cant_gain_life_this_turn = g.players_cant_gain_life_this_turn
                                                          || dd->params.players_cant_gain_life_this_turn;
                        g.damage_cant_be_prevented_this_turn = g.damage_cant_be_prevented_this_turn
                                                            || dd->params.damage_cant_be_prevented_this_turn;
                    }
                    if (t != 0 && BfIndex(g, t) < 0) { return; }   // the target left: the spell does nothing
                    (void)DealPermanentAbilityDamage(g, 1, *dd, amount, t, /*ask_human=*/false);
                    // Searing Blood: "When that creature dies this turn, Searing Blood deals 3 damage to that creature's
                    // controller" -- the lethal damage killed it at once (DealPermanentAbilityDamage's lethal check).
                    if (death_dmg > 0 && t != 0 && BfIndex(g, t) < 0)
                    { (void)DealPermanentAbilityDamage(g, 1, *dd, death_dmg, 0, false); }
                    if (lifegain > 0 && !g.players_cant_gain_life_this_turn) { g.players[1].life += lifegain; }
                };
                out.push_back(std::move(o));
            }
        }
    }
}

// ---- 3. Pyrohemia and Grim Lavamancer --------------------------------------------------------------------------------
void PingOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (c.window == Window::BeginCombat || c.window == Window::AfterCast) { return; }
    std::vector<std::string> pyro_done;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        {
            const int xi = BfIndex(X, kProjBase + p.card.m_number);
            if (xi < 0 || X.battlefield[static_cast<std::size_t>(xi)].controller_index != 1) { continue; }   // gone: no ability
        }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        // Pyrohemia: no {T}, so a tapped one activates too. k activations, k = 1..what our red mana allows; each is its
        // own damage event. After blockers and at the end step.
        if (d->params.ping_all_cost.has_value() && d->params.ping_all_amount > 0
            && (c.window == Window::AfterBlockers || c.window == Window::EndStep))
        {
            if (std::find(pyro_done.begin(), pyro_done.end(), p.card.m_name.str()) != pyro_done.end()) { continue; }
            pyro_done.push_back(p.card.m_name.str());   // two Pyrohemias share one mana pool: identical activations
            const ManaCost one = *d->params.ping_all_cost;
            for (int k = 1; k <= 20; ++k)
            {
                ManaCost cost;
                cost.generic = one.generic * k; cost.white = one.white * k; cost.blue = one.blue * k;
                cost.black = one.black * k; cost.red = one.red * k; cost.green = one.green * k;
                cost.colorless = one.colorless * k;
                if (!CanPayLive(own, unusable, cost)) { break; }
                const int amt = d->params.ping_all_amount;
                const int src = kProjBase + p.card.m_number;
                Option o;
                o.label = p.card.m_name.str() + " x" + std::to_string(k);
                o.pay = [cost, unusable](GameState& g) { (void)PayMana(g, unusable, cost); };
                GameState after = own;
                o.pay(after);
                o.pay_active = TapProjections(TapsOf(own, after));
                const CardDefinition* dd = d;
                o.resolve = [dd, amt, k, src](GameState& g)
                {
                    for (int a = 0; a < k; ++a)
                    {
                        if (BfIndex(g, src) < 0) { break; }   // the source left: the rest of the activations still
                        PerformDamageEachCreatureAndPlayer(g, 1, *dd, amt);   // resolve (CR 113.7a), but none are left
                    }                                                          // here once it is gone in this model
                };
                out.push_back(std::move(o));
            }
        }
        // Grim Lavamancer: {R}, {T}, exile two cards from our graveyard: 2 damage to any target.
        if (d->params.tap_graveyard_exile_damage > 0 && !p.tapped
            && std::find(unusable.begin(), unusable.end(), p.card.m_number) == unusable.end()
            && CanTapNow(p, own.battlefield) && own.players[0].graveyard.size() >= 2)
        {
            ManaCost cost;
            cost.red = 1;
            if (!CanPayLive(own, unusable, cost)) { continue; }
            const int amount = d->params.tap_graveyard_exile_damage;
            std::vector<int> targets;
            if (c.window == Window::EndStep) { targets.push_back(0); }
            for (int n : CreatureTargets(c, amount, false)) { targets.push_back(n); }
            for (int t : targets)
            {
                const int src = p.card.m_number;
                Option o;
                o.label = p.card.m_name.str() + " -> " + (t == 0 ? std::string("face") : NameOf(X, t));
                o.pay = [src, cost, unusable](GameState& g)
                {
                    const int si = BfIndex(g, src);
                    if (si < 0) { return; }
                    g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                    std::vector<int> un = unusable;
                    un.push_back(src);
                    (void)PayMana(g, un, cost);
                    // Which two graveyard cards: the oldest two (a sound fold -- our list reads the graveyard only
                    // through its size: Lavamancer's own fuel).
                    std::vector<Card>& gy = g.players[0].graveyard;
                    for (int k = 0; k < 2 && !gy.empty(); ++k)
                    {
                        g.exile.push_back(gy.front());
                        gy.erase(gy.begin());
                    }
                };
                GameState after = own;
                o.pay(after);
                o.pay_active = TapProjections(TapsOf(own, after));
                const CardDefinition* dd = d;
                const int psrc = kProjBase + p.card.m_number;
                o.resolve = [dd, amount, t, psrc](GameState& g)
                {
                    (void)psrc;   // the ability resolves even if Lavamancer has left (CR 113.7a)
                    if (t != 0 && BfIndex(g, t) < 0) { return; }
                    (void)DealPermanentAbilityDamage(g, 1, *dd, amount, t, /*ask_human=*/false);
                };
                out.push_back(std::move(o));
            }
        }
    }
}
// ---- 4. Firebreathing blockers ---------------------------------------------------------------------------------------
// After blockers, a blocking creature of ours with "{cost}: +N/+0 until end of turn" (Scourge of Valkas, Inferno of the
// Star Mounts) pumps k times, k = 1..the fewest pumps that make it lethal to the attacker it blocks (a sound prune: a
// blocker's damage beyond lethal is wasted -- it has no trample to carry it -- and fewer pumps than that kill nothing the
// unpumped block does not, unless another blocker shares the attacker, when every k up to our mana is offered).
void FirebreathOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    if (c.window != Window::AfterBlockers || c.site == nullptr || c.site->blocks == nullptr || c.site->atk_idx == nullptr)
    { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const std::vector<std::vector<int>>& rows = *c.site->blocks;
    const std::vector<int>& atk = *c.site->atk_idx;
    for (std::size_t k = 0; k < rows.size() && k < atk.size(); ++k)
    {
        const int ai = atk[k];
        if (ai < 0 || ai >= static_cast<int>(X.battlefield.size())) { continue; }
        const Permanent& a = X.battlefield[static_cast<std::size_t>(ai)];
        for (int bnum : rows[k])
        {
            const int bi = BfIndex(X, bnum);
            const int oi = BfIndex(own, duel::OwnerNumber(bnum));
            if (bi < 0 || oi < 0) { continue; }
            const CardDefinition* d = Def(own.battlefield[static_cast<std::size_t>(oi)].card);
            if (d == nullptr || !d->params.firebreathing_cost.has_value() || d->params.firebreathing_power <= 0) { continue; }
            const Permanent& b = X.battlefield[static_cast<std::size_t>(bi)];
            const int pw = std::max(0, CombatPowerOf(b, X));
            const int need = LethalToughness(a, X) - a.damage;
            const int step = d->params.firebreathing_power;
            const bool shared = rows[k].size() > 1;
            if (!shared && (pw >= need || a.HasKeyword(Keyword::Indestructible))) { continue; }   // nothing to gain
            const int kmax = shared ? 20 : (need - pw + step - 1) / step;
            const ManaCost one = *d->params.firebreathing_cost;
            for (int n = 1; n <= kmax; ++n)
            {
                ManaCost cost;
                cost.generic = one.generic * n; cost.white = one.white * n; cost.blue = one.blue * n;
                cost.black = one.black * n; cost.red = one.red * n; cost.green = one.green * n;
                cost.colorless = one.colorless * n;
                if (!CanPayLive(own, unusable, cost)) { break; }
                if (!shared && n < kmax) { continue; }   // only the lethal count (see above)
                const int dp = step * n, dt = d->params.firebreathing_tough * n;
                Option o;
                o.label = own.battlefield[static_cast<std::size_t>(oi)].card.m_name.str() + " +" + std::to_string(dp) + "/+0";
                o.pay = [cost, unusable](GameState& g) { (void)PayMana(g, unusable, cost); };
                GameState after = own;
                o.pay(after);
                o.pay_active = TapProjections(TapsOf(own, after));
                o.resolve = [bnum, dp, dt](GameState& g)
                {
                    const int i = BfIndex(g, bnum);
                    if (i < 0) { return; }
                    g.battlefield[static_cast<std::size_t>(i)].temp_power_bonus += dp;
                    g.battlefield[static_cast<std::size_t>(i)].temp_tough_bonus += dt;
                };
                out.push_back(std::move(o));
            }
        }
    }
}
}  // namespace

unsigned Windows(const GameState& own)
{
    const unsigned aa = WindowBit(Window::AfterAttackers), ab = WindowBit(Window::AfterBlockers),
                   es = WindowBit(Window::EndStep);
    unsigned m = 0;
    const Player& me = own.players[0];
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        if (IsVial(p, d) && !p.tapped)
        {
            for (const Card& h : me.hand)
            {
                const CardDefinition* hd = Def(h);
                if (hd != nullptr && hd->card.IsCreature() && hd->card.m_mana_cost.ManaValue() == p.charge_counters)
                { m |= aa | ab | es; break; }
            }
        }
        if (IsCreaturePutter(d) && !p.tapped && CanTapNow(p, own.battlefield))
        {
            for (const Card& h : me.hand) { if (PutterTakes(*d, h)) { m |= aa; break; } }
        }
        if (d->params.ping_all_cost.has_value() && d->params.ping_all_amount > 0) { m |= ab | es; }
        if (d->params.firebreathing_cost.has_value() && d->params.firebreathing_power > 0 && p.card.IsCreature()) { m |= ab; }
        if (d->params.tap_graveyard_exile_damage > 0 && !p.tapped && CanTapNow(p, own.battlefield)
            && me.graveyard.size() >= 2)
        { m |= aa | ab | es; }
    }
    for (const Card& h : me.hand) { if (IsInstantBurn(Def(h))) { m |= aa | ab | es; break; } }
    return m;
}

void Menu(const duelresp::MenuCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.owner == nullptr) { return; }
    const std::vector<int> unusable = Unusable(*c.active, *c.owner);
    PutOptions(c, unusable, out);
    BurnOptions(c, unusable, Gone(*c.active, *c.owner), out);
    PingOptions(c, unusable, out);
    FirebreathOptions(c, unusable, out);
}
}  // namespace opresp
