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
#include "../../core/EffectHandler.h"
#include "../../core/DuelHooks.h"
#include "../../core/EnvFlags.h"
#include "../../core/LandAbilityLoss.h"
#include "../../core/FlashGrant.h"   // W3-EOT: CreatureHasFlashNow (Teferi's grant)
#include "../../core/OpponentChoice.h"   // W3-EOT light-up [P8]: Fact or Fiction's pile pins
#include "../../core/SpellEffects.h"
#include "../../core/ModalSpell.h"   // P4: EnumerateModalPlans / ResolveModalSpell (section 7)
#include "../../duel/DuelChannel.h"
#include "../../duel/DuelMill.h"   // STAGE-2 MILL: MillRealLibrary (M-C1..M-C3)
#include "../DecisionProviders.h"
#include "../EngineFlags.h"     // W3-MODAL review: ModalOppDrawDeckingOnly (shared with TurnSolver)
#include "../ManaPayment.h"
#include "../TurnSolver.h"

#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <iterator>
#include <optional>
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

// CR 608.2b for a responder's option with ONE permanent target (card number `t` in the ACTIVE state) and no player
// target: on resolution the target must still be there and still targetable by the responder (player 1 there) -- the
// active side's answer may have given it hexproof (Reaper of the Wilds' {1}{G}: ReaperHexproofAnswerOptions) or shroud.
// False = the object does nothing and leaves as countered on resolution (DuelExchange BeginResolve).
std::function<bool(const GameState&, const GameState*, const duelresp::ExStack&)> OneTargetStillLegal(int t)
{
    return [t](const GameState& g, const GameState*, const duelresp::ExStack&)
    {
        const int i = BfIndex(g, t);
        return i >= 0 && !OpposingUntargetable(g, g.battlefield[static_cast<std::size_t>(i)], 1);
    };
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
bool IsInstantNonbasicBurn(const CardDefinition* d)   // Price of Progress
{
    return d != nullptr && d->card.IsInstant() && d->params.damage_per_nonbasic_land > 0;
}

bool IsInstantBurn(const CardDefinition* d)
{
    if (d == nullptr || !d->card.IsInstant()) { return false; }
    if (d->params.boros_charm_modal) { return true; }
    // A printed {X} is W3-X's XBurnOptions (XSpellWindow.inc: X is a searched axis there); this menu prices a FIXED amount.
    if (d->tmpl != CardTemplate::DirectDamage || d->card.m_mana_cost.has_x || d->params.damage_divided) { return false; }
    // W3-EOT light-up [W1-3]: Ire of Kaminari's amount is read on resolution (DynamicBurnAmount: the Arcane cards in the
    // CASTER's graveyard); BurnOptions prices it from our own state. Skred / Consuming Corruption share the helper but
    // are the off-turn-removal package's call (they are not this package's cards).
    if (d->params.damage <= 0 && d->params.damage_equals_graveyard_subtype.empty()) { return false; }
    const Targeting t = d->params.targeting;
    return t == Targeting::Any || t == Targeting::Creature || t == Targeting::Player;
}

bool IsInstantPairedBurn(const CardDefinition* d)
{
    return d != nullptr && d->card.IsInstant() && d->tmpl == CardTemplate::DirectDamage
        && d->params.targeting == Targeting::Multi && d->params.damage > 0
        && !d->card.m_mana_cost.has_x && !d->params.damage_divided;
}

// A creature whose enter trigger acts on the OTHER side (its targets live in X's state, which our own state's enter
// cascade cannot reach), or that copies on entering. Vialed Image has a separate, restricted copied-face menu below.
// STAGE2-DELVER C1: every clause but Torrential Gearhulk's recast (GearhulkFlashOptions builds that put itself).
bool PutUnsupportedOtherThanRecast(const CardDefinition& d)
{
    const CardParams& p = d.params;
    // W3-EOT review: Brinelin's enter ("you may return target nonland permanent") is RECORDED on g_pending_etb_bounces
    // by the enter cascade and drained only at EffectHandler / the rollout / the turn-start safety net -- never by this
    // side's PutFromHand -- so a put here (flash under Teferi's grant, Vial, a putter) left a record for an unrelated
    // later drain (a menu dry run's copy included); and in our state its opposing targets are X's projections (a free
    // cast, FreeCastUnsupported, does drain it, but on projections too). Not offered until the bounce has its own option
    // (R4's window_x_op). No deck holds Brinelin with Vial, a putter, a cycling free cast or a grant: byte-identical.
    if (p.etb_bounce_nonland) { return true; }
    return p.etb_exile_opp_nonland_nontoken_max_mv > 0 || p.etb_destroy_nonbasic_land_optional
        || p.etb_destroy_artifact_enchantment_optional || p.etb_damage_divided_creatures > 0
        || p.EntersAsCopy()
        // W3-EOT light-up [P5]: Torrential Gearhulk's enter RECORDS a free graveyard recast on
        // g_pending_etb_free_casts, which only EffectHandler / AIEngine drain -- never this side's PutFromHand -- so a
        // flash or Vial put here would leave the record for an unrelated later resolution. Not offered until R3 / R7
        // give the recast its own option (drain it in the owner state, the recast pin fanned as an OwnerChoose).
        // STAGE2-DELVER C1: the flash cast with its recast is GearhulkFlashOptions (MTG_DUEL_GEARHULK_FLASH); every
        // other put (Vial, a putter, the generic flash family) still refuses it here.
        ;
}

bool PutUnsupported(const CardDefinition& d)
{
    return PutUnsupportedOtherThanRecast(d) || d.params.etb_cast_instant_from_graveyard_free;
}

// These printed shapes have a faithful two-state Image put. The two template exceptions need a separate option axis
// or active-state resolution; the named five-deck faces below have no opposing enter effect. Silvergill's draw,
// Craterhoof's team pump and Hornet Queen's tokens run in the owner state, then PutResolve projects the changed
// creatures and new tokens. The three Cyclone legends have cast triggers, which a Vial put does not fire.
// Other copy faces remain explicitly unoffered pending their enter-effect audit.
bool VialImageFaceSupported(const CardDefinition& d)
{
    const std::string& n = d.card.m_name.str();
    if (d.card.HasSupertype(Supertype::Legendary))
    {
        // Ghalta, Stampede Tyrant (duel sweep S1): its hand put runs in the owner state and PutResolve projects the
        // entrants; the hold-back subset is fanned on the option (VialImageGhaltaMasks), never put-all by default.
        return n == "Emrakul, the Aeons Torn" || n == "Ulamog, the Ceaseless Hunger"
            || n == "Ulamog, the Infinite Gyre" || n == "Ghalta, Stampede Tyrant";
    }
    if (d.card.m_name == "Corsair Captain" || d.card.m_name == "Undercellar Myconid") { return false; }
    if (d.tmpl == CardTemplate::LordEffect || d.tmpl == CardTemplate::ManaDork) { return true; }
    return n == "Cosi's Trickster" || n == "Kumena's Speaker" || n == "Silvergill Adept"
        || n == "Tide Shaper" || n == "Curator of Mysteries" || n == "Street Wraith"
        || n == "Grim Lavamancer" || n == "Monastery Swiftspear"
        || n == "Craterhoof Behemoth" || n == "Hornet Queen" || n == "Elderscale Wurm"
        || n == "Worldspine Wurm" || n == "Vaultborn Tyrant"
        || n == "Chandra's Incinerator";
}

// PutResolve projects additions and stat changes, but not the old object's removal when an Image copy of our own
// legend wins a legend-rule choice. Opposing legends are safe to copy unless we already control one of that name.
bool OwnLegendConflict(const GameState& X, const CardDefinition& face)
{
    if (!face.card.HasSupertype(Supertype::Legendary)) { return false; }
    return std::any_of(X.battlefield.begin(), X.battlefield.end(), [&](const Permanent& p)
    {
        if (p.controller_index != 1) { return false; }
        std::string name = p.card.m_name.str();
        if (name.size() >= 6 && name.compare(name.size() - 6, 6, " (opp)") == 0)
        { name.resize(name.size() - 6); }
        return name == face.card.m_name.str();
    });
}

// A prior put can be present only as a projection while its owner operation is deferred. Its public name identifies
// the copiable face; the projection's P/T and keywords include continuous effects and must not be copied. An Image
// source also has Illusion in its copiable values. A face-down source has no public face and is not offered here.
std::optional<Card> ProjectedCopyFace(const Permanent& src)
{
    if (src.card.m_number < kProjBase) { return std::nullopt; }
    std::string name = src.card.m_name.str();
    if (name.size() >= 6 && name.compare(name.size() - 6, 6, " (opp)") == 0)
    { name.resize(name.size() - 6); }
    const CardDefinition* d = CardDatabase::Instance().Lookup(name);
    if (d == nullptr) { return std::nullopt; }
    Card face = d->card;
    face.m_number = src.card.m_number - kProjBase;
    if (src.copy_printed_name == "Phantasmal Image" && !CardHasSubtype(face, "Illusion"))
    { face.m_subtypes.push_back("Illusion"); }
    return face;
}

// Does this creature pump another creature of ours (a lord)? Then a put after blockers can change the combat.
bool IsLord(const CardDefinition& d) { return !d.params.subtypes_affected.empty(); }

// Q9 (e): a creature whose trigger watches the OTHER side's library shuffles (Cosi's Trickster; recognised by name as
// SpellEffects.h FireOpponentShuffleWatchers recognises it).
bool IsOppShuffleWatcher(const CardDefinition& d) { return d.card.IsCreature() && d.card.m_name == "Cosi's Trickster"; }

// Q9 (e): does this spell search (and so shuffle) its controller's library when it resolves? Tutors, Natural Order,
// a fetch or land-search spell. Only ADMITS the Trickster put at the after-cast window (the window's scorer resolves
// the spell in the probe, so whether the shuffle really happens is what scores the option).
bool SearchesOwnLibrary(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return p.tutor_to_hand || p.tutor_to_top || p.tutor_to_battlefield || p.tutor_to_battlefield_single
        || p.tutor_shuffle_after || !p.fetch_land_types.empty() || p.land_search_count > 0;
}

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

// P16 THE SINGLE ACTIVATION CHECK in the responder's menus (core/SpellEffects.h ActivationBlocked: Pithing Needle's
// name, Karn, the Great Creator's opposing-artifact static, Overwhelming Splendor's player lock). Every option that
// ACTIVATES an ability of the responder's -- a Vial or putter, a pinger, firebreathing, a sacrifice counter, the
// Ranger's sacrifice, cycling, a Horizon land's draw -- asks it before it is offered. BOTH states are read: the
// responder's own (its own Needles, and the active side's prohibitors as they stood when the turn began, projected)
// and the active side's (a Needle or Karn the active side put down THIS turn crosses only at the turn's end; there the
// responder is player 1). A mana ability (CR 605) is Karn's alone, read by the payer's own chokepoints. One byte test
// per state for every game without a prohibitor in either list (GameState::deck_act_statics).
bool RespActBlocked(const duelresp::MenuCtx& c, const Permanent& p, ActKind kind = ActKind::Other)
{
    if (c.owner != nullptr && c.owner->deck_act_statics != 0 && ActivationBlockedPerm(*c.owner, p, kind)) { return true; }
    if (c.active == nullptr || c.active->deck_act_statics == 0) { return false; }
    Permanent q = p;
    q.controller_index = 1;
    return ActivationBlocked(*c.active, q.card, &q, 1, kind);
}
// The same for an ability activated from the responder's HAND (cycling; CR 602.2: Needle names a card in any zone).
bool RespHandActBlocked(const duelresp::MenuCtx& c, const Card& h)
{
    if (c.owner != nullptr && c.owner->deck_act_statics != 0 && ActivationBlocked(*c.owner, h, nullptr, 0, ActKind::Other))
    { return true; }
    if (c.active == nullptr || c.active->deck_act_statics == 0) { return false; }
    return ActivationBlocked(*c.active, h, nullptr, 1, ActKind::Other);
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

// THE EXACT PAYMENT (duel Claude-play sweep 2, N1/N2, 2026-12-25). Pay `cost` from player 0's usable sources of `g`
// (not in `unusable`) with the executor's REAL payer: the shared payment (which sources is the standing mana-payment
// exemption), or the direct payer when the flat pool cannot express the payment (a filter land: AvailableManaPool
// models Cascade Bluffs' {U} -> {R}{R} as one wild). False, and `g` untouched, when it cannot be paid. The flat pool
// (AvailableManaPool) is only the shared payer's input: it is deliberately OPTIMISTIC about colour -- a dual credits
// one `wild` that pays any pip, so Blood Crypt (B/R) read as a blue source, and a colored_creature_only land (Unclaimed
// Territory) as coloured mana for a noncreature spell -- so it never decides payability on its own. Reading it as the
// answer offered (and, through the ignored failure, resolved) a Remand with only Mountain + Blood Crypt untapped and a
// {U} Curator cycle with no blue source. `for_creature`: a creature spell (Hexcatcher's flash, a flash creature) may
// spend creature-only mana.
bool PayMana(GameState& g, const std::vector<int>& unusable, const ManaCost& cost, bool for_creature = false)
{
    return WithHeld(g, unusable, [&]
    {
        ManaPool pool = AvailableManaPool(g);
        if (pool.CanPay(cost))
        {
            GameState trial = g;
            if (TapForCostSharedOnce(trial, cost, for_creature, 0, &pool, /*honor_legacy_cco=*/false))
            {
                g = std::move(trial);
                return true;
            }
        }
        GameState trial = g;
        if (!TapForCostDirect(trial, cost, for_creature)) { return false; }
        g = std::move(trial);
        return true;
    });
}

// Can we pay `cost` at this window? The exact payment above, run on a copy of our state.
bool CanPayLive(const GameState& own, const std::vector<int>& unusable, const ManaCost& cost, bool for_creature = false)
{
    TapSpeculationScope spec;   // a query on a copy: no play events
    GameState g = own;
    return PayMana(g, unusable, cost, for_creature);
}

// AN OPTION'S PAYMENT REPORTS SUCCESS (sweep 2, N1). A builder writes the payment as a body returning whether it paid,
// simulates it on a copy of our state now (Simulate: the same state the real replay starts from, so the same result),
// and DROPS the option when it fails -- an unpayable option is not a legal action (a correctness rule, not a prune).
// The option's `pay` is the body Committed: it runs on a scratch copy and lands only when the whole payment succeeded,
// so a failure leaves our state untouched (no card moved, no trigger, no draw) instead of half-applied.
using PayBody = std::function<bool(GameState&)>;

bool Simulate(const GameState& own, const PayBody& body, GameState& after)
{
    after = own;
    return body(after);
}

std::function<void(GameState&)> Committed(PayBody body)
{
    return [body = std::move(body)](GameState& g)
    {
        GameState t = g;
        if (body(t)) { g = std::move(t); }
    };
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
void PutFromHand(GameState& g, int number, bool haste, const std::string& tutor = std::string(),
                 const Card* copied = nullptr, int etb_kx = -1)
{
    Player& me = g.players[0];
    auto it = std::find_if(me.hand.begin(), me.hand.end(), [&](const Card& c) { return c.m_number == number; });
    if (it == me.hand.end()) { return; }
    const CardDefinition* d = Def(*it);
    if (d == nullptr) { return; }
    Permanent perm;
    perm.card = d->card;
    perm.card.m_number = number;
    if (copied != nullptr && d->params.enter_as_copy_of_creature)
    {
        perm.card = *copied;
        perm.card.m_number = number;
        if (!CardHasSubtype(perm.card, "Illusion")) { perm.card.m_subtypes.push_back("Illusion"); }
        perm.copy_printed_name = d->card.m_name;
    }
    perm.controller_index = 0;
    perm.owner_index = 0;
    perm.entered_this_turn = true;
    if (haste) { perm.temp_haste = true; }
    const CardDefinition* entered = Def(perm.card);
    if (entered != nullptr && entered->params.enters_tapped) { perm.tapped = true; }
    // A copied Incinerator can enter a deck without a printed Incinerator.
    // Arm its per-game damage history before any later noncombat hit.
    if (entered != nullptr && entered->params.incinerator_damage_trigger)
    { g.deck_tracks_noncombat_damage = true; }
    g.battlefield.push_back(perm);
    me.hand.erase(it);
    const int slot = static_cast<int>(g.battlefield.size()) - 1;
    {
        // E5 (W1-1): Galvanic Alchemist's searched soulbond partner rides etb_kx into Trigger A, as on a main-phase cast
        // or Vial put (SoulbondPinForCast is 0 for every other card -> the standing value, unchanged).
        const int sb_pin = SoulbondPinForCast(d->params, etb_kx);
        SoulbondPartnerPinScope _spp(sb_pin != 0 ? sb_pin : g_soulbond_partner_pin);
        FireEtbWatchers(g, 0, slot);
    }
    FireOwnEtbTriggers(g, 0, slot, tutor, etb_kx);
    if (entered != nullptr && entered->params.etb_dig_count > 0)
    {
        const Permanent* self_p = (slot < static_cast<int>(g.battlefield.size())
                                   && g.battlefield[static_cast<std::size_t>(slot)].card.m_name == d->card.m_name)
                                      ? &g.battlefield[static_cast<std::size_t>(slot)] : nullptr;
        PerformEtbDig(g, 0, entered->params, self_p);
    }
    if (perm.card.HasSupertype(Supertype::Legendary)) { EnforceLegendRule(g, 0); }
    if (d->params.enter_as_copy_of_creature && copied == nullptr)
    { (void)SbaKillDeadCreatures(g, "a declined Image copy"); }
}

// E5 (W1-1): the ETB-choice pins a window's Vial put of `d` is fanned over -- TurnSolver::EtbChoicePinsFor, the main
// phase's ETB CHOICE AXIS values (player 0 = us in the owner state). {-1} (one unpinned option) for every other creature.
// [DEFERRED, duel architecture -- W1-1 B, Aether Channeler] the BOUNCE mode is dropped here: a window's PutResolve
// projects fresh / changed permanents into X but never REMOVES one, and PutFromHand does not drain the recorded enter
// bounce (g_pending_etb_bounces), so a bounced permanent could not leave the projection. The token and draw modes are
// offered; the bounce stays a main-phase (turn search) line until the window can carry a removal.
std::vector<int> VialPutEtbKxs(const GameState& own, const CardDefinition& d)
{
    std::vector<int> kxs = TurnSolver::EtbChoicePinsFor(own, 0, d);
    const auto& modes = d.params.etb_modal_modes;
    if (!modes.empty())
    {
        kxs.erase(std::remove_if(kxs.begin(), kxs.end(), [&modes](int kx) {
            return kx >= 1 && kx <= static_cast<int>(modes.size())
                && modes[static_cast<std::size_t>(kx - 1)] == CardParams::EtbModalMode::BounceOtherNonland; }),
                  kxs.end());
    }
    if (kxs.empty()) { kxs.push_back(-1); }
    return kxs;
}

// A Vialed Image copying a Ghalta: the copied trigger's hold-back axis (the main-phase cast's GHALTA HOLD-BACK post-pass,
// TurnSolver.cpp), as (etb_kx mask, physical-card pin) pairs. {0, ""} = put all, always first; the provider decides
// whether the subset is searched at all (OffersPutSubset: against a sweeper-capable opponent). `image_hand_index` is the
// Image's own slot in our hand (it is on its way to the battlefield, never put by its own trigger).
std::vector<std::pair<int, std::string>> VialImageGhaltaMasks(const GameState& own, const CardDefinition& face,
                                                              int image_hand_index)
{
    std::vector<std::pair<int, std::string>> out{{0, std::string()}};
    if (!face.params.etb_put_creature_cards_from_hand
        || !ResolveProvider(own).OffersPutSubset(own, 0, face)) { return out; }
    int total = 0;
    const std::vector<std::string> classes = GhaltaHoldbackClasses(own, 0, image_hand_index, &total);
    auto add = [&](int mask) { out.emplace_back(mask, GhaltaPutChoicePin(std::string(), mask, own, 0, image_hand_index)); };
    for (int mask = 1; mask < (1 << classes.size()); ++mask) { add(mask); }
    for (std::size_t ci = 0; ci < classes.size(); ++ci)
    { if (GhaltaClassCount(own, 0, classes[ci], image_hand_index) >= 2) { add(9 + static_cast<int>(ci)); } }
    if (total > static_cast<int>(classes.size())) { add(8); }
    return out;
}

// S8 stompy item 2 (set8 S8__MBurn__Stompy__00 seq 24): THE TUTOR NAMES OF A RESOLUTION CHOICE, independent of the
// library's ORDER. An OwnerChoose candidate is an INDEX into this list, and the window's search applies it in the
// scorer's copy of our state after NcBlind has re-sampled our library for that determinisation (FovForecast), while
// exch::Combine adds the K samples' scores per index and the label comes from the real state. Providers list names in
// library order wherever their own rule leaves ties (GenericProvider::TutorCandidates is pure library order; Stompy
// appends its scaled dorks in it), so the same index named Priest of Titania in one determinisation and Elvish
// Archdruid in the next: Worldly Tutor's Priest scored better in 6 of 8 samples, the mixed index carrying the
// "Archdruid" label won, and Archdruid went on top. Reading the provider on a copy whose library is sorted by name
// makes the list a function of the library's CONTENTS (what a search sees), so every determinisation, the probe and
// the real application agree. The provider's ranking is untouched; only its library-order tie-breaks become canonical.
// A rules-neutral consistency fix (no lever): the order of a hidden library is not something the choice may read.
// opresp::OrderFreeTutorNames (declared in OpponentResponses.h) is defined at the end of this file.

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
        for (const Permanent& p : fresh)
        {
            if (BfIndex(X, p.card.m_number) >= 0) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
            if (d != nullptr && d->params.incinerator_damage_trigger)
            { X.deck_tracks_noncombat_damage = true; }
            X.battlefield.push_back(p);
        }
        if (X.deck_has_type_statics) { (void)RefreshTypeStatics(X); }
    };
}

bool Lethal(const GameState& X, const Permanent& p, int amount)
{
    return !PermanentIndestructible(X, p) && p.damage + amount >= LethalToughness(p, X);
}

// A Phantasmal Image copy of X's (its projection here is X's own permanent with copy_printed_name): "When this creature
// becomes the target of a spell or ability, sacrifice it" (SacrificeTargetedImageCopy). Targeting it kills it whatever
// the damage, so for the kill-now prune it is killed by any burn or ping (set7 S7__MBurn__Merfolk__01 seq 62-66: the Image
// copy of Kumena's Speaker blocked and later attacked; every burn aimed at it is a kill, not "1 damage").
bool DiesWhenTargeted(const Permanent& p)
{
    if (p.copy_printed_name.empty()) { return false; }
    const CardDefinition* pd = CardDatabase::Instance().Lookup(p.copy_printed_name);
    return pd != nullptr && pd->params.enter_as_copy_of_creature;
}

// set7 fix (burn group, item 1; S7__MBurn__Merfolk__01 r4 seq 52-56): does X's NON-ATTACKING creature `p` change THIS
// combat? A lord / anthem whose static pump or keyword grant reaches one of the attackers (Master of the Pearl Trident:
// "Other Merfolk creatures you control get +1/+1 and have islandwalk"). Killing it before blocks / damage shrinks the
// attackers and removes their evasion, so the end step does NOT dominate it (the prune's premise: "a non-attacker can wait
// for the end step"). The match reads the definition's scope (subtypes_affected, affects_all_creatures, the mana-ability
// and chosen-subtype lords: over-approximated, which only admits a searched option). False for a creature with no
// definition (a token) and for every non-lord.
bool PumpsAnAttacker(const GameState& X, const Permanent& p, const std::vector<int>& attackers)
{
    const CardDefinition* d = p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
    if (d == nullptr) { return false; }
    const CardParams& lp = d->params;
    const bool lord = IsLordPermanent(*d) || !lp.subtypes_affected.empty();
    if (!lord) { return false; }
    for (int an : attackers)
    {
        if (an == p.card.m_number) { continue; }
        const int ai = BfIndex(X, an);
        if (ai < 0) { continue; }
        const Permanent& q = X.battlefield[static_cast<std::size_t>(ai)];
        if (q.controller_index != p.controller_index) { continue; }
        if (lp.affects_all_creatures || lp.lord_affects_chosen_subtype || lp.lord_affects_mana_ability_creatures)
        { return true; }
        if (q.AnimatedAllTypes() && !lp.subtypes_affected.empty()) { return true; }
        for (const std::string& sub : lp.subtypes_affected) { if (CardHasSubtype(q.card, sub)) { return true; } }
    }
    return false;
}

// The creatures of X's a burn / ping of `amount` may target at this window (OpponentResponses.h, THE PRUNES): legal
// (BurnPermanentTargetLegal from our side, player 1 of X's state), and killed now, or -- after blockers -- a blocked
// attacker. Identical candidates folded (LegendCopiesInterchangeable). Card numbers.
// In combat a NON-attacker is offered only when it pumps an attacker (PumpsAnAttacker: a lord at home); "killed now"
// counts a Phantasmal Image copy, which dies as it becomes the target (DiesWhenTargeted).
// A HUMAN responder (MenuCtx::human) skips the two prunes (kill-now / blocked, attackers only in combat): it is offered
// every legal creature (WP-S2, duel Claude-play sweep flag 6). The identity fold stays (a sound fold).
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
        // In combat: only an attacker (a non-attacker can wait for the end step), or a lord at home that pumps one
        // (killing it changes this combat: set7 fix item 1).
        if (combat && !attacking && !c.human && !PumpsAnAttacker(X, p, attackers)) { continue; }
        const bool is_blocked = std::find(blocked.begin(), blocked.end(), num) != blocked.end();
        if (!c.human && !Lethal(X, p, amount) && !DiesWhenTargeted(p)
            && !(c.window == Window::AfterBlockers && is_blocked)) { continue; }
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
            // The land's CURRENT type (CR 305.7): an islandized Mountain does not pay Fireblast's alternative cost.
            if (mountains && !LandHasSubtypeNow(own, p, "Mountain")) { continue; }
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

// WP-C2 (section 6): does X's spell on the stack threaten our permanent `num`?
bool SpellThreatens(const duelresp::MenuCtx& c, int num);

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
    // blockers only a lord, when we blocked; always at the end step; after a cast only when the spell threatens the
    // Vial (WP-C2: put the creature while the Vial is still there), or (Q9 (e), USER 2026-12-22: "Cards like Cosi's
    // Trickster could be vialed in response to a library shuffle effect") a shuffle watcher when the spell searches
    // X's library: the put resolves first, so the spell's shuffle triggers it. Never at begin-combat.
    const bool vial_window = (c.window == Window::AfterAttackers && attacked)
                          || (c.window == Window::AfterBlockers && we_blocked) || c.window == Window::EndStep
                          || c.window == Window::AfterCast;
    bool spell_shuffles = false;
    if (c.window == Window::AfterCast && c.site != nullptr && c.site->spell != nullptr)
    {
        const CardDefinition* sd = Def(c.site->spell->source);
        spell_shuffles = sd != nullptr && SearchesOwnLibrary(*sd);
    }
    std::vector<int> vial_levels;   // charge counter levels already offered (two untapped Vials at one level: identical)
    for (const Permanent& v : own.battlefield)
    {
        if (v.controller_index != 0 || v.tapped) { continue; }
        if (std::find(unusable.begin(), unusable.end(), v.card.m_number) != unusable.end()) { continue; }
        if (RespActBlocked(c, v)) { continue; }   // P16: the Vial's / putter's ability is prohibited
        const CardDefinition* vd = Def(v.card);
        const bool vial_threat = c.window == Window::AfterCast && SpellThreatens(c, v.card.m_number);
        if (IsVial(v, vd) && vial_window && (c.window != Window::AfterCast || vial_threat || spell_shuffles))
        {
            const int k = v.charge_counters;
            if (k < 0 || std::find(vial_levels.begin(), vial_levels.end(), k) != vial_levels.end()) { continue; }
            vial_levels.push_back(k);
            std::vector<std::string> names;
            for (const Card& h : own.players[0].hand)
            {
                const CardDefinition* hd = Def(h);
                if (hd == nullptr || !hd->card.IsCreature() || hd->card.m_mana_cost.ManaValue() != k) { continue; }
                const bool image = hd->card.m_name == "Phantasmal Image" && hd->params.enter_as_copy_of_creature;
                if (PutUnsupported(*hd) && !image) { continue; }
                if (c.window == Window::AfterBlockers && !IsLord(*hd) && !image) { continue; }
                if (c.window == Window::AfterCast && !vial_threat && !IsOppShuffleWatcher(*hd)) { continue; }
                if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // same card
                names.push_back(h.m_name.str());
                const int vial = v.card.m_number, hn = h.m_number;
                if (image)
                {
                    // The copy choice is made as Image enters, after the Vial ability resolves. X's creatures
                    // that entered this turn may be absent from our owner-side snapshot, so take their PUBLIC
                    // copiable card from the live active state. Verify old owner creatures against their live
                    // projections, and use X for our own prior puts whose owner operations are still deferred.
                    // Each distinct source and the printed 0/0 decline are separate searched answers.
                    std::vector<std::pair<Card, std::string>> faces;
                    for (const Permanent& src : own.battlefield)
                    {
                        if (src.controller_index != 0 || !src.card.IsCreature()) { continue; }
                        const int live = BfIndex(X, kProjBase + src.card.m_number);
                        if (live < 0 || X.battlefield[static_cast<std::size_t>(live)].controller_index != 1)
                        { continue; }  // the owner snapshot may still hold a creature X removed this turn
                        const CardDefinition* face_def = Def(src.card);
                        if (face_def == nullptr || OwnLegendConflict(X, *face_def)
                            || (!VialImageFaceSupported(*face_def)
                                && !face_def->params.etb_fight_up_to_one_opp_creature)) { continue; }
                        faces.emplace_back(src.card, "copy " + src.card.m_name.str() + " #"
                                                  + std::to_string(src.card.m_number) + " ours");
                    }
                    for (const Permanent& src : X.battlefield)
                    {
                        if (src.controller_index != 1 || src.card.m_number < kProjBase
                            || !src.card.IsCreature()) { continue; }
                        const int number = src.card.m_number - kProjBase;
                        if (BfIndex(own, number) >= 0) { continue; }
                        const std::optional<Card> face = ProjectedCopyFace(src);
                        const CardDefinition* face_def = face ? Def(*face) : nullptr;
                        if (face_def == nullptr || OwnLegendConflict(X, *face_def)
                            || (!VialImageFaceSupported(*face_def)
                                && !face_def->params.etb_fight_up_to_one_opp_creature)) { continue; }
                        // A prior response this turn may have put this creature in X already, while its owner
                        // operation is deferred. Its public projection identifies the live copy source.
                        faces.emplace_back(*face, "copy " + face->m_name.str() + " #"
                                                  + std::to_string(number) + " ours");
                    }
                    for (const Permanent& src : X.battlefield)
                    {
                        if (src.controller_index != 0 || !src.card.IsCreature()) { continue; }
                        const CardDefinition* face_def = Def(src.card);
                        if (face_def == nullptr || OwnLegendConflict(X, *face_def)
                            || (!VialImageFaceSupported(*face_def)
                                && !face_def->params.etb_fight_up_to_one_opp_creature)) { continue; }
                        faces.emplace_back(src.card, "copy " + src.card.m_name.str() + " #"
                                                  + std::to_string(src.card.m_number) + " opponent");
                    }
                    faces.emplace_back(Card{}, "decline copy");
                    for (const auto& [face, label] : faces)
                    {
                        const bool copy = label != "decline copy";
                        const CardDefinition* copied_def = copy ? Def(face) : hd;
                        if (c.window == Window::AfterBlockers && (!copy || copied_def == nullptr
                            || !IsLord(*copied_def))) { continue; }
                        if (copy && copied_def != nullptr && copied_def->params.etb_fight_up_to_one_opp_creature)
                        {
                            // Apex's fight targets live in X, not in our owner snapshot. Suppress the owner-side
                            // unpinned fight and fan the full fight-chain choice on X after the new projection enters.
                            // AF alone declines the optional ETB fight; every chain pins all its Enrage links too.
                            Option base;
                            base.label = "Aether Vial -> Phantasmal Image (" + label + ")";
                            base.untap_restored = true;   // s12fix-levers #42: the Vial's tap untaps; the card is deployed
                            base.pay = [vial, hn, face](GameState& g)
                            {
                                const int vi = BfIndex(g, vial);
                                if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                                g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                                PutFromHand(g, hn, /*haste=*/false, AltisaurPin({}), &face);
                            };
                            GameState after = own;
                            base.pay(after);
                            base.pay_active = TapProjections(TapsOf(own, after));
                            const std::function<void(GameState&)> put = PutResolve(own, after, hn, false);
                            GameState projected = X;
                            put(projected);
                            const int ii = BfIndex(projected, kProjBase + hn);
                            if (ii < 0) { continue; }
                            std::vector<std::string> pins{AltisaurPin({})};
                            for (const AltisaurChain& chain : AltisaurFightChains(projected, 1, ii))
                            { pins.push_back(AltisaurPin(chain.targets)); }
                            for (const std::string& pin : pins)
                            {
                                Option o = base;
                                o.label += " (fight " + pin + ")";
                                o.resolve = [put, hn, pin](GameState& g)
                                {
                                    put(g);
                                    ResolveAltisaurFights(g, 1, kProjBase + hn, pin);
                                };
                                out.push_back(std::move(o));
                            }
                            continue;
                        }
                        int image_slot = -1;
                        for (int k = 0; k < static_cast<int>(own.players[0].hand.size()); ++k)
                        { if (own.players[0].hand[static_cast<std::size_t>(k)].m_number == hn) { image_slot = k; break; } }
                        const std::vector<std::pair<int, std::string>> holds = (copy && copied_def != nullptr)
                            ? VialImageGhaltaMasks(own, *copied_def, image_slot)
                            : std::vector<std::pair<int, std::string>>{{0, std::string()}};
                        const std::vector<std::string> tutors = copied_def != nullptr
                            ? PutTutorTargets(own, *copied_def) : std::vector<std::string>{std::string()};
                        for (const auto& [hold_mask, hold_pin] : holds)
                        for (const std::string& tut0 : tutors)
                        {
                            Option o;
                            const std::string tut = hold_mask != 0 ? hold_pin : tut0;
                            const int kx = hold_mask != 0 ? hold_mask : -1;
                            o.label = "Aether Vial -> " + h.m_name.str() + " (" + label + ")"
                                + (tut0.empty() ? std::string() : " (tutor " + tut0 + ")")
                                + (hold_mask != 0 ? " (hold " + std::to_string(hold_mask) + ")" : std::string());
                            o.untap_restored = true;   // s12fix-levers #42 (Option::untap_restored)
                            o.pay = [vial, hn, face, copy, tut, kx](GameState& g)
                            {
                                const int vi = BfIndex(g, vial);
                                if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                                g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                                PutFromHand(g, hn, /*haste=*/false, tut, copy ? &face : nullptr, kx);
                            };
                            GameState after = own;
                            o.pay(after);
                            o.pay_active = TapProjections(TapsOf(own, after));
                            o.resolve = PutResolve(own, after, hn, /*sac_new=*/false);
                            out.push_back(std::move(o));
                        }
                    }
                    continue;
                }
                // E5 (W1-1): an ETB-CHOICE creature's put is one option per searched pin (VialPutEtbKxs: the main
                // phase's ETB CHOICE AXIS values; {-1} = unpinned for every other creature, the prior single option),
                // never the provider default resolved inside the window.
                for (const int kx : VialPutEtbKxs(own, *hd))
                for (const std::string& tut : PutTutorTargets(own, *hd))
                {
                    Option o;
                    o.label = "Aether Vial -> " + h.m_name.str() + (tut.empty() ? std::string() : " (tutor " + tut + ")")
                            + (kx > 0 ? " (choice " + std::to_string(kx) + ")" : std::string());
                    o.untap_restored = true;   // s12fix-levers #42 (Option::untap_restored)
                    o.pay = [vial, hn, tut, kx](GameState& g)
                    {
                        const int vi = BfIndex(g, vial);
                        if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                        g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                        PutFromHand(g, hn, /*haste=*/false, tut, nullptr, kx);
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
                    const PayBody body = [src, hn, cost, unusable, haste, tut](GameState& g)
                    {
                        const int si = BfIndex(g, src);
                        if (si < 0 || g.battlefield[static_cast<std::size_t>(si)].tapped) { return false; }
                        g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                        std::vector<int> un = unusable;
                        un.push_back(src);
                        if (!PayMana(g, un, cost)) { return false; }
                        PutFromHand(g, hn, haste, tut);
                        return true;
                    };
                    GameState after;
                    if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
                    o.pay = Committed(body);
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
// s11fix-sb item 2: see the end-step Fireblast restriction in BurnOptions. DEFAULT OFF (a provider restriction that is
// not strictly sound: A/B + the USER's call). Read per call (not cached) so the unit test can arm it; it is read only
// when a land-sacrifice way meets a creature target in an end-step window.
bool EotSacBurnDeferOn() { return EnvOn("MTG_DUEL_EOT_SACBURN_DEFER"); }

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
        // W3-EOT light-up [W1-3]: a resolution-time amount (Ire of Kaminari) read from OUR state, the caster's (player
        // 0 here). At cap 2 nothing between the cast and its resolution changes our graveyard (an answer either counters
        // it or does not touch it), so the menu-time count is the resolution's. 0 damage and nothing else: dominated by
        // pass, not offered.
        const int dyn = pp.damage_equals_graveyard_subtype.empty() ? -1 : DynamicBurnAmount(*d, own, 0);
        if (dyn == 0) { continue; }
        const int amount = charm ? 4 : (dyn > 0 ? dyn : pp.damage);
        const Targeting tg = charm ? Targeting::Player : pp.targeting;
        // The ways to pay: the mana cost; Fireblast's two Mountains; Shard Volley's mana plus a land.
        struct Way { bool mana = true; std::vector<int> sac; std::string tag; };
        std::vector<Way> ways;
        const std::vector<int> mtn = pp.sacrifice_mountains_alternative ? SacLandOrder(own, unusable, gone, true)
                                                                        : std::vector<int>{};
        if (pp.sacrifice_land)
        {
            if (CanPayLive(own, unusable, EffectiveSpellCostFor(*d, own, 0)))
            {
                // The sacrificed land is chosen after the mana (it may be one the mana just tapped): first of the order
                // on the state after paying, a tapped land before an untapped one.
                ways.push_back(Way{ true, { -1 }, "" });
            }
        }
        else if (CanPayLive(own, unusable, EffectiveSpellCostFor(*d, own, 0))) { ways.push_back(Way{ true, {}, "" }); }
        if (mtn.size() >= 2) { ways.push_back(Way{ false, { mtn[0], mtn[1] }, " (sacrificing two Mountains)" }); }
        if (ways.empty()) { continue; }
        // Targets: X's face at the end step only; X's creatures per CreatureTargets. A HUMAN responder may aim at the
        // face in every window this menu runs in (WP-S2, duel Claude-play sweep flag 6: the end-step window kept only
        // the creature targets of a Fireblast, see the land-sacrifice rule below).
        std::vector<int> targets;   // 0 = X's face
        const bool face_ok = tg == Targeting::Any || tg == Targeting::Player;
        if (face_ok && (c.window == Window::EndStep || c.human)
            && (!pp.target_dealt_damage_this_turn || FaceDamagedThisTurn(X)))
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
                // provider restriction; the lethal shot stays, and a creature target (removal) is never held. Not for
                // a HUMAN responder, who is offered every legal line (WP-S2, duel Claude-play sweep flag 6: a Fireblast
                // in the end-step window was offered at creatures only, never at the face).
                if (t == 0 && !w.sac.empty() && X.players[0].life > amount && !c.human) { continue; }
                // s11fix-sb item 2 (S11__MBurn__Stompy__00 seq 39): Fireblast's two-Mountain way aimed at a CREATURE in X's
                // end-step window. Nothing X can do changes between this window and our own main phase (X's turn is
                // over; X's mana and hand are the same then), while waiting lets us TAP both Mountains for mana first and
                // sacrifice them tapped, and draw, and keep the face shot open. So the end-step shot is dominated by the
                // same shot on our turn -- EXCEPT where this turn's state makes it lethal now and not then: damage
                // already marked on the target, or a negative until-end-of-turn toughness (both clear at cleanup); those
                // targets stay offered. The window's scorer cannot see the dominance (the 'wait' branch relies on our
                // forecast copy re-finding the kill at the window's starved decision price; the seq-39 keys read
                // pass 8/0/13/10 vs Fireblast 8/0/15/-55 on tier alone). Not strictly sound: an X permanent with an
                // upkeep trigger that hurts us between now and our main is not excluded (the engine exposes no generic
                // "has an upkeep trigger" read), so a provider restriction, DEFAULT OFF pending an A/B and the USER.
                if (t != 0 && !w.mana && !w.sac.empty() && c.window == Window::EndStep && !c.human && EotSacBurnDeferOn())
                {
                    const int bi = BfIndex(X, t);
                    if (bi >= 0)
                    {
                        const Permanent& tp = X.battlefield[static_cast<std::size_t>(bi)];
                        if (tp.damage <= 0 && tp.temp_tough_bonus >= 0) { continue; }
                    }
                }
                const int hn = h.m_number;
                const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
                const int cast_draw = pp.cast_draw;
                const int cast_scry = pp.cast_scry;   // Magma Jet's "Scry 2"
                const CardDefinition* dd = d;
                Option o;
                o.label = h.m_name.str() + w.tag + " -> " + (t == 0 ? std::string("face") : NameOf(X, t));
                o.spell_def = d;   // WP10d: a spell, so the active side's counterspells may answer it
                o.spell_number = hn;
                if (t != 0) { o.target_numbers.push_back(t); }   // its Image target dies even if it is countered
                if (t != 0) { o.targets_legal = OneTargetStillLegal(t); }   // CR 608.2b (Gorgons: Reaper's hexproof)
                const PayBody body = [hn, cost, w, unusable, gone, cast_draw, cast_scry, dd](GameState& g)
                {
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy)) { return false; }
                    if (w.mana && !PayMana(g, unusable, cost)) { return false; }   // the exact payment (sweep 2, N1)
                    for (int s : w.sac)
                    {
                        if (s >= 0) { SacrificeOwn(g, s); continue; }
                        const std::vector<int> order = SacLandOrder(g, unusable, gone, false);
                        if (order.empty()) { return false; }   // no land to sacrifice: the cost cannot be paid
                        SacrificeOwn(g, order.front());
                    }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    FireOnCastTriggers(g, *dd, w.mana ? cost.ManaValue() : 0);   // our own Eidolon sees our cast
                    if (cast_draw > 0) { TrickDraw(g, 0, cast_draw); }
                    // Magma Jet's scry (Midrange Burn duel audit): our own library, in our state, as the cast's draw
                    // above is (the resolution half runs in the other side's state). ScryTop reads the ACTIVE player,
                    // so point it at us for the call. The disposition is the provider's (the burn scry), as on our turn.
                    if (cast_scry > 0)
                    {
                        const int was = g.active_player_index;
                        g.active_player_index = 0;
                        ScryTop(g, cast_scry, dd->card.m_name.str());
                        g.active_player_index = was;
                    }
                    return true;
                };
                GameState after;
                if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
                o.pay = Committed(body);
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
                    // ...or it became untargetable (CR 608.2b; the exchange's targets_legal fizzles it first).
                    if (t != 0 && OpposingUntargetable(g, g.battlefield[static_cast<std::size_t>(BfIndex(g, t))], 1)) { return; }
                    // False for a target that left as it became the target (a Phantasmal Image copy sacrificed:
                    // PermanentBecomesTarget): the spell does nothing, and Searing Blood's death rider below must not
                    // read that sacrifice as a death by its damage.
                    if (!DealPermanentAbilityDamage(g, 1, *dd, amount, t, /*ask_human=*/false) && t != 0) { return; }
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

// Searing Blaze has a player target and a creature target controlled by that player. On X's turn, X is player 0
// and Burn is player 1. The landfall condition belongs to Burn in the live X state at resolution; Burn's deferred
// own state still describes its previous turn. One missing target does not invalidate the other.
void PairedBurnOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    if (c.window == Window::BeginCombat || c.window == Window::AfterCast) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsInstantPairedBurn(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        if (!CanPayLive(own, unusable, EffectiveSpellCostFor(*d, own, 0))) { continue; }

        std::vector<int> targets;
        // Blaze needs a creature target even when its damage is not lethal.
        // Keep physical creatures distinct: equal names can have different
        // combat roles, damage, counters, or attachments.
        for (const Permanent& p : X.battlefield)
        {
            if (p.controller_index == 0 && (p.card.IsCreature() || p.is_animated)
                && BurnPermanentTargetLegal(X, 1, p))
            { targets.push_back(p.card.m_number); }
        }
        std::vector<int> player_targets{ 0 };   // X's face
        for (const Permanent& p : X.battlefield)
        {
            if (p.controller_index == 0 && p.card.HasType(CardType::Planeswalker)
                && BurnPermanentTargetLegal(X, 1, p))
            { player_targets.push_back(p.card.m_number); }
        }
        // idea-mburn item W1 (MTG_DUEL_WINDOW_LANDFALL_HOLD, DEFAULT OFF; OpponentResponses.h LandfallWindowCastAdmitted):
        // an engine responder's 1 + 1 cast of a landfall card is offered only when it kills now. The inputs: the landfall
        // mode live for us (player 1) in X's state, X's face at or below the base damage, and per creature target a kill
        // now (Lethal, DiesWhenTargeted, or a blocked attacker after blockers, as CreatureTargets reads it).
        const bool lf_hold = !c.human && WindowLandfallHoldOn() && d->params.landfall_damage > d->params.damage;
        const bool lf_live = lf_hold && LandEnteredUnderControlThisTurn(X, 1);
        auto lf_blocked = [&](int num) -> bool
        {
            if (c.window != Window::AfterBlockers || c.site == nullptr || c.site->atk_idx == nullptr
                || c.site->blocks == nullptr)
            { return false; }
            const std::vector<int>& atk = *c.site->atk_idx;
            for (std::size_t k = 0; k < atk.size() && k < c.site->blocks->size(); ++k)
            {
                const int i = atk[k];
                if (i < 0 || i >= static_cast<int>(X.battlefield.size())) { continue; }
                if (X.battlefield[static_cast<std::size_t>(i)].card.m_number == num && !(*c.site->blocks)[k].empty())
                { return true; }
            }
            return false;
        };
        for (int t : targets)
        {
            bool lf_kills = false;
            if (lf_hold)
            {
                const int ti = BfIndex(X, t);
                if (ti >= 0)
                {
                    const Permanent& tp = X.battlefield[static_cast<std::size_t>(ti)];
                    lf_kills = Lethal(X, tp, d->params.damage) || DiesWhenTargeted(tp) || lf_blocked(t);
                }
            }
            for (int player_target : player_targets)
            {
                if (lf_hold)
                {
                    const bool face_lethal = player_target == 0 && X.players[0].life <= d->params.damage;
                    if (!LandfallWindowCastAdmitted(d->params.landfall_damage, d->params.damage, lf_live, face_lethal,
                                                    lf_kills))
                    { continue; }
                }
                const int hn = h.m_number;
                const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
                const CardDefinition* dd = d;
                Option o;
                std::string target_label = NameOf(X, t);
                if (std::count_if(targets.begin(), targets.end(), [&](int number)
                    { return NameOf(X, number) == target_label; }) > 1)
                { target_label += " #" + std::to_string(t); }
                o.label = h.m_name.str() + " -> "
                    + (player_target == 0 ? std::string("face") : NameOf(X, player_target)) + " + " + target_label;
                o.spell_def = d;
                o.spell_number = hn;
                o.target_numbers.push_back(t);   // the becomes-the-target point at the cast (Option::target_numbers)
                if (player_target > 0) { o.target_numbers.push_back(player_target); }
                const PayBody body = [hn, cost, unusable, dd](GameState& g)
                {
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy) || !PayMana(g, unusable, cost)) { return false; }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    FireOnCastTriggers(g, *dd, cost.ManaValue());
                    return true;
                };
                GameState after;
                if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
                o.pay = Committed(body);
                o.pay_active = TapProjections(TapsOf(own, after));
                o.resolve = [dd, t, player_target](GameState& g)
                {
                    const int damage = dd->params.landfall_damage > 0 && LandEnteredUnderControlThisTurn(g, 1)
                        ? dd->params.landfall_damage : dd->params.damage;
                    NoncombatTriggerScope triggers(g);   // Blaze's two hits resolve before Incinerator's trigger.
                    // Each target resolves independently when the other one left in a response chain.
                    if (player_target == 0) { (void)DealPermanentAbilityDamage(g, 1, *dd, damage, 0, false); }
                    else
                    {
                        const int wi = BfIndex(g, player_target);
                        if (wi >= 0 && g.battlefield[static_cast<std::size_t>(wi)].controller_index == 0
                            && g.battlefield[static_cast<std::size_t>(wi)].card.HasType(CardType::Planeswalker)
                            && BurnPermanentTargetLegal(g, 1, g.battlefield[static_cast<std::size_t>(wi)]))
                        { (void)DealPermanentAbilityDamage(g, 1, *dd, damage, player_target, false,
                                                          player_target == t); }
                    }
                    const int i = BfIndex(g, t);
                    if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 0
                        && BurnPermanentTargetLegal(g, 1, g.battlefield[static_cast<std::size_t>(i)]))
                    { (void)DealPermanentAbilityDamage(g, 1, *dd, damage, t, false); }
                };
                out.push_back(std::move(o));
            }
        }
    }
}

// ---- 2b. Price of Progress (Midrange Burn duel audit (d)) -------------------------------------------------------------
// "deals damage to each player equal to twice the number of nonbasic lands that player controls": an instant with no
// target, so IsInstantBurn (damage > 0, a target) never offered it on the other side's turn. Offered at X's END STEP (the
// face-burn window, as for every burn above), only when it would deal X damage. It resolves in X's state: X takes 2 per
// nonbasic X controls, and we -- player 1 there, with our lands projected under their real cards -- take 2 per nonbasic
// we control (our Fiery Islets); that half crosses back as a Life message like any damage to us there. A counter skips
// the resolve, so a countered Price of Progress damages nobody. Searched against pass like every option.
void NonbasicBurnOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (c.window != Window::EndStep) { return; }
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsInstantNonbasicBurn(d)) { continue; }
        const int mult = d->params.damage_per_nonbasic_land;
        if (NonbasicLandDamage(X, 0, mult) <= 0) { continue; }   // nothing to X: never better than holding it
        if (!CanPayLive(own, unusable, EffectiveSpellCostFor(*d, own, 0))) { continue; }
        const int hn = h.m_number;
        const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
        const CardDefinition* dd = d;
        Option o;
        o.label = h.m_name.str() + " -> each player";
        o.spell_def = d;
        o.spell_number = hn;
        const PayBody body = [hn, cost, unusable, dd](GameState& g)
        {
            std::vector<Card> gy;
            if (!TakeFromHand(g, hn, gy) || !PayMana(g, unusable, cost)) { return false; }
            for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
            FireOnCastTriggers(g, *dd, cost.ManaValue());
            return true;
        };
        GameState after;
        if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
        o.pay = Committed(body);
        o.pay_active = TapProjections(TapsOf(own, after));
        o.resolve = [dd, mult](GameState& g)
        {
            const int to_x = NonbasicLandDamage(g, 0, mult);
            const int to_us = NonbasicLandDamage(g, 1, mult);
            if (to_x > 0) { (void)DealPermanentAbilityDamage(g, 1, *dd, to_x, 0, /*ask_human=*/false); }
            if (to_us > 0) { (void)DealPermanentAbilityDamage(g, 1, *dd, to_us, kAbilitySelfTarget, false); }
        };
        out.push_back(std::move(o));
        break;   // two copies: identical
    }
}

// ---- 3. Pyrohemia and Grim Lavamancer --------------------------------------------------------------------------------
void PingOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (c.window == Window::BeginCombat) { return; }
    // AfterCast: only a Grim Lavamancer the spell THREATENS (Sink into Stupor, a Wave's exile, a sweeper) is offered --
    // use it before it is gone (Midrange Burn duel audit (c); the Vial's WP-C2 exception). Otherwise waiting for the end
    // step dominates, as before. Pyrohemia keeps its windows (below).
    const bool after_cast = c.window == Window::AfterCast;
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
        if (RespActBlocked(c, p)) { continue; }   // P16: Pyrohemia's / Lavamancer's ability is prohibited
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
                const PayBody body = [cost, unusable](GameState& g) { return PayMana(g, unusable, cost); };
                GameState after;
                if (!Simulate(own, body, after)) { break; }   // unpayable (the exact payment): neither is a larger k
                o.pay = Committed(body);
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
            && (!after_cast || SpellThreatens(c, p.card.m_number))
            && std::find(unusable.begin(), unusable.end(), p.card.m_number) == unusable.end()
            && CanTapNow(p, own.battlefield) && own.players[0].graveyard.size() >= 2)
        {
            ManaCost cost;
            cost.red = 1;
            if (!CanPayLive(own, unusable, cost)) { continue; }
            const int amount = d->params.tap_graveyard_exile_damage;
            std::vector<int> targets;
            if (c.window == Window::EndStep || after_cast || c.human) { targets.push_back(0); }   // human: every window (WP-S2)
            for (int n : CreatureTargets(c, amount, false)) { targets.push_back(n); }
            for (int t : targets)
            {
                const int src = p.card.m_number;
                Option o;
                o.label = p.card.m_name.str() + " -> " + (t == 0 ? std::string("face") : NameOf(X, t));
                if (t != 0) { o.target_numbers.push_back(t); }   // the becomes-the-target point at the activation
                if (t != 0) { o.targets_legal = OneTargetStillLegal(t); }   // CR 608.2b (Gorgons: Reaper's hexproof)
                const PayBody body = [src, cost, unusable](GameState& g)
                {
                    const int si = BfIndex(g, src);
                    if (si < 0) { return false; }
                    g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                    std::vector<int> un = unusable;
                    un.push_back(src);
                    if (!PayMana(g, un, cost) || g.players[0].graveyard.size() < 2) { return false; }
                    // Which two graveyard cards: the oldest two (a sound fold -- our list reads the graveyard only
                    // through its size: Lavamancer's own fuel).
                    std::vector<Card>& gy = g.players[0].graveyard;
                    for (int k = 0; k < 2 && !gy.empty(); ++k)
                    {
                        g.exile.push_back(gy.front());
                        gy.erase(gy.begin());
                    }
                    return true;
                };
                GameState after;
                if (!Simulate(own, body, after)) { break; }   // unpayable: no target makes it payable
                o.pay = Committed(body);
                o.pay_active = TapProjections(TapsOf(own, after));
                const CardDefinition* dd = d;
                const int psrc = kProjBase + p.card.m_number;
                o.resolve = [dd, amount, t, psrc](GameState& g)
                {
                    (void)psrc;   // the ability resolves even if Lavamancer has left (CR 113.7a)
                    if (t != 0 && BfIndex(g, t) < 0) { return; }
                    if (t != 0 && OpposingUntargetable(g, g.battlefield[static_cast<std::size_t>(BfIndex(g, t))], 1)) { return; }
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
            if (RespActBlocked(c, own.battlefield[static_cast<std::size_t>(oi)])) { continue; }   // P16
            const Permanent& b = X.battlefield[static_cast<std::size_t>(bi)];
            const int pw = std::max(0, CombatPowerOf(b, X));
            const int need = LethalToughness(a, X) - a.damage;
            const int step = d->params.firebreathing_power;
            const bool shared = rows[k].size() > 1;
            if (!shared && (pw >= need || PermanentIndestructible(X, a))) { continue; }   // nothing to gain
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
                const PayBody body = [cost, unusable](GameState& g) { return PayMana(g, unusable, cost); };
                GameState after;
                if (!Simulate(own, body, after)) { break; }   // unpayable (the exact payment): neither is a larger k
                o.pay = Committed(body);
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

// ---- 4b. REGENERATION (P9 / E16; CR 701.15; docs/design/control-decks-integration-plan.md P9) -------------------------
// Our creatures' "{cost}: Regenerate" abilities -- Deathbellow Raider and Golgari Grave-Troll (this creature; the Troll
// also removes a +1/+1 counter), Ezuri (another target Elf), Krosan Warchief (target Beast) -- used on the OTHER side's
// turn. `resolve` sets the shield (GrantRegenShield) on our creature's projection in X's state, where X's destroy or
// lethal damage then uses it (tapped, damage removed, out of combat: the tap crosses back through the channel's Diff;
// the shield itself ends at X's cleanup). `pay` spends the mana (and the Troll's counter) in our own state; `pay_active`
// taps those sources' projections (and shrinks the Troll's by -1/-1 for the turn). A searched action like every other
// option here; the driver always offers pass, which wins ties.
// THE PRUNES (provider restrictions, each stated):
//   * AFTER BLOCKERS: only for a blocker of ours an attacker it blocks can kill this combat (its power reaches the
//     blocker's remaining toughness, or its damage destroys: deathtouch). Any other shield would go unused in this
//     combat, and the after-cast window can still buy one against a later spell: an unused shield only spends mana.
//   * AFTER A CAST: only for a creature the spell threatens -- it targets it (SpellThreatens), or it damages every
//     creature (Pyroclasm, Chain Reaction, Rolling Earthquake) or every creature of ours.
//   * never a second shield on a creature that has one (one destruction uses one shield);
//   * one option per distinct (cost, counter) among the sources (RegenerationAbilities: interchangeable sources fold).
// Dimir House Guard's "Sacrifice a creature: Regenerate" is not offered (no parameters: a disclosed partial).
bool SpellDamagesOurCreatures(const CardDefinition& d)
{
    return d.params.damage_all_creatures > 0 || d.params.damage_all_creatures_count_creatures
        || d.params.x_damage_each_creature_and_player || d.params.x_damage_all_creatures || d.params.damage_opp_creatures_mv_cast
        || d.params.destroy_target_threshold_damage_each > 0;   // Rancid Earth (offered on the param; a needless shield is scored)
}

bool ControlsRegenSource(const GameState& own)
{
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        if (d->params.regenerate_other_cost.has_value()) { return true; }
        if (d->params.regenerate_self_cost.has_value() && p.card.IsCreature()) { return true; }
    }
    return false;
}

// One regeneration option for our creature `num` (its number in OUR state) from source ability `r`.
Option RegenOption(const GameState& X, const GameState& own, const std::vector<int>& unusable, int num,
                   const ctrlblock::Regeneration& r)
{
    const ManaCost cost = r.cost;
    const bool rc = r.remove_counter;
    Option o;
    o.label = "Regenerate " + NameOf(own, num);
    if (r.source != num) { o.label += " (" + NameOf(own, r.source) + ")"; }
    o.pay = [cost, unusable, rc, num](GameState& g)
    {
        (void)PayMana(g, unusable, cost);
        if (!rc) { return; }
        const int i = BfIndex(g, num);
        if (i >= 0) { RemovePlusCounters(g.battlefield[static_cast<std::size_t>(i)], 1); }
    };
    GameState after = own;
    o.pay(after);
    const std::function<void(GameState&)> taps = TapProjections(TapsOf(own, after));
    o.pay_active = [taps, rc, num](GameState& a)
    {
        taps(a);
        if (!rc) { return; }
        const int i = BfIndex(a, kProjBase + num);   // the projection's P/T is baked: the counter leaves as -1/-1
        if (i < 0) { return; }
        a.battlefield[static_cast<std::size_t>(i)].temp_power_bonus -= 1;
        a.battlefield[static_cast<std::size_t>(i)].temp_tough_bonus -= 1;
    };
    o.resolve = [num](GameState& g) { (void)GrantRegenShield(g, kProjBase + num); };
    (void)X;
    return o;
}

void RegenOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    if (c.window != Window::AfterBlockers && c.window != Window::AfterCast) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (!ControlsRegenSource(own)) { return; }
    std::vector<int> cands;   // our creatures (numbers in our state) the prune admits
    auto add = [&cands](int n) { if (std::find(cands.begin(), cands.end(), n) == cands.end()) { cands.push_back(n); } };
    if (c.window == Window::AfterBlockers)
    {
        if (c.site == nullptr || c.site->blocks == nullptr || c.site->atk_idx == nullptr) { return; }
        const std::vector<std::vector<int>>& rows = *c.site->blocks;
        const std::vector<int>& atk = *c.site->atk_idx;
        for (std::size_t k = 0; k < rows.size() && k < atk.size(); ++k)
        {
            const int ai = atk[k];
            if (ai < 0 || ai >= static_cast<int>(X.battlefield.size())) { continue; }
            const Permanent& a = X.battlefield[static_cast<std::size_t>(ai)];
            const int apw = std::max(0, CombatPowerOf(a, X));
            if (apw <= 0) { continue; }
            const bool destroys = ctrlblock::KillsByDamage(X, a);
            for (int bnum : rows[k])
            {
                const int bi = BfIndex(X, bnum);
                if (bi < 0) { continue; }
                const Permanent& b = X.battlefield[static_cast<std::size_t>(bi)];
                if (!destroys && b.damage + apw < LethalToughness(b, X)) { continue; }
                add(duel::OwnerNumber(bnum));
            }
        }
    }
    else
    {
        if (c.site == nullptr || c.site->spell == nullptr) { return; }
        const CardDefinition* sd = Def(c.site->spell->source);
        const bool sweep = sd != nullptr && SpellDamagesOurCreatures(*sd);
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || !p.card.IsCreature()) { continue; }
            if (sweep || SpellThreatens(c, p.card.m_number)) { add(p.card.m_number); }
        }
    }
    const std::vector<int> gone = Gone(X, own);
    auto is_gone = [&gone](int n) { return std::find(gone.begin(), gone.end(), n) != gone.end(); };
    for (int num : cands)
    {
        const int oi = BfIndex(own, num);
        const int xi = BfIndex(X, kProjBase + num);
        if (oi < 0 || xi < 0 || is_gone(num)) { continue; }
        if (X.battlefield[static_cast<std::size_t>(xi)].RegenShields() > 0) { continue; }
        if (PermanentIndestructible(X, X.battlefield[static_cast<std::size_t>(xi)])) { continue; }   // never destroyed
        for (const ctrlblock::Regeneration& r : ctrlblock::RegenerationAbilities(own, own.battlefield[static_cast<std::size_t>(oi)]))
        {
            if (is_gone(r.source) || !CanPayLive(own, unusable, r.cost)) { continue; }
            out.push_back(RegenOption(X, own, unusable, num, r));
        }
    }
}

// AS THE ACTIVE SIDE (Answers): the responder's action (`answering`) would destroy, or deal lethal damage to, one of our
// creatures that can regenerate: the shield is our answer, set before that action resolves (pay_active pays it in our
// own state; resolve grants it). THE PRUNE (a sound dominance): the answer is offered only for a creature the action
// would kill WITHOUT the shield and that survives WITH it -- both read by running the action's own resolution on copies
// of our state (its closures are pure: DuelResponse.h), then the state-based actions the driver runs after it. Any
// other shield goes unused and only spends mana. One option per distinct (cost, counter), as above.
void RegenAnswerOptions(const duelresp::CounterCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.answering == nullptr) { return; }
    const Option& y = *c.answering;
    if (!y.resolve && !y.resolve_with_departures) { return; }
    const GameState& act = *c.active;
    std::vector<std::pair<int, std::vector<ctrlblock::Regeneration>>> cands;
    const std::vector<int> no_unusable;
    for (const Permanent& p : act.battlefield)
    {
        if (p.controller_index != 0 || !p.card.IsCreature() || p.RegenShields() > 0) { continue; }
        std::vector<ctrlblock::Regeneration> rs = ctrlblock::RegenerationAbilities(act, p);
        // The exact payment (duel sweep 2 N1/N2, extended to P9's answer at integration).
        rs.erase(std::remove_if(rs.begin(), rs.end(), [&act, &no_unusable](const ctrlblock::Regeneration& r)
                                { return !CanPayLive(act, no_unusable, r.cost); }), rs.end());
        if (!rs.empty()) { cands.emplace_back(p.card.m_number, std::move(rs)); }
    }
    if (cands.empty()) { return; }
    TapSpeculationScope quiet;   // the dry runs below emit no play events
    auto survives = [&y](GameState g, int num, bool shield)
    {
        if (shield) { (void)GrantRegenShield(g, num); }
        std::vector<int> departed;
        if (y.resolve_with_departures) { y.resolve_with_departures(g, departed); }
        else { y.resolve(g); }
        (void)SbaKillDeadCreatures(g, "regeneration dry run");
        return BfIndex(g, num) >= 0;
    };
    const std::vector<int> none;
    for (const auto& [num, rs] : cands)
    {
        if (survives(act, num, false) || !survives(act, num, true)) { continue; }
        for (const ctrlblock::Regeneration& r : rs)
        {
            const ManaCost cost = r.cost;
            const bool rc = r.remove_counter;
            const int n = num;
            Option o;
            o.label = "Regenerate " + NameOf(act, num);
            if (r.source != num) { o.label += " (" + NameOf(act, r.source) + ")"; }
            o.pay_active = [cost, rc, n, none](GameState& g)
            {
                (void)PayMana(g, none, cost);
                if (!rc) { return; }
                const int i = BfIndex(g, n);
                if (i >= 0) { RemovePlusCounters(g.battlefield[static_cast<std::size_t>(i)], 1); }
            };
            o.resolve = [n](GameState& g) { (void)GrantRegenShield(g, n); };
            out.push_back(std::move(o));
        }
    }
}

// GORGONS: REAPER OF THE WILDS AS THE ACTIVE SIDE (Answers) -- "{1}{G}: This creature gains hexproof until end of turn."
// as our answer to the responder's action on OUR turn (its instant burn, its Lavamancer, its Parallax Wave's exile): the
// answer resolves first (it is above the action on the stack), so when the action resolves its target is illegal and it
// does nothing (CR 608.2b: the action's targets_legal -- OneTargetStillLegal -- or, for a Wave, ActiveWaveSeq's own
// re-check; an action with a player target too still resolves for the player). No {T}: usable while attacking or
// blocked. pay_active pays the mana in our state; resolve sets Permanent::temp_hexproof on the Reaper (our cleanup ends
// it). THE PRUNE (a sound dominance, the RegenAnswerOptions dry-run style): offered only when the answered action
// changes the Reaper WITHOUT the answer (it leaves the battlefield, takes damage, is tapped, changes control) and the
// answer changes that outcome -- both read by running the action's own resolution on copies of our state, with its
// legality re-check, then the state-based actions. Otherwise the activation only spends mana. Searched against pass (the
// driver's), which wins ties.
void ReaperHexproofAnswerOptions(const duelresp::CounterCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.answering == nullptr) { return; }
    const Option& y = *c.answering;
    if (!y.resolve && !y.resolve_with_departures) { return; }
    const GameState& act = *c.active;
    std::vector<std::pair<int, ManaCost>> cands;   // (our Reaper's number, its cost)
    const std::vector<int> none;
    for (const Permanent& p : act.battlefield)
    {
        if (p.controller_index != 0 || p.def_absent || p.HasKeyword(Keyword::Hexproof)) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr || !d->params.activate_self_hexproof_cost.has_value()) { continue; }
        if (ActivationBlocked(act, p.card, &p, 0, ActKind::Other)) { continue; }
        const ManaCost cost = EffectiveActivationCost(act, 0, p.card, *d->params.activate_self_hexproof_cost);
        if (!CanPayLive(act, none, cost)) { continue; }
        cands.emplace_back(p.card.m_number, cost);
    }
    if (cands.empty()) { return; }
    TapSpeculationScope quiet;   // the dry runs below emit no play events
    RevealLogPause pause;        // ...nor reach a human side's choosers
    struct Seen { bool on = false; int damage = 0; bool tapped = false; int ctrl = -1; };
    auto run = [&y](GameState g, int num, bool hexproof)
    {
        if (hexproof)
        {
            const int i = BfIndex(g, num);
            if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].temp_hexproof = true; }
        }
        const duelresp::ExStack empty;
        if (!y.targets_legal || y.targets_legal(g, nullptr, empty))
        {
            std::vector<int> departed;
            if (y.resolve_with_departures) { y.resolve_with_departures(g, departed); }
            else { y.resolve(g); }
            (void)SbaKillDeadCreatures(g, "hexproof dry run");
        }
        Seen r;
        const int i = BfIndex(g, num);
        if (i >= 0)
        {
            const Permanent& q = g.battlefield[static_cast<std::size_t>(i)];
            r.on = true; r.damage = q.damage; r.tapped = q.tapped; r.ctrl = q.controller_index;
        }
        return r;
    };
    for (const auto& [num, cost] : cands)
    {
        const Seen bare = run(act, num, false);
        const int i0 = BfIndex(act, num);
        const Permanent& q0 = act.battlefield[static_cast<std::size_t>(i0)];
        const bool touched = !bare.on || bare.damage != q0.damage || bare.tapped != q0.tapped || bare.ctrl != q0.controller_index;
        if (!touched) { continue; }
        const Seen shielded = run(act, num, true);
        if (shielded.on == bare.on && shielded.damage == bare.damage && shielded.tapped == bare.tapped
            && shielded.ctrl == bare.ctrl) { continue; }
        const int n = num;
        const ManaCost k = cost;
        Option o;
        o.label = NameOf(act, num) + " gains hexproof (in response to " + y.label + ")";
        o.pay_active = [k, none](GameState& g) { (void)PayMana(g, none, k); };
        o.resolve = [n](GameState& g)
        {
            const int i = BfIndex(g, n);
            if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].temp_hexproof = true; }
        };
        out.push_back(std::move(o));
    }
}

// ---- 4c. DAUNTLESS BODYGUARD (WK-D1; docs/design/duel-idea-wk-engine.md) ---------------------------------------------
// "Sacrifice this creature: The chosen creature gains indestructible until end of turn." An instant-speed activation
// with no {T} (usable the turn the Bodyguard enters), its only cost the sacrifice (CR 602.2: paid on activation; the
// ability then resolves above the threat). The chosen creature is Permanent::guard_chosen, read through
// GuardChosenIndex (read-time verified: still ours, still a creature). Indestructible (CR 702.12b) stops destroy and
// lethal damage only -- exile, -X/-X, bounce and sacrifice go through (the engine's own resolvers read
// PermanentIndestructible). Searched against pass, which the driver always offers and which wins ties.
//   * AS THE RESPONDER (the other side's turn; GuardOptions, in Menu): AFTER A CAST, for a chosen creature the spell
//     threatens (it targets it, destroys permanents, or damages every creature -- SpellThreatens / SpellDamagesOurCreatures,
//     the RegenOptions prune); AFTER BLOCKERS, for a chosen creature of ours blocking an attacker that can kill it this
//     combat (its power reaches the remaining toughness, or deathtouch). `pay` sacrifices the Bodyguard in our state,
//     `pay_active` its projection in X's (SacProjection re-bakes the rest), `resolve` sets temp_indestructible on the
//     chosen creature's projection in X (X's cleanup ends it). The spell's permanent targets are re-found by number
//     (remap_spell_targets): the sacrifice moves X's battlefield indices.
//   * AS THE ACTIVE SIDE answering the responder's action on OUR turn (GuardAnswerOptions, in Answers): the
//     RegenAnswerOptions dry run -- offered only when the action kills the chosen creature without the grant and not
//     with it (the Bodyguard sacrificed first in the dry run too, as it is for real).
//   * AT OUR OWN AFTER-BLOCKERS PRIORITY (GuardActiveOptions, the ActiveAfterBlockersPut route): our attacking chosen
//     creature blocked by creatures whose damage can kill it (total power reaches its remaining toughness, or deathtouch).
// THE PRUNES (sound dominance, each stated): never when the chosen creature is already indestructible (printed, a Knight
// Exemplar, an earlier grant) -- the grant changes nothing; only against a threat as above -- an unused grant only costs
// the Bodyguard, which pass keeps; one option per chosen creature (two Bodyguards naming one creature: the fold keeps the
// first by TargetIdentityFoldKey class -- interchangeable sources). Where the prunes are over-approximations (first
// strike, a pump after the window) the option is still scored by the search.
// NOT HERE (disclosed): an enter-trigger window (Scourge of Valkas' ping, Terastodon's destroy), a planeswalker ability
// (Chandra's -3) and the opponent's removal ORDER reading the protection (design step 7, a heuristic: not built).
std::function<void(GameState&)> SacProjection(const GameState& own, int num);   // defined below (section 5)

struct GuardLink { int guard = 0; int chosen = 0; };
// Our Bodyguards (controller 0 of `g`) with a live chosen creature, one per chosen creature and source identity class.
std::vector<GuardLink> LiveGuards(const GameState& g)
{
    std::vector<GuardLink> out;
    std::vector<std::string> keys;
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0 || p.guard_chosen == 0 || p.def_absent) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr || !d->params.as_enters_choose_guarded_creature) { continue; }
        const int ci = GuardChosenIndex(p, g);
        if (ci < 0) { continue; }
        std::string k = std::to_string(p.guard_chosen) + "#" + TargetIdentityFoldKey(g, p);
        if (std::find(keys.begin(), keys.end(), k) != keys.end()) { continue; }
        keys.push_back(std::move(k));
        out.push_back(GuardLink{ p.card.m_number, p.guard_chosen });
    }
    return out;
}
bool ControlsLiveGuard(const GameState& g)
{
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0 || p.guard_chosen == 0) { continue; }
        if (GuardChosenIndex(p, g) >= 0) { return true; }
    }
    return false;
}
void SetTempIndestructible(GameState& g, int number)
{
    const int i = BfIndex(g, number);
    if (i >= 0) { g.battlefield[static_cast<std::size_t>(i)].temp_indestructible = true; }
}

void GuardOptions(const duelresp::MenuCtx& c, std::vector<Option>& out)
{
    if (c.window != Window::AfterBlockers && c.window != Window::AfterCast) { return; }
    if (c.active == nullptr || c.owner == nullptr) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    if (!ControlsLiveGuard(own)) { return; }
    std::vector<int> threatened;   // our creatures (numbers in our state) the prune admits
    auto add = [&threatened](int n)
    { if (std::find(threatened.begin(), threatened.end(), n) == threatened.end()) { threatened.push_back(n); } };
    if (c.window == Window::AfterBlockers)
    {
        if (c.site == nullptr || c.site->blocks == nullptr || c.site->atk_idx == nullptr) { return; }
        const std::vector<std::vector<int>>& rows = *c.site->blocks;
        const std::vector<int>& atk = *c.site->atk_idx;
        for (std::size_t k = 0; k < rows.size() && k < atk.size(); ++k)
        {
            const int ai = atk[k];
            if (ai < 0 || ai >= static_cast<int>(X.battlefield.size())) { continue; }
            const Permanent& a = X.battlefield[static_cast<std::size_t>(ai)];
            const int apw = std::max(0, CombatPowerOf(a, X));
            if (apw <= 0) { continue; }
            const bool destroys = ctrlblock::KillsByDamage(X, a);
            for (int bnum : rows[k])
            {
                const int bi = BfIndex(X, bnum);
                if (bi < 0) { continue; }
                const Permanent& b = X.battlefield[static_cast<std::size_t>(bi)];
                if (!destroys && b.damage + apw < LethalToughness(b, X)) { continue; }
                add(duel::OwnerNumber(bnum));
            }
        }
    }
    else
    {
        if (c.site == nullptr || c.site->spell == nullptr) { return; }
        const CardDefinition* sd = Def(c.site->spell->source);
        const bool sweep = sd != nullptr && SpellDamagesOurCreatures(*sd);   // a destroy-all: SpellThreatens reads it
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || (!p.card.IsCreature() && !p.is_animated)) { continue; }
            if (sweep || SpellThreatens(c, p.card.m_number)) { add(p.card.m_number); }
        }
    }
    if (threatened.empty()) { return; }
    const std::vector<int> gone = Gone(X, own);
    auto is_gone = [&gone](int n) { return std::find(gone.begin(), gone.end(), n) != gone.end(); };
    for (const GuardLink& gl : LiveGuards(own))
    {
        if (std::find(threatened.begin(), threatened.end(), gl.chosen) == threatened.end()) { continue; }
        if (is_gone(gl.guard) || is_gone(gl.chosen)) { continue; }
        const int gi = BfIndex(own, gl.guard);
        const int xi = BfIndex(X, kProjBase + gl.chosen);
        if (gi < 0 || xi < 0) { continue; }
        if (RespActBlocked(c, own.battlefield[static_cast<std::size_t>(gi)])) { continue; }   // P16
        if (PermanentIndestructible(X, X.battlefield[static_cast<std::size_t>(xi)])) { continue; }   // nothing to add
        const int gnum = gl.guard, cnum = gl.chosen;
        Option o;
        o.label = NameOf(own, gnum) + " sacrificed -> " + NameOf(own, cnum) + " gains indestructible";
        o.obj = Option::Obj::Activated;
        o.pay = [gnum](GameState& g) { SacrificeOwn(g, gnum); };
        o.pay_active = SacProjection(own, gnum);
        o.resolve = [cnum](GameState& g) { SetTempIndestructible(g, kProjBase + cnum); };
        o.remap_spell_targets = true;   // the sacrificed projection leaves X's battlefield (indices move)
        o.drop_spell_targets.push_back(kProjBase + gnum);
        out.push_back(std::move(o));
    }
}

void GuardAnswerOptions(const duelresp::CounterCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.answering == nullptr) { return; }
    const Option& y = *c.answering;
    if (!y.resolve && !y.resolve_with_departures) { return; }
    const GameState& act = *c.active;
    if (!ControlsLiveGuard(act)) { return; }
    TapSpeculationScope quiet;   // the dry runs below emit no play events
    RevealLogPause pause;        // ...nor reach a human side's choosers
    auto survives = [&y](GameState g, int guard, int num, bool grant)
    {
        if (grant) { SacrificeOwn(g, guard); SetTempIndestructible(g, num); }
        const duelresp::ExStack empty;
        if (!y.targets_legal || y.targets_legal(g, nullptr, empty))
        {
            std::vector<int> departed;
            if (y.resolve_with_departures) { y.resolve_with_departures(g, departed); }
            else { y.resolve(g); }
        }
        (void)SbaKillDeadCreatures(g, "bodyguard dry run");
        return BfIndex(g, num) >= 0;
    };
    for (const GuardLink& gl : LiveGuards(act))
    {
        const int ci = BfIndex(act, gl.chosen);
        const int gi = BfIndex(act, gl.guard);
        if (ci < 0 || gi < 0) { continue; }
        if (PermanentIndestructible(act, act.battlefield[static_cast<std::size_t>(ci)])) { continue; }
        if (ActivationBlockedPerm(act, act.battlefield[static_cast<std::size_t>(gi)])) { continue; }   // P16
        if (survives(act, gl.guard, gl.chosen, false) || !survives(act, gl.guard, gl.chosen, true)) { continue; }
        const int gnum = gl.guard, cnum = gl.chosen;
        Option o;
        o.label = NameOf(act, gnum) + " sacrificed -> " + NameOf(act, cnum) + " gains indestructible (in response to "
                + y.label + ")";
        o.obj = Option::Obj::Activated;
        o.pay_active = [gnum](GameState& g) { SacrificeOwn(g, gnum); };
        o.resolve = [cnum](GameState& g) { SetTempIndestructible(g, cnum); };
        out.push_back(std::move(o));
    }
}

// ---- 5. COUNTERSPELLS AND THEIR KIN (WP10d; duel-audit-round2.md WP10 10d, R2-15, round-1 E2) ------------------------
// What a side may do about a SPELL of the other side. As the RESPONDER (after-cast window, the other side's spell about
// to resolve): Counterspell, Drown in the Loch's counter mode, Remand, Sink into Stupor's spell mode, Vodalian
// Hexcatcher's and Mausoleum Wanderer's tax counters, Boros Charm's indestructible mode against a destroy spell, and
// Ranger-Captain of Eos's lock (also at the draw step and the beginning of combat). As the ACTIVE side (Answers): the
// same counters against the responder's spell (a Force of Vigor cast on our turn). Each is a searched option; pass is
// always offered by the driver and wins ties.
// THE CARDS: Counterspell / Drown / Remand / Sink / Boros Charm are read from their cards.json params. Hexcatcher's and
// Wanderer's sacrifice-counters and Ranger-Captain's sacrifice-lock are not in cards.json (the goldfish omits them,
// USER-approved partials, and adding params would move no goldfish play), so they are recognised here by name.
// THE PRUNES (provider restrictions, each stated):
//   * a sacrificed creature: one per distinct name, a tapped one before an untapped one of that name (an identity fold
//     plus a dominance: on the other side's turn the untapped one can still block, the tapped one cannot);
//   * a Hexcatcher is flashed in from hand only when none is on the battlefield (with one there, the activation needs
//     no mana or card);
//   * a tax counter is never offered against a spell whose controller can still pay the tax (it would pay: the mana
//     has no other use on the other side's turn; the counter would cost us the sacrifice for nothing). Its own
//     controller's payment against OUR tax counter is the driver's searched answer (GenericWindow);
//   * Boros Charm's indestructible mode only against a spell that destroys permanents (Calming Verse's sweep, Force of
//     Vigor's destroy); its double-strike mode and its use in combat are not offered;
//   * Ranger-Captain's lock is not offered once the lock is on.
// One level: an answer is never itself answered (DuelResponse.h).
// Counterspells (2026-12-24): LibraryTop (Memory Lapse: countered onto its owner's library top) and Tax (Miscalculation:
// "unless its controller pays {N}", from hand -- the responder's option carries Option::tax; as the active side's
// answer it is offered only when the responder cannot pay, the battlefield tax counters' prune below). Dismiss is a
// Hard counter whose card also draws (params.draw, read for Hard and Remand alike); Spell Snare a Hard counter with a
// mana-value restriction (counter_target_spell_exact_mv, CounterLegal); Force of Will a Hard counter with a pitch
// alternative cost (PitchOptions below).
// W1-10: DiscardHand (Perplex: "unless its controller discards their hand", to the graveyard) -- the responder's
// option carries Option::unless_discard_hand and the driver offers the active side "discard your hand"; never offered
// against an empty hand (CounterLegal: discarding nothing is free, so the counter would do nothing -- a sound fold).
// Not offered as the ACTIVE side's answer (AnswerOptions): the responder's reply to it would be an unsearched fold
// there (deferred, W3).
enum class CtrKind { None, Hard, Drown, Remand, Sink, Charm, LibraryTop, Tax, DiscardHand };

CtrKind HandCounterKind(const CardDefinition* d)
{
    if (d == nullptr) { return CtrKind::None; }
    const CardParams& pp = d->params;
    if (pp.modal_counter_or_destroy_by_controller_graveyard) { return CtrKind::Drown; }
    if (pp.counters_target_spell_to_hand) { return CtrKind::Remand; }
    if (pp.counter_unless_discards_hand) { return CtrKind::DiscardHand; }   // W1-10 Perplex (loader: never with a tax)
    if (pp.counter_unless_pays > 0) { return CtrKind::Tax; }
    if (pp.counters_target_spell_to_library_top) { return CtrKind::LibraryTop; }
    if (pp.counters_target_spell_to_graveyard) { return CtrKind::Hard; }
    if (pp.bounce_target_spell) { return CtrKind::Sink; }
    if (pp.boros_charm_modal) { return CtrKind::Charm; }
    return CtrKind::None;
}
bool IsHexcatcher(const Card& c) { return c.m_name == "Vodalian Hexcatcher"; }
bool IsWanderer(const Card& c) { return c.m_name == "Mausoleum Wanderer"; }
bool IsRangerCaptain(const Card& c) { return c.m_name == "Ranger-Captain of Eos"; }
bool IsMerfolk(const Card& c) { return c.IsCreature() && CardMatchesTypeName(c, "Merfolk"); }

// A spell whose resolution destroys permanents of the other side (Boros Charm's indestructible mode is offered only
// against these). P2: every destroy-all (Wrath of God, Day of Judgment, Jokulhaups, Ruination) -- a responder's
// Boros Charm saves its board from them.
bool DestroysPermanents(const CardDefinition& d)
{
    return d.params.destroy_opp_enchantments_then_own_if_untapped_land || d.params.destroy_up_to_artifacts_enchantments > 0
        || d.params.destroy_all_type_mask != 0 || d.params.modal_destroy_all   // + Austere Command
        || d.params.destroy_each_nonland_mv_le_x;   // Gorgons: Gaze of Granite
}

// The spell a counter would target: its definition, mana value (X included on the stack, CR 202.3), and whether it
// can be countered NOW (P24 / E42: SpellUncounterableNow -- the printed text or its controller's turn lock, read in the
// state `s` where the spell's controller is players[caster]).
struct SpellFacts
{
    const CardDefinition* def = nullptr;
    int mv = 0;
    bool uncounterable = false;
    bool creature = false;
    bool instant_or_sorcery = false;
    // W1-10: the spell controller's hand size (public information), -1 = unknown. Read only by DiscardHand: a
    // discard-your-hand counter against an empty hand does nothing, so it is not offered (unknown = not offered).
    int ctrl_hand = -1;
};
SpellFacts FactsOf(const GameState& s, int caster, const CardDefinition* d, int chosen_x)
{
    SpellFacts f;
    f.def = d;
    if (d == nullptr) { return f; }
    // E19: a kicked spell's mana value is the printed card's (CR 202.3e), not the "(Kicked)" face's summed cost --
    // Drown in the Loch's "mana value less than or equal to ..." bound reads it.
    f.mv = PrintedSpellManaValue(*d) + (d->card.m_mana_cost.has_x ? chosen_x * std::max(1, d->card.m_mana_cost.x_pips) : 0);
    f.uncounterable = SpellUncounterableNow(s, *d, caster);   // P24 / E42: the one predicate
    f.creature = d->card.IsCreature();
    f.instant_or_sorcery = d->card.IsInstant() || d->card.IsSorcery();
    return f;
}

// The responder's spell the ACTIVE side would answer (AnswerOptions, ModalAnswerOptions). Its controller is the
// responder: player 0 of its own state (c.responder) and player 1 of the active state. Uncounterable when EITHER view
// says so -- a turn lock is public once it resolved (P24: Veil of Summer), and a view that has not seen it yet must
// not make the active side counter a spell the rules protect.
SpellFacts AnsweredFacts(const duelresp::CounterCtx& c, int chosen_x)
{
    SpellFacts f = FactsOf(*c.active, 1, c.answering->spell_def, chosen_x);
    if (f.def != nullptr && !f.uncounterable && c.responder != nullptr)
    { f.uncounterable = SpellUncounterableNow(*c.responder, *f.def, 0); }
    return f;
}

// Does a counter of kind `k` legally target and counter `f`? Drown's bound is the spell controller's graveyard size
// (`ctrl_gy`, -1 = unknown: not offered). Sink is not a counter (it returns the spell), so "can't be countered" does
// not stop it (CR 101.1 / the card's own text).
// The TARGETING half alone (CR 115.1 / 601.2c): may this counter target `f` at all, whether or not it can then counter
// it? C3 (P24) asks it for a counter that resolves for its extras against an uncounterable spell.
bool CounterTargetLegal(const CardDefinition* counter, const SpellFacts& f)
{
    if (f.def == nullptr) { return false; }
    // Spell Snare: "target spell with mana value 2" -- the stack mana value (FactsOf: X included).
    if (counter != nullptr && counter->params.counter_target_spell_exact_mv >= 0
        && f.mv != counter->params.counter_target_spell_exact_mv)
    { return false; }
    // Muddle the Mixture (W1-5): "target instant or sorcery spell" -- the spell's own types (the shared filter).
    if (counter != nullptr && !CounterTargetTypeOk(counter->params, f.def->card)) { return false; }
    return true;
}

bool CounterLegal(CtrKind k, const CardDefinition* counter, const SpellFacts& f, int ctrl_gy)
{
    if (!CounterTargetLegal(counter, f)) { return false; }
    switch (k)
    {
        case CtrKind::Hard:
        case CtrKind::Remand:
        case CtrKind::LibraryTop:
        case CtrKind::Tax: return !f.uncounterable;
        case CtrKind::Drown: return !f.uncounterable && ctrl_gy >= 0 && f.mv <= ctrl_gy;
        case CtrKind::DiscardHand: return !f.uncounterable && f.ctrl_hand > 0;   // W1-10: the empty-hand fold
        case CtrKind::Sink: return true;
        case CtrKind::Charm: return DestroysPermanents(*f.def);
        case CtrKind::None: return false;
    }
    return false;
}

// C3 (P24; README-F C3): A COUNTER WITH EXTRAS AGAINST AN UNCOUNTERABLE SPELL. "Counter target spell. Draw a card."
// (Dismiss, Exclude, Remand) still TARGETS a spell that can't be countered (CR 101.2: only the counter part is
// prohibited) and still RESOLVES: it counters nothing, and every other instruction happens -- the draw, Rewind's
// untap (P22's untap_lands_on_resolve), Arcane Denial's delayed draws (P25). So such a counter is offered against it
// with Option::counter = None (the answered side's spell resolves) and its extras on resolution. A counter whose only
// effect is the counter does nothing there and stays unoffered: casting it is dominated by passing (sound fold).
// The kinds whose ONLY blocker is uncounterability (Hard, Remand, LibraryTop, Tax); Drown's other mode is a separate
// modal route and Sink / Charm are not counters.
bool CounterResolvesForExtras(const CardDefinition& d)
{
    return d.params.draw > 0
        || d.params.delayed_draw_next_upkeep > 0                          // P25 Arcane Denial: "you draw" next upkeep
        || d.params.delayed_target_controller_may_draw_next_upkeep > 0    // ...and "its controller may draw up to two"
        || d.params.untap_lands_on_resolve > 0;   // P22 Rewind / Unwind: "untap up to four / three lands" (the duel-side
                                                  // untap itself is DEFERRED to W3-r45's projection untaps; the C3 offer
                                                  // is the rule: the counter still resolves against the target)
}
bool C3CounterOffered(CtrKind k, const CardDefinition* counter, const SpellFacts& f)
{
    if (counter == nullptr || !f.uncounterable) { return false; }
    if (k != CtrKind::Hard && k != CtrKind::Remand && k != CtrKind::LibraryTop && k != CtrKind::Tax) { return false; }
    return CounterTargetLegal(counter, f) && CounterResolvesForExtras(*counter);
}

// S10FIX-RULES item 3 (S10__Merfolk__MBurn__00 seq 52-54): the one-per-name sacrifice fold's KEY. Same-name creatures
// are interchangeable as a cost only when they are the same kind of object: a Phantasmal Image copy is sacrificed the
// moment anything targets it (it is not its original), and a creature the answered spell TARGETS (`targeted`, card
// numbers) is the one that spell would hit. Merfolk's real Hexcatcher and its targeted Image-Hexcatcher folded into one
// option, so the doomed Image could never be the cost and the real Hexcatcher was spent.
std::string SacFoldKey(const Permanent& p, const std::vector<int>& targeted)
{
    std::string k = p.card.m_name.str();
    if (!p.copy_printed_name.empty()) { k += "|copy:" + p.copy_printed_name.str(); }
    if (std::find(targeted.begin(), targeted.end(), p.card.m_number) != targeted.end()) { k += "|targeted"; }
    return k;
}

// Our creatures a sacrifice may take (THE PRUNES: one per name, a tapped one first), `pred` on the card; `gone` /
// `unusable` as in Unusable / Gone (a projection that left X's battlefield is not ours to sacrifice; one tapped there
// counts as tapped). Card numbers.
template <class P>
std::vector<int> SacCandidates(const GameState& own, const std::vector<int>& unusable, const std::vector<int>& gone,
                               P&& pred)
{
    auto in = [](const std::vector<int>& v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    std::vector<int> out;
    std::vector<std::string> names;
    for (int pass = 0; pass < 2; ++pass)
    {
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || in(gone, p.card.m_number) || !pred(p.card)) { continue; }
            const bool spent = p.tapped || in(unusable, p.card.m_number);
            if ((pass == 0) != spent) { continue; }
            const std::string key = SacFoldKey(p, {});   // S10FIX-RULES item 3: an Image copy is not its original
            if (std::find(names.begin(), names.end(), key) != names.end()) { continue; }
            names.push_back(key);
            out.push_back(p.card.m_number);
        }
    }
    return out;
}

// Our creature `num` sacrificed in X's state (its projection; controller 1, so through the engine chokepoint as that
// controller, as the WP10b Grove does), and the rest of our projections re-baked from our state after the sacrifice
// (a lord leaving changes the others' P/T: PutResolve's `changed` path).
std::function<void(GameState&)> SacProjection(const GameState& own, int num)
{
    GameState after = own;
    SacrificeOwn(after, num);
    const std::function<void(GameState&)> rebake = PutResolve(own, after, -1, false);
    return [num, rebake](GameState& X)
    {
        const int i = BfIndex(X, kProjBase + num);
        if (i >= 0 && X.battlefield[static_cast<std::size_t>(i)].controller_index == 1)
        {
            SacrificePermanentAt(X, 1, i);
            SweepOrphanedAuras(X);
        }
        rebake(X);
    };
}

std::string SpellLabel(const SpellFacts& f) { return f.def != nullptr ? f.def->card.m_name.str() : std::string("?"); }

Option::Counter DestOf(CtrKind k)
{
    if (k == CtrKind::Remand || k == CtrKind::Sink) { return Option::Counter::Hand; }
    if (k == CtrKind::LibraryTop) { return Option::Counter::LibraryTop; }
    return Option::Counter::Graveyard;
}

// The colour test of a pitch alternative cost (CardParams::pitch_alt_cost_color): a card of that colour (CR 105.2: a
// coloured card, read off its definition; a land is colourless unless its definition says otherwise).
bool PitchColorMatches(const CardDefinition* d, const std::string& col)
{
    if (d == nullptr || col.empty()) { return false; }
    const Color c = col == "W" ? Color::White : col == "U" ? Color::Blue : col == "B" ? Color::Black
                  : col == "R" ? Color::Red : Color::Green;
    return d->card.HasColor(c);
}
// Distinct-name cards of `hand` a pitch cost may exile, never `exclude` (the card being cast): one card number per
// name (identical copies are interchangeable -- an identity fold), in hand order.
std::vector<int> PitchableHand(const std::vector<Card>& hand, const std::string& col, int exclude)
{
    std::vector<int> out;
    std::vector<std::string> seen;
    for (const Card& c : hand)
    {
        if (c.m_number == exclude || !PitchColorMatches(Def(c), col)) { continue; }
        if (std::find(seen.begin(), seen.end(), c.m_name.str()) != seen.end()) { continue; }
        seen.push_back(c.m_name.str());
        out.push_back(c.m_number);
    }
    return out;
}
// Does the hand hold `count` cards (any names) a pitch cost may exile, other than `exclude`?
bool PitchPayable(const std::vector<Card>& hand, const std::string& col, int count, int exclude)
{
    int n = 0;
    for (const Card& c : hand) { if (c.m_number != exclude && PitchColorMatches(Def(c), col)) { ++n; } }
    return n >= std::max(1, count);
}

// ---- W1-5: THE DISCARD PITCH (Foil: "You may discard an Island card and another card rather than pay this spell's mana
// cost."; CardParams::pitch_alt_cost_discard / _count / _subtype / _subtype_count; CR 118.9, 601.2h) ----------------
// Every legal SET of cards the cost may discard from `hand`, never `exclude` (the card being cast: it is on the stack
// while the cost is paid): each distinct-NAME multiset of pitch_alt_cost_count cards (a name at most as often as the
// hand holds it -- two Islands only with two in hand), every card of pitch_alt_cost_color when one is set, and at least
// pitch_alt_cost_subtype_count of them carrying pitch_alt_cost_subtype (an "Island card" is the land SUBTYPE, CR 205.3i,
// read off the definition: Island and Hallowed Fountain are, a Dimir Aqueduct is not, nor is a blue spell). Identical
// copies are interchangeable and a set is unordered: an identity fold, nothing else is removed. Card numbers (the first
// copies of each name), sets in hand order of their names -- an ORDER only (the first set is the menu's first option).
std::vector<std::vector<int>> PitchSets(const std::vector<Card>& hand, const CardParams& pp, int exclude)
{
    struct NameRow { std::string name; std::vector<int> nums; bool sub = false; };
    std::vector<NameRow> rows;
    for (const Card& c : hand)
    {
        if (c.m_number == exclude) { continue; }
        const CardDefinition* d = Def(c);
        if (d == nullptr) { continue; }
        if (!pp.pitch_alt_cost_color.empty() && !PitchColorMatches(d, pp.pitch_alt_cost_color)) { continue; }
        const std::string nm = c.m_name.str();
        auto it = std::find_if(rows.begin(), rows.end(), [&nm](const NameRow& r) { return r.name == nm; });
        if (it == rows.end())
        {
            NameRow r;
            r.name = nm;
            r.sub = !pp.pitch_alt_cost_subtype.empty() && CardMatchesTypeName(d->card, pp.pitch_alt_cost_subtype);
            rows.push_back(std::move(r));
            it = std::prev(rows.end());
        }
        it->nums.push_back(c.m_number);
    }
    const int need = std::max(1, pp.pitch_alt_cost_count);
    const int need_sub = pp.pitch_alt_cost_subtype.empty() ? 0 : std::max(0, pp.pitch_alt_cost_subtype_count);
    std::vector<std::vector<int>> out;
    std::vector<int> cur;
    // Row i onward, `subs` subtype cards chosen so far: take k = most .. 0 copies of row i (its first k numbers).
    std::function<void(std::size_t, int)> rec = [&](std::size_t i, int subs)
    {
        if (static_cast<int>(cur.size()) == need)
        {
            if (subs >= need_sub) { out.push_back(cur); }
            return;
        }
        if (i >= rows.size()) { return; }
        const NameRow& r = rows[i];
        const int most = std::min(static_cast<int>(r.nums.size()), need - static_cast<int>(cur.size()));
        for (int k = most; k >= 0; --k)
        {
            for (int j = 0; j < k; ++j) { cur.push_back(r.nums[static_cast<std::size_t>(j)]); }
            rec(i + 1, subs + (r.sub ? k : 0));
            for (int j = 0; j < k; ++j) { cur.pop_back(); }
        }
    };
    rec(0, 0);
    return out;
}

// A pitch set's label part ("Island, The One Ring").
std::string PitchSetLabel(const std::vector<Card>& hand, const std::vector<int>& set)
{
    std::string s;
    for (int n : set)
    {
        std::string nm = "?";
        for (const Card& c : hand) { if (c.m_number == n) { nm = c.m_name.str(); break; } }
        s += (s.empty() ? "" : ", ") + nm;
    }
    return s;
}

// Card `number` of our hand (player 0) DISCARDED as a cost, through the shared discard path (DiscardCardFromHand: to
// the graveyard, its watchers; no madness host is reachable from a duel cost, so a madness card is declined -- the
// unhosted counter -- and stays in the graveyard). Counted as a discard this turn (the callers' convention: Hollow One).
bool DiscardFromHand(GameState& g, int number, const std::string& cause)
{
    Player& me = g.players[0];
    for (int i = 0; i < static_cast<int>(me.hand.size()); ++i)
    {
        if (me.hand[static_cast<std::size_t>(i)].m_number != number) { continue; }
        (void)DiscardCardFromHand(g, 0, i, nullptr, cause);
        ++me.cards_cycled_or_discarded_this_turn;
        return true;
    }
    return false;
}

// The responder's counters to X's spell at the after-cast window.
void CounterOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, const std::vector<int>& gone,
                    std::vector<Option>& out)
{
    if (c.window != Window::AfterCast || c.site == nullptr || c.site->spell == nullptr) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const StackEntry& e = *c.site->spell;
    SpellFacts f = FactsOf(X, 0, Def(e.source), e.chosen_x.value_or(0));   // X cast it: player 0 of X
    if (f.def == nullptr) { return; }
    const int x_gy = static_cast<int>(X.players[0].graveyard.size());
    f.ctrl_hand = static_cast<int>(X.players[0].hand.size());   // W1-10 Perplex: X's hand size is public
    // (a) Spells from hand. Priced at the CASTER's effective cost (WP-C1: our Sapphire Medallion discounts our
    // counters on X's turn; we are player 0 of `own`). A counter with a pitch alternative cost (Force of Will) is also
    // offered paid by the pitch -- a second option, never instead of the mana one.
    const int y_life = X.players[1].life;   // our life now (X's view carries this turn's damage)
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        const CtrKind k = HandCounterKind(d);
        if (k == CtrKind::None) { continue; }
        // C3 (P24): not a legal counter, but a legal TARGET it resolves against for its extras (X's spell can't be
        // countered): offered as a non-counter.
        const bool c3 = !CounterLegal(k, d, f, x_gy) && C3CounterOffered(k, d, f);
        if (!c3 && !CounterLegal(k, d, f, x_gy)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // copies: identical
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        // The card's "Draw a card" (Remand, Dismiss): on RESOLUTION, in our own state -- resolve_own, which the driver
        // skips when the active side counters this response (WP-C3). It never sat in `pay` (paid even when countered).
        const int draw = c3 ? d->params.draw : (k == CtrKind::Remand || k == CtrKind::Hard) ? d->params.draw : 0;
        const CardDefinition* dd = d;
        auto base = [&](const std::string& how)
        {
            Option o;
            o.label = h.m_name.str() + how + (k == CtrKind::Charm ? std::string(" (indestructible)") : std::string())
                    + " -> " + SpellLabel(f) + (c3 ? std::string(" (can't be countered: it resolves)") : std::string());
            o.spell_def = d;
            o.spell_number = hn;
            // W3-R45 / R5 (D2): the DRIVER moves the card -- hand -> Player::casting when it is cast (CastToStack), and on
            // to its zone when it leaves the stack (resolved: graveyard; countered by an answer: that answer's
            // destination, a Remand's to our hand). `pay` no longer takes it from the hand.
            o.card_number = hn;
            if (k != CtrKind::Charm && !c3) { o.counter = DestOf(k); }   // C3 (P24): Counter::None -- X's spell resolves
            if (k == CtrKind::Tax && !c3) { o.tax = d->params.counter_unless_pays; }
            if (k == CtrKind::DiscardHand && !c3) { o.unless_discard_hand = true; }   // W1-10 Perplex
            if (draw > 0) { o.resolve_own = [draw](GameState& g) { TrickDraw(g, 0, draw); }; }
            if (k == CtrKind::Charm)
            {
                // "Permanents you control gain indestructible until end of turn" (CR 702.12b): our projections in X.
                o.resolve = [](GameState& g)
                {
                    for (Permanent& p : g.battlefield) { if (p.controller_index == 1) { p.temp_indestructible = true; } }
                };
            }
            // P25 Arcane Denial's two delayed triggers, created on RESOLUTION (both closures are skipped when X's answer
            // counters this response, WP-C3; against an uncounterable spell they still run, C3): "you draw" is owed in
            // our own state (player 0), "its controller may draw up to two" in X's state (X cast it: X's player 0).
            // They resolve at each state's next upkeep (ResolvePendingUpkeepDraws). DEFERRED (W3-r45): the duel turn
            // boundary -- X's may-draw at OUR upkeep, decided by X in its own process -- and the forecast reading them.
            {
                const int dmust = d->params.delayed_draw_next_upkeep;
                const int dmay  = d->params.delayed_target_controller_may_draw_next_upkeep;
                if (dmust > 0 || dmay > 0)
                {
                    o.label += " (next upkeep: you draw " + std::to_string(dmust) + ", they may draw up to "
                             + std::to_string(dmay) + ")";
                }
                if (dmust > 0)
                {
                    auto prev = o.resolve_own;
                    o.resolve_own = [prev, dmust](GameState& g) { if (prev) { prev(g); } AddPendingUpkeepDraws(g.players[0], dmust, 0); };
                }
                if (dmay > 0)
                {
                    auto prev = o.resolve;
                    o.resolve = [prev, dmay](GameState& g) { if (prev) { prev(g); } AddPendingUpkeepDraws(g.players[0], 0, dmay); };
                }
            }
            return o;
        };
        const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);
        {
            // The exact payment (sweep 2, N1; onto W3-R45's driver-moved card): the body is simulated now, an unpayable
            // counter is not offered, and `pay` lands only when the whole payment succeeds (no trigger, no draw).
            const PayBody body = [cost, unusable, dd](GameState& g)
            {
                if (!PayMana(g, unusable, cost)) { return false; }   // the card: the driver's (card_number)
                FireOnCastTriggers(g, *dd, cost.ManaValue());
                return true;
            };
            GameState after;
            if (Simulate(own, body, after))   // unpayable: not a legal action
            {
                Option o = base("");
                o.pay = Committed(body);
                o.pay_active = TapProjections(TapsOf(own, after));
                out.push_back(std::move(o));
            }
        }
        // The PITCH (Force of Will: "pay 1 life and exile a blue card from your hand rather than pay this spell's mana
        // cost"; CR 118.9). On X's turn, so a "not your turn" pitch is legal here. Offered while the hand holds the
        // cards (never this one: it is on the stack, CR 601.2h) and the life leaves us above 0 (CR 119.4 allows paying
        // to exactly 0, which loses at once -- dominated by pass: a sound fold). WHICH card is exiled is the driver's
        // SEARCHED pitch (Option::pitch_color -> DuelRunner's PitchOp: SearchPitch, as Force of Vigor's, a human asked).
        // The life is paid in X's view of us (pay_active: player 1 of X) and crosses back through the channel's raw
        // life remainder -- paid exactly once (the owner-side `pay` does not touch life).
        const CardParams& pp = d->params;
        if (!pp.pitch_alt_cost_color.empty() && !pp.pitch_alt_cost_discard && y_life > pp.pitch_alt_cost_life
            && PitchPayable(own.players[0].hand, pp.pitch_alt_cost_color, pp.pitch_alt_cost_count, hn))
        {
            Option o = base(" (pitch" + (pp.pitch_alt_cost_life > 0 ? ", " + std::to_string(pp.pitch_alt_cost_life)
                                                                       + " life" : std::string()) + ")");
            o.pitch_color = pp.pitch_alt_cost_color;
            o.pitch_count = std::max(1, pp.pitch_alt_cost_count);
            o.pay = [dd](GameState& g) { FireOnCastTriggers(g, *dd, 0); };   // no mana spent; the card: the driver's
            const int life = pp.pitch_alt_cost_life;
            if (life > 0) { o.pay_active = [life](GameState& g) { g.players[1].life -= life; }; }
            out.push_back(std::move(o));
        }
        // W1-5: the DISCARD pitch (Foil: "discard an Island card and another card rather than pay this spell's mana
        // cost"). One option per legal card SET (PitchSets: distinct-name, unordered -- the identity fold only), so WHICH
        // cards is searched by this window exactly as which counter is; a human sees every set. The cards are discarded
        // in our own state as the cost (`pay`, paid even when the active side answers it: CR 601.2h), through the shared
        // discard path. No mana, so nothing taps in X's view; a life part (none on Foil) as Force of Will's.
        if (pp.pitch_alt_cost_discard && y_life > pp.pitch_alt_cost_life)
        {
            for (const std::vector<int>& set : PitchSets(own.players[0].hand, pp, hn))
            {
                Option o = base(" (discard " + PitchSetLabel(own.players[0].hand, set) + ")");
                const std::string cause = h.m_name.str();
                o.pay = [hn, dd, set, cause](GameState& g)
                {
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy)) { return; }
                    {
                        const QuietDiscardScope quiet;   // credited in X's state by pay_active (below)
                        for (int pn : set) { (void)DiscardFromHand(g, pn, cause); }
                    }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    FireOnCastTriggers(g, *dd, 0);   // no mana spent
                };
                // THE OPPONENT-DISCARD WATCHERS (Tourach, Dread Cantor): the discards are paid in OUR state after X's
                // turn (ApplyResponses), where X's board is a projection re-projected before our next turn, so a counter
                // put there would be lost; they are credited in X's state now, where X's real watcher lives (we are
                // player 1 there), and the `pay` discards run quiet.
                const int life = pp.pitch_alt_cost_life;
                const int k = static_cast<int>(set.size());
                o.pay_active = [life, k](GameState& g)
                {
                    if (life > 0) { g.players[1].life -= life; }
                    FireOpponentDiscardWatchers(g, /*discarder=*/1, k);
                };
                out.push_back(std::move(o));
            }
        }
    }
    if (f.uncounterable) { return; }
    // (b) Vodalian Hexcatcher: "Sacrifice a Merfolk: Counter target noncreature spell unless its controller pays {1}."
    if (!f.creature)
    {
        bool hex_out = false;
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index == 0 && IsHexcatcher(p.card)
                && std::find(gone.begin(), gone.end(), p.card.m_number) == gone.end()
                && !RespActBlocked(c, p))   // P16
            { hex_out = true; break; }
        }
        if (hex_out)
        {
            for (int s : SacCandidates(own, unusable, gone, [](const Card& cd) { return IsMerfolk(cd); }))
            {
                Option o;
                o.label = "Vodalian Hexcatcher (sacrificing " + NameOf(X, kProjBase + s) + ") -> " + SpellLabel(f);
                o.counter = Option::Counter::Graveyard;
                o.tax = 1;
                o.pay = [s](GameState& g) { SacrificeOwn(g, s); };
                o.pay_active = SacProjection(own, s);
                out.push_back(std::move(o));
            }
        }
        else
        {
            // Flash: cast one from hand ({1}{U}), then sacrifice a Merfolk (it, or another).
            for (const Card& h : own.players[0].hand)
            {
                if (!IsHexcatcher(h)) { continue; }
                if (RespHandActBlocked(c, h)) { break; }   // P16: a Needle on the name stops the new one's ability too
                const CardDefinition* d = Def(h);
                if (d == nullptr || !CanPayLive(own, unusable, EffectiveSpellCostFor(*d, own, 0), /*for_creature=*/true)) { break; }
                const int hn = h.m_number;
                const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
                std::vector<int> sacs = SacCandidates(own, unusable, gone, [](const Card& cd) { return IsMerfolk(cd); });
                sacs.insert(sacs.begin(), hn);   // the new Hexcatcher itself
                for (int s : sacs)
                {
                    Option o;
                    o.label = "Vodalian Hexcatcher (flash; sacrificing "
                            + (s == hn ? std::string("itself") : NameOf(X, kProjBase + s)) + ") -> " + SpellLabel(f);
                    o.cast_def = d;   // P11: casting the Hexcatcher is a spell (DropLockedCasts)
                    o.counter = Option::Counter::Graveyard;
                    o.tax = 1;
                    const CardDefinition* dd = d;
                    const PayBody body = [hn, s, cost, unusable, dd](GameState& g)
                    {
                        if (!PayMana(g, unusable, cost, /*for_creature=*/true)) { return false; }
                        PutFromHand(g, hn, false);   // cast and resolved (flash; one level: never answered)
                        FireOnCastTriggers(g, *dd, cost.ManaValue());
                        SacrificeOwn(g, s);
                        return true;
                    };
                    GameState after;
                    if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
                    o.pay = Committed(body);
                    std::function<void(GameState&)> taps = TapProjections(TapsOf(own, after));
                    std::function<void(GameState&)> put = PutResolve(own, after, hn, false);
                    const bool old_sac = s != hn;
                    o.pay_active = [taps, put, old_sac, s](GameState& g)
                    {
                        taps(g);
                        if (old_sac)
                        {
                            const int i = BfIndex(g, kProjBase + s);
                            if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 1)
                            {
                                SacrificePermanentAt(g, 1, i);
                                SweepOrphanedAuras(g);
                            }
                        }
                        put(g);
                    };
                    out.push_back(std::move(o));
                }
                break;   // copies: identical
            }
            // Q9 (d) (USER 2026-12-22: "Vodalian Hexcatcher could be vialed in response to an opponent noncreature spell
            // so you can catch them off guard"): the same counter with the Hexcatcher put by an untapped Aether Vial
            // whose charge equals its mana value -- no mana spent, so it is a different option from the flash route
            // (offered beside it). Same sacrifice folds as the flash route; two Vials at one level are one option.
            std::vector<int> levels;
            for (const Permanent& v : own.battlefield)
            {
                if (v.controller_index != 0 || v.tapped || !IsVial(v, Def(v.card))) { continue; }
                if (std::find(unusable.begin(), unusable.end(), v.card.m_number) != unusable.end()) { continue; }
                if (std::find(levels.begin(), levels.end(), v.charge_counters) != levels.end()) { continue; }
                if (RespActBlocked(c, v)) { continue; }   // P16: the Vial's ability
                for (const Card& h : own.players[0].hand)
                {
                    if (!IsHexcatcher(h)) { continue; }
                    if (RespHandActBlocked(c, h)) { break; }   // P16: the Hexcatcher's ability
                    const CardDefinition* d = Def(h);
                    if (d == nullptr || d->card.m_mana_cost.ManaValue() != v.charge_counters) { break; }
                    levels.push_back(v.charge_counters);
                    const int hn = h.m_number, vial = v.card.m_number;
                    std::vector<int> sacs = SacCandidates(own, unusable, gone, [](const Card& cd) { return IsMerfolk(cd); });
                    sacs.insert(sacs.begin(), hn);   // the new Hexcatcher itself
                    for (int s : sacs)
                    {
                        Option o;
                        o.label = "Aether Vial -> Vodalian Hexcatcher (sacrificing "
                                + (s == hn ? std::string("itself") : NameOf(X, kProjBase + s)) + ") -> " + SpellLabel(f);
                        o.counter = Option::Counter::Graveyard;
                        o.tax = 1;
                        o.pay = [vial, hn, s](GameState& g)
                        {
                            const int vi = BfIndex(g, vial);
                            if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                            g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                            PutFromHand(g, hn, false);   // a put, not a cast: no cast trigger
                            SacrificeOwn(g, s);
                        };
                        GameState after = own;
                        o.pay(after);
                        std::function<void(GameState&)> taps = TapProjections(TapsOf(own, after));
                        std::function<void(GameState&)> put = PutResolve(own, after, hn, false);
                        const bool old_sac = s != hn;
                        o.pay_active = [taps, put, old_sac, s](GameState& g)
                        {
                            taps(g);
                            if (old_sac)
                            {
                                const int i = BfIndex(g, kProjBase + s);
                                if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 1)
                                {
                                    SacrificePermanentAt(g, 1, i);
                                    SweepOrphanedAuras(g);
                                }
                            }
                            put(g);
                        };
                        out.push_back(std::move(o));
                    }
                    break;   // copies: identical
                }
            }
        }
    }
    // (c) Mausoleum Wanderer: "Sacrifice this creature: Counter target instant or sorcery spell unless its controller
    // pays {X}, where X is this creature's power." The power is its projection's in X's state (its pumps this turn).
    if (f.instant_or_sorcery)
    {
        std::vector<int> taxes;
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || !IsWanderer(p.card)
                || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()
                || RespActBlocked(c, p))   // P16
            { continue; }
            const int i = BfIndex(X, kProjBase + p.card.m_number);
            if (i < 0) { continue; }
            const int tax = X.battlefield[static_cast<std::size_t>(i)].EffectivePower();
            if (tax <= 0 || std::find(taxes.begin(), taxes.end(), tax) != taxes.end()) { continue; }   // same power: identical
            taxes.push_back(tax);
            const int s = p.card.m_number;
            Option o;
            o.label = "Mausoleum Wanderer (power " + std::to_string(tax) + ") -> " + SpellLabel(f);
            o.counter = Option::Counter::Graveyard;
            o.tax = tax;
            o.pay = [s](GameState& g) { SacrificeOwn(g, s); };
            o.pay_active = SacProjection(own, s);
            out.push_back(std::move(o));
        }
    }
}

// Ranger-Captain of Eos: "Sacrifice this creature: Your opponents can't cast noncreature spells this turn."
void RangerOptions(const duelresp::MenuCtx& c, const std::vector<int>& gone, std::vector<Option>& out)
{
    if (c.window != Window::DrawStep && c.window != Window::BeginCombat && c.window != Window::AfterCast) { return; }
    const GameState& X = *c.active;
    if (X.noncreature_cast_lock) { return; }
    for (const Permanent& p : c.owner->battlefield)
    {
        if (p.controller_index != 0 || !IsRangerCaptain(p.card)
            || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()
            || RespActBlocked(c, p))   // P16
        { continue; }
        const int s = p.card.m_number;
        Option o;
        o.label = "Ranger-Captain of Eos (sacrificed: no noncreature spells this turn)";
        o.pay = [s](GameState& g) { SacrificeOwn(g, s); };
        o.pay_active = SacProjection(*c.owner, s);
        o.resolve = [](GameState& g) { g.noncreature_cast_lock = true; };
        out.push_back(std::move(o));
        break;   // two Captains: identical
    }
}

// P11 ORIM'S CHANT on the ACTIVE side's turn (CardParams::target_player_cant_cast_spells_this_turn; core/CastLock.h):
// "Target player can't cast spells this turn. If this spell was kicked, creatures can't attack this turn." The target is
// the active side (player 0 of X's state): ApplyCastLock sets its cast-lock bit, and the kicked face every no-attack bit,
// so X's own engine (the forecast, the real turn) offers no cast -- paid or free -- and declares no attacker. Lands,
// abilities and the Vial put stay X's. THE MENU (a menu may restrict, never pick; pass is the driver's and wins ties):
//   * DrawStep (the earliest window on X's turn: no upkeep window exists, and X holds priority first in its upkeep
//     anyway), BeginCombat, AfterCast (in response to X's spell: that spell resolves, the rest of X's turn is locked):
//     unkicked ({W}) and kicked ({W}{W}, the "(Kicked)" face);
//   * AfterAttackers / AfterBlockers: unkicked only -- the attackers are declared, so the kicked rider does nothing
//     there (a dominated duplicate: same effect, more mana); likewise an AfterCast in X's post-combat main;
//   * nothing when X is already locked, except the kicked face while the rider is still live (the unkicked one would
//     change nothing). Targeting OURSELVES on X's turn is not offered: it locks only our own later responses (dominated).
// spell_def is the cast face, so the active side may counter it (one level). Two copies in hand: identical (one each).
// DEFERRED (W3): an instant-speed RESPONSE of X's to the Chant (its last chance to cast) -- the one-level answer model
// lets X counter it, not cast something else first; the own-upkeep window; Isochron Scepter delivery (P13).
void ChantOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    const bool early = c.window == Window::DrawStep || c.window == Window::BeginCombat || c.window == Window::AfterCast;
    const bool late = c.window == Window::AfterAttackers || c.window == Window::AfterBlockers;
    if (!early && !late) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool pre_combat = c.window == Window::DrawStep || c.window == Window::BeginCombat
                         || (c.window == Window::AfterCast && (X.phase == Phase::Beginning || X.phase == Phase::PreCombatMain));
    const bool rider_live = pre_combat && !CantAttackThisTurn(X, 0);
    const bool x_locked = AllSpellsCastLocked(X, 0);
    if (x_locked && !rider_live) { return; }
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr || !d->params.target_player_cant_cast_spells_this_turn || !d->params.kicked_base_name.empty())
        { continue; }
        const int hn = h.m_number;
        const CardDefinition* kd = d->params.kicker_cost.has_value()
            ? CardDatabase::Instance().Lookup(d->card.m_name.str() + " (Kicked)") : nullptr;
        for (int kicked = 0; kicked < 2; ++kicked)
        {
            const CardDefinition* cd = kicked ? kd : d;
            if (cd == nullptr) { continue; }
            if (kicked ? !rider_live : x_locked) { continue; }   // see THE MENU above
            const bool rider = kicked != 0 && cd->params.kicked_creatures_cant_attack_this_turn;
            const ManaCost cost = cd->card.m_mana_cost;
            if (!CanPayLive(own, unusable, cost)) { continue; }
            Option o;
            o.label = h.m_name.str() + (kicked ? " (kicked) -> no spells, no attacks this turn" : " -> no spells this turn");
            o.spell_def = cd;   // a spell: the active side's counterspells may answer it
            o.spell_number = hn;
            o.pay = [hn, cost, unusable, cd](GameState& g)
            {
                std::vector<Card> gy;   // the PRINTED card (the hand card), never the kicked face (CR 608.2m)
                if (!TakeFromHand(g, hn, gy)) { return; }
                (void)PayMana(g, unusable, cost);
                for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                FireOnCastTriggers(g, *cd, cost.ManaValue());
            };
            GameState after = own;
            o.pay(after);
            o.pay_active = TapProjections(TapsOf(own, after));
            o.resolve = [rider](GameState& g) { ApplyCastLock(g, 0, rider, false); };
            out.push_back(std::move(o));
        }
        break;   // two copies: identical
    }
}

// P10 ORISS, SAMITE GUARDIAN'S GRANDEUR on the ACTIVE side's turn (CardParams::grandeur_cant_cast_and_attack; the
// resolver is core/CastLock.h ApplyCastLock, the cost SpellEffects.h PayGrandeurCost): "Discard another card named Oriss,
// Samite Guardian: Target player can't cast spells this turn, and creatures that player controls can't attack this
// turn." THE DECK'S LOCK: with Oriss on our battlefield and another copy in hand, lock X on its own turn. The target is
// the active side (player 0 of X's state): ApplyCastLock sets X's cast-lock bit and X's own no-attack bit, so X's engine
// (the forecast, the real turn) casts nothing -- paid or free -- and declares no attacker; X's lands, abilities and Vial
// put stay. THE MENU (a menu may restrict, never pick; pass is the driver's and wins ties) -- ChantOptions' windows:
//   * DrawStep (the earliest window on X's turn; no upkeep window exists), BeginCombat, and AfterCast before combat:
//     both halves live;
//   * AfterAttackers / AfterBlockers, and AfterCast after combat: the attackers are declared, so only the cast lock
//     still does anything -- the SAME option (the no-attack half is inert), offered while X is not yet locked;
//   * nothing when X is already locked and the no-attack half is spent or already set.
// It is an ABILITY (spell_def unset), so no counterspell answers it, and it stays usable while WE are cast-locked. The
// cost touches only our own hand (pay_active empty). Targeting OURSELVES on X's turn is not offered: it locks only our
// own later responses (dominated). Two copies in hand: identical (one option -- the copy discarded is an identity fold).
// DEFERRED (W3): an instant-speed RESPONSE of X's to the grandeur (its last chance to cast; the one-level answer model),
// the own-upkeep window, and Linessa's / Korlash's grandeur on the opponent's turn (Linessa's needs X's own searched
// choice of what to return: the opponent-choice hook).
void GrandeurLockOptions(const duelresp::MenuCtx& c, const std::vector<int>& gone, std::vector<Option>& out)
{
    const bool early = c.window == Window::DrawStep || c.window == Window::BeginCombat || c.window == Window::AfterCast;
    const bool late = c.window == Window::AfterAttackers || c.window == Window::AfterBlockers;
    if (!early && !late) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool pre_combat = c.window == Window::DrawStep || c.window == Window::BeginCombat
                         || (c.window == Window::AfterCast && (X.phase == Phase::Beginning || X.phase == Phase::PreCombatMain));
    const bool no_attack_live = pre_combat && !CantAttackThisTurn(X, 0);
    const bool x_locked = AllSpellsCastLocked(X, 0);
    if (x_locked && !no_attack_live) { return; }
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0 || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr || !d->params.grandeur_cant_cast_and_attack) { continue; }
        if (GrandeurHandCopies(own, 0, p.card.m_name) < 1) { continue; }
        const InternedName nm = p.card.m_name;
        Option o;
        o.label = p.card.m_name.str() + " (grandeur: discard another) -> no spells, no attacks this turn";
        // The discard is paid in OUR state after X's turn: quiet there, credited to X's opponent-discard watchers
        // (Tourach, Dread Cantor) in X's state now (see the Foil option's note).
        o.pay = [nm](GameState& g) { const QuietDiscardScope quiet; (void)PayGrandeurCost(g, 0, nm, nm.str()); };
        o.pay_active = [](GameState& g) { FireOpponentDiscardWatchers(g, /*discarder=*/1, 1); };
        o.resolve = [](GameState& g) { ApplyCastLock(g, 0, /*all_no_attack=*/false, /*target_no_attack=*/true); };
        out.push_back(std::move(o));
        break;   // legendary: one source
    }
}

// The ACTIVE side's answers to the responder's SPELL (X = player 0 of `act`, the responder's projections controller 1).
void AnswerOptions(const duelresp::CounterCtx& c, std::vector<Option>& out)
{
    RegenAnswerOptions(c, out);   // P9 / E16: a spell's or an ability's action alike (section 4b)
    if (c.active == nullptr || c.answering == nullptr || c.answering->spell_def == nullptr) { return; }
    const GameState& act = *c.active;
    // E25 (W1-5): the answered spell's own X (Option::spell_x), not 0 -- its stack mana value includes X (CR 202.3e).
    const SpellFacts f = AnsweredFacts(c, c.answering->spell_x);
    const int y_gy = c.responder != nullptr ? static_cast<int>(c.responder->players[0].graveyard.size()) : -1;
    const int y_card = c.answering->spell_number;
    auto can_pay = [&c](int n) { return c.payer_can_pay && c.payer_can_pay(n); };
    const std::vector<int> none;
    // To the responder's hand (Remand, Sink): the card it put into its graveyard on casting comes back (its state).
    auto back_to_hand = [y_card](GameState& own)
    {
        Player& me = own.players[0];
        for (std::size_t i = 0; i < me.graveyard.size(); ++i)
        {
            if (me.graveyard[i].m_number != y_card) { continue; }
            me.hand.push_back(me.graveyard[i]);
            me.graveyard.erase(me.graveyard.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
    };
    // Memory Lapse's answer: the responder's spell onto the top of ITS library (its state; known to both players).
    auto back_to_top = [y_card](GameState& own)
    {
        Player& me = own.players[0];
        for (std::size_t i = 0; i < me.graveyard.size(); ++i)
        {
            if (me.graveyard[i].m_number != y_card) { continue; }
            Card top = me.graveyard[i];
            me.graveyard.erase(me.graveyard.begin() + static_cast<std::ptrdiff_t>(i));
            if (duelhook::t_track_public) { top.m_public_known = true; }
            me.library.insert(me.library.begin(), std::move(top));
            return;
        }
    };
    std::vector<std::string> names;
    for (const Card& h : act.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        const CtrKind k = HandCounterKind(d);
        if (k == CtrKind::None) { continue; }
        // W1-10 Perplex: not the active side's answer (deferred, W3 -- the responder's "discard my hand" reply would be
        // an unsearched fold one level down). f.ctrl_hand is unset here anyway, so CounterLegal refuses it too.
        if (k == CtrKind::DiscardHand) { continue; }
        // C3 (P24): the responder's spell can't be countered; a counter with extras still resolves against it.
        const bool c3 = !CounterLegal(k, d, f, y_gy) && C3CounterOffered(k, d, f);
        if (!c3 && !CounterLegal(k, d, f, y_gy)) { continue; }
        // A hand TAX counter (Miscalculation) only when the responder cannot pay (THE PRUNES, as the battlefield tax
        // counters below: one level, so the responder's pay is not searched here; with the mana it would pay).
        if (!c3 && k == CtrKind::Tax && can_pay(d->params.counter_unless_pays)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const int hn = h.m_number;
        const int draw = c3 ? d->params.draw
                            : (k == CtrKind::Remand || k == CtrKind::Hard) ? d->params.draw : 0;   // Remand, Dismiss
        const CardDefinition* dd = d;
        auto base = [&](const std::string& how)
        {
            Option o;
            o.label = h.m_name.str() + how + (k == CtrKind::Charm ? std::string(" (indestructible)") : std::string())
                    + " -> " + SpellLabel(f) + (c3 ? std::string(" (can't be countered: it resolves)") : std::string());
            o.cast_def = d;               // P11: a spell answer (DropLockedCasts: none while the active side is cast-locked)
            o.counters_answered = !c3;    // a Charm against a destroy-only spell: it destroys nothing (it then fizzles
                                          // on its targets or hits nothing; the same as countered for the window).
                                          // C3 (P24): the responder's spell is NOT countered -- its resolve still runs.
            // W3-R45 / R5 (D2): the card moves through our Player::casting (the driver's CastToStack / LeaveCasting),
            // it is a SPELL the responder may counter in turn (spell_def / spell_number), and what it counters goes
            // where its kind sends it (`counter`: a Remand's target to its owner's hand, a Memory Lapse's to the top).
            o.card_number = hn;
            o.spell_def = d;
            o.spell_number = hn;
            if (k != CtrKind::Charm && !c3) { o.counter = DestOf(k); }   // C3: Counter::None
            if (k == CtrKind::Charm)
            {
                o.resolve = [](GameState& g)
                {
                    for (Permanent& p : g.battlefield) { if (p.controller_index == 0) { p.temp_indestructible = true; } }
                };
            }
            else if (draw > 0) { o.resolve = [draw](GameState& g) { TrickDraw(g, 0, draw); }; }
            // The LEGACY fallback: a responder's object with no card here (card_number 0: the Force of Vigor of the
            // counter step, whose card its own cost op moved to the graveyard) is moved by this closure, in the
            // responder's state ON RESOLUTION (resolve_own: never when this answer is countered). A card-numbered one
            // is the driver's move (its casting zone -> `counter`'s zone).
            if (c.answering->card_number == 0 && !c3)   // C3 (P24): nothing is countered, nothing moves
            {
                if (k == CtrKind::Remand || k == CtrKind::Sink) { o.resolve_own = back_to_hand; }
                if (k == CtrKind::LibraryTop) { o.resolve_own = back_to_top; }
            }
            // P25 Arcane Denial as OUR answer on our own turn (an answer always resolves; C3 included): "you draw" is
            // owed in our (the active) state, "its controller may draw up to two" in the responder's own state
            // (integration x W3-R45: `resolve_own`, the answer's Y-side RESOLUTION -- an answer is a counterable spell now, so
            // a countered Denial grants neither draw; P25 wrote `pay`, the pre-R45 legacy home). The next turn is the RESPONDER's, so both belong to its upkeep: until the
            // duel turn boundary lands (DEFERRED, W3-r45) ours is resolved at our own next upkeep, a turn late.
            {
                const int dmust = d->params.delayed_draw_next_upkeep;
                const int dmay  = d->params.delayed_target_controller_may_draw_next_upkeep;
                if (dmust > 0 || dmay > 0)
                {
                    o.label += " (next upkeep: you draw " + std::to_string(dmust) + ", they may draw up to "
                             + std::to_string(dmay) + ")";
                }
                if (dmust > 0)
                {
                    auto prev = o.resolve;
                    o.resolve = [prev, dmust](GameState& g) { if (prev) { prev(g); } AddPendingUpkeepDraws(g.players[0], dmust, 0); };
                }
                if (dmay > 0)
                {
                    auto prev = o.resolve_own;
                    o.resolve_own = [prev, dmay](GameState& g) { if (prev) { prev(g); } AddPendingUpkeepDraws(g.players[0], 0, dmay); };
                }
            }
            return o;
        };
        // WP-C1: our own reducers price it (we are player 0 of `act`, the active player).
        const ManaCost cost = EffectiveSpellCostFor(*d, act, 0);
        {
            // The exact payment (sweep 2, N1), simulated on the active side's state as it answers (the flat pool's
            // colour optimism offered an answer the payer then could not pay).
            const PayBody body = [cost, none, dd](GameState& g)
            {
                if (!PayMana(g, none, cost)) { return false; }   // the card: the driver's (card_number)
                FireOnCastTriggers(g, *dd, cost.ManaValue());
                return true;
            };
            GameState after;
            if (Simulate(act, body, after))
            {
                Option o = base("");
                o.pay_active = Committed(body);
                out.push_back(std::move(o));
            }
        }
        // The PITCH on our own turn (Force of Will; a "not your turn" pitch is not legal here). WHICH card is exiled is
        // searched as this answer menu is: one option per distinct pitchable name (the answer search scores each).
        // Life: ours, in our own state, paid exactly once; never to 0 (dominated by pass, as in CounterOptions).
        const CardParams& pp = d->params;
        if (!pp.pitch_alt_cost_color.empty() && !pp.pitch_alt_cost_discard && !pp.pitch_alt_cost_not_your_turn
            && pp.pitch_alt_cost_count <= 1
            && act.players[0].life > pp.pitch_alt_cost_life)
        {
            for (int pn : PitchableHand(act.players[0].hand, pp.pitch_alt_cost_color, hn))
            {
                std::string pname = "?";
                for (const Card& hc : act.players[0].hand) { if (hc.m_number == pn) { pname = hc.m_name.str(); break; } }
                Option o = base(" (pitch " + pname + (pp.pitch_alt_cost_life > 0
                                    ? ", " + std::to_string(pp.pitch_alt_cost_life) + " life" : std::string()) + ")");
                const int life = pp.pitch_alt_cost_life;
                o.pay_active = [pn, life, dd](GameState& g)
                {
                    std::vector<Card> ex;   // the card itself: the driver's (card_number), cast before this cost
                    if (!TakeFromHand(g, pn, ex)) { return; }
                    for (Card& c2 : ex) { g.exile.push_back(std::move(c2)); }
                    g.players[0].life -= life;   // life LOSS (CR 119.4), not damage
                    FireOnCastTriggers(g, *dd, 0);
                };
                out.push_back(std::move(o));
            }
        }
        // W1-5: the DISCARD pitch on our own turn (Foil has no "not your turn" clause): one answer option per legal card
        // set (PitchSets), searched by the answer search as the Force of Will pitch names are. Discarded in our own state
        // through the shared discard path; a life part (none on Foil) paid once, never to 0.
        if (pp.pitch_alt_cost_discard && !pp.pitch_alt_cost_not_your_turn
            && act.players[0].life > pp.pitch_alt_cost_life)
        {
            for (const std::vector<int>& set : PitchSets(act.players[0].hand, pp, hn))
            {
                Option o = base(" (discard " + PitchSetLabel(act.players[0].hand, set) + ")");
                const int life = pp.pitch_alt_cost_life;
                const std::string cause = h.m_name.str();
                o.pay_active = [hn, set, life, dd, cause](GameState& g)
                {
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy)) { return; }
                    for (int pn : set) { (void)DiscardFromHand(g, pn, cause); }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    g.players[0].life -= life;   // life LOSS (CR 119.4), not damage
                    FireOnCastTriggers(g, *dd, 0);
                };
                out.push_back(std::move(o));
            }
        }
    }
    if (f.uncounterable) { return; }
    // Tax counters from our battlefield, only when the responder cannot pay (THE PRUNES).
    auto in = [](const std::vector<int>& v, int n) { return std::find(v.begin(), v.end(), n) != v.end(); };
    if (!f.creature && !can_pay(1))
    {
        bool hex_out = false;
        for (const Permanent& p : act.battlefield) { if (p.controller_index == 0 && IsHexcatcher(p.card)) { hex_out = true; break; } }
        if (hex_out)
        {
            std::vector<std::string> seen;
            std::vector<int> sacs;
            for (int pass = 0; pass < 2; ++pass)
            {
                for (const Permanent& p : act.battlefield)
                {
                    if (p.controller_index != 0 || !IsMerfolk(p.card) || (pass == 0) != p.tapped) { continue; }
                    if (in(sacs, p.card.m_number)) { continue; }
                    const std::string key = SacFoldKey(p, c.answering->target_numbers);
                    if (std::find(seen.begin(), seen.end(), key) != seen.end()) { continue; }
                    seen.push_back(key);
                    sacs.push_back(p.card.m_number);
                }
            }
            for (int s : sacs)
            {
                Option o;
                o.label = "Vodalian Hexcatcher (sacrificing " + NameOf(act, s) + ") -> " + SpellLabel(f);
                o.counters_answered = true;
                o.pay_active = [s](GameState& g)
                {
                    const int i = BfIndex(g, s);
                    if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 0) { SacrificePermanentAt(g, 0, i); }
                };
                out.push_back(std::move(o));
            }
        }
        else
        {
            // Q9 (d), the active side's twin of CounterOptions' Vial route: an untapped Aether Vial at the Hexcatcher's
            // mana value puts it (no mana), then a Merfolk is sacrificed -- the new Hexcatcher itself or one per
            // distinct name of the others, a tapped one first (the folds above). Two Vials at one level: one option.
            std::vector<int> levels;
            for (const Permanent& v : act.battlefield)
            {
                if (v.controller_index != 0 || v.tapped || !IsVial(v, Def(v.card))) { continue; }
                if (in(levels, v.charge_counters)) { continue; }
                for (const Card& h : act.players[0].hand)
                {
                    if (!IsHexcatcher(h)) { continue; }
                    const CardDefinition* d = Def(h);
                    if (d == nullptr || d->card.m_mana_cost.ManaValue() != v.charge_counters) { break; }
                    levels.push_back(v.charge_counters);
                    const int hn = h.m_number, vial = v.card.m_number;
                    std::vector<std::string> seen;
                    std::vector<int> sacs{ hn };
                    for (int pass = 0; pass < 2; ++pass)
                    {
                        for (const Permanent& p : act.battlefield)
                        {
                            if (p.controller_index != 0 || !IsMerfolk(p.card) || (pass == 0) != p.tapped) { continue; }
                            if (in(sacs, p.card.m_number)) { continue; }
                            const std::string key = SacFoldKey(p, c.answering->target_numbers);
                            if (std::find(seen.begin(), seen.end(), key) != seen.end()) { continue; }
                            seen.push_back(key);
                            sacs.push_back(p.card.m_number);
                        }
                    }
                    for (int s : sacs)
                    {
                        Option o;
                        o.label = "Aether Vial -> Vodalian Hexcatcher (sacrificing "
                                + (s == hn ? std::string("itself") : NameOf(act, s)) + ") -> " + SpellLabel(f);
                        o.counters_answered = true;
                        o.pay_active = [vial, hn, s](GameState& g)
                        {
                            const int vi = BfIndex(g, vial);
                            if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                            g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                            PutFromHand(g, hn, false);
                            const int i = BfIndex(g, s);
                            if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 0)
                            { SacrificePermanentAt(g, 0, i); }
                        };
                        out.push_back(std::move(o));
                    }
                    break;   // copies: identical
                }
            }
        }
    }
    if (f.instant_or_sorcery)
    {
        std::vector<int> taxes;
        for (const Permanent& p : act.battlefield)
        {
            if (p.controller_index != 0 || !IsWanderer(p.card)) { continue; }
            const int tax = p.EffectivePower();
            if (tax <= 0 || can_pay(tax) || in(taxes, tax)) { continue; }
            taxes.push_back(tax);
            const int s = p.card.m_number;
            Option o;
            o.label = "Mausoleum Wanderer (power " + std::to_string(tax) + ") -> " + SpellLabel(f);
            o.counters_answered = true;
            o.pay_active = [s](GameState& g)
            {
                const int i = BfIndex(g, s);
                if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 0) { SacrificePermanentAt(g, 0, i); }
            };
            out.push_back(std::move(o));
        }
    }
}

// ---- 6. INSTANT-SPEED ACTIONS OF OUR OWN (WP-C2; docs/design/duel-review-set1-plan.md, the review-set-1 audits) -------
// What the non-active side does at instant speed that is not an answer to a spell: cycling, instant draws and tutors,
// a Horizon land's draw, Sink into Stupor's permanent mode, a flash creature, and an Aether Vial put in response to a
// spell that would remove the Vial. Each is a SEARCHED option beside pass (the driver always offers pass, which wins
// every tie). Card-driven: read from cards.json params (and the Flash keyword), so every deck holding such a card gains
// it.
// THE WINDOWS (which windows an action is offered in; not a prune of a legal option in an offered window):
//   * cycling, instant draws / tutors, a Horizon land's draw: the END STEP (draw-go: the mana untaps with us, and the
//     card is ours one turn earlier than a main-phase cast) -- and cycling also AFTER A CAST of a spell that would
//     destroy, exile or bounce our cycling-draw replacer (Unpredictable Cyclone: the walk resolves before the spell
//     does, CR 608.1);
//   * Sink into Stupor's permanent mode: after attackers (an attacking creature) and at the end step;
//   * a flash creature (Vodalian Hexcatcher; any creature card with Flash): after attackers when X attacked (a flash
//     blocker) and at the end step (it untaps with us); its counter use stays in section 5;
//   * Aether Vial: after a cast whose spell targets the Vial or destroys permanents of ours (section 1 otherwise).
// THE PRUNES (provider restrictions, each stated):
//   * two copies of a card in hand are one option (an identity fold);
//   * a cycler with a life cost only while life > that cost (CyclingLifePayable: paying to 0 loses before the draw);
//   * Sink into Stupor's permanent mode after attackers only at an ATTACKING creature (a non-attacker can wait for the
//     end step: the same dominance section 2 uses for burn); identical targets folded (LegendCopiesInterchangeable);
//   * Cyclone's free cast of the walk's hit is not TAKEN when the hit's cast or enter trigger acts on the OTHER side
//     (Ulamog's cast triggers, a Skyclave Apparition) or carries its own resolution choice (a put-back, a tutor, a
//     look): our own state cannot reach the other side's permanents, and the nested choice would be unsearched. The
//     hit is then declined to the bottom (a stated gap, OpponentResponses.h NOT OFFERED YET).
// THE CHOICES AT RESOLUTION (Brainstorm's put-back, Long-Term Plans' card, Curator's scry, Cyclone's take / decline)
// are made by duelresp::OwnerChoose (DuelResponse.h): searched by the driver when the action really resolves, the
// provider's default (candidate 0) in the menu's dry run and in the window scorer's leaf. An option whose resolution
// holds such a choice leaves `resolve` EMPTY: what it changes on our battlefield (a free-cast Emrakul) reaches the other
// side through the channel when the turn ends, so the active state never depends on the choice. At the end step
// nothing of X's turn is left but cleanup, so nothing is lost; after a cast (cycling in response to removal) X does not
// see the free-cast permanent for the rest of its turn (a stated approximation).

// Resolve our own stack in our state (the spell cast at instant speed, its cast triggers, a free cast): the engine's
// resolver, top first, then the creature state-based actions.
void ResolveOwnStack(GameState& g)
{
    for (int guard = 0; !g.stack.empty() && guard < 64; ++guard)
    {
        StackEntry e = g.stack.back();
        g.stack.pop_back();
        const CardDefinition* d = Def(e.source);
        if (d == nullptr) { continue; }
        (void)EffectHandler::Resolve(g, e, *d);
    }
    (void)SbaKillDeadCreatures(g, "duel response (own state)");
}

// A free cast of the walk's hit that our own state cannot carry faithfully (THE PRUNES above).
bool FreeCastUnsupported(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return PutUnsupported(d) || p.cast_trigger_exile_target_permanents > 0 || p.cast_trigger_destroy_target_permanents > 0
        || p.put_back_from_hand > 0 || IsLibraryTutor(p) || p.cast_reorder > 0 || p.cast_scry > 0
        || p.targeting != Targeting::None || p.bounce_opponent_nonland_permanent || p.bounce_target_permanent
        || p.bounce_target_creatures > 0;
}

// W3-EOT light-up [W1-1]: a TYPECYCLER's effect in our state (OwnInstantWindow.inc; defined there).
void EotTypecycleResolveOwn(GameState& g, const CardDefinition& cyc);

// The cycling draw (or its replacement) in our state, after the cost and the discard: Curator's scry triggers (j
// searched: OwnerChoose), then Cyclone's walk and the free cast (take / decline searched), else the draw.
void CycleResolveOwn(GameState& g, const CardDefinition& cyc)
{
    const int nscry = DiscardScryTriggers(g, 0);
    if (nscry > 0)
    {
        int j = -1;
        if (DiscardScryTriggersAllOne(g, 0))
        {
            duelresp::OwnerChoice oc;
            oc.what = "scry before " + cyc.card.m_name.str() + "'s cycling draw";
            oc.n = nscry + 1;
            const CardDefinition* cp = &cyc;
            oc.apply = [nscry, cp](GameState& h, int i)
            {
                ResolveDiscardScryTriggers(h, 0, nscry, i);
                OnCardCycled(h, 0, cp->params.cycling_mill_opponent, cp->params.cycling_is_channel);
                // the variant's playout: the draw (a replacer's walk is its own choice below); a typecycler's search
                // instead (W3-EOT light-up [W1-1]: the provider's front, its own choice below).
                if (IsTypecycler(*cp)) { TypecyclingResolve(h, 0, *cp, std::string()); }
                else { TrickDraw(h, 0, 1); }
            };
            oc.describe = [](int i) { return "bottom the top " + std::to_string(i); };
            j = duelresp::OwnerChoose(g, oc);
        }
        ResolveDiscardScryTriggers(g, 0, nscry, j);
    }
    OnCardCycled(g, 0, cyc.params.cycling_mill_opponent, cyc.params.cycling_is_channel);
    // W3-EOT light-up [W1-1]: typecycling searches INSTEAD of drawing (CR 702.29e): no draw, so no draw replacement (the
    // Cyclone walk) and no draw trigger. Before this hook a duel end-step islandcycle DREW a card.
    if (IsTypecycler(cyc)) { EotTypecycleResolveOwn(g, cyc); return; }
    const CardDefinition* const rep = CycleDrawReplacer(g, 0, cyc);
    if (rep == nullptr) { TrickDraw(g, 0, 1); return; }
    CycleWalk w;
    WalkExileUntilSharedType(g, 0, CycleWalkTypeMask(cyc.card), w);
    const CardDefinition* hd = w.have ? Def(w.hit) : nullptr;
    const bool hit_castable = w.have && CycleHitCastable(g, 0, hd);
    const bool castable = hit_castable && !FreeCastUnsupported(*hd);
    // Candidate 0 = the provider's default (TakeFreeCast, or a provably dominant take), 1 = the other.
    const bool def_take = castable && ResolveCycleFreeCastChoice(g, 0, *hd, true, -1, nullptr) != kCycFcDecline;
    auto finish = [](GameState& h, CycleWalk wk, bool take)
    {
        bool cast = false;
        if (take && wk.have) { cast = EffectHandler::PushFreeCast(h, wk.hit, 0); }
        if (!cast && wk.have) { wk.rest.push_back(std::move(wk.hit)); }
        BottomInRandomOrder(h, 0, std::move(wk.rest));
        if (cast) { ResolveOwnStack(h); }
        return cast;
    };
    bool take = def_take;
    if (castable)
    {
        duelresp::OwnerChoice oc;
        oc.what = cyc.card.m_name.str() + " cycled: free cast of " + w.hit.m_name.str();
        oc.n = 2;
        oc.apply = [w, def_take, finish](GameState& h, int i) { finish(h, w, i == 0 ? def_take : !def_take); };
        oc.describe = [def_take](int i) { return (i == 0) == def_take ? std::string("cast it") : std::string("decline"); };
        take = duelresp::OwnerChoose(g, oc) == 0 ? def_take : !def_take;
    }
    // s8fix-cycee item 3 (LOG ONLY): the walk's steps and the free-cast outcome as a REVEAL, the executor's own record
    // (EmitCycloneWalk, AIEngine's cycle site). Before this an end-step walk that cast nothing left no record at all
    // (S8__Cyclone__EE__00 seq 96: a known Ulamog, the Infinite Gyre revealed and bottomed unseen). The reason a found
    // hit was not cast is named. Emitted only where a reveal logger is live: on the real path Y's off-phase RESPONSE
    // log (DuelRunner: nothing there folds into Y's digest), never in a paused reconstruction.
    const bool show = RevealVisible();
    CycleWalk shown;
    if (show) { shown = w; }
    const bool cast = finish(g, std::move(w), take);
    if (show)
    {
        const char* why_not = nullptr;
        if (shown.have && !cast)
        {
            why_not = !hit_castable ? "not castable"
                    : !castable     ? "not offered in a response window: its cast trigger acts on the other side or holds"
                                      " its own choice (OpponentResponses.h NOT OFFERED YET)"
                    : !take         ? "declined"
                                    : "the free cast failed";
        }
        EmitCycloneWalk(g, *rep, cyc, shown, cast, why_not);
    }
}

// Does X's spell on the stack threaten our permanent `num` (its projection targeted, or a spell that destroys
// permanents of ours)?
bool SpellThreatens(const duelresp::MenuCtx& c, int num)
{
    if (c.window != Window::AfterCast || c.site == nullptr || c.site->spell == nullptr) { return false; }
    const StackEntry& e = *c.site->spell;
    const CardDefinition* d = Def(e.source);
    if (d != nullptr && DestroysPermanents(*d)) { return true; }
    const GameState& X = *c.active;
    for (const Target& t : e.targets)
    {
        if (t.type != Target::Type::Permanent || t.permanent_index < 0
            || t.permanent_index >= static_cast<int>(X.battlefield.size()))
        { continue; }
        if (X.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number == kProjBase + num) { return true; }
    }
    return false;
}

// Our cycling-draw replacers on the battlefield that X's spell threatens.
bool ReplacerThreatened(const duelresp::MenuCtx& c, const std::vector<int>& gone)
{
    for (const Permanent& p : c.owner->battlefield)
    {
        if (p.controller_index != 0 || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d != nullptr && d->params.cycle_draw_exile_shared_type_freecast && SpellThreatens(c, p.card.m_number))
        { return true; }
    }
    return false;
}

// An instant draw spell this menu casts (draw N, maybe "put two back"; no target, no other resolution choice).
bool IsInstantDraw(const CardDefinition* d)
{
    if (d == nullptr || !d->card.IsInstant() || d->card.IsCreature()) { return false; }
    const CardParams& p = d->params;
    // A printed {X} draw is W3-X's XDrawOptions (XSpellWindow.inc); this classifier casts a FIXED draw.
    if (d->tmpl != CardTemplate::DrawSpell || p.draw <= 0 || d->card.m_mana_cost.has_x) { return false; }
    return p.targeting == Targeting::None && p.cast_scry == 0 && p.cast_reorder == 0 && !p.stages_cards
        && !p.expressive_iteration && p.opp_may_take_damage_instead_of_draw == 0 && !p.counters_target_spell_to_hand
        && !p.counters_target_spell_to_graveyard && !p.bounce_target_spell && !p.bounce_opponent_nonland_permanent
        && !p.bounce_target_permanent;
}
// An instant library tutor (Long-Term Plans): no target.
bool IsInstantTutor(const CardDefinition* d)
{
    return d != nullptr && d->card.IsInstant() && !d->card.IsCreature() && IsLibraryTutor(d->params)
        && d->params.targeting == Targeting::None && !d->card.m_mana_cost.has_x && d->params.draw == 0;
}
bool IsSacDrawLand(const CardDefinition* d) { return d != nullptr && d->card.IsLand() && d->params.sacrifice_draw_cost.has_value(); }
// Sink into Stupor and Boomerang (the instant single-target bounces; IsSingleTargetBounceSpell).
bool IsSink(const CardDefinition* d) { return d != nullptr && IsSingleTargetBounceSpell(d->params) && d->card.IsInstant(); }
// (IsFlashCreature, the keyword-only test, became W3-EOT's EotFlashCastable: printed Flash or Teferi's grant.)

// WP-S2 (duel Claude-play sweep flag 4): a HUMAN responder's instant resolves on whichever thread applies it -- the
// active side's thread for every reconstruction of the responder's state within the turn (GameOverCheck,
// PaidOwnerState), the responder's own thread for the real application. HumanPlayActive() reads false on the active
// side's thread (HumanPlayThreadOff), so the provider's PRUNED tutor list came back there and the human's own thread
// built the full one: two menus of different sizes, two OwnerPick memo keys, two prompts, the first one missing legal
// cards. This scope makes the resolution read human play the same on both threads (the human's thread already does),
// and turns off the resolution's own human tutor re-pick (PerformTutor's `human_repick` frame): the OwnerChoose below
// is the human's one prompt and binds. Installed only for a human responder (MenuCtx::human), so the engine responder
// is untouched.
struct HumanResolutionScope
{
    bool on = false;
    bool saved_thread = false;
    TutorChooser* saved_tutor = nullptr;
    explicit HumanResolutionScope(bool human) : on(human)
    {
        if (!on) { return; }
        saved_thread = g_human_play_thread;
        g_human_play_thread = true;
        saved_tutor = g_play_tutor_chooser;
        g_play_tutor_chooser = nullptr;
    }
    ~HumanResolutionScope()
    {
        if (!on) { return; }
        g_human_play_thread = saved_thread;
        g_play_tutor_chooser = saved_tutor;
    }
    HumanResolutionScope(const HumanResolutionScope&) = delete;
    HumanResolutionScope& operator=(const HumanResolutionScope&) = delete;
};

// W3-EOT: the own-state instant window (draw-go) and the flash family, section 6b (its own file).
#include "OwnInstantWindow.inc"

// CASTING `hn` (an instant in our hand) in our state: its cost, its cast triggers (our own Eidolon / prowess resolve
// first), and the card parked in our graveyard -- where it ends whether it resolves or is countered (WP-C3: the
// option's `pay`, paid even when the active side counters it; X's Remand answer returns it from there). False when it
// cannot be cast (not in hand, or the exact payment fails: sweep 2 N1/N2): then nothing has moved.
// CARDS4 `delve_k` (default 0 = the old cast exactly): a DELVE instant (Dig Through Time) cast with k cards exiled from
// our graveyard (`cost` is then already DelveReducedCost'd by k). The exile is paid at casting (CR 601.2h) after the card
// has left the hand and before it is filed in the graveyard, so it can never exile itself. WHICH cards is an OwnerChoose
// over the distinct exile multisets (DelvePicks over DelveClasses; candidate 0 = the provider order's pick, the playout
// policy) -- searched by the driver at the real application, never a front pick.
bool CastOwnInstantPay(GameState& g, int hn, const ManaCost& cost, const std::vector<int>& unusable, int delve_k = 0)
{
    Player& me = g.players[0];
    auto it = std::find_if(me.hand.begin(), me.hand.end(), [hn](const Card& c) { return c.m_number == hn; });
    if (it == me.hand.end()) { return false; }
    const CardDefinition* d = Def(*it);
    if (d == nullptr) { return false; }
    if (delve_k > 0 && DelveClassTotal(DelveClasses(g, 0)) < delve_k) { return false; }   // the graveyard changed
    if (!PayMana(g, unusable, cost)) { return false; }
    it = std::find_if(me.hand.begin(), me.hand.end(), [hn](const Card& c) { return c.m_number == hn; });
    if (it == me.hand.end()) { return false; }
    const Card card = *it;
    me.hand.erase(it);
    if (delve_k > 0)
    {
        std::vector<std::vector<int>> picks;
        (void)DelvePicks(DelveClasses(g, 0), delve_k, picks);
        int pick = 0;
        if (picks.size() > 1)
        {
            duelresp::OwnerChoice oc;
            const std::string nm = d->card.m_name.str();
            oc.what = nm + " (delve: the cards exiled)";
            oc.n = static_cast<int>(picks.size());
            oc.apply = [delve_k, nm](GameState& h, int i) { (void)ApplyDelveExile(h, 0, delve_k, i, nm); };
            const std::vector<DelveClass> cls = DelveClasses(g, 0);
            oc.describe = [picks, cls](int i)
            {
                std::string s;
                const std::vector<int>& t = picks[static_cast<std::size_t>(i)];
                for (std::size_t c = 0; c < t.size() && c < cls.size(); ++c)
                {
                    if (t[c] <= 0) { continue; }
                    s += (s.empty() ? "exile " : ", ") + std::to_string(t[c]) + "x " + cls[c].name;
                }
                return s.empty() ? std::string("exile nothing") : s;
            };
            pick = duelresp::OwnerChoose(g, oc);
        }
        (void)ApplyDelveExile(g, 0, delve_k, pick, d->card.m_name.str());
    }
    {
        const duelhook::OffTurnOwnCastScope offturn;   // W3-EOT review: an optional bounce trigger declines (DuelHooks.h)
        FireOnCastTriggers(g, *d, cost.ManaValue());
        ResolveOwnStack(g);   // its cast triggers (our own Eidolon / prowess) resolve first
    }
    me.graveyard.push_back(card);
    return true;
}

// RESOLVING it (the option's `resolve_own`: skipped when the active side counters it, WP-C3), with its resolution
// choice searched (a human responder: asked, HumanResolutionScope). The card comes back off the graveyard first:
// the resolution puts it there itself (EffectHandler::Resolve), exactly as the one-step cast always did.
// W3-X: `untap_pin` = the searched untap set of an untap-on-resolve instant (Frantic Search: StackEntry::untap_pin, the
// resolver's own axis; XSpellWindow.inc EotUntapVariants); `flashback` = cast from the graveyard with flashback (the
// entry exiles it on resolution: XSpellWindow.inc FlashbackOwnOptions). Both default to the old resolution exactly.
void CastOwnInstant(GameState& g, int hn, bool human, int untap_pin = 0, bool flashback = false)
{
    const HumanResolutionScope human_scope(human);
    Player& me = g.players[0];
    auto it = std::find_if(me.graveyard.rbegin(), me.graveyard.rend(), [hn](const Card& c) { return c.m_number == hn; });
    if (it == me.graveyard.rend()) { return; }
    const CardDefinition* d = Def(*it);
    if (d == nullptr) { return; }
    StackEntry e;
    e.type = StackEntry::EntryType::Spell;
    e.source = *it;
    e.controller_index = 0;
    e.untap_pin = static_cast<std::int8_t>(untap_pin);   // W3-X (P22's duel closure)
    e.cast_with_flashback = flashback;                   // W3-X (R7's end-step flashback)
    me.graveyard.erase(std::next(it).base());
    const CardParams& p = d->params;
    if (IsInstantTutor(d))
    {
        // The card: every name the provider ranks (RankedTutorCandidates; it restricts and orders, it does not pick).
        // S8 stompy item 2: in a library-order-free order (OrderFreeTutorNames), so a searched index names one card.
        const std::vector<std::string> names = OrderFreeTutorNames(g, 0, p);
        duelresp::OwnerChoice oc;
        oc.what = d->card.m_name.str() + " (the card)";
        oc.n = static_cast<int>(names.size());
        oc.apply = [e, names, d](GameState& h, int i)
        {
            StackEntry x = e;
            x.tutor_target = names[static_cast<std::size_t>(i)];
            (void)EffectHandler::Resolve(h, x, *d);
        };
        oc.describe = [names](int i) { return names[static_cast<std::size_t>(i)]; };
        if (!names.empty()) { e.tutor_target = names[static_cast<std::size_t>(duelresp::OwnerChoose(g, oc))]; }
        (void)EffectHandler::Resolve(g, e, *d);
        return;
    }
    if (p.put_back_from_hand > 0)
    {
        // The put-back: the candidates the resolution will list after its draws (PutBackCandidates, provider-ordered,
        // every distinct ordered selection), read on a copy that has drawn them.
        GameState probe = g;
        TrickDraw(probe, 0, SpellDrawCount(probe, p, /*controller=*/0));
        const std::vector<std::vector<int>> cands = PutBackCandidates(probe, 0, p.put_back_from_hand);
        if (human)
        {
            // A HUMAN responder (WP-S2, duel Claude-play sweep flag 4): EVERY legal put-back, as its main-phase
            // Brainstorm offers (ResolvePutBackFromHand's dig frames: any eligible card, top first). PutBackCandidates
            // is the provider's list, and a provider's plan-level admission (CantripPlanFilter: Unpredictable
            // Cyclone's put-back plans) narrows it -- to ONE candidate in the sweep's game, so OwnerChoose (n <= 1)
            // never asked and the AI's put-back was taken for the human. Identical cards are one choice (the class
            // fold); the provider's candidates come first, so the default (0) is unchanged.
            const Player& hp = probe.players[0];
            std::vector<std::uint64_t> keys;
            std::vector<std::vector<int>> members;
            int eligible = 0;
            for (int i = 0; i < static_cast<int>(hp.hand.size()); ++i)
            {
                const Card& hc = hp.hand[static_cast<std::size_t>(i)];
                if (!PutBackEligible(hc)) { continue; }
                ++eligible;
                const std::uint64_t k = PutBackClassKey(probe, hc);
                const auto it = std::find(keys.begin(), keys.end(), k);
                if (it == keys.end()) { keys.push_back(k); members.push_back({ i }); }
                else { members[static_cast<std::size_t>(it - keys.begin())].push_back(i); }
            }
            const int take = std::min(p.put_back_from_hand, eligible);
            auto class_of = [&](int hi)
            {
                for (std::size_t ci = 0; ci < members.size(); ++ci)
                { if (std::find(members[ci].begin(), members[ci].end(), hi) != members[ci].end()) { return static_cast<int>(ci); } }
                return -1;
            };
            auto class_seq = [&](const std::vector<int>& sel)
            {
                std::vector<int> cs;
                for (int hi : sel) { cs.push_back(class_of(hi)); }
                return cs;
            };
            std::vector<std::vector<int>> all = cands;   // hand indices of the probe, top first
            std::vector<std::vector<int>> seen;
            for (const std::vector<int>& c0 : cands) { seen.push_back(class_seq(c0)); }
            std::vector<int> used(members.size(), 0), cur;
            std::function<void()> rec = [&]()
            {
                if (static_cast<int>(cur.size()) == take)
                {
                    if (std::find(seen.begin(), seen.end(), cur) != seen.end()) { return; }
                    seen.push_back(cur);
                    std::vector<int> sel, taken(members.size(), 0);
                    for (int ci : cur)
                    { sel.push_back(members[static_cast<std::size_t>(ci)][static_cast<std::size_t>(taken[static_cast<std::size_t>(ci)]++)]); }
                    all.push_back(std::move(sel));
                    return;
                }
                for (std::size_t ci = 0; ci < members.size(); ++ci)
                {
                    if (used[ci] >= static_cast<int>(members[ci].size())) { continue; }
                    ++used[ci]; cur.push_back(static_cast<int>(ci));
                    rec();
                    cur.pop_back(); --used[ci];
                }
            };
            if (take > 0) { rec(); }
            // The chosen cards by number (the resolution's hand is the probe's: the same draws).
            std::vector<std::vector<int>> nums;
            for (const std::vector<int>& sel : all)
            {
                std::vector<int> v;
                for (int hi : sel) { v.push_back(hp.hand[static_cast<std::size_t>(hi)].m_number); }
                nums.push_back(std::move(v));
            }
            // The resolution puts back exactly these cards: its human-play put-back frames (the dig chooser), answered.
            auto resolve_with = [e, d](GameState& h, const std::vector<int>& want)
            {
                std::size_t slot = 0;
                DigChooser pin = [&want, &slot](const GameState&, int, const std::string&, const std::vector<Card>& ex,
                                                const std::vector<int>&, int def)
                {
                    const int w = slot < want.size() ? want[slot] : -1;
                    ++slot;
                    for (std::size_t k = 0; k < ex.size(); ++k) { if (ex[k].m_number == w) { return static_cast<int>(k); } }
                    return def;
                };
                DigChooser* const saved = g_play_dig_chooser;
                const int saved_pin = g_scripted_putback_choice;
                // W3-X (E53): a DISCARD put-back (post_draw_discard: Frantic Search, Careful Study) asks the human's
                // discard chooser BEFORE the dig chooser (ResolvePutBackFromHand), so the OwnerChoose answer would be
                // asked again and could be overridden. Held off for this resolution: the pinned dig chooser binds.
                auto* const saved_discard = g_play_discard_chooser;
                g_play_discard_chooser = nullptr;
                g_play_dig_chooser = &pin;
                g_scripted_putback_choice = -1;
                (void)EffectHandler::Resolve(h, e, *d);
                g_play_dig_chooser = saved;
                g_play_discard_chooser = saved_discard;
                g_scripted_putback_choice = saved_pin;
            };
            duelresp::OwnerChoice oc;
            oc.what = d->card.m_name.str() + " put-back";
            oc.n = static_cast<int>(all.size());
            oc.apply = [resolve_with, nums](GameState& h, int i) { resolve_with(h, nums[static_cast<std::size_t>(i)]); };
            oc.describe = [all, probe](int i)
            {
                std::string s;
                for (int k : all[static_cast<std::size_t>(i)])
                { s += (s.empty() ? "" : ", ") + probe.players[0].hand[static_cast<std::size_t>(k)].m_name.str(); }
                return "put back " + s + " (first on top)";
            };
            if (all.empty()) { (void)EffectHandler::Resolve(g, e, *d); return; }
            resolve_with(g, nums[static_cast<std::size_t>(duelresp::OwnerChoose(g, oc))]);
            return;
        }
        duelresp::OwnerChoice oc;
        oc.what = d->card.m_name.str() + " put-back";
        oc.n = static_cast<int>(cands.size());
        oc.apply = [e, d](GameState& h, int i)
        {
            g_scripted_putback_choice = i;
            (void)EffectHandler::Resolve(h, e, *d);
            g_scripted_putback_choice = -1;
        };
        oc.describe = [cands, probe](int i)
        {
            std::string s;
            for (int k : cands[static_cast<std::size_t>(i)])
            {
                if (k >= 0 && k < static_cast<int>(probe.players[0].hand.size()))
                { s += (s.empty() ? "" : ", ") + probe.players[0].hand[static_cast<std::size_t>(k)].m_name.str(); }
            }
            return "put back " + s + " (first on top)";
        };
        g_scripted_putback_choice = cands.empty() ? -1 : duelresp::OwnerChoose(g, oc);
        (void)EffectHandler::Resolve(g, e, *d);
        g_scripted_putback_choice = -1;
        return;
    }
    // W3-EOT: a hook card's resolution choice (an entry pin, a look-take dig) is searched through OwnerChoose; every
    // other resolution is exactly the plain resolve.
    EotResolveOwnInstant(g, e, *d);
}

// W3-X (XSpellWindow.inc, included below): Frantic Search's untap-set variants and its after-cast window bit.
void EotUntapVariants(const GameState& own, const GameState& after, const Option& o, int hn, bool human,
                      const CardDefinition& d, std::vector<Option>& out);
bool EotUntapAfterCast(const GameState& own, const CardDefinition* d);

}  // namespace (reopened below: duel-speed7's two helpers are declared in OpponentResponses.h)
bool WalkHitOffTurnCastable(const CardDefinition& d) { return !FreeCastUnsupported(d); }   // s12fix-levers #43
bool SacDrawLandSurplus(int lands_after, int hand_max_mv) { return lands_after >= std::max(2, hand_max_mv); }
bool SacDrawSurplusOn()
{
    static const bool env = EnvOn("MTG_DUEL_WINDOW_SACDRAW_SURPLUS");   // DEFAULT OFF (a lossy prune: A/B + the USER's call)
    return env;
}
// idea-mburn item W1 (OpponentResponses.h): S11__Cyclone__MBurn__01 seq 62 -- Burn's after-blockers window cast Searing
// Blaze for 1 + 1 at an unblocked attacking 4/4 Curator into five open Cyclone lands; Remand returned it and Burn's r6
// landfall recast dealt 3 + 3. The window's scorer prices the held card through a forecast copy of our next turn at the
// window price (s11fix-sb item C: keys 8/0/16/0/27 -> 11/6/16/0/30, the pass branch never realised the landfall recast),
// so the 1 + 1 now reads as pure gain. What the restriction keeps: every cast that kills something now or wins now, and
// every non-landfall card (landfall_damage <= base damage). What it drops: a 1 + 1 that only chips. Not strictly sound:
// the chip can matter (a 1-life race, a creature that grows before our turn), hence DEFAULT OFF.
bool LandfallWindowCastAdmitted(int landfall_damage, int base_damage, bool landfall_live, bool face_lethal,
                                bool kills_target)
{
    if (landfall_damage <= base_damage) { return true; }   // not a landfall-upgrade card: nothing is lost by casting now
    return landfall_live || face_lethal || kills_target;
}
bool WindowLandfallHoldOn()
{
    static const bool env = EnvOn("MTG_DUEL_WINDOW_LANDFALL_HOLD");   // DEFAULT OFF (a lossy restriction: A/B + the USER)
    return env;
}
// STAGE-2 MILL flags (OpponentResponses.h). Read per call (cheap: only on a menu row's card test), so a unit test can
// toggle them; a per-job manifest arm is not needed for a correctness default.
bool EotArchiveTrapOn() { return EnvOn("MTG_DUEL_EOT_ARCHIVE_TRAP", true); }
bool CycleMillCrossOn() { return EnvOn("MTG_DUEL_CYCLE_MILL_CROSS", true); }
bool OffTurnPushDrownOn() { return EnvOn("MTG_DUEL_OFFTURN_PUSH_DROWN", true); }
namespace
{
void OwnActionOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, const std::vector<int>& gone,
                      std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool end = c.window == Window::EndStep;
    const bool attacked = c.site != nullptr && c.site->atk_idx != nullptr && !c.site->atk_idx->empty();
    // MTG_DUEL_CYCLE_NEEDS_REPLACER (default ON: a LOSSY provider prune, USER-owned; USER 2026-12-22 Q12 "I think that
    // makes sense"). In a deck with a
    // cycling-draw replacer (Unpredictable Cyclone), end-step cycling is offered only while a replacer of ours is on the
    // battlefield (the audit's play: the walk and the free cast on the other side's turn). Without one, the end-step
    // cycle is a plain draw that spends a cycler the replacer would later turn into a walk. The window scorer took that
    // plain draw in review-set-1 Cyclone e147 and e017, and both games went from a Cyclone win to an EE win
    // (logs/duel/review-set1/wp-c2-findings.md). Inert in a deck without a replacer.
    // Per menu (a unit test toggles the env); per job through heurarm (a manifest "flags" / "duel.b_flags" arm).
    const bool s_cycle_needs_replacer = heurarm::Flag(heurarm::DUEL_CYCLE_NEEDS_REPLACER, EnvOn("MTG_DUEL_CYCLE_NEEDS_REPLACER", true));
    bool replacer_live = false;
    if (s_cycle_needs_replacer && end && own.deck_has_cycle_draw_replacement)
    {
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d != nullptr && d->params.cycle_draw_exile_shared_type_freecast) { replacer_live = true; break; }
        }
    }
    // A HUMAN responder is offered end-step cycling whatever the prune says (WP-S2, duel Claude-play sweep flag 5: the
    // prune is the engine responder's provider restriction; human play keeps every legal option).
    const bool end_cycle = end && (c.human || !s_cycle_needs_replacer || !own.deck_has_cycle_draw_replacement
                                   || replacer_live);
    const bool cycle_window = end_cycle || (c.window == Window::AfterCast && ReplacerThreatened(c, gone));
    std::vector<std::string> names;
    auto first_of = [&names](const std::string& n)
    {
        if (std::find(names.begin(), names.end(), n) != names.end()) { return false; }
        names.push_back(n);
        return true;
    };
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr) { continue; }
        const int hn = h.m_number;
        // (a) Cycling.
        if (cycle_window && d->params.cycling_cost.has_value() && CyclingLifePayable(own, 0, *d)
            && !RespHandActBlocked(c, h)   // P16: cycling is an activated ability (a Needle on the name stops it)
            && first_of("cycle " + h.m_name.str()))
        {
            const ManaCost cost = EffectiveCyclingCostFor(own, *d);
            if (CanPayLive(own, unusable, cost))
            {
                Option o;
                o.label = "cycle " + h.m_name.str();
                // s12fix-levers #42: a mana-only cycle spends only what the untap restores (the card replaces itself);
                // a life part (Street Wraith's 2 life) does not untap.
                o.untap_restored = d->params.cycling_life_cost <= 0;
                const bool human = c.human;   // W3-EOT review [W1-1]: a typecycler's find is an OwnerChoose (below)
                const PayBody body = [hn, cost, unusable, human](GameState& g)
                {
                    Player& me = g.players[0];
                    auto it = std::find_if(me.hand.begin(), me.hand.end(), [hn](const Card& x) { return x.m_number == hn; });
                    if (it == me.hand.end()) { return false; }
                    const CardDefinition* cd = Def(*it);
                    if (cd == nullptr || !CyclingLifePayable(g, 0, *cd) || !PayMana(g, unusable, cost)) { return false; }
                    PayCyclingLife(g, 0, *cd);
                    it = std::find_if(me.hand.begin(), me.hand.end(), [hn](const Card& x) { return x.m_number == hn; });
                    if (it == me.hand.end()) { return false; }
                    {
                        std::vector<MadnessPending> mq;
                        const CycleDiscardScope cds;   // the cycle fires Curator's trigger itself (CycleResolveOwn)
                        const QuietDiscardScope quiet;   // credited to X's watchers by pay_active (below)
                        (void)DiscardCardFromHand(g, 0, static_cast<int>(it - me.hand.begin()), &mq, cd->card.m_name.str());
                        ResolveEffectMadness(g, mq, cd->card.m_name.str());
                    }
                    // W3-EOT review [W1-1]: a HUMAN responder's typecycling find reads human play on every thread
                    // (HumanResolutionScope, WP-S2): the provider-ranked finds (RankedTutorCandidates / the land search
                    // picks) are then one list on the active side's thread and on the human's own, so the OwnerChoose
                    // prompt and its memo key agree. Plain cycling is untouched (the scope is off for it).
                    const HumanResolutionScope human_scope(human && IsTypecycler(*cd));
                    CycleResolveOwn(g, *cd);
                    return true;
                };
                GameState after;
                if (Simulate(own, body, after))   // unpayable (sweep 2, N2): not a legal action, not offered
                {
                    o.pay = Committed(body);
                    // Cycling IS discarding (CR 702.29a): X's opponent-discard watchers (Tourach, Dread Cantor) are
                    // credited in X's state, where X's real watcher lives (see the Foil option's note); `pay` is quiet.
                    o.pay_active = [taps = TapProjections(TapsOf(own, after))](GameState& g)
                    {
                        taps(g);
                        FireOpponentDiscardWatchers(g, /*discarder=*/1, 1);
                    };
                    // STAGE-2 MILL M-C3 (MTG_DUEL_CYCLE_MILL_CROSS, DEFAULT ON): the cycle trigger's "each opponent mills
                    // N" lands on the active side's REAL library (player 0 of X's state), with the milled cards' graveyard
                    // triggers (DuelMill.h). CycleResolveOwn in `pay` still mills our stale copy of their library, which the
                    // next Project replaces. Every other cycle: no resolve in X's turn (see the section comment).
                    if (CycleMillCrossOn() && d->params.cycling_mill_opponent > 0)
                    {
                        const int cm = d->params.cycling_mill_opponent;
                        o.resolve = [cm](GameState& g) { (void)duel::MillRealLibrary(g, 0, cm); };
                    }
                    out.push_back(std::move(o));
                }
            }
        }
        // (b) Our own-state instants at the end step (W3-EOT: the classifier EotKindOf -- instant draws, tutors and the
        // per-card hook rows; OwnInstantWindow.inc).
        // W3-X: an untap-on-resolve instant (Frantic Search) also after a cast while we hold a counter (the Rewind chain:
        // EotUntapAfterCast, a window statement).
        if ((end || (c.window == Window::AfterCast && EotUntapAfterCast(own, d))) && EotKindOf(d) != EotKind::None
            && first_of(h.m_name.str()))
        {
            const ManaCost cost0 = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
            // CARDS4 DELVE (Dig Through Time at the end step): one option per exile COUNT k = 0..DelveMaxFor (the generic
            // part after every reducer, bounded by our graveyard; the coloured pips are never delved), each priced at
            // DelveReducedCost(cost, k) -- the own-turn delve post-pass's k axis. WHICH cards is the pay's OwnerChoose
            // (CastOwnInstantPay). k = 0 alone for every non-delve card: the old option exactly.
            const int kmax = d->params.delve ? DelveMaxFor(cost0, DelveClasses(own, 0)) : 0;
            for (int dk = 0; dk <= kmax; ++dk)
            {
            const ManaCost cost = DelveReducedCost(cost0, dk);
            if (CanPayLive(own, unusable, cost))
            {
                Option o;
                o.label = dk > 0 ? h.m_name.str() + " (delve " + std::to_string(dk) + ")" : h.m_name.str();
                o.spell_def = d;   // a spell: the active side's counterspells may answer it
                // s12fix-levers #42: an instant DRAW (Brainstorm, Brainsurge) paid with mana alone spends only what the
                // untap restores (it replaces itself); a delve exiles graveyard cards, which do not come back.
                o.untap_restored = dk == 0 && EotKindOf(d) == EotKind::Draw;
                o.spell_number = hn;
                const bool human = c.human;
                // WP-C3: the cast (`pay`) and the resolution (`resolve_own`, skipped when the active side counters it)
                // are separate, so a countered Brainstorm draws nothing. The exact payment (sweep 2, N1/N2): the cast
                // is simulated now and an unpayable one is not offered.
                const PayBody body = [hn, cost, unusable, dk](GameState& g) { return CastOwnInstantPay(g, hn, cost, unusable, dk); };
                GameState after;
                if (Simulate(own, body, after))   // unpayable: not a legal action, not offered
                {
                    o.pay = Committed(body);
                    o.resolve_own = [hn, human](GameState& g) { CastOwnInstant(g, hn, human); };
                    o.pay_active = TapProjections(TapsOf(own, after));
                    // W3-X (P22's duel closure): an untap-on-resolve instant's untap set is a searched variant, applied
                    // to our lands and to their projections in X's state (XSpellWindow.inc EotUntapVariants).
                    if (d->params.untap_lands_on_resolve > 0) { EotUntapVariants(own, after, o, hn, human, *d, out); }
                    else { out.push_back(std::move(o)); }
                }
            }
            }
        }
        // (b2) STAGE-2 MILL M-C2 (MTG_DUEL_EOT_ARCHIVE_TRAP, DEFAULT ON; docs/design/duel-stage2-mill.md): Archive Trap
        // ("If an opponent searched their library this turn, you may pay {0} rather than pay this spell's mana cost.
        // Target opponent mills thirteen cards.") at the active side's END STEP. FREE when the active side searched its
        // library this turn (MenuCtx::active_searched == 1: a fetch crack, Worldly Tutor, Natural Order, a Dragonstorm's
        // search, Long-Term Plans, Idyllic Tutor, Sterling Grove), else at the printed cost (EffectiveSpellCostFor). When
        // free, the paid option is not offered (the same cast for more mana: a sound dominance). THE WINDOW RULE (the W3-X
        // draw / mill precedent, XSpellWindow.inc): a non-lethal mill of the active side waits for its end step -- every
        // search of its turn has happened by then, a tutored card it put on top is milled with the rest, and a deck-out
        // lands at its next draw either way. A HUMAN responder is offered it in every window the menu runs in. The mill
        // runs in X's state on its REAL library (DuelMill.h: the graveyard triggers included); X's counters may answer it
        // (spell_def).
        if (EotArchiveTrapOn() && d->params.archive_trap_free_if_opponent_searched && d->params.spell_mill_opponent > 0
            && (end || c.human) && first_of("trap " + h.m_name.str()))
        {
            const bool free_now = c.active_searched == 1;
            const ManaCost cost = free_now ? ManaCost{} : EffectiveSpellCostFor(*d, own, 0);
            if (free_now || CanPayLive(own, unusable, cost))
            {
                const int n = d->params.spell_mill_opponent;
                const CardDefinition* dd = d;
                Option o;
                o.label = h.m_name.str() + (free_now ? " (free: they searched)" : "") + " -> mill " + std::to_string(n);
                o.spell_def = d;   // a spell: the active side's counterspells may answer it
                o.spell_number = hn;
                const PayBody body = [hn, cost, unusable, dd, free_now](GameState& g)
                {
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy)) { return false; }
                    if (!free_now && !PayMana(g, unusable, cost)) { return false; }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    FireOnCastTriggers(g, *dd, free_now ? 0 : cost.ManaValue());
                    return true;
                };
                GameState after;
                if (Simulate(own, body, after))   // unpayable: not a legal action, not offered
                {
                    o.pay = Committed(body);
                    o.pay_active = TapProjections(TapsOf(own, after));
                    o.resolve = [n](GameState& g) { (void)duel::MillRealLibrary(g, 0, n); };
                    out.push_back(std::move(o));
                }
            }
        }
        // (c) Sink into Stupor's permanent mode (its spell mode is section 5).
        if ((end || (c.window == Window::AfterAttackers && attacked)) && IsSink(d) && first_of(h.m_name.str()))
        {
            const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
            if (CanPayLive(own, unusable, cost))
            {
                std::vector<int> atk;
                if (!end && c.site != nullptr && c.site->atk_idx != nullptr)
                {
                    for (int i : *c.site->atk_idx)
                    {
                        if (i >= 0 && i < static_cast<int>(X.battlefield.size()))
                        { atk.push_back(X.battlefield[static_cast<std::size_t>(i)].card.m_number); }
                    }
                }
                std::vector<int> kept;
                for (std::size_t i = 0; i < X.battlefield.size(); ++i)
                {
                    const Permanent& p = X.battlefield[i];
                    // Boomerang (bounce_target_permanent) also returns an opposing LAND (mana denial; the land drop
                    // replays it). [Partial: only the windows Sink has (end step, after attackers), and only the
                    // active side's permanents -- our own (resolve_owner) and the draw-step / begin-combat windows are
                    // the deferred duel half; see the card's oracle bracket.]
                    // P22 (Snap): the shared scope rule (BounceTargetLegal + BounceScopeOf) instead of a hand-coded land
                    // test, so Snap (bounce_target_permanent + creature targeting -> AnyCreature) refuses a land or an
                    // enchantment. Same result for Sink (OpponentNonland: the land test + SpellCanTargetPermanent) and
                    // Boomerang (AnyPermanent: SpellCanTargetPermanent alone) -- byte-identical for both.
                    if (p.controller_index != 0 || !BounceTargetLegal(X, 1, p, BounceScopeOf(d->params))) { continue; }
                    if (!end && std::find(atk.begin(), atk.end(), p.card.m_number) == atk.end()) { continue; }
                    bool dup = false;
                    for (int k : kept)
                    {
                        if (X.battlefield[static_cast<std::size_t>(k)].card.m_name != p.card.m_name) { continue; }
                        if (LegendCopiesInterchangeable(X, std::vector<int>{ k, static_cast<int>(i) })) { dup = true; break; }
                    }
                    if (dup) { continue; }
                    kept.push_back(static_cast<int>(i));
                    const int t = p.card.m_number;
                    const CardDefinition* dd = d;
                    Option o;
                    o.label = h.m_name.str() + " -> " + p.card.m_name.str();
                    o.spell_def = d;
                    o.spell_number = hn;
                    o.order_target = t;          // the responder's threat ORDER (DuelBase::OrderBounceOptions)
                    o.order_temporary = true;    // a bounce: the permanent comes back
                    o.target_numbers.push_back(t);   // the becomes-the-target point at the cast (Option::target_numbers)
                    const PayBody body = [hn, cost, unusable, dd](GameState& g)
                    {
                        std::vector<Card> gy;
                        if (!TakeFromHand(g, hn, gy) || !PayMana(g, unusable, cost)) { return false; }
                        for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                        FireOnCastTriggers(g, *dd, cost.ManaValue());
                        return true;
                    };
                    GameState after;
                    if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
                    o.pay = Committed(body);
                    o.pay_active = TapProjections(TapsOf(own, after));
                    // CR 608.2b re-check through the same scope rule (P22: Snap's target must still be a creature).
                    // DEFERRED (W3-r45 closures, not P22): Snap's "untap up to two lands" is NOT applied here -- our lands'
                    // tapped state on the opponent's turn lives in X's projections; the projection untap + the owner-
                    // state mirror is the W3-r45 package (control-decks-integration-plan-batch5.md, 1d / 2b P22).
                    o.resolve = [t, dd](GameState& g)
                    {
                        const int i2 = BfIndex(g, t);
                        if (i2 < 0 || !BounceTargetLegal(g, 1, g.battlefield[static_cast<std::size_t>(i2)],
                                                         BounceScopeOf(dd->params))) { return; }
                        (void)ReturnPermanentToOwnersHand(g, i2, dd->card.m_name.str());
                        SweepOrphanedAuras(g);
                        if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
                    };
                    o.remap_spell_targets = true;
                    out.push_back(std::move(o));
                }
            }
        }
        // (d) A flash creature: a blocker after attackers, or a creature that untaps with us at the end step.
        if ((end || (c.window == Window::AfterAttackers && attacked)) && EotFlashCastable(own, d)   // W3-EOT: + grant
            && first_of("flash " + h.m_name.str()))
        {
            const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: the caster's reducers
            if (CanPayLive(own, unusable, cost, /*for_creature=*/true))
            {
                const CardDefinition* dd = d;
                Option o;
                o.label = h.m_name.str() + " (flash)";
                o.spell_def = d;
                o.spell_number = hn;
                // WP-C3: cast (`pay`: the mana, the card onto the "stack" -- parked in our graveyard, where a countered
                // creature spell goes -- and its cast triggers) apart from resolving (`resolve_own`: it enters, with its
                // enter cascade), which the driver skips when the active side counters it.
                const PayBody body = [hn, cost, unusable, dd](GameState& g)
                {
                    if (!PayMana(g, unusable, cost, /*for_creature=*/true)) { return false; }
                    std::vector<Card> gy;
                    if (!TakeFromHand(g, hn, gy)) { return false; }
                    for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                    const duelhook::OffTurnOwnCastScope offturn;   // W3-EOT review: an optional bounce trigger declines
                    FireOnCastTriggers(g, *dd, cost.ManaValue());
                    return true;
                };
                // W3-EOT: an enter LOOK-TAKE DIG's pick is searched (EotResolveSearched); without one, the plain entry.
                // A HUMAN responder's resolution reads human play on every thread (HumanResolutionScope, WP-S2): the dig's
                // candidates (the provider's EtbDigCandidates) are then the same list on the active side's thread and
                // on the human's own, so the OwnerChoose prompt and its memo key agree.
                const bool digs = EotResolutionDigs(*d);
                const std::string what = h.m_name.str() + " (flash)";
                const bool human = c.human;
                o.resolve_own = [hn, digs, what, human](GameState& g)
                {
                    const HumanResolutionScope human_scope(human);
                    EotResolveSearched(g, what, digs, [hn](GameState& s)
                    {
                        Player& me = s.players[0];
                        auto it = std::find_if(me.graveyard.rbegin(), me.graveyard.rend(),
                                               [hn](const Card& x) { return x.m_number == hn; });
                        if (it == me.graveyard.rend()) { return; }
                        me.hand.push_back(*it);
                        me.graveyard.erase(std::next(it).base());
                        PutFromHand(s, hn, false);   // resolved: it enters (one level: an answer is never answered)
                    });
                };
                GameState after;
                if (Simulate(own, body, after))   // unpayable (sweep 2, N1/N2): not a legal action, not offered
                {
                    o.pay = Committed(body);
                    o.pay_active = TapProjections(TapsOf(own, after));
                    GameState resolved = after;
                    o.resolve_own(resolved);
                    o.resolve = PutResolve(own, resolved, hn, false);
                    out.push_back(std::move(o));
                }
            }
        }
    }
    // (e) A Horizon land's draw ({1}, {T}, sacrifice it: draw a card), at the end step. Two lands of one name: one option.
    // duel-speed7 (MTG_DUEL_WINDOW_SACDRAW_SURPLUS, DEFAULT OFF; SacDrawLandSurplus): an ENGINE responder is offered it only
    // when the land is surplus. WHY (duel-speed6 panel S): this option alone made Stompy__Merfolk__00's round-2 end-step
    // window a one-option menu -- pass + "Waterlogged Grove (sacrifice: draw)" with two lands on the battlefield and a hand
    // of 2- and 3-drops -- and the window scored 2 x fov_k = 16 forecast leaves (61.5 s CPU pooled, 83.6 s unpooled) to
    // decline it (pass 8/0/15/-19/... vs the draw 8/0/15/-25/...). Pruned, the menu is empty and no window search runs.
    // A human responder keeps every legal option (MenuCtx::human).
    int sacdraw_lands = 0, sacdraw_hand_mv = 0;
    const bool sacdraw_rule = end && !c.human && SacDrawSurplusOn();
    if (sacdraw_rule)
    {
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d != nullptr && d->card.IsLand()) { ++sacdraw_lands; }
        }
        for (const Card& h : own.players[0].hand)
        {
            const CardDefinition* d = Def(h);
            if (d != nullptr && !d->card.IsLand()) { sacdraw_hand_mv = std::max(sacdraw_hand_mv, d->card.m_mana_cost.ManaValue()); }
        }
    }
    if (end)
    {
        std::vector<std::string> lands;
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || p.tapped) { continue; }
            if (std::find(unusable.begin(), unusable.end(), p.card.m_number) != unusable.end()) { continue; }
            const CardDefinition* d = Def(p.card);
            if (!IsSacDrawLand(d)) { continue; }
            if (RespActBlocked(c, p)) { continue; }   // P16
            if (sacdraw_rule && !SacDrawLandSurplus(sacdraw_lands - 1, sacdraw_hand_mv)) { continue; }   // duel-speed7
            if (std::find(lands.begin(), lands.end(), p.card.m_name.str()) != lands.end()) { continue; }
            const ManaCost cost = *d->params.sacrifice_draw_cost;
            std::vector<int> un = unusable;
            un.push_back(p.card.m_number);   // {T} is part of the cost: it cannot pay its own {1}
            if (!CanPayLive(own, un, cost)) { continue; }
            lands.push_back(p.card.m_name.str());
            const int src = p.card.m_number;
            Option o;
            o.label = p.card.m_name.str() + " (sacrifice: draw)";
            const PayBody body = [src, cost, un](GameState& g)
            {
                const int si = BfIndex(g, src);
                if (si < 0 || g.battlefield[static_cast<std::size_t>(si)].tapped) { return false; }
                g.battlefield[static_cast<std::size_t>(si)].tapped = true;
                if (!PayMana(g, un, cost)) { return false; }
                SacrificeOwn(g, src);
                TrickDraw(g, 0, 1);
                return true;
            };
            o.answerable = true;
            GameState after;
            if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
            o.pay = Committed(body);
            o.pay_active = TapProjections(TapsOf(own, after));
            out.push_back(std::move(o));
        }
    }
    // (f) DRAW-GO with the Wizards' activated draws (W1-1 F), at the end step: Azami, Lady of Scrolls ("Tap an untapped
    // Wizard you control: Draw a card" -- no {T}: sick Wizards and Azami herself pay) and Triskaidekaphile ("{3}{U}:
    // Draw a card"). Everything tapped here untaps in our untap step before anything reads it, so WHICH bodies and
    // which lands pay is not a decision (a full identity fold): the one axis is HOW MANY cards. One aggregate option
    // per N = 1..(untapped Wizards, with an Azami ours) + (Trisk activations the mana pays) -- the responder takes one
    // action per window (G5), and the draws are order-free, so the aggregate is exact. Azami's taps go first (both
    // refresh alike). Pass (N = 0) is the driver's own option and wins ties. N never exceeds the library: a draw from
    // an empty library loses at once (TrickDraw), which pass weakly dominates -- every N up to it is offered (the exact
    // 13 Trisk's upkeep win wants included). A Wizard that also taps for mana is held out of Trisk's payment.
    if (end)
    {
        std::string sub;
        const CardDefinition* trisk = nullptr;
        std::string azami_name, trisk_name;
        for (const Permanent& p : own.battlefield)
        {
            if (p.controller_index != 0 || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d == nullptr) { continue; }
            if (RespActBlocked(c, p)) { continue; }   // P16: Azami's / Triskaidekaphile's draw is prohibited
            if (!d->params.tap_subtype_draw_subtype.empty() && sub.empty())
            { sub = d->params.tap_subtype_draw_subtype; azami_name = p.card.m_name.str(); }
            if (d->params.pay_draw_cost.has_value() && trisk == nullptr) { trisk = d; trisk_name = p.card.m_name.str(); }
        }
        std::vector<int> bodies;
        if (!sub.empty())
        {
            for (const Permanent& p : own.battlefield)
            {
                if (p.controller_index != 0 || p.tapped || !PermCountsAsSubtype(p, sub)) { continue; }
                if (std::find(unusable.begin(), unusable.end(), p.card.m_number) != unusable.end()) { continue; }
                if (std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end()) { continue; }
                bodies.push_back(p.card.m_number);
            }
        }
        std::vector<int> un2 = unusable;
        un2.insert(un2.end(), bodies.begin(), bodies.end());
        ManaCost per;
        int m_max = 0;
        if (trisk != nullptr)
        {
            per = *trisk->params.pay_draw_cost;
            GameState probe = own;
            while (m_max < 16 && PayMana(probe, un2, per)) { ++m_max; }
        }
        const int b = static_cast<int>(bodies.size());
        const int lib = static_cast<int>(own.players[0].library.size());
        const int n_max = std::min(b + m_max, lib);
        for (int n = 1; n <= n_max; ++n)
        {
            const int k  = std::min(n, b);
            const int mm = n - k;
            Option o;
            o.label = (k > 0 ? azami_name + ": tap " + std::to_string(k) + " " + sub + (k == 1 ? "" : "s") : std::string())
                    + (k > 0 && mm > 0 ? " + " : "")
                    + (mm > 0 ? trisk_name + " x" + std::to_string(mm) : std::string())
                    + " -- draw " + std::to_string(n);
            o.pay = [k, mm, bodies, per, un2, sub](GameState& g)
            {
                int drawn = 0;
                for (int num : bodies)
                {
                    if (drawn >= k) { break; }
                    const int i = BfIndex(g, num);
                    if (i < 0) { continue; }
                    Permanent& q = g.battlefield[static_cast<std::size_t>(i)];
                    if (q.tapped || !PermCountsAsSubtype(q, sub)) { continue; }
                    q.tapped = true;
                    ++drawn;
                }
                for (int j = 0; j < mm; ++j)
                {
                    if (!PayMana(g, un2, per)) { break; }
                    ++drawn;
                }
                TrickDraw(g, 0, drawn);
            };
            o.answerable = true;
            GameState after = own;
            o.pay(after);
            o.pay_active = TapProjections(TapsOf(own, after));
            out.push_back(std::move(o));
        }
    }
}

// The windows section 6 may need during the other side's coming turn.
unsigned OwnActionWindows(const GameState& own)
{
    const unsigned aa = WindowBit(Window::AfterAttackers), es = WindowBit(Window::EndStep),
                   ac = WindowBit(Window::AfterCast);
    unsigned m = 0;
    bool replacer = false;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr) { continue; }
        if (d->params.cycle_draw_exile_shared_type_freecast) { replacer = true; }
        if (IsSacDrawLand(d) && !p.tapped) { m |= es; }
        // W1-1 F: an Azami (with any untapped body of its subtype) or a Triskaidekaphile -- the (f) end-step draw.
        if (d->params.pay_draw_cost.has_value()) { m |= es; }
        if (!d->params.tap_subtype_draw_subtype.empty())
        {
            for (const Permanent& q : own.battlefield)
            {
                if (q.controller_index == 0 && !q.tapped && PermCountsAsSubtype(q, d->params.tap_subtype_draw_subtype))
                { m |= es; break; }
            }
        }
    }
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (d == nullptr) { continue; }
        if (d->params.cycling_cost.has_value()) { m |= es | (replacer ? ac : 0u); }
        if (IsSink(d)) { m |= aa | es; }
        if (d->params.archive_trap_free_if_opponent_searched && EotArchiveTrapOn()) { m |= es; }   // STAGE-2 MILL M-C2
    }
    return m | EotWindows(own);   // W3-EOT: the classifier's instants (end step) and the flash family (after attackers, end)
}

// W3-X: the end-of-turn X spells and the own-instant families (section 6c, its own file); the re-priority menu.
#include "XSpellWindow.inc"

// The windows our counters may need during the other side's coming turn.
unsigned CounterWindows(const GameState& own)
{
    unsigned m = 0;
    const unsigned ac = WindowBit(Window::AfterCast);
    for (const Card& h : own.players[0].hand)
    {
        if (HandCounterKind(Def(h)) != CtrKind::None || IsHexcatcher(h)) { m |= ac; break; }
    }
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        if (IsHexcatcher(p.card) || IsWanderer(p.card)) { m |= ac; }
        if (IsRangerCaptain(p.card)) { m |= ac | WindowBit(Window::DrawStep) | WindowBit(Window::BeginCombat); }
    }
    return m;
}

// ---- 7. MODAL SPELLS (P4 = R6; docs/design/duel-control-response-architecture.md section 8) --------------------------
// Cryptic Command, Archmage's Charm, Sublime Epiphany, Dawn Charm: every legal PLAN (core/ModalSpell.h
// EnumerateModalPlans: subset x per-mode target, sound folds only) is its own searched option; the driver offers pass
// beside them and pass wins ties. One shared enumerator with the own-turn search (TurnSolver CollectActions).
// THE WINDOWS (design 8.4): AfterCast -- every plan, the counter subsets included (the window's spell is the counter
// target); the draw step, beginning of combat, after attackers, after blockers and the end step -- the non-counter
// plans. Dawn Charm's fog only before combat damage (the four pre-damage windows and an after-cast window before
// combat); after combat damage it prevents nothing.
// THE SPLIT OF ONE PLAN across the two states: the counter is Option::counter (the driver moves the spell); the
// bounce of an opposing permanent, the tap, the fog -> `resolve` (active state, the shared resolver with the responder
// as player 1); our draw and our token copy -> `resolve_own` (our state) plus the copy's projection in `resolve`.
// W3-MODAL (R6/R8, on P4): our OWN permanent is a bounce target too (resolve_own bounces it in our state; recasting
// it the same turn needs it in our hand, which resolve_own gives), the active side is a draw target, decking or not
// (review: the decking-only narrowing is the default-OFF lever MTG_MODAL_OPP_DRAW_DECKING_ONLY), and the steal is live
// (C8: MsgKind::Steal carries the control change).
// STATED PARTIALS (each a later package, never a silent gap): the split's library patch for the active side's draw (a
// counted window-patch GAP until R4), our own turn's answer drawing the responder (its draw lives in the responder's state: an answer has no own-state
// closure until R3), a token copy's own enter trigger (P5 pins Gearhulk/Snapcaster), and "counter target spell that
// targets you" as our own turn's ANSWER (the answered Option carries no player targets yet). At cap 2 nothing acts
// between the cast and the resolution but a counter, so 608.2b across the two states needs no cross-check.
// W1-6: a modal card with a printed {X} (Drown in Dreams) is NOT a responder here -- these windows pay the printed cost
// with X = 0, which makes its {X} modes do nothing. Its off-turn cast (X searched at the opponent's end step) is the
// W3 X-instant family (W3-X, deferred); its own-turn cast is the engine's modal-X fan.
bool IsModalCard(const CardDefinition* d)
{
    return d != nullptr && !d->params.modal_modes.empty() && d->card.IsInstant() && !d->card.m_mana_cost.has_x;
}

// W3-MODAL: would "target player draws n" at the active side (player 0 of `active`) deck it? Its library COUNT is public
// (the split's scratch holds a sample of the right size), so this reads nothing hidden. Read only under the default-OFF
// lever MTG_MODAL_OPP_DRAW_DECKING_ONLY (EngineFlags.h).
bool ModalDecks(const GameState& active, int n)
{
    return n > 0 && static_cast<int>(active.players[0].library.size()) < n;
}

// Does the stack entry `e` target player `player` (an index of the state it lives in)? Its Target list, or a fixed
// burn pin's first target (0 = the caster's opponent, -1 = the caster).
bool SpellTargetsPlayer(const StackEntry& e, int player)
{
    for (const Target& t : e.targets) { if (t.type == Target::Type::Player && t.player_index == player) { return true; } }
    FixedBurnPin pin;
    if (DecodeFixedBurnPin(e.tutor_target, pin))
    {
        if (pin.first == 0 && player != e.controller_index) { return true; }
        if (pin.first == -1 && player == e.controller_index) { return true; }
    }
    return false;
}

bool ModalFogLive(const duelresp::MenuCtx& c)
{
    switch (c.window)
    {
        case Window::DrawStep:
        case Window::BeginCombat:
        case Window::AfterAttackers:
        case Window::AfterBlockers: return true;
        // An after-cast window in the second main phase / the end: combat damage is over. Unknown phase -> offered.
        case Window::AfterCast:
            return c.active != nullptr && c.active->phase != Phase::PostCombatMain && c.active->phase != Phase::Ending;
        default: return false;
    }
}

void ModalOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, const std::vector<int>& gone,
                  std::vector<Option>& out)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool after_cast = c.window == Window::AfterCast && c.site != nullptr && c.site->spell != nullptr;
    SpellFacts f;
    if (after_cast)
    {
        const StackEntry& e = *c.site->spell;
        f = FactsOf(X, 0, Def(e.source), e.chosen_x.value_or(0));   // X cast it: player 0 of X
    }
    const bool fog_live = ModalFogLive(c);
    // W3-MODAL (C9, design 9): an S1 TRIGGER point (a native cast trigger / an inline trigger of the active side) is
    // Sublime Epiphany's "counter target activated or triggered ability" target. Only plans holding that mode are offered
    // there (the other plans belong to the windows). NAMED DEFERRAL C9-OPEN: GenericWindowY still returns before the
    // menu at every S1 kind ("S1 points have empty menus for now"); opening them is R3b's ("S1 trigger points open an
    // exchange when a menu names them"), so this branch is unreachable until then. The engine's CastTrigger site already
    // skips a countered trigger (GameEngine.cpp, W3-MODAL); the InlineTrigger sites do not read site.countered yet.
    const bool s1_trigger = c.site != nullptr && c.site->object != nullptr
                         && (c.site->kind == duelhook::PrioritySite::Kind::CastTrigger
                             || c.site->kind == duelhook::PrioritySite::Kind::InlineTrigger)
                         && c.site->object->controller_index == 0;
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsModalCard(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // copies: identical
        names.push_back(h.m_name.str());
        const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);   // WP-C1: our reducers
        if (!CanPayLive(own, unusable, cost)) { continue; }
        ModalCtx mc;
        mc.controller = 1;                  // we are player 1 of the active state
        mc.human = c.human;
        // W3-MODAL (R6; review): "target player draws" at the ACTIVE side (Archmage's Charm 2, Sublime 1) is SEARCHED
        // beside our own draw, decking or not (the active side really draws: its own state, its own library). The
        // decking-only restriction -- offered only when the active side's library (a public COUNT) holds fewer cards
        // than the draw -- is the design's 8.3 LOSSY narrowing: the default-OFF lever MTG_MODAL_OPP_DRAW_DECKING_ONLY
        // (EngineFlags.h; the own-turn enumerator reads the same reader), pending data + the USER. A human always sees
        // both. It resolves in the active state (TrickDraw on player 0). SPLIT: the window runs on the responder's
        // scratch of the active state, whose library is a SAMPLE, so the taken draw's patch cannot carry the library
        // and StatePatchOf names it (window patch GAP "p0.library", counted by NoteGap: never silent) until R4's
        // window_x_op runs the closure on the active side's real state.
        mc.opp_draw = c.human || !ModalOppDrawDeckingOnly() || ModalDecks(X, d->params.modal_target_player_draws);
        mc.bounce_sides = 3;                // W3-MODAL: our own permanents too (resolve_own below; design 8.2)
        mc.allow_steal = true;              // W3-MODAL: C8 (a control change crosses the channel: MsgKind::Steal)
        mc.spell_target = after_cast && f.def != nullptr;
        mc.spell_uncounterable = mc.spell_target && f.uncounterable;
        mc.spell_targets_caster = mc.spell_target && SpellTargetsPlayer(*c.site->spell, 1);
        mc.ability_target = s1_trigger;   // W3-MODAL (C9)
        std::vector<ModalPlan> plans;
        EnumerateModalPlans(X, *d, mc, plans);
        const int hn = h.m_number;
        const CardDefinition* dd = d;
        for (const ModalPlan& mp : plans)
        {
            if (s1_trigger)   // W3-MODAL (C9): only the counter-ability plans at a trigger point
            {
                bool ca = false;
                for (std::size_t i = 0; i < d->params.modal_modes.size(); ++i)
                { if (mp.Has(static_cast<int>(i)) && d->params.modal_modes[i] == ModalMode::CounterAbility) { ca = true; } }
                if (!ca) { continue; }
            }
            unsigned x_modes = 0, own_modes = 0;
            bool counter = false, fog = false, copy = false;
            int copy_own = 0;
            int opp_draw_n = 0;      // W3-MODAL: the active side draws (TargetPlayerDraws at player 1 = our opponent)
            int own_bounce = 0;      // W3-MODAL: our own permanent bounced (its number in OUR state)
            for (std::size_t i = 0; i < d->params.modal_modes.size(); ++i)
            {
                if (!mp.Has(static_cast<int>(i))) { continue; }
                const ModalMode m = d->params.modal_modes[i];
                if (ModalModeCounters(m)) { counter = true; continue; }
                if (m == ModalMode::TargetPlayerDraws && mp.tgt[i] == 1)
                { opp_draw_n += d->params.modal_target_player_draws; continue; }
                if (m == ModalMode::YouDraw || m == ModalMode::TargetPlayerDraws) { own_modes |= 1u << i; continue; }
                if ((m == ModalMode::BouncePermanent || m == ModalMode::BounceNonland) && mp.tgt[i] >= kProjBase
                    && ModalBfIndexOf(X, mp.tgt[i]) >= 0
                    && X.battlefield[static_cast<std::size_t>(ModalBfIndexOf(X, mp.tgt[i]))].controller_index == 1)
                {
                    // Our own permanent's projection: the shared resolver bounces it in the active state (x_modes: the
                    // channel's Bounce then finds it already in our hand -- a no-op), and resolve_own bounces the real one
                    // in our state at once, so our later responses this turn cannot tap or sacrifice it.
                    own_bounce = mp.tgt[i] - kProjBase;
                }
                if (m == ModalMode::TokenCopyOwnCreature)
                {
                    copy = true;
                    copy_own = mp.tgt[i] - kProjBase;
                    if (std::find(gone.begin(), gone.end(), copy_own) != gone.end()) { copy_own = 0; }
                    continue;
                }
                if (m == ModalMode::PreventAllCombatDamage) { fog = true; }
                x_modes |= 1u << i;
            }
            if (counter && !after_cast && !s1_trigger) { continue; }
            if (fog && !fog_live) { continue; }   // a fog after combat damage prevents nothing
            if (copy && copy_own <= 0) { continue; }
            Option o;
            o.label = h.m_name.str() + " (" + ModalPlanLabel(X, *d, mp, 1) + ")"
                    + (counter ? " -> " + SpellLabel(f) : std::string());
            o.spell_def = d;
            o.spell_number = hn;
            o.cast_def = d;   // P11: a modal cast is a spell (DropLockedCasts: none while the active side is cast-locked)
            // (at an S1 trigger point the driver counters the SITE's object -- site.countered -- and moves nothing: an
            // ability is not a card; W3-MODAL C9, wired with R3b's opening)
            if (counter) { o.counter = Option::Counter::Graveyard; }
            o.pay = [hn, cost, unusable, dd](GameState& g)
            {
                std::vector<Card> gy;
                if (!TakeFromHand(g, hn, gy)) { return; }
                (void)PayMana(g, unusable, cost);
                for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                FireOnCastTriggers(g, *dd, cost.ManaValue());
            };
            GameState after = own;
            o.pay(after);
            o.pay_active = TapProjections(TapsOf(own, after));
            // Our own-state part: the draw(s) and the token copy (a copy of OUR permanent, in our state).
            const int you_draw = (own_modes != 0)
                ? [&]() { int k = 0;
                          for (std::size_t i = 0; i < d->params.modal_modes.size(); ++i)
                          {
                              if ((own_modes & (1u << i)) == 0) { continue; }
                              k += d->params.modal_modes[i] == ModalMode::YouDraw ? d->params.modal_you_draw
                                                                                   : d->params.modal_target_player_draws;
                          }
                          return k; }()
                : 0;
            if (you_draw > 0 || copy || own_bounce > 0)
            {
                const std::string nm = d->card.m_name.str();
                o.resolve_own = [you_draw, copy_own, own_bounce, nm](GameState& g)
                {
                    // Printed order (CR 608.2c): Cryptic / Sublime list the bounce before the copy and the draws.
                    if (own_bounce > 0)   // W3-MODAL: our own permanent to our hand (no-op if it already left)
                    {
                        const int i2 = BfIndex(g, own_bounce);
                        if (i2 >= 0) { (void)ReturnPermanentToOwnersHand(g, i2, nm); (void)SweepOrphanedAuras(g); }
                    }
                    if (copy_own > 0)
                    {
                        const int i2 = BfIndex(g, copy_own);
                        if (i2 >= 0) { const Card src = g.battlefield[static_cast<std::size_t>(i2)].card; CreateTokenCopyOfCard(g, 0, src); }
                    }
                    if (you_draw > 0) { TrickDraw(g, 0, you_draw); }
                };
            }
            // The active-state part: the opposing bounce, the tap, the fog (the shared resolver, we are player 1), and
            // the token copy's projection.
            std::function<void(GameState&)> project;
            if (copy)
            {
                GameState with_copy = own;
                const int i2 = BfIndex(with_copy, copy_own);
                if (i2 >= 0) { const Card src = with_copy.battlefield[static_cast<std::size_t>(i2)].card; CreateTokenCopyOfCard(with_copy, 0, src); }
                project = PutResolve(own, with_copy, -1, false);
            }
            if (x_modes != 0 || project || opp_draw_n > 0)
            {
                const ModalPlan plan = mp;
                o.resolve = [dd, plan, x_modes, project, opp_draw_n](GameState& g)
                {
                    if (x_modes != 0) { ResolveModalSpell(g, 1, *dd, plan, dd->card.m_name.str(), x_modes); }
                    if (project) { project(g); }
                    // W3-MODAL: the active side draws in its own (active) state -- player 0 there. Printed order puts
                    // "target player draws" last on both cards, after the bounce / copy above.
                    if (opp_draw_n > 0) { TrickDraw(g, 0, opp_draw_n); }
                    if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
                };
                o.remap_spell_targets = true;
            }
            out.push_back(std::move(o));
        }
    }
}

// ---- STAGE2-DELVER C1: TORRENTIAL GEARHULK AT INSTANT SPEED ON THE OTHER SIDE'S TURN ----------------------------------
// docs/design/duel-stage2-delver.md section 5 (C1); architecture doc section 6 ("Composite = sequence"). Before this,
// PutUnsupported refused every enter trigger that records a free graveyard recast, so the flash family never offered
// Torrential Gearhulk: a Delver Counterspell / Counterspells responder could not flash it in at all, the deck's signature
// play. LEVER MTG_DUEL_GEARHULK_FLASH, DEFAULT OFF until the parent's combined build runs this file's unit test and the
// Delver sanity games: it is a COMPLETENESS fix (a legal line that was unfindable), which the repo rules ship with no
// lever once validated ("delete, don't lever") -- the flag exists only so the integration can land it dark.
//
// THE SHAPE (a collapsed composite, stated): one OPTION per (Gearhulk, recast choice). The recast choice -- decline (the
// "may") or one castable graveyard instant with one legal plan -- is made when the Gearhulk is cast rather than when its
// trigger goes on the stack: the engine's own-turn convention (the #GH recast pin rides the cast), and nothing the
// responder could learn in between changes under the model except whether the Gearhulk was countered, in which case
// the recast never happens either way. Every choice is its own searched option (pass first, as always); none is picked.
//   * AfterCast (the active side's spell on the stack): the COUNTER recasts only -- a graveyard Counterspell / Dismiss
//     (Hard) or Memory Lapse (LibraryTop) legal against that spell (CounterLegal), and every modal plan holding a counter
//     mode (Cryptic Command, Sublime Epiphany: mc.spell_target). The option carries the counter (Option::counter, the
//     window's object), so the driver counters the spell exactly as a hand counter would. The non-counter recasts are
//     offered at the later windows, as the flash family offers a plain flash creature (AfterAttackers / EndStep).
//   * AfterAttackers (the active side attacked) and EndStep: decline (a flash 5/6) and every modal plan WITHOUT a
//     counter mode.
//   * Modes the two-state split carries: draws (ours: resolve_own; the active side's: resolve, as ModalOptions),
//     tapping the active side's creatures and bouncing ITS permanents (resolve, the shared resolver with us as player
//     1). NOT OFFERED (stated partials, each a later package): a recast that bounces OUR permanent or token-copies a
//     creature (the copy's own enter trigger, e.g. a second Gearhulk recast, needs the follow-up shape: R7), Fact or
//     Fiction (its pile pin does not ride the recast yet: ResolveEtbGyFreeCast passes no tutor pin), a TAX recast
//     (Spell Pierce: the active side's payment choice on a composite), a steal, a counter-ability plan.
// THE MODEL'S APPROXIMATION (stated): the active side answers the Gearhulk SPELL only. In the rules it could instead let
// the Gearhulk resolve and answer the recast; countering the Gearhulk dominates that for a hard counter (it stops both),
// but a NONCREATURE-only answer (Spell Pierce, Vodalian Hexcatcher) could hit the recast and cannot hit the Gearhulk --
// that answer is not offered here (in our favour; R7's object sequence removes it).
// Resolution, our state: the Gearhulk enters through the flash family's own PutFromHand, its recorded recast
// (g_pending_etb_free_casts, kGyRecast) is dropped because this option performs the recast itself, then the recast card
// -- the most recent copy of that name still in our graveyard (gone by then = an illegal target, CR 608.2b: nothing) --
// is cast (cast triggers fire), its own-state modes resolve, and it is EXILED (Gearhulk's rider). The active state gets
// the Gearhulk's projection (PutResolve) and the recast's active-state modes.
bool GearhulkFlashOn() { return EnvOn("MTG_DUEL_GEARHULK_FLASH"); }   // per menu: a unit test toggles it

bool IsGearhulkCard(const CardDefinition* d)
{
    return d != nullptr && d->card.IsCreature() && d->params.etb_cast_instant_from_graveyard_free
        && !PutUnsupportedOtherThanRecast(*d);
}

unsigned GearhulkWindows(const GameState& own)
{
    if (!GearhulkFlashOn()) { return 0; }
    for (const Card& h : own.players[0].hand)
    {
        if (IsGearhulkCard(Def(h)))
        {
            return WindowBit(Window::AfterCast) | WindowBit(Window::AfterAttackers) | WindowBit(Window::EndStep);
        }
    }
    return 0;
}

struct GearhulkRecast
{
    const CardDefinition* def = nullptr;   // null = decline
    std::string name;
    std::string label;
    bool modal = false;
    ModalPlan plan;
    unsigned x_modes = 0;                  // modes resolved in the active state (the shared resolver, we are player 1)
    int own_draw = 0;                      // our draws (YouDraw, "target player draws" at us, Dismiss's draw)
    int opp_draw = 0;                      // the active side's draws
    bool counter = false;
    Option::Counter dest = Option::Counter::None;
};

std::vector<GearhulkRecast> GearhulkRecasts(const duelresp::MenuCtx& c, bool after_cast, const SpellFacts& f)
{
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    std::vector<GearhulkRecast> out;
    if (!after_cast) { out.push_back(GearhulkRecast{}); }   // decline: a plain flash 5/6
    const int x_gy = static_cast<int>(X.players[0].graveyard.size());
    std::vector<std::string> names;
    for (const Card& gc : own.players[0].graveyard)
    {
        const CardDefinition* d = Def(gc);
        if (d == nullptr || !d->card.IsInstant() || d->card.m_mana_cost.has_x) { continue; }
        if (std::find(names.begin(), names.end(), gc.m_name.str()) != names.end()) { continue; }   // copies: identical
        names.push_back(gc.m_name.str());
        if (!d->params.modal_modes.empty())
        {
            ModalCtx mc;
            mc.controller = 1;                  // we are player 1 of the active state
            mc.human = c.human;
            mc.opp_draw = c.human || !ModalOppDrawDeckingOnly() || ModalDecks(X, d->params.modal_target_player_draws);
            mc.spell_target = after_cast;
            mc.spell_uncounterable = after_cast && f.uncounterable;
            mc.bounce_sides = 2;                // the active side's permanents only (our own: not offered, above)
            mc.allow_steal = false;
            mc.allow_copy = false;
            std::vector<ModalPlan> plans;
            EnumerateModalPlans(X, *d, mc, plans);
            for (const ModalPlan& mp : plans)
            {
                GearhulkRecast r;
                r.def = d;
                r.name = gc.m_name.str();
                r.modal = true;
                r.plan = mp;
                bool carried = true;
                for (std::size_t i = 0; i < d->params.modal_modes.size() && carried; ++i)
                {
                    if (!mp.Has(static_cast<int>(i))) { continue; }
                    const ModalMode m = d->params.modal_modes[i];
                    if (m == ModalMode::CounterSpell) { r.counter = true; continue; }
                    if (m == ModalMode::YouDraw) { r.own_draw += d->params.modal_you_draw; continue; }
                    if (m == ModalMode::TargetPlayerDraws)
                    {
                        (mp.tgt[i] == 1 ? r.opp_draw : r.own_draw) += d->params.modal_target_player_draws;
                        continue;
                    }
                    if (m == ModalMode::TapAllOppCreatures) { r.x_modes |= 1u << i; continue; }
                    if ((m == ModalMode::BouncePermanent || m == ModalMode::BounceNonland)
                        && ModalBfIndexOf(X, mp.tgt[i]) >= 0
                        && X.battlefield[static_cast<std::size_t>(ModalBfIndexOf(X, mp.tgt[i]))].controller_index == 0)
                    { r.x_modes |= 1u << i; continue; }
                    carried = false;   // a mode the split does not carry (above)
                }
                if (!carried || r.counter != after_cast) { continue; }
                if (r.counter) { r.dest = Option::Counter::Graveyard; }
                r.label = r.name + " (" + ModalPlanLabel(X, *d, mp, 1) + ")";
                out.push_back(std::move(r));
            }
            continue;
        }
        if (!after_cast) { continue; }   // a non-modal non-counter instant (Fact or Fiction): not offered (above)
        const CtrKind k = HandCounterKind(d);
        if ((k != CtrKind::Hard && k != CtrKind::LibraryTop) || !CounterLegal(k, d, f, x_gy)) { continue; }
        GearhulkRecast r;
        r.def = d;
        r.name = gc.m_name.str();
        r.counter = true;
        r.dest = DestOf(k);
        r.own_draw = k == CtrKind::Hard ? d->params.draw : 0;   // Dismiss
        r.label = r.name;
        out.push_back(std::move(r));
    }
    return out;
}

// STAGE2-DELVER C4 (R7-lite; docs/design/duel-stage2-delver.md section 5): THE GEARHULK AS TWO OBJECTS. C1 collapses the
// Gearhulk and its recast into one option, so the other side can answer only the Gearhulk spell: a noncreature-only
// answer (Spell Pierce, Vodalian Hexcatcher, Mausoleum Wanderer) can never hit the recast, and a counter aimed at the
// recast is unfindable. With MTG_DUEL_GEARHULK_OBJECTS (DEFAULT OFF, read per menu; it needs MTG_DUEL_GEARHULK_FLASH) the
// window offers ONE option per Gearhulk -- the creature spell, no counter -- whose resolution pushes the recast as the
// exchange's FOLLOW-UP (Option::on_resolve_push, DuelExchange.h 3.2): a choice node of the Gearhulk's controller over
// {decline (push_may: the "may"), every GearhulkRecasts choice}, never a pick. A chosen recast is a real SPELL object of
// ours (spell_def = the recast card): it goes on the stack above whatever is left, the other side receives priority
// and may counter it with anything that counters a spell, and it resolves (or not) on its own. Its card moves from our
// graveyard to Player::casting as it is cast (its `pay`; the driver's CastToStack reads the hand only) and leaves with
// Leave::ExileIfGraveyard ("if that spell would be put into your graveyard, exile it instead": resolved or countered
// to the graveyard -> exile; a Remand or Memory Lapse of it still returns it to hand / library top).
// SIMPLIFICATION (stated): the enters trigger itself is not an object (the recast is chosen as the trigger resolves,
// with nothing in between): Sublime's counter-ability mode cannot hit the trigger. The recast set is C1's
// (GearhulkRecasts: the counter recasts when the window is after a cast, else the non-counter modal plans), and a counter
// recast targets the window's object (ordinal 0; it fizzles if that is gone by then, CR 608.2b -- the driver's check).
bool GearhulkObjectsOn() { return EnvOn("MTG_DUEL_GEARHULK_OBJECTS"); }   // per menu: a unit test toggles it

// The Gearhulk enters in our state: from the graveyard (the flash body's legacy shape put it there) to the battlefield;
// its recorded recast is dropped (the recast is this option's own choice: C1's collapse or C4's follow-up).
bool GearhulkEnters(GameState& g, int hn)
{
    Player& me = g.players[0];
    auto it = std::find_if(me.graveyard.rbegin(), me.graveyard.rend(), [hn](const Card& x) { return x.m_number == hn; });
    if (it == me.graveyard.rend()) { return false; }
    me.hand.push_back(*it);
    me.graveyard.erase(std::next(it).base());
    PutFromHand(g, hn, false);   // it enters (the flash family's entry)
    g_pending_etb_free_casts.erase(
        std::remove_if(g_pending_etb_free_casts.begin(), g_pending_etb_free_casts.end(),
                       [hn](const PendingEtbFreeCast& p) { return p.kind == PendingEtbFreeCast::kGyRecast && p.source.m_number == hn; }),
        g_pending_etb_free_casts.end());
    return true;
}

// The recast follow-ups, built from the post-resolution states (`owner`: our state, player 0; `active`: X's, we are 1).
std::vector<Option> GearhulkRecastObjects(const GameState& active, const GameState* owner, bool after_cast,
                                          const SpellFacts& f, bool human, Window w)
{
    std::vector<Option> out;
    if (owner == nullptr) { return out; }
    duelresp::MenuCtx mc;
    mc.window = w;
    mc.active = &active;
    mc.owner = owner;
    mc.human = human;
    for (const GearhulkRecast& r : GearhulkRecasts(mc, after_cast, f))
    {
        if (r.def == nullptr) { continue; }   // decline: the follow-up node's own "may"
        int rn = 0;   // the most recent copy of the name in our graveyard (copies are identical)
        for (auto it = owner->players[0].graveyard.rbegin(); it != owner->players[0].graveyard.rend(); ++it)
        {
            if (it->m_name.str() == r.name) { rn = it->m_number; break; }
        }
        if (rn == 0) { continue; }
        Option o;
        o.label = "Torrential Gearhulk recast " + r.label + (r.counter ? " -> " + SpellLabel(f) : std::string());
        o.spell_def = r.def;
        o.spell_number = rn;
        o.cast_def = r.def;
        o.card_number = rn;
        o.leave = Option::Leave::ExileIfGraveyard;
        if (r.counter)
        {
            o.counter = r.dest;
            o.counter_target = 0;
        }
        const CardDefinition* rd = r.def;
        o.pay = [rn, rd](GameState& g)   // cast without paying its mana cost: the card to the stack, the cast triggers
        {
            Player& me = g.players[0];
            auto it = std::find_if(me.graveyard.begin(), me.graveyard.end(), [rn](const Card& x) { return x.m_number == rn; });
            if (it == me.graveyard.end()) { return; }
            me.casting.push_back(*it);
            me.graveyard.erase(it);
            const duelhook::OffTurnOwnCastScope offturn;
            FireOnCastTriggers(g, *rd, 0);
        };
        if (r.own_draw > 0)
        {
            const int k = r.own_draw;
            o.resolve_own = [k](GameState& g) { TrickDraw(g, 0, k); };
        }
        const unsigned x_modes = r.modal ? r.x_modes : 0u;
        const int opp_draw = r.opp_draw;
        if (x_modes != 0 || opp_draw > 0)
        {
            const ModalPlan plan = r.plan;
            o.resolve = [rd, plan, x_modes, opp_draw](GameState& g)
            {
                if (x_modes != 0) { ResolveModalSpell(g, 1, *rd, plan, rd->card.m_name.str(), x_modes); }
                if (opp_draw > 0) { TrickDraw(g, 0, opp_draw); }
                if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
            };
            o.remap_spell_targets = x_modes != 0;
        }
        out.push_back(std::move(o));
    }
    return out;
}

void GearhulkFlashOptions(const duelresp::MenuCtx& c, const std::vector<int>& unusable, std::vector<Option>& out)
{
    if (!GearhulkFlashOn() || c.active == nullptr || c.owner == nullptr) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const bool after_cast = c.window == Window::AfterCast && c.site != nullptr && c.site->spell != nullptr;
    const bool attacked = c.site != nullptr && c.site->atk_idx != nullptr && !c.site->atk_idx->empty();
    if (!after_cast && c.window != Window::EndStep && !(c.window == Window::AfterAttackers && attacked)) { return; }
    SpellFacts f;
    if (after_cast)
    {
        const StackEntry& e = *c.site->spell;
        f = FactsOf(X, 0, Def(e.source), e.chosen_x.value_or(0));   // X cast it: player 0 of X
        if (f.def == nullptr) { return; }
    }
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* gh = Def(h);
        if (!IsGearhulkCard(gh) || !CreatureHasFlashNow(own, 0, *gh)) { continue; }
        const ManaCost cost = EffectiveSpellCostFor(*gh, own, 0);   // WP-C1: Sapphire Medallion discounts it
        if (!CanPayLive(own, unusable, cost, /*for_creature=*/true)) { continue; }
        const int hn = h.m_number;
        const PayBody body = [hn, cost, unusable, gh](GameState& g)
        {
            if (!PayMana(g, unusable, cost, /*for_creature=*/true)) { return false; }
            std::vector<Card> gy;
            if (!TakeFromHand(g, hn, gy)) { return false; }
            for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
            const duelhook::OffTurnOwnCastScope offturn;
            FireOnCastTriggers(g, *gh, cost.ManaValue());
            return true;
        };
        GameState after;
        if (!Simulate(own, body, after)) { continue; }   // unpayable: not a legal action
        if (GearhulkObjectsOn())   // STAGE2-DELVER C4: the Gearhulk, then its recast as a follow-up object (above)
        {
            Option o;
            o.label = h.m_name.str() + " (flash; the recast is a follow-up)";
            o.spell_def = gh;
            o.spell_number = hn;
            o.cast_def = gh;
            o.pay = Committed(body);
            o.pay_active = TapProjections(TapsOf(own, after));
            o.resolve_own = [hn](GameState& g)
            {
                if (GearhulkEnters(g, hn)) { (void)SbaKillDeadCreatures(g, "duel response (own state)"); }
            };
            GameState resolved = after;
            o.resolve_own(resolved);
            const std::function<void(GameState&)> project = PutResolve(own, resolved, hn, false);
            o.resolve = [project](GameState& g)
            {
                if (project) { project(g); }
                if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
            };
            o.remap_spell_targets = true;
            const bool human = c.human;
            const Window w = c.window;
            o.on_resolve_push = [after_cast, f, human, w](const GameState& active, const GameState* owner)
            { return GearhulkRecastObjects(active, owner, after_cast, f, human, w); };
            o.push_decider = -1;   // the Gearhulk's controller (us)
            o.push_may = true;     // "you may cast"
            out.push_back(std::move(o));
            break;   // copies of the Gearhulk in hand: identical
        }
        for (const GearhulkRecast& r : GearhulkRecasts(c, after_cast, f))
        {
            Option o;
            o.label = h.m_name.str() + " (flash; " + (r.def == nullptr ? std::string("decline the recast")
                                                                        : "recast " + r.label) + ")"
                    + (after_cast ? " -> " + SpellLabel(f) : std::string());
            o.spell_def = gh;
            o.spell_number = hn;
            o.cast_def = gh;
            o.counter = r.counter ? r.dest : Option::Counter::None;
            o.pay = Committed(body);
            o.pay_active = TapProjections(TapsOf(own, after));
            const std::string rname = r.name;
            const CardDefinition* rd = r.def;
            const int own_draw = r.own_draw;
            o.resolve_own = [hn, rname, rd, own_draw](GameState& g)
            {
                Player& me = g.players[0];
                // It enters; this option performs the recast itself, so its recorded recast is dropped (GearhulkEnters).
                if (!GearhulkEnters(g, hn)) { return; }
                if (rd == nullptr) { return; }   // declined
                auto ri = std::find_if(me.graveyard.rbegin(), me.graveyard.rend(),
                                       [&rname](const Card& x) { return x.m_name.str() == rname; });
                if (ri == me.graveyard.rend()) { return; }   // the target left the graveyard (CR 608.2b): nothing
                const Card rc = *ri;
                me.graveyard.erase(std::next(ri).base());
                {
                    const duelhook::OffTurnOwnCastScope offturn;
                    FireOnCastTriggers(g, *rd, 0);   // a real (free) cast
                }
                if (!g.stack.empty()) { ResolveOwnStack(g); }
                if (own_draw > 0) { TrickDraw(g, 0, own_draw); }
                g.exile.push_back(rc);   // "If that spell would be put into your graveyard, exile it instead."
                (void)SbaKillDeadCreatures(g, "duel response (own state)");
            };
            GameState resolved = after;
            o.resolve_own(resolved);
            const std::function<void(GameState&)> project = PutResolve(own, resolved, hn, false);
            const ModalPlan plan = r.plan;
            const unsigned x_modes = r.modal ? r.x_modes : 0u;
            const int opp_draw = r.opp_draw;
            o.resolve = [project, rd, plan, x_modes, opp_draw](GameState& g)
            {
                if (project) { project(g); }
                if (x_modes != 0 && rd != nullptr) { ResolveModalSpell(g, 1, *rd, plan, rd->card.m_name.str(), x_modes); }
                if (opp_draw > 0) { TrickDraw(g, 0, opp_draw); }
                if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
            };
            o.remap_spell_targets = true;
            out.push_back(std::move(o));
        }
        break;   // copies of the Gearhulk in hand: identical (one set of options)
    }
}

// The windows a modal card in hand needs (design 8.4).
unsigned ModalWindows(const GameState& own)
{
    unsigned m = 0;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsModalCard(d)) { continue; }
        bool counter = false, other = false;
        for (ModalMode mm : d->params.modal_modes) { (ModalModeCounters(mm) ? counter : other) = true; }
        if (counter || other) { m |= WindowBit(Window::AfterCast); }
        if (other)
        {
            m |= WindowBit(Window::DrawStep) | WindowBit(Window::BeginCombat) | WindowBit(Window::AfterAttackers)
               | WindowBit(Window::AfterBlockers) | WindowBit(Window::EndStep);
        }
    }
    return m;
}

// As the ACTIVE side (our own turn): a modal counter answering the responder's spell -- every plan with a counter mode
// (the other modes resolve in our own state, the active one: the shared resolver, we are player 0). Dawn Charm's
// "targets you" counter is not offered here (stated partial: the answered Option carries no player targets).
void ModalAnswerOptions(const duelresp::CounterCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.answering == nullptr || c.answering->spell_def == nullptr) { return; }
    const GameState& act = *c.active;
    const SpellFacts f = AnsweredFacts(c, 0);
    const std::vector<int> none;
    std::vector<std::string> names;
    for (const Card& h : act.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsModalCard(d)) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
        names.push_back(h.m_name.str());
        const ManaCost cost = EffectiveSpellCostFor(*d, act, 0);
        if (!CanPayLive(act, none, cost)) { continue; }   // the exact payment (sweep 2 N1, extended at integration)
        ModalCtx mc;
        mc.controller = 0;
        mc.opp_draw = false;
        mc.bounce_sides = 3;
        mc.allow_steal = true;   // W3-MODAL: C8 (the responder's projection changes control: MsgKind::Steal crosses)
        mc.spell_target = true;
        mc.spell_uncounterable = f.uncounterable;
        std::vector<ModalPlan> plans;
        EnumerateModalPlans(act, *d, mc, plans);
        const int hn = h.m_number;
        const CardDefinition* dd = d;
        for (const ModalPlan& mp : plans)
        {
            bool counter = false;
            for (std::size_t i = 0; i < d->params.modal_modes.size(); ++i)
            { if (mp.Has(static_cast<int>(i)) && ModalModeCounters(d->params.modal_modes[i])) { counter = true; } }
            if (!counter) { continue; }   // a non-counter cast is not an answer (our own main phase casts it)
            Option o;
            o.label = h.m_name.str() + " (" + ModalPlanLabel(act, *d, mp, 0) + ") -> " + SpellLabel(f);
            o.counters_answered = !f.uncounterable;
            o.pay_active = [hn, cost, none, dd](GameState& g)
            {
                std::vector<Card> gy;
                if (!TakeFromHand(g, hn, gy)) { return; }
                (void)PayMana(g, none, cost);
                for (Card& c2 : gy) { g.players[0].graveyard.push_back(std::move(c2)); }
                FireOnCastTriggers(g, *dd, cost.ManaValue());
            };
            const ModalPlan plan = mp;
            o.resolve = [dd, plan](GameState& g)
            {
                ResolveModalSpell(g, 0, *dd, plan, dd->card.m_name.str());
                if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
            };
            out.push_back(std::move(o));
        }
    }
}

// A response that damages X can create Incinerator triggers after the spell resolves.
// Their legal targets depend on earlier hits (Blaze may kill one creature first, and
// an earlier Incinerator may kill another), so replay each target prefix on a copy.
// Each complete path becomes a normal response option for the window search.
void ExpandIncineratorTargets(const duelresp::MenuCtx& c, std::size_t begin, std::vector<Option>& out)
{
    if (c.human || !c.active->deck_tracks_noncombat_damage) { return; }
    const bool has_incinerator = std::any_of(c.active->battlefield.begin(), c.active->battlefield.end(),
        [](const Permanent& p)
        {
            if (p.controller_index != 1) { return false; }
            const CardDefinition* d = Def(p.card);
            return d != nullptr && d->params.incinerator_damage_trigger;
        });
    if (!has_incinerator) { return; }

    std::vector<Option> expanded;
    expanded.reserve(out.size() - begin);
    for (std::size_t i = begin; i < out.size(); ++i)
    {
        Option& original = out[i];
        if (!original.resolve && !original.resolve_with_departures)
        { expanded.push_back(std::move(original)); continue; }

        struct Path { std::vector<int> pins; std::string label; };
        std::vector<Path> paths;
        std::function<void(const std::vector<int>&, const std::string&)> visit;
        visit = [&](const std::vector<int>& pins, const std::string& label)
        {
            GameState trial = *c.active;
            std::vector<int> next;
            IncineratorTargetProbe probe = [&](const std::vector<int>& legal)
            {
                if (next.empty() && g_incinerator_pin_cursor == pins.size() + 1) { next = legal; }
            };
            {
                IncineratorPinScope pinned(pins);
                IncineratorTargetProbeScope probing(probe, pins, 0);
                if (original.pay_active) { original.pay_active(trial); }
                if (original.resolve_with_departures)
                {
                    std::vector<int> departed;
                    original.resolve_with_departures(trial, departed);
                }
                else { original.resolve(trial); }
            }
            if (next.empty()) { paths.push_back({ pins, label }); return; }
            for (int id : next)
            {
                std::vector<int> more = pins;
                more.push_back(id);
                visit(more, label + "; Incinerator -> " + NameOf(*c.active, id)
                    + " #" + std::to_string(id));
            }
        };
        visit({}, "");
        if (paths.size() == 1 && paths.front().pins.empty())
        {
            // X may answer the action by adding a creature before it resolves.
            // Even without a target on the menu's snapshot, that later AI
            // trigger must never call X's human target chooser.
            Option choice = std::move(original);
            if (choice.resolve)
            {
                const auto resolve = choice.resolve;
                choice.resolve = [resolve](GameState& g)
                { IncineratorAiResponseScope ai_target(1); resolve(g); };
            }
            if (choice.resolve_with_departures)
            {
                const auto resolve = choice.resolve_with_departures;
                choice.resolve_with_departures = [resolve](GameState& g, std::vector<int>& departed)
                { IncineratorAiResponseScope ai_target(1); resolve(g, departed); };
            }
            expanded.push_back(std::move(choice));
            continue;
        }
        for (const Path& path : paths)
        {
            Option choice = original;
            if (paths.size() > 1) { choice.label += path.label; }
            if (choice.resolve)
            {
                const auto resolve = choice.resolve;
                choice.resolve = [resolve, pins = path.pins](GameState& g)
                {
                    IncineratorAiResponseScope ai_target(1);
                    IncineratorPinScope pinned(pins);
                    resolve(g);
                };
            }
            if (choice.resolve_with_departures)
            {
                const auto resolve = choice.resolve_with_departures;
                choice.resolve_with_departures = [resolve, pins = path.pins](GameState& g, std::vector<int>& departed)
                {
                    IncineratorAiResponseScope ai_target(1);
                    IncineratorPinScope pinned(pins);
                    resolve(g, departed);
                };
            }
            expanded.push_back(std::move(choice));
        }
    }
    out.erase(out.begin() + static_cast<std::ptrdiff_t>(begin), out.end());
    out.insert(out.end(), std::make_move_iterator(expanded.begin()), std::make_move_iterator(expanded.end()));
}

// ---- CHAIN LIGHTNING'S COPY (OpponentResponses.h) --------------------------------------------------------------------
// {R}{R} from the sources of player 0 of `g` that are usable (not in `unusable`): the shared payment (which sources is
// the standing mana-payment exemption), or the executor's real payer when the flat pool cannot express the payment (a
// filter land: AvailableManaPool models Cascade Bluffs' {U} -> {R}{R} as one wild). False, and `g` untouched, when it
// cannot be paid.
bool PayChainCost(GameState& g, const std::vector<int>& unusable)
{
    ManaCost rr;
    rr.red = 2;
    return PayMana(g, unusable, rr);   // the exact payment (sweep 2): the shared payer, else the direct one
}

bool CanPayChainCost(const GameState& g, const std::vector<int>& unusable)
{
    GameState trial = g;
    return PayChainCost(trial, unusable);
}

// One Chain Lightning copy controlled by `caster` (an index of `g`) resolving: its damage at `pin` (FixedBurnPin, relative
// to the caster: 0 its opponent, -1 itself, else a permanent's number). Not a cast. Its own noncombat-damage triggers are
// flushed when it finishes (they go on the stack above the next copy, which is created during this one's resolution);
// the resolving original's pending triggers are held aside meanwhile and restored as they were, so the copy does the same
// thing on the active side's real state (inside the original's resolution) and on a scratch import of it (the split).
// "An opponent lost life this turn" belongs to the ACTIVE player's opponent: a copy of the responder's that hits the
// active player does not set it.
void ResolveChainCopy(GameState& g, int caster, const CardDefinition& def, const FixedBurnPin& pin)
{
    std::vector<IncineratorDamageTrigger> held = std::move(g.pending_incinerator_damage);
    g.pending_incinerator_damage.clear();
    const int depth = g.noncombat_trigger_depth;
    g.noncombat_trigger_depth = 0;
    const bool lost0 = g.opponent_lost_life_this_turn;
    {
        NoncombatTriggerScope scope(g);
        // False = the copy fizzled (CR 608.2b): reported to the driver, whose chain then ends (t_chain_copy_resolved).
        t_chain_copy_resolved = ResolveFixedBurnPin(g, caster, def, pin, def.params.damage) ? 1 : 0;
    }
    if (caster != g.active_player_index) { g.opponent_lost_life_this_turn = lost0; }
    g.noncombat_trigger_depth = depth;
    for (IncineratorDamageTrigger& t : g.pending_incinerator_damage) { held.push_back(std::move(t)); }
    g.pending_incinerator_damage = std::move(held);
}

// The label of a copy's target in the active state `X` (the responder is player 1 there).
std::string ChainTargetLabel(const GameState& X, int caster, int target)
{
    if (target <= 0)
    {
        const int who = target == -1 ? caster : 1 - caster;
        return who == X.active_player_index ? std::string("the active player") : std::string("the responder");
    }
    const int i = BfIndex(X, target);
    if (i < 0) { return "?"; }
    const Permanent& p = X.battlefield[static_cast<std::size_t>(i)];
    std::string name = p.card.m_name.str();
    if (name.size() >= 6 && name.compare(name.size() - 6, 6, " (opp)") == 0) { name.resize(name.size() - 6); }
    return name + (p.controller_index == X.active_player_index ? " (active)" : " (responder)");
}
}  // namespace

// W3-OFF: off-turn instant removal and activations (section 7; the responder's menus and the active side's own
// after-blockers options). One include so a sibling package's edits to this file stay conflict-free.
#include "OffTurnResponses.inc"

// ---- SET6 FIX A item 5: A HELD FETCH CRACKED IN RESPONSE (2026-12-26) -------------------------------------------------
// The USER's timing model (2026-12-05): "Except for with the fetch, we cannot react on this decision at instant speed."
// A held fetch was cracked only at the end of the other side's turn (DuelRunner EndOfTurnFetchCracks), so a spell that
// takes the fetch -- Spreading Seas, a land-destruction spell targeting it, Terastodon's or a kicked Tide Shaper's enters
// trigger -- found it uncrackable: a MISSING SEARCHED OPTION (a completeness gap, not a lever). The option: at the
// after-cast window of such a spell, crack the fetch (1 life, sacrifice) for each target the duel provider's ruled
// fetch prune leaves at an off-turn crack (NarrowOnPlayFetch with t_fetch_off_turn: the land enters tapped, as at the
// end-of-turn crack -- it untaps in our untap step; a shock's life is never paid). A spell that targeted the fetch then
// has an illegal target (CR 608.2b: it does nothing to it). Stated approximation: an enters trigger chooses its targets
// as it resolves here (core/DuelResponseHooks.h EtbTrigger), so the crack is offered in response to the CREATURE SPELL
// (legal, one priority earlier: the trigger then targets what is left) rather than to its trigger after its targets
// are known. MTG_DUEL_FETCH_RESPONSE (default ON; =0 removes the option, an A/B switch only).
namespace
{
bool FetchResponseOn()
{
    static const bool on = EnvOn("MTG_DUEL_FETCH_RESPONSE", true);
    return on;
}
// nowindow (S9__Stompy__EE__02 r3 A, int13e repro): THE PUBLIC PUT RULE. DEFAULT ON; =0 restores the pin-only read of
// s9fix-rules item 5. Under nc (every duel set) the driver builds the responder's menu on the spell's PUBLIC copy
// (DuelRunner.cpp GenericWindowY: y_blind -> wire::ClearPrivateStackRiders), which clears tutor_target for Natural Order
// and every other put-tutor: WHICH creature it will find is the caster's private choice, made at resolution. So item
// 5's carrier read saw an empty carrier and never fired under nc; it could only ever fire in a non-nc game. On the
// public copy the responder decides from what it may know: the spell puts a creature card onto the battlefield (a
// put-tutor such as Natural Order, or a cast Ghalta putting creatures from hand) and the caster's HIDDEN cards (library
// and hand together: under nc which hidden card sits in which zone is a sample, so the rule reads their union and does
// not move with the sample) hold an enters-destroy creature the spell can deliver (directly, or through a from-hand
// putter it can find, Natural Order -> Ghalta -> Terastodon). The crack is then OFFERED (pass stays; the exchange
// search scores it), as for a cast Terastodon. A pinned carrier (a non-nc game) keeps item 5's exact read.
bool FetchResponsePublicPutOn()
{
    static const bool on = EnvOn("MTG_DUEL_FETCH_RESPONSE_PUBLIC_PUT", true);
    return on;
}
bool EtbDestroyCreatureDef(const CardDefinition* d)
{ return d != nullptr && d->card.IsCreature() && d->params.etb_destroy_own_noncreature_max > 0; }
bool FromHandPutterDef(const CardDefinition* d)   // Ghalta: "put any number of creature cards from your hand"
{
    return d != nullptr && d->card.IsCreature() && d->params.etb_put_creature_cards_from_hand
        && !d->params.enter_as_copy_of_creature;
}
// The public put rule above, on the active side's state `X` (under nc the driver's model: its hidden zones sampled).
bool PublicPutMayTakeFetch(const GameState& X, const StackEntry& e, const CardDefinition* d)
{
    if (d == nullptr || e.controller_index < 0 || e.controller_index >= static_cast<int>(X.players.size())) { return false; }
    const bool tutor_put = d->params.tutor_to_battlefield_single && !d->params.tutor_types.empty();
    const bool hand_put = FromHandPutterDef(d);
    if (!tutor_put && !hand_put) { return false; }
    const Player& p = X.players[static_cast<std::size_t>(e.controller_index)];
    bool tera_found = false;    // an enters-destroy creature the spell itself can deliver
    bool tera_hidden = false;   // ...one among the hidden cards at all
    bool putter_found = false;  // a from-hand putter the tutor can find
    auto scan = [&](const auto& zone)   // the library (Library) and the hand (vector<Card>)
    {
        for (const Card& c : zone)
        {
            const CardDefinition* cd = CardDatabase::Instance().LookupCached(c);
            if (cd == nullptr) { continue; }
            if (EtbDestroyCreatureDef(cd))
            {
                tera_hidden = true;
                if (hand_put || TutorPutTargetMatches(cd->card, d->params)) { tera_found = true; }
            }
            if (tutor_put && FromHandPutterDef(cd) && TutorPutTargetMatches(cd->card, d->params)) { putter_found = true; }
        }
    };
    scan(p.library);
    scan(p.hand);
    return tera_found || (tera_hidden && putter_found);
}
bool InstantFetchDef(const CardDefinition& d)   // DuelRunner's InstantFetch: zero mana, one life, sacrifice, find one
{
    const CardParams& p = d.params;
    return d.card.IsLand() && !p.fetch_land_types.empty() && p.land_search_activation_cost.has_value()
        && p.land_search_activation_cost->ManaValue() == 0 && p.land_search_activation_life_cost == 1
        && p.land_search_activation_sacrifice_self && p.land_search_count == 1;
}
bool HeldFetchUsable(const GameState& own, const Permanent& p)
{
    if (p.controller_index != 0 || p.card.m_number <= 0 || own.players[0].life <= 1) { return false; }
    const CardDefinition* d = Def(p.card);
    if (d == nullptr || !InstantFetchDef(*d) || LandNonManaAbilitiesSuppressed(own)) { return false; }
    return !LandTypeChangedToIsland(own, p);   // a Seas'd fetch has no ability (WP8)
}
// X's spell on the stack takes our fetch `num`: it targets the fetch's projection, or it is a creature spell whose
// enters trigger destroys noncreature permanents (Terastodon) or turns a land into an Island (a kicked Tide Shaper).
bool SpellTakesFetch(const duelresp::MenuCtx& c, int num, const char** why = nullptr)
{
    const char* dummy = nullptr;
    const char*& w = why != nullptr ? *why : dummy;
    w = "none";
    if (c.window != Window::AfterCast || c.site == nullptr || c.site->spell == nullptr) { w = "no-spell"; return false; }
    const StackEntry& e = *c.site->spell;
    const CardDefinition* d = Def(e.source);
    if (d != nullptr && d->card.IsCreature())
    {
        if (d->params.etb_destroy_own_noncreature_max > 0) { w = "cast-etb-destroy"; return true; }
        if (d->params.kicked_etb_target_land_island && e.source.m_name.str().find("(Kicked)") != std::string::npos)
        { w = "kicked-islandize"; return true; }
    }
    // s9fix-rules item 5 (S9__Stompy__EE__02 seq 30-32): a spell that PUTS an enters-destroy creature -- Natural Order
    // fetching Terastodon, or fetching Ghalta who puts Terastodon from hand, or a Ghalta cast doing so -- carries the
    // searched Terastodon targets on its put carrier ("<name>@TD<n>,...#K<k>", SpellEffects.h TeraPutChoicePin). The
    // put creature's enters trigger is never a cast, so before this no window opened at all and the targeted fetch was
    // destroyed. Its targets are chosen when that trigger goes on the stack, after the spell resolves; the crack is
    // offered in response to the SPELL, the cast Terastodon's own stated approximation (one priority earlier: the
    // trigger then targets what is left; the s8fix-pin re-decide re-picks the put's pinned targets on the new board).
    // A pin naming our fetch takes it; an UNPINNED put of an enters-destroy creature (its targets are picked at
    // resolution) is treated as a cast one is. Not covered: a put by an ability (Call of the Wild's activation).
    {
        std::string name, opp_pin;
        int own_k = 0;
        std::vector<int> tera;
        const std::string carrier = ImprintPutChoiceBase(e.tutor_target);
        if (SplitTeraPutChoice(carrier, name, opp_pin, own_k) && TeraOppPinTargets(opp_pin, tera))
        {
            if (std::find(tera.begin(), tera.end(), kProjBase + num) != tera.end()) { w = "put-pin"; return true; }
        }
        else if (d != nullptr && !d->card.IsCreature())
        {
            const CardDefinition* put = CardDatabase::Instance().Lookup(TeraPutChoiceName(carrier));
            if (put != nullptr && put->card.IsCreature() && put->params.etb_destroy_own_noncreature_max > 0)
            { w = "put-name"; return true; }
        }
        // nowindow: the PUBLIC copy (nc) carries no put choice at all; decide from what the responder may know.
        if (carrier.empty() && FetchResponsePublicPutOn() && c.active != nullptr && PublicPutMayTakeFetch(*c.active, e, d))
        { w = "public-put"; return true; }
    }
    const GameState& X = *c.active;
    for (const Target& t : e.targets)
    {
        if (t.type != Target::Type::Permanent || t.permanent_index < 0
            || t.permanent_index >= static_cast<int>(X.battlefield.size()))
        { continue; }
        if (X.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number == kProjBase + num)
        { w = "target"; return true; }
    }
    return false;
}
}  // namespace

unsigned FetchResponseWindows(const GameState& own)
{
    if (!FetchResponseOn()) { return 0; }
    for (const Permanent& p : own.battlefield)
    { if (HeldFetchUsable(own, p)) { return WindowBit(Window::AfterCast); } }
    return 0;
}

bool FetchResponseTraceOn()
{
    static const bool on = EnvOn("MTG_DUEL_FETCH_RESP_TRACE");   // DEFAULT OFF: log only (nowindow diagnostic)
    return on;
}

void FetchResponseMenu(const duelresp::MenuCtx& c, std::vector<Option>& out)
{
    if (!FetchResponseOn() || c.window != Window::AfterCast || c.active == nullptr || c.owner == nullptr) { return; }
    const GameState& own = *c.owner;
    const std::vector<int> gone = Gone(*c.active, own);
    const bool trace = FetchResponseTraceOn();
    const std::size_t out0 = out.size();
    for (const Permanent& p : own.battlefield)
    {
        const int num = p.card.m_number;
        // nowindow diagnostic (MTG_DUEL_FETCH_RESP_TRACE): every held fetch's gate, in order, with the carrier the menu
        // saw (empty = the spell's public copy under nc) and which rule took the fetch.
        if (trace && p.controller_index == 0 && num > 0 && Def(p.card) != nullptr && InstantFetchDef(*Def(p.card)))
        {
            const char* why = "-";
            const bool usable = HeldFetchUsable(own, p);
            const bool is_gone = std::find(gone.begin(), gone.end(), num) != gone.end();
            const bool blocked = RespActBlocked(c, p);
            const bool takes = SpellTakesFetch(c, num, &why);
            const StackEntry* e = c.site != nullptr ? c.site->spell : nullptr;
            std::fprintf(stderr, "[fetch-resp] menu spell=%s carrier='%s' fetch=%s#%d usable=%d gone=%d blocked=%d takes=%d why=%s"
                                 " public_put=%d life=%d\n",
                         e != nullptr ? e->source.m_name.str().c_str() : "?", e != nullptr ? e->tutor_target.c_str() : "",
                         p.card.m_name.str().c_str(), num, usable ? 1 : 0, is_gone ? 1 : 0, blocked ? 1 : 0, takes ? 1 : 0,
                         why, FetchResponsePublicPutOn() ? 1 : 0, own.players[0].life);
        }
        if (!HeldFetchUsable(own, p) || std::find(gone.begin(), gone.end(), num) != gone.end() || RespActBlocked(c, p)
            || !SpellTakesFetch(c, num))
        { continue; }
        const CardDefinition* d = Def(p.card);
        std::vector<std::string> cands;
        {
            // The fetch owner's crack decision, as at the end-of-turn crack (its duel provider's ruled prune, off turn).
            const bool ll0 = duelhook::t_land_life, off0 = duelhook::t_fetch_off_turn;
            const int fm0 = duelhook::t_fetch_mode;
            duelhook::t_land_life = true;
            if (duelhook::t_fetch_mode < 0) { duelhook::t_fetch_mode = 3; }
            duelhook::t_fetch_off_turn = true;
            cands = OnPlayFetchCandidates(own, 0, *d);
            NarrowOnPlayFetch(own, 0, *d, cands);
            duelhook::t_land_life = ll0;
            duelhook::t_fetch_off_turn = off0;
            duelhook::t_fetch_mode = fm0;
        }
        const std::function<void(GameState&)> sac = SacProjection(own, num);
        for (const std::string& t : cands)
        {
            GameState after = own;
            SacrificeOwn(after, num);
            std::vector<int> before;
            for (const Permanent& q : after.battlefield) { before.push_back(q.card.m_number); }
            PerformFetch(after, 0, d->params, t, LandEntryTap::ForcedTapped);
            int fresh = 0;
            for (const Permanent& q : after.battlefield)
            {
                if (q.controller_index == 0 && std::find(before.begin(), before.end(), q.card.m_number) == before.end())
                { fresh = q.card.m_number; break; }
            }
            if (fresh == 0) { continue; }   // nothing found: no option
            Option o;
            o.label = p.card.m_name.str() + " cracked in response -> " + t;
            o.obj = Option::Obj::Activated;
            o.pay_active = [sac](GameState& X) { sac(X); X.players[1].life -= 1; };
            o.resolve = PutResolve(own, after, fresh, false);
            o.pay = [num](GameState& g) { SacrificeOwn(g, num); };
            const CardParams* fp = &d->params;
            o.resolve_own = [fp, t](GameState& g) { PerformFetch(g, 0, *fp, t, LandEntryTap::ForcedTapped); };
            o.remap_spell_targets = true;
            o.drop_spell_targets.push_back(kProjBase + num);
            out.push_back(std::move(o));
        }
    }
    if (trace) { std::fprintf(stderr, "[fetch-resp] menu options=%zu\n", out.size() - out0); }
}

// ---- HELD-UP FETCH MANA (USER 2026-12-30) -----------------------------------------------------------------------------
// The USER, verbatim: "Actually if we are holding mana up and have a fetch we probably should not crack it until we commit
// to casting the spell." -- "Because, for example, if you hold up mana for Remand and your opponent casts nothing or
// nothing relevant then you would probably let the land enter tapped or use it to cast something else in which case you
// might need a different land." -- "Essentially leaving it uncracked let's you replan based on what your opponent did."
// Before this, a held fetch made NO mana at a response window: the payer (PayMana: the executor's shared / direct payer)
// taps sources and never activates a fetch, and the only window crack was FetchResponseMenu's (in response to a spell
// that takes the fetch, into a TAPPED land). So a fetch held by DuelLandTimingFold ("crack it at the earliest legal time
// prior to when we need it") could never pay for the Remand it was held up for. A MISSING SEARCHED OPTION (a
// completeness fix, no lever needed): at every window, for each held fetch we can activate and each target its owner's
// ruled fetch prune leaves for a crack whose mana is needed NOW (OnPlayFetchCandidates + NarrowOnPlayFetch, on-turn
// rules: the land enters by the engine rule -- a basic untapped, a shock untapped with its 2 life paid when life allows),
// the whole menu is rebuilt on the board AFTER that crack, and every option it offers that the uncracked menu did not,
// and whose payment taps the fetched land, is offered as ONE composite: crack (1 life + the shock's, sacrifice, search,
// shuffle) then cast. The crack target is therefore chosen at crack time for the spell actually cast (one option per
// target; the window searches them with pass, which still wins every tie). The crack is part of the cost (`pay`, paid
// even when the cast is countered; mirrored at once in the active state by `pay_active`: the fetch's projection
// sacrificed, the life, the fetched land's projection put, tapped by the cast's own payment).
// Stated approximations: the crack and the cast are one act (the other side never answers the fetch's ability on its
// own; nothing in a duel list answers an ability); one crack per option (two held fetches paying one spell together is
// not offered); an option the uncracked menu already offers is not offered again paid by the crack (the payer keeps its
// standing exemption over WHICH sources pay). MTG_DUEL_FETCH_PAY (DEFAULT ON; =0 removes the composites, an A/B switch).
namespace
{
bool FetchPayOn()
{
    static const bool on = EnvOn("MTG_DUEL_FETCH_PAY", true);
    return on;
}
}  // namespace

static void MenuCore(const duelresp::MenuCtx& c, std::vector<Option>& out, bool fetch_resp);

void FetchPayMenu(const duelresp::MenuCtx& c, std::size_t begin, std::vector<Option>& out)
{
    if (!FetchPayOn() || c.active == nullptr || c.owner == nullptr) { return; }
    const GameState& own = *c.owner;
    const GameState& X = *c.active;
    // Cheap gate: a crack can only pay for something we could cast or activate; with no nonland card in hand and no
    // usable fetch there is nothing to rebuild.
    bool nonland = false;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* hd = Def(h);
        if (hd != nullptr && !hd->card.IsLand()) { nonland = true; break; }
    }
    const std::vector<int> unusable = Unusable(X, own);
    std::vector<std::string> labels;
    bool labels_read = false;
    for (const Permanent& p : own.battlefield)
    {
        const int num = p.card.m_number;
        if (p.tapped || !HeldFetchUsable(own, p) || std::find(unusable.begin(), unusable.end(), num) != unusable.end()
            || RespActBlocked(c, p))
        { continue; }
        if (!nonland) { break; }
        if (!labels_read)
        {
            for (std::size_t i = begin; i < out.size(); ++i) { labels.push_back(out[i].label); }
            labels_read = true;
        }
        const CardDefinition* d = Def(p.card);
        std::vector<std::string> cands;
        {
            // The fetch owner's crack decision for mana needed NOW (its duel provider's ruled prune, on-turn rules).
            const bool ll0 = duelhook::t_land_life, off0 = duelhook::t_fetch_off_turn;
            const int fm0 = duelhook::t_fetch_mode;
            duelhook::t_land_life = true;
            if (duelhook::t_fetch_mode < 0) { duelhook::t_fetch_mode = 3; }
            duelhook::t_fetch_off_turn = false;
            cands = OnPlayFetchCandidates(own, 0, *d);
            NarrowOnPlayFetch(own, 0, *d, cands);
            duelhook::t_land_life = ll0;
            duelhook::t_fetch_off_turn = off0;
            duelhook::t_fetch_mode = fm0;
        }
        const std::function<void(GameState&)> sac = SacProjection(own, num);
        const CardParams* fpp = &d->params;
        const std::string fname = p.card.m_name.str();
        for (const std::string& t : cands)
        {
            GameState own2 = own;
            SacrificeOwn(own2, num);
            std::vector<int> before;
            for (const Permanent& q : own2.battlefield) { before.push_back(q.card.m_number); }
            PerformFetch(own2, 0, *fpp, t, LandEntryTap::Natural);
            int fresh = 0;
            bool fresh_untapped = false;
            for (const Permanent& q : own2.battlefield)
            {
                if (q.controller_index == 0 && std::find(before.begin(), before.end(), q.card.m_number) == before.end())
                { fresh = q.card.m_number; fresh_untapped = !q.tapped; break; }
            }
            if (fresh == 0 || !fresh_untapped) { continue; }   // nothing found, or no mana now: no option
            const int life_paid = own.players[0].life - own2.players[0].life;
            const std::function<void(GameState&)> put = PutResolve(own, own2, fresh, false);
            GameState X2 = X;
            put(X2);   // appended: no index of X's battlefield moves
            duelresp::MenuCtx c2 = c;
            c2.active = &X2;
            c2.owner = &own2;
            std::vector<Option> sub;
            MenuCore(c2, sub, /*fetch_resp=*/false);
            std::string how = " (" + fname + " cracked -> " + t;
            if (life_paid > 1) { how += ", " + std::to_string(life_paid) + " life"; }
            how += ")";
            for (Option& o : sub)
            {
                if (std::find(labels.begin(), labels.end(), o.label) != labels.end()) { continue; }
                // Only a cast the fetched land's mana pays: its payment, run on the post-crack board, taps that land.
                if (!o.pay) { continue; }
                {
                    TapSpeculationScope spec;   // a query on a copy: no play events
                    GameState probe = own2;
                    o.pay(probe);
                    const int fi = BfIndex(probe, fresh);
                    if (fi >= 0 && !probe.battlefield[static_cast<std::size_t>(fi)].tapped) { continue; }
                }
                o.label += how;
                const auto pa0 = o.pay_active;
                o.pay_active = [sac, put, life_paid, pa0](GameState& Xs)
                {
                    sac(Xs);
                    Xs.players[1].life -= life_paid;
                    put(Xs);
                    if (pa0) { pa0(Xs); }
                };
                const auto p0 = o.pay;
                o.pay = [num, fpp, t, p0](GameState& g)
                {
                    SacrificeOwn(g, num);
                    PerformFetch(g, 0, *fpp, t, LandEntryTap::Natural);
                    p0(g);
                };
                o.remap_spell_targets = true;   // the fetch's projection leaves X's battlefield (indices move)
                o.drop_spell_targets.push_back(kProjBase + num);
                out.push_back(std::move(o));
            }
        }
    }
}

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
                { m |= aa | ab | es | WindowBit(Window::AfterCast); break; }   // after a cast: WP-C2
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
        { m |= aa | ab | es | WindowBit(Window::AfterCast); }   // after a cast: only when it threatens the Lavamancer
    }
    for (const Card& h : me.hand) { if (IsInstantBurn(Def(h)) || IsInstantPairedBurn(Def(h))) { m |= aa | ab | es; break; } }
    for (const Card& h : me.hand) { if (IsInstantNonbasicBurn(Def(h))) { m |= es; break; } }   // Price of Progress
    if (ControlsRegenSource(own)) { m |= ab | WindowBit(Window::AfterCast); }   // P9 / E16: regeneration (section 4b)
    if (ControlsLiveGuard(own)) { m |= ab | WindowBit(Window::AfterCast); }   // WK-D1: Dauntless Bodyguard (section 4c)
    for (const Card& h : me.hand)   // P11: Orim's Chant (ChantOptions)
    {
        const CardDefinition* d = Def(h);
        if (d != nullptr && d->params.target_player_cant_cast_spells_this_turn)
        { m |= WindowBit(Window::DrawStep) | WindowBit(Window::BeginCombat) | WindowBit(Window::AfterCast) | aa | ab; break; }
    }
    for (const Permanent& p : own.battlefield)   // P10: Oriss's grandeur (GrandeurLockOptions)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d != nullptr && d->params.grandeur_cant_cast_and_attack && GrandeurHandCopies(own, 0, p.card.m_name) >= 1)
        { m |= WindowBit(Window::DrawStep) | WindowBit(Window::BeginCombat) | WindowBit(Window::AfterCast) | aa | ab; break; }
    }
    return m | CounterWindows(own) | OwnActionWindows(own) | ModalWindows(own)   // WP10d, WP-C2, P4
             | GearhulkWindows(own)                                         // STAGE2-DELVER C1
             | OffTurnWindows(own)                                          // W3-OFF
             | XSpellWindows(own)                                           // W3-X
             | FetchResponseWindows(own);                                   // set6 fix A item 5
}

// Every card-driven builder of the responder's menu, in order (Menu below adds the fetch-paid variants, the prowess
// wrap and the Incinerator targets). `fetch_resp` = include FetchResponseMenu (false on FetchPayMenu's post-crack menu:
// the fetch it cracks is gone there, and one crack per option is the composite's shape).
static void MenuCore(const duelresp::MenuCtx& c, std::vector<Option>& out, bool fetch_resp)
{
    const std::vector<int> unusable = Unusable(*c.active, *c.owner);
    PutOptions(c, unusable, out);
    BurnOptions(c, unusable, Gone(*c.active, *c.owner), out);
    PairedBurnOptions(c, unusable, out);
    NonbasicBurnOptions(c, unusable, out);   // Price of Progress (Midrange Burn duel audit)
    PingOptions(c, unusable, out);
    FirebreathOptions(c, unusable, out);
    RegenOptions(c, unusable, out);   // P9 / E16
    GuardOptions(c, out);   // WK-D1: Dauntless Bodyguard (section 4c)
    CounterMenu(c, out);   // WP10d
    ChantOptions(c, unusable, out);   // P11: Orim's Chant locks the active side
    GrandeurLockOptions(c, Gone(*c.active, *c.owner), out);   // P10: Oriss's grandeur locks the active side
    OwnActionOptions(c, unusable, Gone(*c.active, *c.owner), out);   // WP-C2
    ModalOptions(c, unusable, Gone(*c.active, *c.owner), out);   // P4: the modal spells (section 7)
    GearhulkFlashOptions(c, unusable, out);   // STAGE2-DELVER C1 (MTG_DUEL_GEARHULK_FLASH, DEFAULT OFF)
    OffTurnMenu(c, unusable, out);   // W3-OFF: off-turn instant removal and activations (section 7)
    XSpellOptions(c, unusable, Gone(*c.active, *c.owner), out);   // W3-X: X spells + own-instant families (section 6c)
    if (fetch_resp) { FetchResponseMenu(c, out); }   // set6 fix A item 5: a held fetch cracked in response to a spell that takes it
}

void Menu(const duelresp::MenuCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.owner == nullptr) { return; }
    const std::size_t begin = out.size();
    MenuCore(c, out, /*fetch_resp=*/true);
    FetchPayMenu(c, begin, out);   // USER 2026-12-30: a held fetch is held-up mana (cracked only to pay a cast)
    // Combat on the active turn reads the responder's projected permanents (player 1 here).
    // The responder's own state replays costs AFTER that turn, so an until-end-of-turn bonus there
    // would survive into its next turn. Prowess belongs on the live projection at CAST time, even
    // when the active side counters the spell. An ability/put has no spell_def and cannot trigger it.
    for (std::size_t i = begin; i < out.size(); ++i)
    {
        Option& o = out[i];
        const CardDefinition* d = o.spell_def;
        if (d == nullptr || d->card.IsCreature()) { continue; }
        const auto pay_active = o.pay_active;
        o.pay_active = [pay_active, d](GameState& active)
        {
            if (pay_active) { pay_active(active); }
            FireProwessFor(active, 1, *d);
        };
    }
    ExpandIncineratorTargets(c, begin, out);
}

void CounterMenu(const duelresp::MenuCtx& c, std::vector<Option>& out)
{
    if (c.active == nullptr || c.owner == nullptr) { return; }
    if (c.window != Window::AfterCast && c.window != Window::DrawStep && c.window != Window::BeginCombat) { return; }
    const std::vector<int> unusable = Unusable(*c.active, *c.owner);
    const std::vector<int> gone = Gone(*c.active, *c.owner);
    CounterOptions(c, unusable, gone, out);
    RangerOptions(c, gone, out);
}

unsigned CounterMenuWindows(const GameState& own) { return CounterWindows(own); }

// ---- Q9: THE VIAL AT INSTANT SPEED, the active side's own puts and the end-of-turn crack response ----------------------
// (docs/design/duel-vial-instant-speed.md; USER 2026-12-22, Q9.)
unsigned ActiveWindows(const GameState& active)
{
    // WK-D1: a Bodyguard of ours with a live chosen creature (GuardActiveOptions; the window re-checks the rows).
    if (ControlsLiveGuard(active)) { return WindowBit(Window::AfterBlockers); }
    // Gorgons (Sisters of Stone Death): its {B}{G} exile in our own combat (ActiveCombatPartnerExiles) -- a Sisters of
    // ours (a cheap over-approximation: the window re-checks the rows and the mana when it opens).
    if (active.duel_hex_search)
    {
        for (const Permanent& p : active.battlefield)
        {
            if (p.controller_index != 0) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d != nullptr && d->params.exile_combat_partner_cost.has_value()) { return WindowBit(Window::AfterBlockers); }
        }
    }
    // The active side's own fade-exile answer to blocks (ActiveBlockExiles): a source with a counter now. A cheap
    // over-approximation (the upkeep's fading may take the last counter; the window re-checks when it opens).
    if (active.duel_hex_search)
    {
        for (const Permanent& p : active.battlefield)
        {
            if (p.controller_index != 0 || p.fade_counters < 1) { continue; }
            const CardDefinition* d = Def(p.card);
            if (d != nullptr && d->params.fade_exile_target_creature) { return WindowBit(Window::AfterBlockers); }
        }
    }
    for (const Permanent& v : active.battlefield)
    {
        if (v.controller_index != 0 || v.tapped || !IsVial(v, Def(v.card))) { continue; }
        for (const Card& h : active.players[0].hand)
        {
            const CardDefinition* hd = Def(h);
            // Read before the turn: the upkeep may still add a charge counter (a cheap over-approximation; the window
            // re-checks when it opens).
            const int mv = hd != nullptr ? hd->card.m_mana_cost.ManaValue() : -1;
            const bool image = hd != nullptr && hd->card.m_name == "Phantasmal Image"
                && hd->params.enter_as_copy_of_creature;
            if (hd != nullptr && hd->card.IsCreature() && (IsLord(*hd) || image)
                && (!PutUnsupported(*hd) || image)
                && (mv == v.charge_counters || mv == v.charge_counters + 1))
            { return WindowBit(Window::AfterBlockers); }
        }
    }
    return 0;
}

void ActivePuts(const GameState& active, const duelhook::PrioritySite& site, std::vector<Option>& out)
{
    if (site.window != Window::AfterBlockers || site.atk_idx == nullptr || site.atk_idx->empty()) { return; }
    std::vector<int> levels;   // two untapped Vials at one level: identical
    for (const Permanent& v : active.battlefield)
    {
        if (v.controller_index != 0 || v.tapped || !IsVial(v, Def(v.card))) { continue; }
        if (ActivationBlockedPerm(active, v)) { continue; }   // P16: the active side's own Vial, in its own state
        const int k = v.charge_counters;
        if (k < 0 || std::find(levels.begin(), levels.end(), k) != levels.end()) { continue; }
        levels.push_back(k);
        std::vector<std::string> names;
        for (const Card& h : active.players[0].hand)
        {
            const CardDefinition* hd = Def(h);
            if (hd == nullptr || !hd->card.IsCreature() || hd->card.m_mana_cost.ManaValue() != k) { continue; }
            // A lord, or an Image entering as a copy of a supported lord. A put that pumps no other creature cannot
            // change this combat, and the same put in main 2 is made with strictly more information.
            const bool image = hd->card.m_name == "Phantasmal Image" && hd->params.enter_as_copy_of_creature;
            if ((!IsLord(*hd) && !image) || (PutUnsupported(*hd) && !image)) { continue; }
            if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // same card
            names.push_back(h.m_name.str());
            const int vial = v.card.m_number, hn = h.m_number;
            if (image)
            {
                for (const Permanent& src : active.battlefield)
                {
                    if (!src.card.IsCreature()) { continue; }
                    // The opponent's creature is a public projection here. Its baked combat stats are not
                    // copiable values, and its "(opp)" name has no ordinary card definition.
                    const std::optional<Card> projected = src.controller_index == 1
                        ? ProjectedCopyFace(src) : std::nullopt;
                    if (src.controller_index == 1 && !projected) { continue; }
                    const Card face = projected ? *projected : src.card;
                    const CardDefinition* face_def = Def(face);
                    if (face_def == nullptr || !VialImageFaceSupported(*face_def) || !IsLord(*face_def)) { continue; }
                    Option o;
                    o.label = "Aether Vial -> Phantasmal Image (copy " + face.m_name.str()
                        + " #" + std::to_string(face.m_number) + ")";
                    o.pay_active = [vial, hn, face](GameState& g)
                    {
                        const int vi = BfIndex(g, vial);
                        if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                        g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                        PutFromHand(g, hn, /*haste=*/false, std::string(), &face);
                    };
                    out.push_back(std::move(o));
                }
                continue;
            }
            // E5 (W1-1): one option per ETB-choice pin (VialPutEtbKxs; {-1} for every other creature).
            for (const int kx : VialPutEtbKxs(active, *hd))
            for (const std::string& tut : PutTutorTargets(active, *hd))
            {
                Option o;
                o.label = "Aether Vial -> " + h.m_name.str() + (tut.empty() ? std::string() : " (tutor " + tut + ")")
                        + (kx > 0 ? " (choice " + std::to_string(kx) + ")" : std::string());
                o.pay_active = [vial, hn, tut, kx](GameState& g)
                {
                    const int vi = BfIndex(g, vial);
                    if (vi < 0 || g.battlefield[static_cast<std::size_t>(vi)].tapped) { return; }
                    g.battlefield[static_cast<std::size_t>(vi)].tapped = true;
                    PutFromHand(g, hn, /*haste=*/false, tut, nullptr, kx);
                };
                out.push_back(std::move(o));
            }
        }
    }
}

// ---- THE ACTIVE SIDE'S OWN FADE-EXILE ANSWER TO BLOCKS (USER 2026-12-24; Blocking.h "THE ATTACKER'S OWN ANSWER") ------
namespace
{
struct FadeSrc { int num = 0; int counters = 0; std::uint32_t colors = 0; };

std::vector<FadeSrc> OwnFadeSources(const GameState& s, int me)
{
    std::vector<FadeSrc> out;
    for (const Permanent& p : s.battlefield)
    {
        if (p.controller_index != me || p.fade_counters < 1) { continue; }
        const CardDefinition* d = Def(p.card);
        if (d == nullptr || !d->params.fade_exile_target_creature) { continue; }
        out.push_back(FadeSrc{ p.card.m_number, p.fade_counters, p.card.m_color_mask });
    }
    return out;
}

bool SrcCanExile(const GameState& s, const FadeSrc& src, const Permanent& b, int me)
{
    return FadeExileTargetLegal(s, b, me) && !ProtectedFromSource(b, src.colors, /*is_spell=*/false);
}
}   // namespace

void ActiveBlockExiles(const GameState& active, const duelhook::PrioritySite& site, std::vector<Option>& out)
{
    if (site.window != Window::AfterBlockers || site.atk_idx == nullptr || site.atk_idx->empty() || site.blocks == nullptr
        || site.blocks->size() != site.atk_idx->size() || !active.duel_hex_search)
    { return; }
    const int me = active.active_player_index;
    const std::vector<FadeSrc> srcs = OwnFadeSources(active, me);
    int cap = 0;
    for (const FadeSrc& f : srcs) { cap += f.counters; }
    if (cap <= 0) { return; }
    const std::vector<int>& atk = *site.atk_idx;
    const std::vector<std::vector<int>>& rows = *site.blocks;
    // EE fix F4 (Blocking.h "THE LOOP AS THE ATTACKER'S ANSWER"): while the Wave + Opalescence loop is legal, the loop
    // itself is an option, FIRST (a menu addition; nothing removed). Not when it would blink an unblocked attacker.
    if (ctrlblock::AnswerLoopOn() && ctrlblock::OwnWaveLoopLegal(active, me)
        && !ctrlblock::LoopWouldBlinkUnblockedAttacker(active, atk, rows))
    {
        GameState probe = active;
        const bool spec = g_tap_speculating;
        g_tap_speculating = true;
        const int cyc = PerformWaveOpalSweep(probe, "after blockers (probe)");
        g_tap_speculating = spec;
        if (cyc > 0)
        {
            Option o;
            o.wins_ties = true;
            o.label = "Parallax Wave + Opalescence: loop (exile every opposing creature for good)";
            o.pay_active = [](GameState& g) { (void)PerformWaveOpalSweep(g, "after blockers"); };
            out.push_back(std::move(o));
        }
    }
    // The candidates: every blocker still on the battlefield that one of our sources can target.
    std::vector<int> cand;
    for (const std::vector<int>& row : rows)
    {
        for (int num : row)
        {
            const int bi = BfIndex(active, num);
            if (bi < 0 || std::find(cand.begin(), cand.end(), num) != cand.end()) { continue; }
            const Permanent& b = active.battlefield[static_cast<std::size_t>(bi)];
            if (b.controller_index == me) { continue; }
            for (const FadeSrc& f : srcs) { if (SrcCanExile(active, f, b, me)) { cand.push_back(num); break; } }
        }
    }
    // More than 12 exilable blockers: the subsets are not enumerated (a stated bound; never met in the suite's decks).
    if (cand.empty() || cand.size() > 12) { return; }
    // THIS COMBAT'S OUTCOME after exiling the subset `m` of `cand`: per attacker (dies, damage through), then the
    // defender's lifelink gain. A blocker that left keeps its attacker blocked (CR 509.1h / 506.4): no damage unless it
    // tramples, then all of it to the player (CR 702.19e).
    auto outcome = [&](unsigned m)
    {
        std::vector<int> o;
        int life = 0;
        for (std::size_t k = 0; k < atk.size(); ++k)
        {
            const Permanent& a = active.battlefield[static_cast<std::size_t>(atk[k])];
            std::vector<int> rest;
            for (int num : rows[k])
            {
                if (BfIndex(active, num) < 0) { continue; }
                const auto it = std::find(cand.begin(), cand.end(), num);
                if (it != cand.end() && (m & (1u << static_cast<unsigned>(it - cand.begin()))) != 0) { continue; }
                rest.push_back(num);
            }
            if (rows[k].empty()) { o.push_back(0); o.push_back(-1); continue; }   // unblocked: no exile changes it
            if (rest.empty())
            {
                o.push_back(0);
                o.push_back(ctrlblock::HasTrample(a, active) ? ctrlblock::UnblockedDamage(active, a) : 0);
                continue;
            }
            const ctrlblock::GangOutcome g = ctrlblock::ResolveBlock(active, a, rest);
            o.push_back(g.a_dies ? 1 : 0);
            o.push_back(g.to_player);
            life += g.lifelink;
        }
        o.push_back(life);
        return o;
    };
    const unsigned n_sets = 1u << cand.size();
    std::vector<std::vector<int>> oc(n_sets);
    for (unsigned m = 0; m < n_sets; ++m) { oc[m] = outcome(m); }
    // NO PRUNE (parent ruling 2026-12-24: an engine prune must be a sound identity/dominance fold or not be there). Every
    // subset within the counters is offered. Dropping a subset with a member whose exile leaves this combat's per-attacker
    // outcome unchanged is NOT sound: the outcome vector does not see which blockers die (an exile can redirect the
    // attacker's damage onto another blocker), a blocker's death / leaves-the-battlefield triggers, the defender's
    // graveyard use, or what the defender can do with that creature between combat damage and main 2. So the
    // "changes this combat" test is used only to ORDER: subsets every member of which changes the outcome come first,
    // then smaller sets first. The menu is small (the blockers of our attackers, <= 12 exilable; within the counters).
    // Pass is the driver's and is always offered.
    std::vector<unsigned> sets;
    std::vector<char> decisive(n_sets, 0);
    auto bits = [](unsigned x) { int n = 0; for (; x != 0; x &= x - 1) { ++n; } return n; };
    for (unsigned m = 1; m < n_sets; ++m)
    {
        if (bits(m) > cap) { continue; }
        bool all_change = true;
        for (std::size_t j = 0; j < cand.size() && all_change; ++j)
        {
            const unsigned bit = 1u << j;
            if ((m & bit) != 0 && oc[m ^ bit] == oc[m]) { all_change = false; }
        }
        decisive[m] = all_change ? 1 : 0;
        sets.push_back(m);
    }
    // An ORDER only: decisive subsets first, then smaller sets first.
    std::stable_sort(sets.begin(), sets.end(), [&](unsigned x, unsigned y)
    {
        if (decisive[x] != decisive[y]) { return decisive[x] > decisive[y]; }
        return bits(x) < bits(y);
    });
    for (unsigned m : sets)
    {
        std::vector<int> targets;
        for (std::size_t j = 0; j < cand.size(); ++j) { if ((m & (1u << j)) != 0) { targets.push_back(cand[j]); } }
        // Each exile paid by the source with the most counters left that can target it (which source pays is folded:
        // a stated simplification -- it decides only which source's leaving returns the card).
        std::vector<FadeSrc> left = srcs;
        bool payable = true;
        std::string label;
        for (int t : targets)
        {
            const Permanent& b = active.battlefield[static_cast<std::size_t>(BfIndex(active, t))];
            int pick = -1;
            for (std::size_t q = 0; q < left.size(); ++q)
            {
                if (left[q].counters <= 0 || !SrcCanExile(active, left[q], b, me)) { continue; }
                if (pick < 0 || left[q].counters > left[static_cast<std::size_t>(pick)].counters) { pick = static_cast<int>(q); }
            }
            if (pick < 0) { payable = false; break; }
            --left[static_cast<std::size_t>(pick)].counters;
            label += (label.empty() ? std::string() : std::string(", ")) + b.card.m_name.str();
        }
        if (!payable) { continue; }
        const InternedName wave_name = active.battlefield[static_cast<std::size_t>(BfIndex(active, srcs.front().num))].card.m_name;
        Option o;
        o.label = wave_name.str() + ": exile blocker" + (targets.size() > 1 ? "s " : " ") + label;
        o.pay_active = [targets, me](GameState& g)
        {
            for (int t : targets)
            {
                const int ti = BfIndex(g, t);
                if (ti < 0) { continue; }
                const std::vector<FadeSrc> now = OwnFadeSources(g, me);
                int pick = -1;
                for (std::size_t q = 0; q < now.size(); ++q)
                {
                    if (!SrcCanExile(g, now[q], g.battlefield[static_cast<std::size_t>(ti)], me)) { continue; }
                    if (pick < 0 || now[q].counters > now[static_cast<std::size_t>(pick)].counters) { pick = static_cast<int>(q); }
                }
                if (pick < 0) { continue; }
                ResolveFadeExileCreature(g, me, now[static_cast<std::size_t>(pick)].num, t);
            }
        };
        out.push_back(std::move(o));
    }
}

// Gorgons (Sisters of Stone Death; implementer i4): THE ACTIVE SIDE'S {B}{G} EXILES IN ITS OWN COMBAT -- "Exile target
// creature blocking or blocked by Sisters of Stone Death." At the after-blockers site (CR 509.6 / 117.3b: the active
// player has priority first), for each attacking Sisters of ours the candidates are the creatures in ITS row still on the
// battlefield that it can target (SistersExileTargetable). Options: every non-empty SUBSET of a Sisters' candidates
// whose {B}{G} x |subset| is payable now (AvailableManaPool of the active player), several Sisters' subsets combined --
// NO PRUNE (the ActiveBlockExiles ruling: no cheap prune is sound); ORDER only: smaller sets first. Each Option's
// pay_active pays the mana (TapForCostShared) and exiles each member linked to its Sisters (SistersExileLinked). The
// blocked Sisters stays blocked (CR 509.1h): no damage to the player (Sisters has no trample). Pass is the driver's.
// More than 10 candidates in total: not enumerated (a stated bound, never met by the pools).
void ActiveCombatPartnerExiles(const GameState& active, const duelhook::PrioritySite& site, std::vector<Option>& out)
{
    if (site.window != Window::AfterBlockers || site.atk_idx == nullptr || site.atk_idx->empty() || site.blocks == nullptr
        || site.blocks->size() != site.atk_idx->size() || !active.duel_hex_search)
    { return; }
    const int me = active.active_player_index;
    struct Cand { int src = 0; int target = 0; ManaCost cost; std::string label; };
    std::vector<Cand> cand;
    const std::vector<int>& atk = *site.atk_idx;
    for (std::size_t k = 0; k < atk.size(); ++k)
    {
        if (atk[k] < 0 || atk[k] >= static_cast<int>(active.battlefield.size())) { continue; }
        const Permanent& a = active.battlefield[static_cast<std::size_t>(atk[k])];
        const CardDefinition* d = Def(a.card);
        if (a.controller_index != me || d == nullptr || !d->params.exile_combat_partner_cost.has_value()) { continue; }
        if (ActivationBlockedPerm(active, a)) { continue; }   // P16 (a petrified Sisters, Pithing Needle)
        const ManaCost one = EffectiveActivationCost(active, me, a.card, *d->params.exile_combat_partner_cost);
        for (int num : (*site.blocks)[k])
        {
            const int bi = BfIndex(active, num);
            if (bi < 0) { continue; }
            const Permanent& b = active.battlefield[static_cast<std::size_t>(bi)];
            if (!SistersExileTargetable(active, me, a.card.m_color_mask, b)) { continue; }
            cand.push_back(Cand{ a.card.m_number, num, one, a.card.m_name.str() + " exiles " + b.card.m_name.str() });
        }
    }
    if (cand.empty() || cand.size() > 10) { return; }
    const ManaPool avail = AvailableManaPool(active);
    auto bits = [](unsigned x) { int n = 0; for (; x != 0; x &= x - 1) { ++n; } return n; };
    std::vector<unsigned> sets;
    for (unsigned m = 1; m < (1u << cand.size()); ++m)
    {
        ManaCost total;
        for (std::size_t j = 0; j < cand.size(); ++j)
        {
            if ((m & (1u << j)) == 0) { continue; }
            const ManaCost& c = cand[j].cost;
            total.generic += c.generic; total.white += c.white; total.blue += c.blue; total.black += c.black;
            total.red += c.red; total.green += c.green; total.colorless += c.colorless;
        }
        if (avail.CanPay(total)) { sets.push_back(m); }
    }
    std::stable_sort(sets.begin(), sets.end(), [&](unsigned x, unsigned y) { return bits(x) < bits(y); });
    for (unsigned m : sets)
    {
        std::vector<std::pair<int, int>> picks;   // (Sisters, target)
        std::string label;
        for (std::size_t j = 0; j < cand.size(); ++j)
        {
            if ((m & (1u << j)) == 0) { continue; }
            picks.emplace_back(cand[j].src, cand[j].target);
            label += (label.empty() ? std::string() : std::string("; ")) + cand[j].label;
        }
        Option o;
        o.label = label + " ({B}{G} each)";
        o.pay_active = [picks, me](GameState& g)
        {
            for (const auto& [src, t] : picks)
            {
                const int si = BfIndex(g, src);
                if (si < 0 || BfIndex(g, t) < 0) { continue; }
                const CardDefinition* d = Def(g.battlefield[static_cast<std::size_t>(si)].card);
                if (d == nullptr || !d->params.exile_combat_partner_cost.has_value()) { continue; }
                const ManaCost cost = EffectiveActivationCost(g, me, g.battlefield[static_cast<std::size_t>(si)].card,
                                                              *d->params.exile_combat_partner_cost);
                ManaPool pool = AvailableManaPool(g);
                if (!pool.CanPay(cost) || !TapForCostShared(g, cost, false, &pool, false)) { break; }
                const int sj = BfIndex(g, src);
                if (sj < 0) { continue; }
                const std::string name = g.battlefield[static_cast<std::size_t>(sj)].card.m_name.str();
                (void)SistersExileLinked(g, me, src, name, t);
            }
        };
        out.push_back(std::move(o));
    }
}

// WK-D1 (section 4c): our own after-blockers priority -- our attacking chosen creature that its blockers can kill this
// combat (their total combat power reaches its remaining toughness, or one deals destroying damage: deathtouch). The
// Bodyguard is sacrificed in our state (pay_active) and the grant set on the chosen creature (resolve). Offered to a
// human active side too (called outside ActiveAfterBlockersPut's AI-only gate).
void GuardActiveOptions(const GameState& active, const duelhook::PrioritySite& site, std::vector<Option>& out)
{
    if (site.window != Window::AfterBlockers || site.atk_idx == nullptr || site.atk_idx->empty() || site.blocks == nullptr
        || site.blocks->size() != site.atk_idx->size())
    { return; }
    if (!ControlsLiveGuard(active)) { return; }
    const std::vector<int>& atk = *site.atk_idx;
    std::vector<int> doomed;   // our attacking creatures (card numbers) their blockers can kill
    for (std::size_t k = 0; k < atk.size(); ++k)
    {
        if (atk[k] < 0 || atk[k] >= static_cast<int>(active.battlefield.size())) { continue; }
        const Permanent& a = active.battlefield[static_cast<std::size_t>(atk[k])];
        if (a.controller_index != 0) { continue; }
        int dmg = 0;
        bool destroys = false;
        for (int num : (*site.blocks)[k])
        {
            const int bi = BfIndex(active, num);
            if (bi < 0) { continue; }
            const Permanent& b = active.battlefield[static_cast<std::size_t>(bi)];
            const int bpw = std::max(0, CombatPowerOf(b, active));
            if (bpw <= 0) { continue; }
            dmg += bpw;
            if (ctrlblock::KillsByDamage(active, b)) { destroys = true; }
        }
        if (dmg <= 0) { continue; }
        if (destroys || a.damage + dmg >= LethalToughness(a, active)) { doomed.push_back(a.card.m_number); }
    }
    if (doomed.empty()) { return; }
    for (const GuardLink& gl : LiveGuards(active))
    {
        if (std::find(doomed.begin(), doomed.end(), gl.chosen) == doomed.end()) { continue; }
        const int ci = BfIndex(active, gl.chosen);
        const int gi = BfIndex(active, gl.guard);
        if (ci < 0 || gi < 0) { continue; }
        if (PermanentIndestructible(active, active.battlefield[static_cast<std::size_t>(ci)])) { continue; }
        if (ActivationBlockedPerm(active, active.battlefield[static_cast<std::size_t>(gi)])) { continue; }   // P16
        const int gnum = gl.guard, cnum = gl.chosen;
        Option o;
        o.label = NameOf(active, gnum) + " sacrificed -> " + NameOf(active, cnum) + " gains indestructible (blocked)";
        o.obj = Option::Obj::Activated;
        o.pay_active = [gnum](GameState& g) { SacrificeOwn(g, gnum); };
        o.resolve = [cnum](GameState& g) { SetTempIndestructible(g, cnum); };
        out.push_back(std::move(o));
    }
}

std::vector<WatcherPut> ShuffleWatcherPuts(const GameState& own)
{
    std::vector<WatcherPut> out;
    std::vector<int> levels;
    for (const Permanent& v : own.battlefield)
    {
        if (v.controller_index != 0 || v.tapped || !IsVial(v, Def(v.card))) { continue; }
        // P16: the responder's own state (a prohibitor the active side put down this turn crosses at the turn's end --
        // disclosed; VialPut re-checks the same state).
        if (ActivationBlockedPerm(own, v)) { continue; }
        if (std::find(levels.begin(), levels.end(), v.charge_counters) != levels.end()) { continue; }
        levels.push_back(v.charge_counters);
        std::vector<std::string> names;
        for (const Card& h : own.players[0].hand)
        {
            const CardDefinition* hd = Def(h);
            if (hd == nullptr || !IsOppShuffleWatcher(*hd) || hd->card.m_mana_cost.ManaValue() != v.charge_counters) { continue; }
            if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
            names.push_back(h.m_name.str());
            out.push_back(WatcherPut{ v.card.m_number, h.m_number, h.m_name.str() });
        }
    }
    return out;
}

bool VialPut(GameState& own, int vial, int card)
{
    const int vi = BfIndex(own, vial);
    if (vi < 0 || own.battlefield[static_cast<std::size_t>(vi)].tapped) { return false; }
    if (ActivationBlockedPerm(own, own.battlefield[static_cast<std::size_t>(vi)])) { return false; }   // P16
    const auto it = std::find_if(own.players[0].hand.begin(), own.players[0].hand.end(),
                                 [card](const Card& c) { return c.m_number == card; });
    if (it == own.players[0].hand.end()) { return false; }
    own.battlefield[static_cast<std::size_t>(vi)].tapped = true;
    PutFromHand(own, card, /*haste=*/false);
    return true;
}

void Answers(const duelresp::CounterCtx& c, std::vector<Option>& out)
{
    AnswerOptions(c, out);
    ModalAnswerOptions(c, out);   // P4: the modal counters as our own turn's answers
    ReaperHexproofAnswerOptions(c, out);   // Gorgons: Reaper of the Wilds' {1}{G} hexproof against a targeted action
    GuardAnswerOptions(c, out);   // WK-D1: Dauntless Bodyguard against the responder's action (section 4c)
}

bool CanPayGeneric(const GameState& active, const GameState& own, int n)
{
    ManaCost c;
    c.generic = n;
    return CanPayLive(own, Unusable(active, own), c);
}

bool CanPayGenericActive(const GameState& active, int n)
{
    ManaCost c;
    c.generic = n;
    TapSpeculationScope spec;   // a query on a copy: no play events
    GameState g = active;
    return PayMana(g, {}, c);   // the exact payment (sweep 2), on a copy
}

bool PayGenericActive(GameState& active, int n)
{
    ManaCost c;
    c.generic = n;
    return PayMana(active, {}, c);
}

unsigned ChainCopyWindows(const GameState& own, const std::vector<Card>& other_mainboard)
{
    const bool chain = std::any_of(other_mainboard.begin(), other_mainboard.end(), [](const Card& c)
    {
        const CardDefinition* d = Def(c);
        return d != nullptr && d->params.chain_lightning_copy;
    });
    if (!chain || !CanPayChainCost(own, {})) { return 0; }
    return WindowBit(Window::ChainCopy);
}

void ChainCopyMenu(const duelresp::MenuCtx& c, const CardDefinition& def, std::vector<Option>& out)
{
    if (c.active == nullptr || c.owner == nullptr || !def.params.chain_lightning_copy) { return; }
    const GameState& X = *c.active;
    const GameState& own = *c.owner;
    const std::vector<int> unusable = Unusable(X, own);
    GameState after = own;
    if (!PayChainCost(after, unusable)) { return; }
    const std::function<void(GameState&)> pay = [unusable](GameState& g) { (void)PayChainCost(g, unusable); };
    const std::function<void(GameState&)> taps = TapProjections(TapsOf(own, after));
    const std::size_t begin = out.size();
    const CardDefinition* d = &def;
    for (const FixedBurnPin& pin : FixedBurnCandidates(X, 1, def, /*pending=*/false, /*all_legal=*/true))
    {
        Option o;
        o.label = def.card.m_name.str() + " copy -> " + ChainTargetLabel(X, 1, pin.first);
        o.spell_def = d;     // a copy is a spell: the active side's counterspells may answer it
        o.spell_number = 0;  // ...and a countered copy ceases to exist (nothing returns to a hand)
        o.chain_hit = BurnTargetController(X, 1, pin.first);
        if (pin.first > 0) { o.target_numbers.push_back(pin.first); }   // the copy's target: its trigger before X's answer
        o.pay = pay;
        o.pay_active = taps;
        o.resolve = [d, pin](GameState& g) { ResolveChainCopy(g, 1, *d, pin); };
        out.push_back(std::move(o));
    }
    // Our Chandra's Incinerator on the board: its trigger's target is branched exactly as for our other damage.
    ExpandIncineratorTargets(c, begin, out);
}

void ChainCopyBacks(const GameState& active, const CardDefinition& def, std::vector<Option>& out)
{
    if (!def.params.chain_lightning_copy || !CanPayChainCost(active, {})) { return; }
    const CardDefinition* d = &def;
    const int me = active.active_player_index;
    for (const FixedBurnPin& pin : FixedBurnCandidates(active, me, def, /*pending=*/false, /*all_legal=*/true))
    {
        const int hit = BurnTargetController(active, me, pin.first);
        if (hit < 0 || hit == me) { continue; }   // OpponentResponses.h: a copy at our own side is not offered
        Option o;
        o.label = def.card.m_name.str() + " copy back -> " + ChainTargetLabel(active, me, pin.first);
        o.chain_hit = hit;
        o.pay_active = [](GameState& g) { (void)PayChainCost(g, {}); };
        o.resolve = [d, pin, me](GameState& g) { ResolveChainCopy(g, me, *d, pin); };
        out.push_back(std::move(o));
    }
}

// ---- BARAL, CHIEF OF COMPLIANCE: THE COUNTER LOOT (CardParams::counters_spell_may_loot) ------------------------------
// The discard candidates of player `who` of `g` after the draw: EVERY non-staged hand card, one per NAME (identical cards
// are one choice: an identity fold), ordered by the provider's shed order in the discarder's view (CleanupDiscardShedOrder:
// an ORDER, never a restriction -- the cards it leaves out are appended in hand order), so candidate 0 is the playout
// default. Hand indices of `g`. A staged card is in exile and cannot be discarded.
namespace
{
std::vector<int> LootDiscardOrder(const GameState& g, int who)
{
    std::vector<int> order;
    const Player& pl = g.players[static_cast<std::size_t>(who)];
    const int hn = static_cast<int>(pl.hand.size());
    if (hn == 0) { return order; }
    const std::vector<int> rank = who == g.active_player_index
        ? ResolveProvider(g).CleanupDiscardShedOrder(g, nullptr)
        : [&g, who]
          {
              GameState view = g;
              view.active_player_index = who;
              return ResolveProvider(view).CleanupDiscardShedOrder(view, nullptr);
          }();
    std::vector<std::string> seen;
    auto offer = [&](int hi)
    {
        if (hi < 0 || hi >= hn) { return; }
        const Card& c = pl.hand[static_cast<std::size_t>(hi)];
        if (c.m_is_staged) { return; }
        const std::string nm = c.m_name.str();
        if (std::find(seen.begin(), seen.end(), nm) != seen.end()) { return; }
        seen.push_back(nm);
        order.push_back(hi);
    };
    for (int hi : rank) { offer(hi); }
    for (int hi = 0; hi < hn; ++hi) { offer(hi); }
    return order;
}

// Discard the first non-staged hand card of player `who` named `name` (the shared discard hook: graveyard, madness is not
// modelled here -- DiscardFromHand's precedent for a responder's discard -- and the per-turn discard count).
void LootDiscardNamed(GameState& g, int who, const std::string& name, const std::string& cause)
{
    Player& pl = g.players[static_cast<std::size_t>(who)];
    for (int i = 0; i < static_cast<int>(pl.hand.size()); ++i)
    {
        const Card& c = pl.hand[static_cast<std::size_t>(i)];
        if (c.m_is_staged || c.m_name.str() != name) { continue; }
        (void)DiscardCardFromHand(g, who, i, nullptr, cause);
        ++pl.cards_cycled_or_discarded_this_turn;
        return;
    }
}
}  // namespace

std::vector<Option> CounterLootFollowUps(const GameState& active, int looter)
{
    std::vector<Option> out;
    // The looter's Baral: player 0's own permanent in the active state (X), or the responder's projection there (Y is
    // player 1 of the active state). Legendary, so at most one per controller past SBA: one trigger.
    const int ctrl = looter == 0 ? 0 : 1;
    const CardDefinition* baral = nullptr;
    for (const Permanent& p : active.battlefield)
    {
        if (p.controller_index != ctrl) { continue; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d != nullptr && d->params.counters_spell_may_loot) { baral = d; break; }
    }
    if (baral == nullptr) { return out; }
    const std::string name = baral->card.m_name.str();
    Option o;
    o.label = name + ": draw a card, then discard a card (a spell was countered)";
    o.obj = Option::Obj::Triggered;   // a triggered ability on the stack: answerable (Sublime's counter-ability mode)
    if (looter == 1)
    {
        // THE RESPONDER (Y): its own state, player 0. The draw (TrickDraw: an empty library loses, CR 704.5b), then the
        // discard through OwnerChoose -- an exchange Own choice node when Y's state is tracked (searched; a human asked
        // duel_owner_choice), the real application's searched OwnerPick otherwise (DuelResponse.h).
        o.resolve_own = [name](GameState& g)
        {
            const bool drew = !g.players[0].library.empty();   // "If you do": no card drawn, nothing discarded
            TrickDraw(g, 0, 1);
            if (!drew) { return; }
            const std::vector<int> order = LootDiscardOrder(g, 0);
            if (order.empty()) { return; }
            std::vector<std::string> names;
            for (int hi : order) { names.push_back(g.players[0].hand[static_cast<std::size_t>(hi)].m_name.str()); }
            duelresp::OwnerChoice oc;
            oc.what = name + " discard";
            oc.n = static_cast<int>(names.size());
            oc.apply = [names, name](GameState& h, int i) { LootDiscardNamed(h, 0, names[static_cast<std::size_t>(i)], name); };
            oc.describe = [names](int i) { return "discard " + names[static_cast<std::size_t>(i)]; };
            const int k = duelresp::OwnerChoose(g, oc);
            LootDiscardNamed(g, 0, names[static_cast<std::size_t>(k)], name);
        };
    }
    else
    {
        // THE ACTIVE SIDE (X): its own (active) state, player 0. The discard is X's resolution choice (decider 0), its
        // candidates read on a probe that has drawn the card -- the choice is made after the draw (the card is known
        // then), and the application draws the same card (the same library). n == 1 is applied without a node.
        o.res_choices = [name](const GameState& act, const GameState*) -> std::vector<duelresp::ResChoice>
        {
            const bool drew = !act.players[0].library.empty();   // "If you do": no card drawn, nothing discarded
            GameState probe = act;
            TrickDraw(probe, 0, 1);
            std::vector<std::string> names;
            if (drew)
            {
                for (int hi : LootDiscardOrder(probe, 0))
                { names.push_back(probe.players[0].hand[static_cast<std::size_t>(hi)].m_name.str()); }
            }
            duelresp::ResChoice c;
            c.decider = 0;
            c.what = name + " discard";
            c.n = std::max(1, static_cast<int>(names.size()));
            c.apply_active = [names, name](GameState& g, int i)
            {
                TrickDraw(g, 0, 1);
                if (names.empty()) { return; }
                LootDiscardNamed(g, 0, names[static_cast<std::size_t>(std::min(i, static_cast<int>(names.size()) - 1))], name);
            };
            c.describe = [names](int i)
            {
                return names.empty() ? std::string("nothing to discard")
                                     : "discard " + names[static_cast<std::size_t>(std::min(i, static_cast<int>(names.size()) - 1))];
            };
            return { c };
        };
    }
    out.push_back(std::move(o));
    return out;
}
}  // namespace opresp

namespace opresp
{
// W3-R45 / R5: THE COUNTER FAMILY GENERALISED OVER THE STACK (OpponentResponses.h; duel-control-response-architecture.md
// 3.4). The holder's counters at every LIVE OPPOSING SPELL object on the exchange's stack -- object 0 (the window's spell)
// included when it is the other side's -- one option per (card name, target object): copies of a card are one option
// (an identity fold), and each target is its own option. Spells only (Option::Obj::Spell): an ability or a trigger is not
// a spell a counterspell may target. Each option carries counter_target (the target's ordinal), card_number (the driver
// moves the card through Player::casting: CastToStack when cast, its zone when it leaves) and its destination.
//   * hand counters (HandCounterKind: Hard, Remand, LibraryTop, Tax, Drown, Sink), priced at the caster's effective cost
//     (WP-C1), legal per CounterLegal (Spell Snare's exact mana value, Drown's graveyard bound, "can't be countered");
//     a pitch alternative cost (Force of Will) as a second option, as CounterOptions / AnswerOptions offer it;
//   * battlefield tax counters: Vodalian Hexcatcher (sacrifice a Merfolk; noncreature spells) and Mausoleum Wanderer
//     (sacrifice it; instants and sorceries), one per sacrifice class (SacCandidates' folds).
// THE PRUNES, unchanged and still the USER's (ledger Q1 / U2 -- they are LOSSY in a counter war, reported, not removed):
// the ACTIVE side's tax counters (hand Miscalculation, Hexcatcher, Wanderer) are offered only when the responder cannot
// pay (`other_can_pay`), exactly as AnswerOptions offers them. The responder's are offered always (CounterOptions' rule:
// the active side's payment is the tax choice node).
// NOT HERE (stated): Boros Charm's indestructible mode (a window menu's answer to a destroy spell, not a counter of an
// exchange object); the flashed-in or Vial-put Hexcatcher (a composite cast -- the creature spell, then its ability --
// that R7's follow-up shape will decompose; the window menus keep offering it at levels 1-2); Sublime Epiphany's
// counter-ability mode (R6 / R8). The responder's NON-counter options at a deeper node (a flash creature, a draw) are
// NOT offered there in R5 (a stated gap): the window menu's options are built on the root state, and nothing re-checks
// their legality after the exchange's earlier acts spent mana. A deck that needs them deeper overrides
// DuelExchangeMenu with node-built options (R6 / R7 bring the modal and composite shapes).
// THE REDUNDANT SECOND COUNTER (OpponentResponses.h; S7__EE__Cyclone__01 seq 85-86). Cyclone Remanded Exploration and,
// holding priority (117.3c stacking), Remanded the same Exploration again. The second resolved first and returned it; the
// first then had no target, fizzled (608.2b) and drew nothing: two Remands and 4 mana for one Remand's effect. The fold
// is SOUND for two copies of one unconditional counter at the same object, whoever holds priority:
//   * if the holder passes, either the other player passes too and the first copy resolves (the object is countered,
//     exactly the outcome the second copy would give, minus the second card and its mana), or the other player acts --
//     and then the holder gets priority again before anything below resolves (117.3b-d), so "cast the second copy
//     now" is still available at that point, with strictly more information;
//   * the copies are the same card, so neither has an effect or rider the other lacks, and a copy has no tax, discard
//     rider or resolution-time bound the other player could dodge (the caller restricts the fold to Hard / Remand /
//     LibraryTop).
// The later act needs one more exchange act than the stacked one, so under the depth-wave PRICE (AdmitWaves) it may sit
// past a finite budget's last wave: the fold is exact at an unlimited budget (every wave) and a re-pricing below it.
bool RedundantSameCounter(const duelresp::ExchangeCtx& c, int holder, int target_ordinal, const CardDefinition* d)
{
    static const bool on = EnvOn("MTG_EXCH_REDUNDANT_COUNTER_FOLD", true);
    if (!on || c.human || d == nullptr || target_ordinal < 0) { return false; }
    for (const duelresp::ExchangeCtx::Item& it : c.stack)
    {
        if (!it.gone && it.ctrl == holder && it.target == target_ordinal && it.def == d) { return true; }
    }
    return false;
}

// STAGE2-DELVER C2 (docs/design/duel-stage2-delver.md section 5): MODAL COUNTERS IN A COUNTER WAR. Before this the deeper
// nodes (level >= 3) offered hand counters only: a Cryptic Command / Sublime Epiphany / Archmage's Charm in the holder's
// hand could counter the window's spell (levels 1-2: ModalOptions, ModalAnswerOptions) but never a counter cast back at
// it, so "Counterspell, Counterspell back, Cryptic (counter + draw)" was unfindable. This is a COMPLETENESS fix: every
// option it adds is a legal cast (the card in hand, its cost payable at the node's state, every mode of the plan with a
// legal target), searched beside pass and every other option. LEVER MTG_EXCH_MODAL_COUNTERS, DEFAULT ON (it adds only
// legal options; =0 restores the old menu for an A/B).
// THE PLANS: every EnumerateModalPlans plan that holds the counter mode aimed at THIS object (one option per plan), the
// other modes resolving as at levels 1-2:
//   * the ACTIVE side (X, player 0 of X's state) -- as ModalAnswerOptions: every non-counter mode resolves in X's state
//     through the shared resolver (we are player 0); "target player draws" at the responder is not offered (the same
//     stated partial as level 2: an X object has no Y-state part for a draw);
//   * the RESPONDER (Y) -- as ModalOptions' split: the opposing bounce / tap / fog in X's state (`resolve`, Y is player 1),
//     our draws, our own bounce and the token copy in our state (`resolve_own`), the copy's projection in `resolve`;
//     "target player draws" at X as ModalOptions offers it (the MTG_MODAL_OPP_DRAW_DECKING_ONLY lever included).
//   * The card moves through Player::casting (card_number: the driver's CastToStack / LeaveStack), as the hand counters'
//     do; pay / pay_active pay the mana and fire the cast triggers only.
//   * Target kinds: a SPELL object -> the CounterSpell mode (spell_target; an uncounterable spell folds by rule 3); an
//     ACTIVATED / TRIGGERED object -> the CounterAbility mode (Sublime; ability_target). At an S1 trigger point's object 0
//     the option is offered only when the site can honour it (PrioritySite::counterable) and the trigger is the active
//     side's, as ModalOptions' C9 branch requires.
// STATED GAPS (never an illegal option): a plan that counters TWO objects (Sublime's spell + ability modes at once) --
// one Option carries one counter_target; Dawn Charm's "counter target spell that targets you" (the item carries no player
// targets); a modal card with {X} (IsModalCard excludes it, as everywhere in the duel).
bool ExchModalCountersOn()
{
    static const bool on = EnvOn("MTG_EXCH_MODAL_COUNTERS", true);
    return on;
}

void ExchangeModalCounters(const duelresp::ExchangeCtx& c, const duelresp::ExchangeCtx::Item& t, const SpellFacts* f,
                           const std::string& tl, const std::vector<int>& unusable, const std::vector<int>& gone,
                           std::vector<Option>& out)
{
    const bool x_holds = c.holder_is_active;
    const GameState& X = *c.active;
    const GameState& own = x_holds ? X : *c.owner;
    const int holder = x_holds ? 0 : 1;
    const bool ability = f == nullptr;
    if (ability && t.ordinal == 0 && c.site != nullptr && c.site->spell == nullptr)
    {
        // An S1 point's own object: only a site that skips a countered trigger, and only the active side's trigger.
        if (!c.site->counterable || c.site->object == nullptr || c.site->object->controller_index != 0) { return; }
    }
    const ModalMode want = ability ? ModalMode::CounterAbility : ModalMode::CounterSpell;
    const std::vector<int> none;
    std::vector<std::string> names;
    for (const Card& h : own.players[0].hand)
    {
        const CardDefinition* d = Def(h);
        if (!IsModalCard(d)) { continue; }
        const int wi = ModalModeIndex(*d, want);
        if (wi < 0) { continue; }
        if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }   // copies: identical
        names.push_back(h.m_name.str());
        const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);
        if (!(x_holds ? CanPayLive(X, none, cost) : CanPayLive(own, unusable, cost))) { continue; }
        ModalCtx mc;
        mc.controller = holder;
        mc.human = c.human;
        mc.opp_draw = !x_holds
                   && (c.human || !ModalOppDrawDeckingOnly() || ModalDecks(X, d->params.modal_target_player_draws));
        mc.bounce_sides = 3;
        mc.allow_steal = true;
        mc.spell_target = !ability;
        mc.spell_uncounterable = !ability && f->uncounterable;
        mc.spell_targets_caster = false;   // stated gap (above)
        mc.ability_target = ability;
        std::vector<ModalPlan> plans;
        EnumerateModalPlans(X, *d, mc, plans);
        const int hn = h.m_number;
        const CardDefinition* dd = d;
        for (const ModalPlan& mp : plans)
        {
            if (!mp.Has(wi)) { continue; }   // a counter war's option counters this object
            Option o;
            o.label = h.m_name.str() + " (" + ModalPlanLabel(X, *d, mp, holder) + ") -> " + tl;
            o.spell_def = d;
            o.spell_number = hn;
            o.cast_def = d;
            o.card_number = hn;   // through the casting zone (D2): the driver moves the card
            o.counter = Option::Counter::Graveyard;
            o.counter_target = t.ordinal;
            if (x_holds)
            {
                o.pay_active = [cost, none, dd](GameState& g)
                {
                    (void)PayMana(g, none, cost);
                    FireOnCastTriggers(g, *dd, cost.ManaValue());
                };
                const ModalPlan plan = mp;
                o.resolve = [dd, plan](GameState& g)
                {
                    ResolveModalSpell(g, 0, *dd, plan, dd->card.m_name.str());   // the counter modes: the driver's
                    if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
                };
                out.push_back(std::move(o));
                continue;
            }
            // The responder: ModalOptions' split of one plan across the two states.
            unsigned x_modes = 0;
            int you_draw = 0, opp_draw_n = 0, own_bounce = 0, copy_own = 0;
            bool copy = false;
            for (std::size_t i = 0; i < d->params.modal_modes.size(); ++i)
            {
                if (!mp.Has(static_cast<int>(i))) { continue; }
                const ModalMode m = d->params.modal_modes[i];
                if (ModalModeCounters(m)) { continue; }
                if (m == ModalMode::TargetPlayerDraws && mp.tgt[i] == 1)
                { opp_draw_n += d->params.modal_target_player_draws; continue; }
                if (m == ModalMode::YouDraw) { you_draw += d->params.modal_you_draw; continue; }
                if (m == ModalMode::TargetPlayerDraws) { you_draw += d->params.modal_target_player_draws; continue; }
                if ((m == ModalMode::BouncePermanent || m == ModalMode::BounceNonland) && mp.tgt[i] >= kProjBase
                    && ModalBfIndexOf(X, mp.tgt[i]) >= 0
                    && X.battlefield[static_cast<std::size_t>(ModalBfIndexOf(X, mp.tgt[i]))].controller_index == 1)
                { own_bounce = mp.tgt[i] - kProjBase; }
                if (m == ModalMode::TokenCopyOwnCreature)
                {
                    copy = true;
                    copy_own = mp.tgt[i] - kProjBase;
                    if (std::find(gone.begin(), gone.end(), copy_own) != gone.end()) { copy_own = 0; }
                    continue;
                }
                x_modes |= 1u << i;
            }
            if (copy && copy_own <= 0) { continue; }
            o.pay = [cost, unusable, dd](GameState& g)
            {
                (void)PayMana(g, unusable, cost);
                FireOnCastTriggers(g, *dd, cost.ManaValue());
            };
            GameState after = own;
            o.pay(after);
            o.pay_active = TapProjections(TapsOf(own, after));
            if (you_draw > 0 || copy || own_bounce > 0)
            {
                const std::string nm = d->card.m_name.str();
                o.resolve_own = [you_draw, copy_own, own_bounce, nm](GameState& g)
                {
                    if (own_bounce > 0)
                    {
                        const int i2 = BfIndex(g, own_bounce);
                        if (i2 >= 0) { (void)ReturnPermanentToOwnersHand(g, i2, nm); (void)SweepOrphanedAuras(g); }
                    }
                    if (copy_own > 0)
                    {
                        const int i2 = BfIndex(g, copy_own);
                        if (i2 >= 0) { const Card src = g.battlefield[static_cast<std::size_t>(i2)].card; CreateTokenCopyOfCard(g, 0, src); }
                    }
                    if (you_draw > 0) { TrickDraw(g, 0, you_draw); }
                };
            }
            std::function<void(GameState&)> project;
            if (copy)
            {
                GameState with_copy = own;
                const int i2 = BfIndex(with_copy, copy_own);
                if (i2 >= 0) { const Card src = with_copy.battlefield[static_cast<std::size_t>(i2)].card; CreateTokenCopyOfCard(with_copy, 0, src); }
                project = PutResolve(own, with_copy, -1, false);
            }
            if (x_modes != 0 || project || opp_draw_n > 0)
            {
                const ModalPlan plan = mp;
                o.resolve = [dd, plan, x_modes, project, opp_draw_n](GameState& g)
                {
                    if (x_modes != 0) { ResolveModalSpell(g, 1, *dd, plan, dd->card.m_name.str(), x_modes); }
                    if (project) { project(g); }
                    if (opp_draw_n > 0) { TrickDraw(g, 0, opp_draw_n); }
                    if (g.deck_has_type_statics) { (void)RefreshTypeStatics(g); }
                };
                o.remap_spell_targets = true;
            }
            out.push_back(std::move(o));
        }
    }
}

void ExchangeMenu(const duelresp::ExchangeCtx& c, std::vector<duelresp::Option>& out)
{
    if (c.active == nullptr) { return; }
    const bool x_holds = c.holder_is_active;
    if (!x_holds && c.owner == nullptr) { return; }   // Y's state is not tracked: nothing deeper to build from
    const GameState& X = *c.active;
    const GameState& own = x_holds ? X : *c.owner;   // the holder's own state (player 0 there)
    const int holder = x_holds ? 0 : 1;
    const std::vector<int> none;
    const std::vector<int> unusable = x_holds ? none : Unusable(X, own);
    const std::vector<int> gone = x_holds ? none : Gone(X, own);
    // W3-X (E52): RE-PRIORITY after an own option resolved -- the responder's own-action families on this node's tracked
    // state when nothing is left above the window's object (XSpellWindow.inc OwnActionsAtRepriority; closes the
    // "non-counter options are not offered deeper" gap stated above for those families).
    if (!x_holds) { OwnActionsAtRepriority(c, out); }
    auto other_pays = [&c](int n) { return c.other_can_pay && c.other_can_pay(n); };
    // The exact payment for both holders (duel sweep 2 N1/N2, extended to the W3-R3 exchange menu at integration): the
    // flat pool's colour optimism is never the answer by itself.
    auto payable = [&](const ManaCost& cost)
    { return x_holds ? CanPayLive(X, none, cost) : CanPayLive(own, unusable, cost); };
    const int my_life = x_holds ? X.players[0].life : X.players[1].life;   // Y's life as X's view carries it
    for (auto it = c.stack.rbegin(); it != c.stack.rend(); ++it)   // top first: the likeliest target leads the menu
    {
        const duelresp::ExchangeCtx::Item& t = *it;
        if (t.gone || t.ctrl == holder) { continue; }
        // STAGE2-DELVER C2: an opposing ABILITY on the stack is a CounterAbility target (Sublime Epiphany), nothing else's.
        if (t.obj == Option::Obj::Activated || t.obj == Option::Obj::Triggered)
        {
            if (ExchModalCountersOn())
            { ExchangeModalCounters(c, t, nullptr, t.label.empty() ? std::string("ability") : t.label, unusable, gone, out); }
            continue;
        }
        if (t.obj != Option::Obj::Spell || t.def == nullptr) { continue; }
        int chosen_x = 0;
        if (t.ordinal == 0 && c.site != nullptr && c.site->spell != nullptr) { chosen_x = c.site->spell->chosen_x.value_or(0); }
        const SpellFacts f = FactsOf(X, t.ctrl, t.def, chosen_x);   // integration: P24's (state, caster) form, X's view
        int ctrl_gy = -1;
        if (t.ctrl == 0) { ctrl_gy = static_cast<int>(X.players[0].graveyard.size()); }
        else if (c.owner != nullptr) { ctrl_gy = static_cast<int>(c.owner->players[0].graveyard.size()); }
        const std::string tl = t.label.empty() ? SpellLabel(f) : t.label;
        std::vector<std::string> names;
        for (const Card& h : own.players[0].hand)
        {
            const CardDefinition* d = Def(h);
            const CtrKind k = HandCounterKind(d);
            if (k == CtrKind::None || k == CtrKind::Charm || !CounterLegal(k, d, f, ctrl_gy)) { continue; }
            if (x_holds && k == CtrKind::Tax && other_pays(d->params.counter_unless_pays)) { continue; }   // THE PRUNES
            if ((k == CtrKind::Hard || k == CtrKind::Remand || k == CtrKind::LibraryTop)
                && RedundantSameCounter(c, holder, t.ordinal, d))
            { continue; }   // a sound fold: a copy of this counter already targets this object (s7fix-ce item 4)
            if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
            names.push_back(h.m_name.str());
            const int hn = h.m_number;
            const int draw = (k == CtrKind::Remand || k == CtrKind::Hard) ? d->params.draw : 0;   // Remand, Dismiss
            const CardDefinition* dd = d;
            auto base = [&](const std::string& how)
            {
                Option o;
                o.label = h.m_name.str() + how + " -> " + tl;
                o.spell_def = d;
                o.spell_number = hn;
                o.card_number = hn;   // through the casting zone (D2): the driver moves the card, no closure does
                o.counter = DestOf(k);
                o.counter_target = t.ordinal;
                if (k == CtrKind::Tax) { o.tax = d->params.counter_unless_pays; }
                if (draw > 0)
                {
                    // "Draw a card" on RESOLUTION, in the caster's own state (never when countered or fizzled).
                    if (x_holds) { o.resolve = [draw](GameState& g) { TrickDraw(g, 0, draw); }; }
                    else { o.resolve_own = [draw](GameState& g) { TrickDraw(g, 0, draw); }; }
                }
                return o;
            };
            const ManaCost cost = EffectiveSpellCostFor(*d, own, 0);
            if (payable(cost))
            {
                Option o = base("");
                if (x_holds)
                {
                    o.pay_active = [cost, none, dd](GameState& g)
                    {
                        (void)PayMana(g, none, cost);
                        FireOnCastTriggers(g, *dd, cost.ManaValue());
                    };
                }
                else
                {
                    o.pay = [cost, unusable, dd](GameState& g)
                    {
                        (void)PayMana(g, unusable, cost);
                        FireOnCastTriggers(g, *dd, cost.ManaValue());
                    };
                    GameState after = own;
                    o.pay(after);
                    o.pay_active = TapProjections(TapsOf(own, after));
                }
                out.push_back(std::move(o));
            }
            // The pitch (CR 118.9), as CounterOptions (responder: the driver's searched pitch) and AnswerOptions (active:
            // one option per distinct pitchable name; "not your turn" pitches are not legal on its own turn).
            const CardParams& pp = d->params;
            if (pp.pitch_alt_cost_color.empty() || my_life <= pp.pitch_alt_cost_life) { continue; }
            const int life = pp.pitch_alt_cost_life;
            if (!x_holds)
            {
                if (!PitchPayable(own.players[0].hand, pp.pitch_alt_cost_color, pp.pitch_alt_cost_count, hn)) { continue; }
                Option o = base(" (pitch" + (life > 0 ? ", " + std::to_string(life) + " life" : std::string()) + ")");
                o.pitch_color = pp.pitch_alt_cost_color;
                o.pitch_count = std::max(1, pp.pitch_alt_cost_count);
                o.pay = [dd](GameState& g) { FireOnCastTriggers(g, *dd, 0); };
                if (life > 0) { o.pay_active = [life](GameState& g) { g.players[1].life -= life; }; }
                out.push_back(std::move(o));
                continue;
            }
            if (pp.pitch_alt_cost_not_your_turn || pp.pitch_alt_cost_count > 1) { continue; }
            for (int pn : PitchableHand(own.players[0].hand, pp.pitch_alt_cost_color, hn))
            {
                std::string pname = "?";
                for (const Card& hc : own.players[0].hand) { if (hc.m_number == pn) { pname = hc.m_name.str(); break; } }
                Option o = base(" (pitch " + pname + (life > 0 ? ", " + std::to_string(life) + " life" : std::string()) + ")");
                o.pay_active = [pn, life, dd](GameState& g)
                {
                    std::vector<Card> ex;
                    if (!TakeFromHand(g, pn, ex)) { return; }
                    for (Card& c2 : ex) { g.exile.push_back(std::move(c2)); }
                    g.players[0].life -= life;   // life LOSS (CR 119.4), not damage
                    FireOnCastTriggers(g, *dd, 0);
                };
                out.push_back(std::move(o));
            }
        }
        // STAGE2-DELVER C2: the modal counters at this spell (an uncounterable one folds by rule 3 in the enumerator).
        if (ExchModalCountersOn()) { ExchangeModalCounters(c, t, &f, tl, unusable, gone, out); }
        if (f.uncounterable) { continue; }
        // Battlefield tax counters. The holder's Merfolk / Wanderers: X's in X's state; Y's in its own state, their
        // projections in X's (a sacrifice moves both, as CounterOptions' Hexcatcher does).
        auto add_tax = [&](const std::string& label, int tax, int sac)
        {
            Option o;
            o.label = label + " -> " + tl;
            o.counter = Option::Counter::Graveyard;
            o.counter_target = t.ordinal;
            o.tax = tax;
            if (x_holds)
            {
                o.pay_active = [sac](GameState& g)
                {
                    const int i = BfIndex(g, sac);
                    if (i >= 0 && g.battlefield[static_cast<std::size_t>(i)].controller_index == 0) { SacrificePermanentAt(g, 0, i); }
                };
            }
            else
            {
                o.pay = [sac](GameState& g) { SacrificeOwn(g, sac); };
                o.pay_active = SacProjection(own, sac);
            }
            out.push_back(std::move(o));
        };
        if (!f.creature && !(x_holds && other_pays(1)))
        {
            bool hex_out = false;
            for (const Permanent& p : own.battlefield)
            {
                if (p.controller_index == 0 && IsHexcatcher(p.card)
                    && std::find(gone.begin(), gone.end(), p.card.m_number) == gone.end())
                { hex_out = true; break; }
            }
            if (hex_out)
            {
                for (int sn : SacCandidates(own, unusable, gone, [](const Card& cd) { return IsMerfolk(cd); }))
                {
                    const std::string nm = x_holds ? NameOf(X, sn) : NameOf(X, kProjBase + sn);
                    add_tax("Vodalian Hexcatcher (sacrificing " + nm + ")", 1, sn);
                }
            }
        }
        if (f.instant_or_sorcery)
        {
            std::vector<int> taxes;
            for (const Permanent& p : own.battlefield)
            {
                if (p.controller_index != 0 || !IsWanderer(p.card)
                    || std::find(gone.begin(), gone.end(), p.card.m_number) != gone.end())
                { continue; }
                int tax = p.EffectivePower();
                if (!x_holds)
                {
                    const int i = BfIndex(X, kProjBase + p.card.m_number);   // its projection's power (this turn's pumps)
                    if (i < 0) { continue; }
                    tax = X.battlefield[static_cast<std::size_t>(i)].EffectivePower();
                }
                if (tax <= 0 || (x_holds && other_pays(tax)) || std::find(taxes.begin(), taxes.end(), tax) != taxes.end())
                { continue; }
                taxes.push_back(tax);
                add_tax("Mausoleum Wanderer (power " + std::to_string(tax) + ")", tax, p.card.m_number);
            }
        }
    }
}
}  // namespace opresp

// W3-R3: the Responder's deeper-node default (DuelResponse.h), out of line so DuelResponse.h need not see opresp.
void duelresp::Responder::DeeperExchangeMenu(const ExchangeCtx& c, std::vector<Option>& out) const
{
    opresp::ExchangeMenu(c, out);
}

// W3-TRIG: trigger response windows (OpponentResponses.h TriggerWindowKinds / TriggerMenu).
#include "TriggerResponses.inc"

namespace opresp
{
// S8 stompy item 2: see the comment above PutTutorTargets and OpponentResponses.h.
std::vector<std::string> OrderFreeTutorNames(const GameState& g, int controller, const CardParams& p)
{
    GameState c = g;
    std::vector<Card> lib(c.players[static_cast<std::size_t>(controller)].library.begin(),
                          c.players[static_cast<std::size_t>(controller)].library.end());
    std::stable_sort(lib.begin(), lib.end(),
                     [](const Card& a, const Card& b) { return a.m_name.str() < b.m_name.str(); });
    auto& dst = c.players[static_cast<std::size_t>(controller)].library;
    for (std::size_t i = 0; i < lib.size() && i < dst.size(); ++i) { dst[i] = lib[i]; }
    std::vector<std::string> out;
    for (const std::string& n : RankedTutorCandidates(ResolveProvider(c), c, controller, p))
    { if (std::find(out.begin(), out.end(), n) == out.end()) { out.push_back(n); } }
    return out;
}

// s10fix-counterhold: see OpponentResponses.h. The mana-value bar of rule 3 (the "costliest spell" reading of the design's
// option A for a spell nobody declared): every small-set key spell without a declaration costs 4 or more, every cheap
// enabler (a 1-mana Aura, a cantrip, Light Up the Stage, Brainsurge, Seething Song) less. Stated misses: a cheap sweeper
// (Toxic Deluge, 3) and a lethal spell whose damage is not a fixed amount (Price of Progress) are not countered here.
bool PlayoutCounterWorthy(const GameState& active, const StackEntry& spell, const DecisionProvider* threat_owner,
                          const DecisionProvider* remover)
{
    constexpr int kMvBar = 4;
    const CardDefinition* d = Def(spell.source);
    const int x = spell.controller_index;
    if (d == nullptr || x < 0 || x > 1) { return false; }
    const int y = 1 - x;
    const bool nonperm = d->card.IsInstant() || d->card.IsSorcery();
    // 1. Lethal fixed burn at the responder.
    if (d->tmpl == CardTemplate::DirectDamage && nonperm)
    {
        const CardParams& p = d->params;
        if ((p.targeting == Targeting::Any || p.targeting == Targeting::Player || p.targeting == Targeting::Multi)
            && !p.damage_divided && !d->card.m_mana_cost.has_x)
        {
            const int dmg = std::max(p.damage, p.landfall_damage);
            if (dmg > 0 && dmg >= active.players[static_cast<std::size_t>(y)].life) { return true; }
        }
    }
    // 2. A permanent spell the owner's class declares: T1 or above is countered, a lower declared tier is not.
    if (!nonperm && threat_owner != nullptr)
    {
        GameState w = active;
        Permanent pm;
        pm.card = spell.source;
        pm.controller_index = pm.owner_index = x;
        pm.entered_this_turn = true;
        pm.fade_counters = std::max(0, d->params.fading_counters);
        w.battlefield.push_back(pm);
        ThreatCtx ctx;
        ctx.remover = remover;
        const int tier = threat_owner->ThreatTier(w, static_cast<int>(w.battlefield.size()) - 1, ctx);
        if (tier > 0) { return tier >= 3 * DecisionProvider::kThreatTierStep; }
    }
    // 3. Undeclared: the mana-value bar.
    const int mv = PrintedSpellManaValue(*d)
                 + (d->card.m_mana_cost.has_x ? spell.chosen_x.value_or(0) * std::max(1, d->card.m_mana_cost.x_pips) : 0);
    return mv >= kMvBar;
}
// prunes-cyc item 1: see OpponentResponses.h.
bool LethalFixedBurnAt(const GameState& active, const StackEntry& spell)
{
    const CardDefinition* d = Def(spell.source);
    const int x = spell.controller_index;
    if (d == nullptr || x < 0 || x > 1) { return false; }
    if (d->tmpl != CardTemplate::DirectDamage || !(d->card.IsInstant() || d->card.IsSorcery())) { return false; }
    const CardParams& p = d->params;
    if (!(p.targeting == Targeting::Any || p.targeting == Targeting::Player || p.targeting == Targeting::Multi)
        || p.damage_divided || d->card.m_mana_cost.has_x)
    { return false; }
    const int dmg = std::max(p.damage, p.landfall_damage);
    return dmg > 0 && dmg >= active.players[static_cast<std::size_t>(1 - x)].life;
}
int ReturnCounterThreatScore(const GameState& active, const StackEntry& spell, const DecisionProvider* threat_owner,
                             const DecisionProvider* remover)
{
    constexpr int kLethal = 1 << 20, kMvWeight = 8, kMaxTierLevel = 5;
    const CardDefinition* d = Def(spell.source);
    const int x = spell.controller_index;
    if (d == nullptr || x < 0 || x > 1) { return 0; }
    if (LethalFixedBurnAt(active, spell)) { return kLethal; }
    const int mv = PrintedSpellManaValue(*d)
                 + (d->card.m_mana_cost.has_x ? spell.chosen_x.value_or(0) * std::max(1, d->card.m_mana_cost.x_pips) : 0);
    int level = 0;
    const bool nonperm = d->card.IsInstant() || d->card.IsSorcery();
    if (!nonperm && threat_owner != nullptr)
    {
        GameState w = active;
        Permanent pm;
        pm.card = spell.source;
        pm.controller_index = pm.owner_index = x;
        pm.entered_this_turn = true;
        pm.fade_counters = std::max(0, d->params.fading_counters);
        w.battlefield.push_back(pm);
        ThreatCtx ctx;
        ctx.remover = remover;
        const int tier = threat_owner->ThreatTier(w, static_cast<int>(w.battlefield.size()) - 1, ctx);
        level = std::clamp(tier / DecisionProvider::kThreatTierStep, 0, kMaxTierLevel);
    }
    return std::max(0, mv) * kMvWeight + level;
}
// prunes-cyc item 4: see OpponentResponses.h.
bool EndStepDrawCard(const CardDefinition& d) { return EotKindOf(&d) == EotKind::Draw; }
}  // namespace opresp
