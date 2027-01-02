#include "EnchantedEveningDuel.h"
#include "EeHandEval.h"
#include "CardRoles.h"
#include "SpdPrunes.h"          // spd-prunecyc P3 census
#include "../BudgetBindLog.h"   // spd-prunecyc P3: bindlog::t_in_forecast
#include "../HeuristicArm.h"
#include "../ManaPayment.h"
#include "../../core/EnvFlags.h"
#include "../../cards/CardDatabase.h"
#include "../../core/ControlInject.h"
#include "../../core/SpellEffects.h"
#include "../../core/ModalSpell.h"   // Austere Command: ModalDestroyAllTakes (MassThreat)
#include "../../duel/DuelChannel.h"
#include <algorithm>
#include <optional>
#include <utility>
// Enchanted Evening duel overrides (see EnchantedEveningDuel.h). The out-of-line DuelName() anchors the class's vtable in this file.

const char* EnchantedEveningDuel::DuelName() const { return "EnchantedEveningDuel"; }

// The lock / combo pieces this deck relies on (an OPPONENT's profile reads them: relies_on_art_ench, round-2 Q1 default
// "any card the deck's provider names as a lock or combo piece"). Read once at duel setup; never in play.
bool EnchantedEveningDuel::IsLockOrComboPiece(const CardDefinition& def) const
{
    const std::string n = def.card.m_name.str();
    return n == "Opalescence" || n == "Enchanted Evening" || n == "Parallax Wave";
}

// R2-47: a block or sacrifice that trades an enchantment creature away also loses its engine effect.
// These are board points, below the leaf's survival and race clocks. The projected names carry " (opp)";
// prefix matching works on both the real and projected board. Fade counters are public in Snapshot.
int EnchantedEveningDuel::DefenderPermanentValue(const GameState& s, int owner, int perm_index) const
{
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    if (p.controller_index != owner) { return 0; }
    const std::string n = p.card.m_name.str();
    auto is = [&](const char* name) { return n == name || n == std::string(name) + " (opp)"; };
    if (is("Opalescence") || is("Enchanted Evening")) { return 30; }
    if (is("Enchantress's Presence")) { return 18; }
    if (is("Sterling Grove")) { return 18; }
    if (is("Parallax Wave")) { return 8 + 4 * std::max(0, p.fade_counters); }
    return 0;
}

// ==== E1: THIS DECK'S THREAT TIERS (docs/design/duel-threat-tiers-draft.md section 1) ===================================
// THE PRE-Q4 TIERS (MTG_DUEL_THREAT_E1A=0, the A/B control arm), kept verbatim below as PreQ4Tier:
// Read from the REMOVER's state: our permanent there is usually a projection ("<name> (opp)"; fade counters and land-Aura
// hosts travel, the hidden hand does not). Public information only. Tiers (kThreatTierStep each):
//   T0  Sterling Grove, the ONLY one we control (USER Q-B 2026-12-19: "Sterling Grove should be something to target
//       here": under Enchanted Evening it shrouds every other enchantment of ours, so it is the shield).
//   T1  Opalescence (+20 paired with Enchanted Evening or a Wave on board), Enchanted Evening (+20 with Opalescence on
//       board), Parallax Wave (4 per fade counter, +10 per card of the REMOVER's it holds: they return when it leaves),
//       Oblivion Ring holding a card of the remover's (that card comes back).
//   T2  Enchantress's Presence; a second Sterling Grove (the tutor role); Wild Growth / Utopia Sprawl while we have 3
//       or fewer lands and neither lock piece (Opalescence, Enchanted Evening) is on the battlefield.
//   T3  Wild Growth, Utopia Sprawl; Exploration; our nonbasic lands (Temple Garden, Sunpetal Grove, an uncracked fetch).
//   below T3 (inside tier 0, above untagged): an Oblivion Ring holding nothing of the remover's.
//   untagged: basic lands, anything else (the generic RemovalValue decides).
namespace
{
int PreQ4Tier(const GameState& s, int perm_index)
{
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const int owner = p.controller_index, remover = 1 - owner;
    const std::string n = duelprov::BaseName(p);
    constexpr int T = DecisionProvider::kThreatTierStep;
    auto owner_has = [&](const char* name)
    {
        int c = 0;
        for (const Permanent& q : s.battlefield)
        { if (q.controller_index == owner && duelprov::BaseName(q) == name) { ++c; } }
        return c;
    };
    // Cards of the remover's held by our permanent `p` (Wave / O-Ring linked exile, CR 607.2a / 610.3c).
    auto held = [&]()
    {
        int c = 0;
        for (const Card& e : s.exile)
        {
            if (CardIsExileUntilLeaves(e) && ExileUntilLeavesSource(e) == p.card.m_number
                && ExileUntilLeavesOwner(e) == remover) { ++c; }
        }
        return c;
    };
    if (n == "Sterling Grove") { return owner_has("Sterling Grove") == 1 ? 4 * T : 2 * T; }
    if (n == "Opalescence")
    { return 3 * T + 30 + ((owner_has("Enchanted Evening") > 0 || owner_has("Parallax Wave") > 0) ? 20 : 0); }
    if (n == "Enchanted Evening") { return 3 * T + 25 + (owner_has("Opalescence") > 0 ? 20 : 0); }
    if (n == "Parallax Wave") { return 3 * T + std::min(T - 1, 4 * std::max(0, p.fade_counters) + 10 * held()); }
    if (n == "Oblivion Ring") { return held() > 0 ? 3 * T : 50; }
    if (n == "Enchantress's Presence") { return 2 * T + 20; }
    if (n == "Wild Growth" || n == "Utopia Sprawl")
    {
        int lands = 0;
        for (const Permanent& q : s.battlefield) { if (q.controller_index == owner && q.card.IsLand()) { ++lands; } }
        const bool early = lands <= 3 && owner_has("Opalescence") == 0 && owner_has("Enchanted Evening") == 0;
        return (early ? 2 * T : 1 * T) + 10;
    }
    if (n == "Exploration") { return 1 * T + 5; }
    if (p.card.IsLand() && !p.card.HasSupertype(Supertype::Basic)) { return 1 * T; }
    return 0;
}

// ---- THE USER's Q4 AMENDMENTS (2026-12-22; MTG_DUEL_THREAT_E1A, DEFAULT ON) ------------------------------------------
// Q4, verbatim: "That seems somewhat reasonable though there would be a number of games where I would target Parallax
// Wave over Enchanted Evening. It partially depends on how big a threat Parallax Wave is to our deck and what it has
// already exiled. Note that Opalescence is always the top target if the Combo is active and the effect can hit it. The
// reason being that it is the only enchantment that the combo cannot protect. This applies to the Sink into Stupor case
// as well."
//
// (b) THE COMBO RULE. The combo is LIVE when we control Opalescence and a Parallax Wave with a fade counter. Rules
//     premise (cards.json oracle text; CR 607.2a / 608.2b / 400.7): Opalescence animates each OTHER non-Aura enchantment,
//     so under it every such enchantment of ours is a creature the Wave can exile in response to an answer (the answer
//     loses its target) and the Wave can then exile itself to return them as new objects. Opalescence itself is not a
//     creature (one copy never animates itself), so the Wave cannot target it: it is the only enchantment the combo
//     cannot protect. While the combo is live Opalescence is therefore the ALWAYS-FIRST target (5T, above even the lone
//     Sterling Grove), for every answer, temporary or not; "the effect can hit it" is the consumer's legality (a
//     creature-only answer never sees it; a Grove's shroud already makes it illegal). Edge stated, not special-cased:
//     with TWO Opalescences each animates the other and the Wave could protect one; the USER's "always" is kept.
// (a) THE WAVE VALUE (replaces the old 4 per counter + 10 per held card), in tier-T1 points, capped at 99:
//       W = H + X + D
//       H = sum over the REMOVER's cards exiled with this Wave of (10 + v(card))   -- they come back when it leaves
//       X = sum of v(c) over the k most valuable of the remover's creatures the Wave can target now, k = the fade
//           counters (every such creature while the combo is live: the loop refreshes the counters)
//       D = 2 x r x cr, r = the counters left after those targets (5 while the combo is live), cr = the creature share
//           of the remover's nonland cards still to come (its library and hand, in its own state)
//       v(c) = 3 + min(max(mana value, power), 10), + 3 when the remover's own tier declaration puts c at T1 or above
//     Enchanted Evening is 25 (45 with Opalescence on the battlefield), Opalescence 30 (50 paired), so the Wave
//     outranks Enchanted Evening exactly when W exceeds those: a remover with several creatures facing a fresh Wave, or
//     one whose cards the Wave already holds (docs/design/duel-threat-tiers-draft.md "Q4 amendments": worked cases).
// (c) THE TEMPORARY-ANSWER AMENDMENT (proposed with E1, kept where (b) does not override it): against a bounce, a Wave
//     or an Oblivion Ring HOLDING the remover's cards comes first (4T + 50: they come back for good, the permanent only
//     for a recast); a lock piece is T1 only with its pair on the battlefield (Enchanted Evening unpaired: T2 + 25); an
//     unpaired Opalescence ranks below Enchantress's Presence (T2 + 10 against Presence's T2 + 20).
// Unchanged from the pre-Q4 tiers: the lone Grove T0, Presence, the second Grove, the mana Auras, Exploration, lands.
int OwnerCount(const GameState& s, int owner, const char* name)
{
    int c = 0;
    for (const Permanent& q : s.battlefield)
    { if (q.controller_index == owner && duelprov::BaseName(q) == name) { ++c; } }
    return c;
}
bool WaveOpalComboLive(const GameState& s, int owner)
{
    if (OwnerCount(s, owner, "Opalescence") == 0) { return false; }
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == owner && duelprov::BaseName(q) == "Parallax Wave" && q.fade_counters > 0) { return true; }
    }
    return false;
}
int CardThreatValue(int mv, int power) { return 3 + std::min(std::max(mv, power), 10); }
// The remover's cards held by our permanent `p` (Wave / O-Ring linked exile, CR 607.2a / 610.3c): count and value.
std::pair<int, int> HeldOfRemover(const GameState& s, const Permanent& p, int remover)
{
    int n = 0, val = 0;
    for (const Card& e : s.exile)
    {
        if (!CardIsExileUntilLeaves(e) || ExileUntilLeavesSource(e) != p.card.m_number
            || ExileUntilLeavesOwner(e) != remover) { continue; }
        ++n;
        std::string nm = e.m_name.str();
        if (nm.size() > 6 && nm.compare(nm.size() - 6, 6, " (opp)") == 0) { nm.resize(nm.size() - 6); }
        const CardDefinition* d = CardDatabase::Instance().Lookup(nm);
        const int mv = std::max(0, e.m_mana_cost.ManaValue());
        const int pw = d != nullptr && d->card.m_power.has_value() ? std::max(0, *d->card.m_power) : 0;
        val += 10 + CardThreatValue(mv, pw);
    }
    return { n, val };
}
}  // namespace

int EnchantedEveningDuel::WaveThreatValue(const GameState& s, int perm_index, const ThreatCtx& ctx)
{
    constexpr int T = DecisionProvider::kThreatTierStep;
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const int owner = p.controller_index, remover = 1 - owner;
    const bool combo = WaveOpalComboLive(s, owner);
    const int f = std::max(0, p.fade_counters);
    std::vector<int> vals;
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    {
        const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
        if (q.controller_index != remover || !FadeExileTargetLegal(s, q, owner)) { continue; }
        int v = CardThreatValue(std::max(0, q.card.m_mana_cost.ManaValue()), std::max(0, q.EffectivePower()));
        if (ctx.remover != nullptr && ctx.remover->ThreatTier(s, i, ThreatCtx{}) >= 3 * T) { v += 3; }
        vals.push_back(v);
    }
    std::sort(vals.rbegin(), vals.rend());
    const int k = combo ? static_cast<int>(vals.size()) : std::min(f, static_cast<int>(vals.size()));
    int X = 0;
    for (int i = 0; i < k; ++i) { X += vals[static_cast<std::size_t>(i)]; }
    const int r = combo ? 5 : std::max(0, f - k);
    int creatures = 0, nonland = 0;
    auto tally = [&](const Card& c)
    {
        if (c.IsLand()) { return; }
        ++nonland;
        if (c.IsCreature()) { ++creatures; }
    };
    for (const Card& c : s.players[static_cast<std::size_t>(remover)].library) { tally(c); }
    for (const Card& c : s.players[static_cast<std::size_t>(remover)].hand) { tally(c); }
    const double cr = nonland > 0 ? static_cast<double>(creatures) / nonland : 0.0;
    const int D = static_cast<int>(2.0 * r * cr + 0.5);
    const int H = HeldOfRemover(s, p, remover).second;
    return std::min(T - 1, H + X + D);
}

int EnchantedEveningDuel::ThreatTier(const GameState& s, int perm_index, const ThreatCtx& ctx) const
{
    if (!duelprov::ThreatE1aOn()) { return PreQ4Tier(s, perm_index); }
    const Permanent& p = s.battlefield[static_cast<std::size_t>(perm_index)];
    const int owner = p.controller_index, remover = 1 - owner;
    const std::string n = duelprov::BaseName(p);
    constexpr int T = kThreatTierStep;
    const bool temp = ctx.temporary;
    if (n == "Opalescence")
    {
        if (WaveOpalComboLive(s, owner)) { return 5 * T; }   // (b): the always-first target
        const bool paired = OwnerCount(s, owner, "Enchanted Evening") > 0 || OwnerCount(s, owner, "Parallax Wave") > 0;
        if (temp && !paired) { return 2 * T + 10; }          // (c): below Enchantress's Presence
        return 3 * T + 30 + (paired ? 20 : 0);
    }
    if (n == "Enchanted Evening")
    {
        const bool paired = OwnerCount(s, owner, "Opalescence") > 0;
        if (temp && !paired) { return 2 * T + 25; }          // (c): unpaired, below T1
        return 3 * T + 25 + (paired ? 20 : 0);
    }
    if (n == "Parallax Wave" || n == "Oblivion Ring")
    {
        const auto [held_n, held_val] = HeldOfRemover(s, p, remover);
        if (temp && held_n > 0) { return 4 * T + 50 + std::min(49, held_val / 2); }   // (c): first against a bounce
        if (n == "Parallax Wave") { return 3 * T + WaveThreatValue(s, perm_index, ctx); }   // (a)
        return held_n > 0 ? 3 * T + std::min(T - 1, held_val) : 50;
    }
    return PreQ4Tier(s, perm_index);   // the rest is unchanged
}

void EnchantedEveningDuel::DestroyUpToArtEnchTargetOptions(const GameState& s, int controller,
                                                           std::vector<std::vector<int>>& options) const
{
    EnchantedEveningProvider::DestroyUpToArtEnchTargetOptions(s, controller, options);
    if (!duelprov::ThreatOrderOn() || Opp().threat_owner == nullptr || options.size() < 2) { return; }
    // Each set's key: its opposing targets' ThreatKeys, largest first; sets compare lexicographically (a superset with
    // the same leading targets ranks above the subset). Own targets add nothing. Stable: ties keep the engine order.
    auto key = [&](const std::vector<int>& set)
    {
        std::vector<long long> k;
        for (int bi : set)
        {
            if (bi < 0 || bi >= static_cast<int>(s.battlefield.size())
                || s.battlefield[static_cast<std::size_t>(bi)].controller_index == controller) { continue; }
            k.push_back(ThreatKey(s, bi));
        }
        std::sort(k.rbegin(), k.rend());
        return k;
    };
    const std::vector<std::vector<int>> before = options;
    std::vector<std::vector<long long>> keys;
    for (const auto& o : options) { keys.push_back(key(o)); }
    std::vector<std::size_t> ord(options.size());
    for (std::size_t i = 0; i < ord.size(); ++i) { ord[i] = i; }
    std::stable_sort(ord.begin(), ord.end(), [&](std::size_t a, std::size_t b) { return keys[a] > keys[b]; });
    std::vector<std::vector<int>> out;
    out.reserve(options.size());
    for (std::size_t i : ord) { out.push_back(options[i]); }
    options.swap(out);
    if (options != before) { duelprov::ThreatCensus("E1", "force"); }
}

// ==== WP10b: EE's RESPONSE MENU on the opponent's turn (duel-audit-round2.md R2-13) =====================================
// The windows are WP10a's (core/DuelResponseHooks.h; the driver's GenericWindow searches {pass} + this menu with the
// Force of Vigor windows' whole-position scorer). Every option here is a legal instant-speed action of ours; the menu
// RESTRICTS (only actions that answer something this window shows) and ORDERS (most valuable permanents first); it
// never picks: pass is always a candidate and wins ties (CLAUDE.md "NO GREEDY", "DO NOTHING MORE").
//
// TWO STATES (DuelResponse.h): the active side's REAL state, where our permanents are projections (number kProj + ours,
// controller 1), and our own state, where the real cards are. Each option mirrors itself in both: `pay_active` /
// `resolve` in the active state now (so the rest of the turn -- the spell, the combat -- sees it), `pay` in ours after
// the turn (DuelRunner ApplyResponses, which runs BEFORE the channel's messages, so a Wave our action exiled our cards
// with is still ours to leave by the active side's Destroy message: the linked cards then come back in our state).
//
// THE OPTIONS, by window:
//  AFTER CAST (the active side's spell about to resolve, CR 117.4):
//   (1) It TARGETS only our permanents: Parallax Wave exiles each target (one fade counter each, CR 602.2b), so every
//       target is illegal and the spell does not resolve (CR 608.2b: it goes to the graveyard -- the window's
//       "countered to the graveyard" route, which is the same move). Two forms: the exile alone (the cards stay
//       exiled until the Wave leaves, CR 607.2a / 610.3c), and the BLINK -- the Wave then exiles itself, so they and
//       the Wave come back at once as new objects (CR 400.7), the Wave with five fresh counters. Sterling Grove's
//       shroud (CR 702.18a) stops our own Wave too: its grant sources are exiled first, exactly as the end-step loop
//       does (WaveSelfTargetEnablers), and come back with the rest. A targeted Sterling Grove may instead be
//       sacrificed for its tutor (CR 602.2: the sacrifice is a cost), which also leaves the spell no target.
//       THE DEFENSIVE COMBO (USER 2026-12-12, "The combo can be used defensively"): the targets are read from the
//       StackEntry AND from a fixed-burn pin (a duel burn deck's Lightning Bolt carries its target there; SpellTargetsOf)
//       -- without the pin every Bolt at our creature looked target-less and went unanswered. A targeted Wave is saved
//       by its own blink, and any Wave by another Wave ("with two Parallax wave one can defend the other"). A pinned
//       spell with a player target too (Searing Blaze) is not countered: its creature half is dodged and it resolves
//       at the player (CR 608.2b; Option::drop_spell_targets drops the blinked creature from the pin). Auras are never
//       targets (Opalescence animates only non-Aura enchantments, so FadeExileTargetLegal refuses them).
//   (2) It TARGETS only the active side's creatures (a pump, an Aura): the Wave exiles them; the spell has no legal
//       target. One counter each.
//   (3) It targets no permanent but would REMOVE some of ours as it resolves (a sweeper; read from its card data:
//       damage to each creature, X damage to each creature, Call Forth the Tempest's mana-value damage, destroy each
//       enchantment): the Wave exiles the threatened ones (the most valuable first, as many as the counters pay). If
//       the wipe also kills the Wave (a creature under Opalescence) they come back right after it resolves; else they
//       wait for the Wave to leave. Another threatened Wave is among them (it comes back with fresh counters), so
//       a creature sweeper leaves only the acting Wave and the (non-creature) Opalescence to hit. A threatened Sterling Grove may be sacrificed for its tutor instead (each tutor
//       name a separate option; with the rest still Waved, or alone).
//  AFTER BLOCKERS (CR 509.6): our blockers that the attacker they block would kill (its power reaches their toughness
//   less damage, or deathtouch) are exiled by the Wave: the attacker REMAINS BLOCKED (CR 509.1h / 506.4) and deals no
//   damage unless it tramples. No blink here: the returned object would be a new one that is not blocking, and the
//   driver's damage step finds blockers by card number. A threatened blocking Grove may be sacrificed for its tutor.
//  AFTER ATTACKERS: a non-attacking creature of the active side whose leaving changes an attacker's power or toughness
//   (a lord) may be exiled by the Wave before blocks (the existing joint Wave + block search then sees the new board).
//  BEGIN COMBAT: the Wave may exile Emrakul or Kalonian Hydra before attackers are declared and their attack triggers
//   are created. Other creatures wait for the more informative after-attackers window.
// NOT HERE (stated, defaults taken): a response to an ETB TRIGGER or an ACTIVATED ability needs a window the engine
// does not open (WP10a opens five: begin-combat, after attackers / blockers, end step, after cast); Force of Vigor's
// end-step pitch and its declare-attackers / cycle casts are the existing Force windows (duel-fov-audit.md section 7);
// no counter is spent on an opposing creature at the END STEP (USER ruling 17, 2026-11-25: *"No, we don't want to
// spend them until the combo is active again."* -- with the loop active the ruling-7 sweep at that end step exiles
// them anyway).
namespace
{
constexpr int kProj = GameState::kDuelProjectionBase;

int FindNum(const GameState& s, int num)
{
    for (int i = 0; i < static_cast<int>(s.battlefield.size()); ++i)
    { if (s.battlefield[static_cast<std::size_t>(i)].card.m_number == num) { return i; } }
    return -1;
}

const CardDefinition* DefOf(const Permanent& p)
{
    return p.def_absent ? nullptr : CardDatabase::Instance().LookupCached(p.card);
}

bool IsWaveDef(const CardDefinition* d) { return d != nullptr && d->params.fade_exile_target_creature; }
bool IsGroveDef(const CardDefinition* d)
{
    return d != nullptr && d->activated_tutor != nullptr && d->params.sac_tutor_top_cost.has_value();
}
bool CreatureNow(const Permanent& p) { return p.card.IsCreature() || p.is_animated; }

// Our permanent `own_num` is still on the active side's battlefield (its projection is there, as ours).
bool ProjLive(const GameState& act, int own_num)
{
    const int i = FindNum(act, kProj + own_num);
    return i >= 0 && act.battlefield[static_cast<std::size_t>(i)].controller_index != act.active_player_index;
}

// P16 THE SINGLE ACTIVATION CHECK (core/SpellEffects.h ActivationBlocked; opresp RespActBlocked's twin): our
// permanent `p` (in our state) may not activate when a Pithing Needle names it, a Karn of the other side's stops it
// (an artifact), or a lock binds us -- read in our own state and, when given, the active side's (a prohibitor put down
// this turn crosses only at the turn's end; there we are player 1). One byte test per state without a prohibitor.
bool OwnActBlocked(const GameState& own, const GameState* act, const Permanent& p)
{
    if (own.deck_act_statics != 0 && ActivationBlockedPerm(own, p)) { return true; }
    if (act == nullptr || act->deck_act_statics == 0) { return false; }
    Permanent q = p;
    q.controller_index = 1;
    return ActivationBlocked(*act, q.card, &q, 1, ActKind::Other);
}

struct OwnWave { int num = 0; int counters = 0; int fading = 0; int idx = -1; };
// Our Waves able to act now: a counter left (our state as of now) and still on the active side's battlefield.
std::vector<OwnWave> LiveOwnWaves(const GameState& own, const GameState& act)
{
    std::vector<OwnWave> out;
    for (int i = 0; i < static_cast<int>(own.battlefield.size()); ++i)
    {
        const Permanent& p = own.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index != 0 || p.fade_counters <= 0) { continue; }
        const CardDefinition* d = DefOf(p);
        if (!IsWaveDef(d) || !ProjLive(act, p.card.m_number)) { continue; }
        if (OwnActBlocked(own, &act, p)) { continue; }   // P16: the Wave's fade ability is prohibited
        out.push_back(OwnWave{ p.card.m_number, p.fade_counters, d->params.fading_counters, i });
    }
    return out;
}

// `seq` (then the Wave itself when `blink`) as Wave `wave`'s activations in OUR state `g` (player 0): one fade counter
// each (the cost), the target exiled linked to the Wave. `check`: every step needs a counter and a legal target
// (CR 602.2b, 115.1) or the whole sequence fails (the menu's legality probe, on a copy). Unchecked (the real `pay`, on
// the state the menu checked): a step whose target is gone is skipped.
bool OwnWaveSeq(GameState& g, int wave, const std::vector<int>& seq, bool blink, bool check)
{
    std::vector<int> all = seq;
    if (blink) { all.push_back(wave); }
    for (int num : all)
    {
        const int wi = FindNum(g, wave);
        if (wi < 0 || g.battlefield[static_cast<std::size_t>(wi)].controller_index != 0
            || g.battlefield[static_cast<std::size_t>(wi)].fade_counters < 1)
        { return false; }
        const int ti = FindNum(g, num);
        if (ti < 0) { if (check) { return false; } continue; }
        if (check && !FadeExileTargetLegal(g, g.battlefield[static_cast<std::size_t>(ti)], 0)) { return false; }
        const std::string name = g.battlefield[static_cast<std::size_t>(wi)].card.m_name.str();
        --g.battlefield[static_cast<std::size_t>(wi)].fade_counters;
        FadeExilePermanent(g, 0, wave, name, num, /*linked=*/true);
    }
    return true;
}

// The same activations in the ACTIVE side's state, on our Wave's projection: `targets` are active-state numbers (our
// projections or its own creatures). The projection's counter goes down with each (the driver reads it back:
// DuelRunner GenericWindow's Wave sync); after a blink the returned projection holds the fresh fading count.
void ActiveWaveSeq(GameState& s, int wave, const std::vector<int>& targets, bool blink, int fading)
{
    const int wp = kProj + wave;
    std::vector<int> all = targets;
    if (blink) { all.push_back(wp); }
    for (int t : all)
    {
        const int wi = FindNum(s, wp);
        if (wi < 0) { return; }
        Permanent& w = s.battlefield[static_cast<std::size_t>(wi)];
        const std::string name = w.card.m_name.str();
        if (w.fade_counters > 0) { --w.fade_counters; }
        const int ti = FindNum(s, t);
        if (ti < 0) { continue; }
        // CR 608.2b: an activation whose target of the ACTIVE side's became illegal before it resolved (Reaper of the
        // Wilds' hexproof answer, OpponentResponses.cpp ReaperHexproofAnswerOptions) does nothing -- its fade counter
        // (the cost) stays spent. Our own permanents (the saves) keep the menu's check (their enablers go first).
        if (s.battlefield[static_cast<std::size_t>(ti)].controller_index != 1
            && !FadeExileTargetLegal(s, s.battlefield[static_cast<std::size_t>(ti)], 1)) { continue; }
        FadeExilePermanent(s, 1, wp, name, t, /*linked=*/true);
    }
    if (blink)
    {
        const int wi = FindNum(s, wp);
        if (wi >= 0) { s.battlefield[static_cast<std::size_t>(wi)].fade_counters = fading; }
    }
}

std::string NamesOf(const GameState& g, const std::vector<int>& nums)
{
    std::string out;
    for (int n : nums)
    {
        const int i = FindNum(g, n);
        if (!out.empty()) { out += ", "; }
        out += i >= 0 ? g.battlefield[static_cast<std::size_t>(i)].card.m_name.str() : std::to_string(n);
    }
    return out;
}

// Our permanents (own numbers) ordered most valuable first (the menu's ORDER: DefenderPermanentValue, then mana value,
// then card number -- deterministic).
void OrderByValue(const EnchantedEveningDuel& prov, const GameState& own, std::vector<int>& nums)
{
    auto key = [&](int n)
    {
        const int i = FindNum(own, n);
        if (i < 0) { return std::make_pair(-1, -1); }
        return std::make_pair(prov.DefenderPermanentValue(own, 0, i),
                              own.battlefield[static_cast<std::size_t>(i)].card.m_mana_cost.ManaValue());
    };
    std::stable_sort(nums.begin(), nums.end(), [&](int a, int b)
    {
        const auto ka = key(a), kb = key(b);
        if (ka != kb) { return ka > kb; }
        return a < b;
    });
}

// The Wave save of our permanents `targets` (own numbers, most valuable first): the enablers its targeting needs (the
// Groves whose shroud grant covers the targets, exiled first and back with the rest), then as many targets as the
// counters pay (`all_or_none`: every target or no option). Returns the sequence (empty = none), checked on a copy of
// our state. `blink`: the Wave then exiles itself (needs one more counter).
// `self`: the Wave itself is one of the permanents to save (a removal spell targets it): only the blink saves it (CR 400.7:
// the Wave that comes back is a new object), and that blink counts as saving something.
std::optional<std::vector<int>> SaveSeq(const GameState& own, const OwnWave& w, std::vector<int> targets, bool blink,
                                       bool all_or_none, bool self = false)
{
    if (self && !blink) { return std::nullopt; }
    const std::vector<int> orig = targets;
    std::vector<int> en;
    if (!WaveSelfTargetEnablers(own, 0, w.idx, en)) { return std::nullopt; }   // no creature Wave, or permanent shroud
    targets.erase(std::remove_if(targets.begin(), targets.end(), [&](int n)
                  { return n == w.num || std::find(en.begin(), en.end(), n) != en.end(); }), targets.end());
    const int room = w.counters - static_cast<int>(en.size()) - (blink ? 1 : 0);
    if (room < 0) { return std::nullopt; }
    if (static_cast<int>(targets.size()) > room)
    {
        if (all_or_none) { return std::nullopt; }
        targets.resize(static_cast<std::size_t>(room));
    }
    std::vector<int> seq = en;
    seq.insert(seq.end(), targets.begin(), targets.end());
    // At least one permanent we set out to save is in it (exiling only enablers saves nothing) -- or the Wave itself,
    // saved by its own blink.
    if (!self && std::none_of(seq.begin(), seq.end(),
                              [&](int n) { return std::find(orig.begin(), orig.end(), n) != orig.end(); }))
    { return std::nullopt; }
    TapSpeculationScope spec;   // a legality probe: no play events
    RevealLogPause pause;       // ...nor the human side's event sink / choosers (duel sweep 10)
    GameState g = own;
    if (!OwnWaveSeq(g, w.num, seq, blink, /*check=*/true)) { return std::nullopt; }
    return seq;
}

std::vector<int> ToProj(const std::vector<int>& own_nums)
{
    std::vector<int> out;
    for (int n : own_nums) { out.push_back(kProj + n); }
    return out;
}

duelresp::Option OwnSaveOption(const OwnWave& w, const std::vector<int>& seq, bool blink, const std::string& label,
                               duelresp::Option::Counter counter, const std::vector<int>& drop = {})
{
    duelresp::Option o;
    o.label = label;
    o.counter = counter;
    o.drop_spell_targets = drop;
    const int wave = w.num, fading = w.fading;
    const std::vector<int> act_seq = ToProj(seq);
    o.resolve = [wave, act_seq, blink, fading](GameState& s) { ActiveWaveSeq(s, wave, act_seq, blink, fading); };
    o.pay = [wave, seq, blink](GameState& st) { (void)OwnWaveSeq(st, wave, seq, blink, /*check=*/false); };
    return o;
}

// Sterling Grove's {1}: the lands of ours the shared payer taps for it, on our state as of now with what the active
// side did this turn seen (a land it tapped or removed cannot pay: LiveCanPay's view). False = it cannot be paid.
bool GrovePayLands(const GameState& act, const GameState& own, const ManaCost& cost, std::vector<int>& lands)
{
    lands.clear();
    if (!duel::LiveCanPay(act, own, cost)) { return false; }
    TapSpeculationScope spec;
    RevealLogPause pause;       // a probe: never the human side's event sink / choosers (duel sweep 10)
    GameState g = own;
    std::vector<int> before;
    for (Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const int i = FindNum(act, kProj + p.card.m_number);
        if (i < 0 || act.battlefield[static_cast<std::size_t>(i)].tapped) { p.tapped = true; }
        if (!p.tapped) { before.push_back(p.card.m_number); }
    }
    ManaPool pool = AvailableManaPool(g, nullptr);
    if (!TapForCostSharedOnce(g, cost, /*for_creature=*/false, 0, &pool, /*honor_legacy_cco=*/false)) { return false; }
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index == 0 && p.tapped
            && std::find(before.begin(), before.end(), p.card.m_number) != before.end())
        { lands.push_back(p.card.m_number); }
    }
    return true;
}

struct GroveNow { int num = 0; std::vector<int> lands; std::vector<std::string> names; };
// Our Sterling Grove `num` can be sacrificed now: its {1} payable, and the tutor has a candidate (the deck's tutor rule,
// RankedTutorCandidates: USER rulings 15 / 16 -- no candidate, no activation, as on our own turn).
bool GroveReady(const EnchantedEveningDuel& prov, const GameState& act, const GameState& own, int num, GroveNow& g)
{
    const int i = FindNum(own, num);
    if (i < 0 || !ProjLive(act, num)) { return false; }
    const CardDefinition* d = DefOf(own.battlefield[static_cast<std::size_t>(i)]);
    if (!IsGroveDef(d)) { return false; }
    if (OwnActBlocked(own, &act, own.battlefield[static_cast<std::size_t>(i)])) { return false; }   // P16
    g.num = num;
    if (!GrovePayLands(act, own, *d->params.sac_tutor_top_cost, g.lands)) { return false; }
    g.names.clear();
    for (const std::string& n : RankedTutorCandidates(prov, own, 0, *d->activated_tutor))
    { if (std::find(g.names.begin(), g.names.end(), n) == g.names.end()) { g.names.push_back(n); } }
    return !g.names.empty();
}

// The Grove's sacrifice (a cost: in the active state at once) and tutor (our library: our state only), then -- if
// `wave_seq` is not empty -- the Wave save of the rest.
duelresp::Option GroveOption(const GroveNow& g, const std::string& tutor, const OwnWave* w,
                             const std::vector<int>& wave_seq, const std::string& label,
                             duelresp::Option::Counter counter)
{
    duelresp::Option o;
    o.label = label;
    o.counter = counter;
    const int grove = g.num;
    const std::vector<int> lands = g.lands;
    o.pay_active = [grove, lands](GameState& s)
    {
        for (int l : lands)
        {
            const int i = FindNum(s, kProj + l);
            if (i >= 0) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
        }
        // The projection is controlled by the non-active side (1), so ApplyOwnerOp (active-controller only) would
        // skip it: sacrifice it through the engine chokepoint as that controller, as DuelChannel does.
        const int gi = FindNum(s, kProj + grove);
        if (gi >= 0)
        {
            SacrificePermanentAt(s, s.battlefield[static_cast<std::size_t>(gi)].controller_index, gi);
            SweepOrphanedAuras(s);
        }
    };
    const int wave = w != nullptr ? w->num : 0, fading = w != nullptr ? w->fading : 0;
    const std::vector<int> act_seq = ToProj(wave_seq);
    if (wave != 0 && !wave_seq.empty())
    { o.resolve = [wave, act_seq, fading](GameState& s) { ActiveWaveSeq(s, wave, act_seq, false, fading); }; }
    o.pay = [grove, lands, tutor, wave, wave_seq](GameState& st)
    {
        for (int l : lands)
        {
            const int i = FindNum(st, l);
            if (i >= 0) { st.battlefield[static_cast<std::size_t>(i)].tapped = true; }
        }
        const int gi = FindNum(st, grove);
        if (gi >= 0) { (void)ResolveSacTutorTop(st, 0, gi, tutor); }
        if (wave != 0 && !wave_seq.empty()) { (void)OwnWaveSeq(st, wave, wave_seq, false, /*check=*/false); }
    };
    return o;
}

// The Wave exile of the active side's creatures `targets` (its own numbers there): linked to our Wave's projection in
// its state; in ours the counters go and each exiled card is parked linked to the Wave (as the combat Wave's exiles are:
// DuelRunner ApplyResponses / ParkLinked), so it returns when the Wave leaves in either state.
duelresp::Option OppExileOption(const GameState& act, const OwnWave& w, const std::vector<int>& targets,
                                const std::string& label, duelresp::Option::Counter counter)
{
    duelresp::Option o;
    o.label = label;
    o.counter = counter;
    const int wave = w.num, fading = w.fading;
    std::vector<Card> parked;
    std::vector<int> spend;
    const duel::PublicView xv = duel::Snapshot(act);
    for (int n : targets)
    {
        spend.push_back(n);
        for (const duel::PubPerm& pp : xv.perms)
        {
            if (pp.perm.card.m_number != kProj + n) { continue; }
            if (!pp.perm.is_token) { parked.push_back(pp.perm.card); }
            break;
        }
    }
    o.resolve = [wave, targets, fading](GameState& s) { ActiveWaveSeq(s, wave, targets, false, fading); };
    const int n_spend = static_cast<int>(spend.size());
    o.pay = [wave, parked, n_spend](GameState& st)
    {
        const int wi = FindNum(st, wave);
        if (wi < 0) { return; }
        Permanent& wp = st.battlefield[static_cast<std::size_t>(wi)];
        wp.fade_counters = std::max(0, wp.fade_counters - n_spend);
        for (const Card& c : parked) { duel::ParkLinked(st, wave, c); }
    };
    return o;
}

// The responder's permanents (active-state numbers) a target-less spell would remove as it resolves, from its card
// data. A RESTRICTION (which saves to offer), never a prediction the search relies on: the scorer plays the real spell.
std::vector<int> MassThreat(const GameState& act, const StackEntry& e, const CardDefinition& d)
{
    std::vector<int> out;
    int dmg = 0;
    int minus = 0;   // Toxic Deluge's -X/-X (X = the cast's chosen_x, the life it paid)
    bool ench = false;
    if (d.params.damage_all_creatures > 0) { dmg = d.params.damage_all_creatures; }
    else if (d.params.x_damage_each_creature_and_player || d.params.x_damage_all_creatures) { dmg = e.chosen_x.value_or(0); }
    else if (d.params.damage_opp_creatures_mv_cast) { dmg = act.mv_cast_this_turn - d.card.m_mana_cost.ManaValue(); }
    else if (d.params.destroy_all_enchantments) { ench = true; }
    else if (d.params.pay_x_life_all_creatures_minus_x) { minus = e.chosen_x.value_or(0); }
    // P2 destroy all (Wrath of God, Day of Judgment, Jokulhaups, Ruination): every responder permanent of a listed type
    // on its live copy (under Opalescence our non-Aura enchantments are creatures), less the indestructible -- the
    // resolver's own predicate (DestroyAllMatches).
    if (d.params.destroy_all_type_mask != 0 && dmg <= 0 && minus <= 0 && !ench)
    {
        for (const Permanent& p : act.battlefield)
        {
            if (p.controller_index == act.active_player_index) { continue; }
            if (DestroyAllMatches(act, p, d.params.destroy_all_type_mask) && !PermanentIndestructible(act, p))
            { out.push_back(p.card.m_number); }
        }
        return out;
    }
    // Austere Command: the cast's chosen destroy modes (StackEntry::modal; an unpinned plan -> every destroy mode,
    // conservative for a restriction), each through the resolver's own predicate (ModalDestroyAllTakes), less the
    // indestructible.
    if (d.params.modal_destroy_all && dmg <= 0 && minus <= 0 && !ench)
    {
        for (const Permanent& p : act.battlefield)
        {
            if (p.controller_index == act.active_player_index || PermanentIndestructible(act, p)) { continue; }
            for (std::size_t i = 0; i < d.params.modal_modes.size(); ++i)
            {
                const ModalMode mm = d.params.modal_modes[i];
                if (!ModalModeDestroysAll(mm) || (!e.modal.Empty() && !e.modal.Has(static_cast<int>(i)))) { continue; }
                if (ModalDestroyAllTakes(act, p, mm)) { out.push_back(p.card.m_number); break; }
            }
        }
        return out;
    }
    // Gorgons: Gaze of Granite -- every responder NONLAND permanent with mana value <= the cast's X (the resolver's own
    // predicate GazeDooms; untargeted, so shroud does not save it), less the indestructible.
    if (d.params.destroy_each_nonland_mv_le_x && dmg <= 0 && minus <= 0 && !ench)
    {
        const int gx = e.chosen_x.value_or(0);
        for (const Permanent& p : act.battlefield)
        {
            if (p.controller_index == act.active_player_index) { continue; }
            if (GazeDooms(p, gx) && !PermanentIndestructible(act, p)) { out.push_back(p.card.m_number); }
        }
        return out;
    }
    if (dmg <= 0 && minus <= 0 && !ench) { return out; }
    for (const Permanent& p : act.battlefield)
    {
        if (p.controller_index == act.active_player_index) { continue; }
        if (minus > 0)
        {
            // -X/-X: toughness 0 or less dies through indestructible (CR 704.5f); damage already marked kills a
            // smaller survivor unless it is indestructible (CR 704.5g). The resolver's own death predicate.
            if (!CreatureNow(p)) { continue; }
            const int t = LethalToughness(p, act) - minus;
            if (t <= 0 || (p.damage > 0 && p.damage >= t && !PermanentIndestructible(act, p)))
            { out.push_back(p.card.m_number); }
            continue;
        }
        if (PermanentIndestructible(act, p)) { continue; }
        const bool hit = dmg > 0 ? CreatureNow(p) && p.damage + dmg >= LethalToughness(p, act)
                                 : PermanentIsEnchantmentNow(p, act);
        if (hit) { out.push_back(p.card.m_number); }
    }
    return out;
}

// Own numbers of active-state projections; drops Waves (a Wave is not saved by a Wave here: exiling it returns what it
// holds at once) and anything not ours.
std::vector<int> OwnNonWave(const GameState& own, const std::vector<int>& act_nums)
{
    std::vector<int> out;
    for (int n : act_nums)
    {
        if (n < kProj) { continue; }
        const int on = n - kProj;
        const int i = FindNum(own, on);
        if (i < 0 || own.battlefield[static_cast<std::size_t>(i)].controller_index != 0) { continue; }
        if (IsWaveDef(DefOf(own.battlefield[static_cast<std::size_t>(i)]))) { continue; }
        out.push_back(on);
    }
    return out;
}

// Own numbers of active-state projections of ours, Waves included (a Wave is saved by its own blink or by another
// Wave); empty when any of them is not ours.
std::vector<int> OwnOf(const GameState& own, const std::vector<int>& act_nums)
{
    std::vector<int> out;
    for (int n : act_nums)
    {
        if (n < kProj) { return {}; }
        const int i = FindNum(own, n - kProj);
        if (i < 0 || own.battlefield[static_cast<std::size_t>(i)].controller_index != 0) { return {}; }
        out.push_back(n - kProj);
    }
    return out;
}

// THE SPELL'S TARGETS as the window sees them (active-state card numbers): its StackEntry targets, and -- for a fixed-
// target burn spell (Lightning Bolt, Chain Lightning, Searing Blaze ...; SpellEffects.h FixedTargetedBurn) -- the
// FIXED-BURN PIN, which carries its targets by card number in `tutor_target` instead (the duel burn providers search
// them: SearchesFixedBurnTargets). Without the pin a Bolt at our creature looked target-less and nothing answered it.
struct SpellTargets
{
    std::vector<int> perm;   // permanent targets (unique)
    bool player = false;     // a player (or other non-permanent) target as well
    bool pin = false;        // the targets came from a fixed-burn pin (dropped by number: Option::drop_spell_targets)
    bool bad = false;        // a target index the window cannot read
};
SpellTargets SpellTargetsOf(const GameState& act, const StackEntry& e)
{
    SpellTargets out;
    auto add = [&](int n) { if (std::find(out.perm.begin(), out.perm.end(), n) == out.perm.end()) { out.perm.push_back(n); } };
    for (const Target& t : e.targets)
    {
        if (t.type != Target::Type::Permanent) { out.player = true; continue; }
        if (t.permanent_index < 0 || t.permanent_index >= static_cast<int>(act.battlefield.size())) { out.bad = true; continue; }
        add(act.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number);
    }
    const CardDefinition* d = CardDatabase::Instance().LookupCached(e.source);
    FixedBurnPin pin;
    if (d != nullptr && FixedTargetedBurn(*d) && DecodeFixedBurnPin(e.tutor_target, pin))
    {
        out.pin = true;
        if (pin.first > 0) { add(pin.first); }
        else if (pin.first == 0 || pin.first == -1) { out.player = true; }
        if (pin.second > 0) { add(pin.second); }
        for (int n : out.perm) { if (FindNum(act, n) < 0) { out.bad = true; } }
    }
    return out;
}

std::string SpellName(const duelresp::MenuCtx& c)
{
    return c.site != nullptr && c.site->spell != nullptr ? c.site->spell->source.m_name.str() : std::string("the spell");
}

// Force is an ordinary AfterCast spell in the response ledger. Its card, pitch and mana are paid in
// the owner's state even if the active side counters it; only its destroy effect is conditional.
//
// THE TARGET SETS go through this deck's provider restriction (`prov`, EnchantedEveningProvider::
// DestroyUpToArtEnchTargetOptions), exactly as TurnSolver's own-turn Force cast does: the sound empty-set fold and the
// USER's own-target prune (2026-11-29: *"Yes, we should not target our own permanents, at least in this deck."*; S13:
// *"Hitting our own stuff is useless in most decks, so the default prune should be to treat it as not cast"*). Without
// it this menu offered every set holding one of OUR permanents (projections, controller 1 in the active state), and
// the window's whole-position scorer cannot tell them apart from pass: its leaf (DefenderLeaf, no provider) prices only
// creatures, life and the race, so a lost Exploration / Wild Growth / Utopia Sprawl / Sterling Grove / Oblivion Ring
// and the pitched card are worth nothing to it, and the budgeted forecast's play-to-play noise decides. The 2026-12-18
// K8 EE vs Anti-Lifegain A/B: 14 of 27 after-cast Forces destroyed only our own permanents (e011_g10n round 3: Force,
// pitching Utopia Sprawl, on our empty Oblivion Ring -- tier 8 -> 11 only because the scored Y turns happened to cast
// Opalescence + Wave in the Force branch). Restrict only: opponent-only sets stay, pass stays, and a HUMAN responder
// (c.human) keeps every legal set. MTG_UNPRUNE=counterdestroy restores our own targets (the provider's gate).
void ForceMenuOptions(const duelresp::MenuCtx& c, const DecisionProvider& prov, std::vector<duelresp::Option>& out)
{
    if (c.window != duelhook::Window::AfterCast || c.site == nullptr || c.site->spell == nullptr) { return; }
    const GameState& act = *c.active;
    const GameState& own = *c.owner;
    const CardDefinition* force = CardDatabase::Instance().Lookup("Force of Vigor");
    if (force == nullptr) { return; }
    auto sets = DestroyUpToArtEnchOptions(act, /*controller=*/1, /*n_max=*/2, force->card.m_color_mask);
    if (!c.human)
    {
        prov.DestroyUpToArtEnchTargetOptions(act, /*controller=*/1, sets);
        // CY2: the spared-target fold (FoldSparedDestroyTargets, SpellEffects.h; a sound identity fold): a set holding
        // an indestructible target duplicates the smaller set without it. A human responder keeps every legal set.
        const int folded = FoldSparedDestroyTargets(act, sets);
        if (folded > 0) { sparedfold::g_menu_drops.fetch_add(folded, std::memory_order_relaxed); }
    }
    sets.erase(std::remove_if(sets.begin(), sets.end(), [](const std::vector<int>& set) { return set.empty(); }),
               sets.end());   // pass dominates a Force that destroys nothing
    if (sets.empty()) { return; }
    std::vector<int> forces;
    for (const Card& h : own.players[0].hand)
    { if (h.m_name.str() == "Force of Vigor") { forces.push_back(h.m_number); } }
    if (forces.empty()) { return; }
    const ManaCost cost = EffectiveSpellCostFor(*force, own, 0);   // WP-C1: the caster's reducers (none in EE today)
    std::vector<int> lands;
    const bool mana = GrovePayLands(act, own, cost, lands);
    const SpellTargets pending = SpellTargetsOf(act, *c.site->spell);
    for (int card : forces)
    {
        std::vector<int> pitches;
        std::vector<std::string> names;
        for (const Card& h : own.players[0].hand)
        {
            if (h.m_number == card) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(h);
            if (d == nullptr || d->card.IsLand() || !d->card.HasColor(Color::Green)) { continue; }
            if (std::find(names.begin(), names.end(), h.m_name.str()) != names.end()) { continue; }
            names.push_back(h.m_name.str());
            pitches.push_back(h.m_number);
        }
        if (!mana && pitches.empty()) { continue; }
        for (const auto& set : sets)
        {
            std::vector<int> nums;
            for (int i : set) { nums.push_back(act.battlefield[static_cast<std::size_t>(i)].card.m_number); }
            auto add = [&](int pitch)
            {
                duelresp::Option o;
                const std::string payment = pitch == 0 ? "mana" : "pitch " + [&]()
                {
                    for (const Card& h : own.players[0].hand)
                    { if (h.m_number == pitch) { return h.m_name.str(); } }
                    return std::string("card");
                }();
                o.label = "Force of Vigor (" + payment + ") -> " + NamesOf(act, nums);
                o.spell_def = force;
                o.spell_number = card;
                o.remap_spell_targets = true;
                for (int n : nums)
                {
                    if (std::find(pending.perm.begin(), pending.perm.end(), n) != pending.perm.end())
                    { o.drop_spell_targets.push_back(n); }
                }
                if (pitch == 0)
                {
                    const std::vector<int> tapped = lands;
                    o.pay_active = [tapped](GameState& s)
                    {
                        for (int n : tapped)
                        {
                            const int i = FindNum(s, kProj + n);
                            if (i >= 0) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
                        }
                    };
                }
                const std::vector<int> tapped = lands;
                o.pay = [card, pitch, tapped](GameState& s)
                {
                    Player& me = s.players[0];
                    auto take = [&](int n, std::vector<Card>& dest)
                    {
                        for (std::size_t i = 0; i < me.hand.size(); ++i)
                        {
                            if (me.hand[i].m_number != n) { continue; }
                            dest.push_back(me.hand[i]);
                            me.hand.erase(me.hand.begin() + static_cast<std::ptrdiff_t>(i));
                            return;
                        }
                    };
                    take(card, me.graveyard);
                    if (pitch != 0) { take(pitch, s.exile); }
                    else
                    {
                        for (int n : tapped)
                        {
                            const int i = FindNum(s, n);
                            if (i >= 0) { s.battlefield[static_cast<std::size_t>(i)].tapped = true; }
                        }
                    }
                };
                o.resolve = [force, nums](GameState& s)
                { ResolveDestroyUpToArtEnch(s, /*controller=*/1, *force, DestroyUpToArtEnchPin(nums)); };
                o.resolve_with_departures = [force, nums](GameState& s, std::vector<int>& departed)
                { ResolveDestroyUpToArtEnch(s, /*controller=*/1, *force, DestroyUpToArtEnchPin(nums), &departed); };
                out.push_back(std::move(o));
            };
            if (mana) { add(0); }
            for (int pitch : pitches) { add(pitch); }
        }
    }
}

// ==== WP10e: THE LOOP SWEEP IN EVERY WINDOW OF THE OPPONENT'S TURN (duel-audit-round2.md WP10e) =====================
// USER (2026-12-09): *"Are we not sweeping at their attack step? That was one of the ideas. End of our turn is not a
// complete waste, but not as crucial. The more likely problem case would be if they played creatures that play off each
// other. In that case, we may want to sweep in response. In theory we could just do that. Eliminate creatures as the next
// step we can exile them. To be clear, this does not allow us to eliminate a cost reducer before the cost reduction for
// the next spell has occurred, but it does let us prevent extra powerful ETBs that depend on the other creatures."* and
// *"So yeah, it actually might make sense to immediately sweep once the combo is active and prepare to do it again every
// time a creature enters."* With the Parallax Wave + Opalescence loop LIVE (USER ruling 17: never without it), the
// ruling-7 sweep (every targetable creature of theirs exiled for good, the Wave and the Grove enablers back as new
// objects with five counters: PerformWaveOpalSweep's loop) is a menu option in EVERY window of their turn: after each
// spell (in response: exiling does not counter it -- a creature spell still resolves and its enters trigger still
// triggers), the enters-trigger window of a creature spell (the entering creature itself is exiled once its trigger has
// resolved: last-known information, see core/DuelResponseHooks.h EtbTrigger), begin combat, after attackers, after
// blockers. The opponent's END STEP keeps WP9's sweep window (DuelRunner SweepWindow). TIE ORDER: the sweep WINS TIES
// (Option::wins_ties) -- the USER's "eliminate creatures as the next step we can exile them"; pass is always offered and
// a strictly better pass or option still beats it (the search decides).
// A spell with permanent targets: a target the loop removes (their creature exiled; our Wave / Grove blinked into a new
// object, CR 400.7) is illegal, so a spell ALL of whose targets it removes does not resolve (CR 608.2b: the graveyard
// route); one none of whose targets it touches keeps them (the driver re-finds them by card number: remap_spell_targets);
// a spell it would make only partly illegal gets no sweep option here (the next window sweeps).
struct LoopNow
{
    OwnWave w;
    std::vector<int> en;   // own numbers of the Grove enablers (exiled first, back with the Wave)
};
// The loop is live in our state as of now with what the active side did this turn seen (a permanent of ours whose
// projection left the active side's battlefield is gone): an Opalescence, a Wave that is a creature, and enough counters
// for the enablers and itself (WaveSelfTargetEnablers, as PerformWaveOpalSweep).
bool LoopLive(const GameState& own, const GameState* act, LoopNow& out)
{
    if (!own.deck_has_wave_opal_sweep) { return false; }
    GameState g = own;
    if (act != nullptr)
    {
        g.battlefield.erase(std::remove_if(g.battlefield.begin(), g.battlefield.end(), [&](const Permanent& p)
                            { return p.controller_index == 0 && !ProjLive(*act, p.card.m_number); }), g.battlefield.end());
        (void)RefreshTypeStatics(g);
    }
    bool opal = false;
    for (const Permanent& p : g.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = DefOf(p);
        if (d != nullptr && d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; break; }
    }
    if (!opal) { return false; }
    for (int i = 0; i < static_cast<int>(g.battlefield.size()); ++i)
    {
        const Permanent& p = g.battlefield[static_cast<std::size_t>(i)];
        if (p.controller_index != 0 || p.fade_counters < 1) { continue; }
        const CardDefinition* d = DefOf(p);
        if (!IsWaveDef(d)) { continue; }
        if (OwnActBlocked(g, act, p)) { continue; }   // P16: the Wave's fade ability is prohibited
        std::vector<int> en;
        if (!WaveSelfTargetEnablers(g, 0, i, en) || p.fade_counters < static_cast<int>(en.size()) + 1) { continue; }
        out.w = OwnWave{ p.card.m_number, p.fade_counters, d->params.fading_counters, FindNum(own, p.card.m_number) };
        out.en = std::move(en);
        return true;
    }
    return false;
}
// The active side's creatures our Wave may target now (active-state numbers).
std::vector<int> LoopTargets(const GameState& act)
{
    std::vector<int> out;
    for (const Permanent& q : act.battlefield)
    {
        if (q.controller_index == act.active_player_index && CreatureNow(q) && FadeExileTargetLegal(act, q, 1))
        { out.push_back(q.card.m_number); }
    }
    return out;
}
// The loop in the ACTIVE side's state: every targetable creature of its exiled for good, then the enablers and our Wave's
// projection blinked (ActiveWaveSeq: back with the fading count). A creature the blink returned (one our Wave held
// linked) is a target of the next cycle, as in PerformWaveOpalSweep.
void ActiveLoopSweep(GameState& s, int wave, const std::vector<int>& en_proj, int fading)
{
    const int wp = kProj + wave;
    for (int cycle = 0; cycle < 8; ++cycle)
    {
        const std::vector<int> t = LoopTargets(s);
        const int wi = FindNum(s, wp);
        if (t.empty() || wi < 0) { return; }
        const std::string name = s.battlefield[static_cast<std::size_t>(wi)].card.m_name.str();
        for (int n : t) { (void)FadeExilePermanent(s, 1, wp, name, n, /*linked=*/false); }
        ActiveWaveSeq(s, wave, en_proj, /*blink=*/true, fading);
    }
}
std::string LoopLabel(const GameState& act, const std::vector<int>& t)
{
    return "Parallax Wave + Opalescence loop exiles " + std::to_string(t.size()) + " creature"
         + (t.size() == 1 ? "" : "s") + (t.empty() ? std::string() : " (" + NamesOf(act, t) + ")");
}

// Follow-up to the Drogskol Captain fix (4f0d34795): would the loop's after_resolve exile the entering creature
// `source`? It enters under the active side's control after the sweep, so the test is FadeExileTargetLegal on a probe
// of the board the sweep leaves: every creature LoopTargets reaches is removed, repeatedly (a creature protected only by
// a lord the sweep removes becomes a target of the next cycle, as in ActiveLoopSweep), then the entrant is placed. The
// probe only erases permanents (no exile machinery, no play events); it decides the menu offer, never the resolution.
bool EntrantExilableAfterSweep(const GameState& act, const Card& source)
{
    GameState probe = act;
    for (int cycle = 0; cycle < 8; ++cycle)
    {
        const std::vector<int> t = LoopTargets(probe);
        if (t.empty()) { break; }
        probe.battlefield.erase(std::remove_if(probe.battlefield.begin(), probe.battlefield.end(),
                                               [&t](const Permanent& p)
                                               { return std::find(t.begin(), t.end(), p.card.m_number) != t.end(); }),
                                probe.battlefield.end());
    }
    Permanent q;
    q.card = source;
    q.controller_index = probe.active_player_index;
    q.owner_index = probe.active_player_index;
    return CreatureNow(q) && FadeExileTargetLegal(probe, q, 1);
}

// WP10e: the loop sweep option at window `c` (none when the loop is not live or nothing would be exiled). Appended FIRST
// to the menu (DuelResponseMenu).
void LoopSweepOption(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out)
{
    using duelhook::Window;
    using duelresp::Option;
    const GameState& act = *c.active;
    const GameState& own = *c.owner;
    if (c.window == Window::EndStep) { return; }   // the opponent's end step is WP9's sweep window
    LoopNow ln;
    if (!LoopLive(own, &act, ln)) { return; }
    const std::vector<int> t = LoopTargets(act);
    const StackEntry* e = (c.window == Window::AfterCast || c.window == Window::EtbTrigger) ? c.site->spell : nullptr;
    // The entering creature (EtbTrigger): exiled after its trigger resolved, unless it cannot be targeted THEN. The
    // after_resolve below re-checks FadeExileTargetLegal on the post-sweep board, so the offer reads the same LIVE test
    // on the board the sweep leaves (EntrantExilableAfterSweep): a printed hexproof, and a lord's grant from a
    // Drogskol Captain the sweep cannot exile (two Captains protect each other; a lone one is exiled, and its Spirits
    // lose the grant). Reading only the printed keyword offered an exile that then did nothing.
    int entrant = 0;
    if (c.window == Window::EtbTrigger && e != nullptr && EntrantExilableAfterSweep(act, e->source))
    { entrant = e->source.m_number; }
    if (t.empty() && entrant == 0) { return; }
    Option o;
    o.wins_ties = true;
    // The spell's permanent targets against what the loop removes (their creatures; our Wave and enablers blinked).
    // Read from its StackEntry targets or its fixed-burn pin (SpellTargetsOf).
    if (e != nullptr)
    {
        const SpellTargets st = SpellTargetsOf(act, *e);
        if (st.bad) { return; }
        std::vector<int> removed = t;
        removed.push_back(kProj + ln.w.num);
        for (int n : ln.en) { removed.push_back(kProj + n); }
        std::vector<int> hits;
        for (int n : st.perm) { if (std::find(removed.begin(), removed.end(), n) != removed.end()) { hits.push_back(n); } }
        const int perm_n = static_cast<int>(st.perm.size()), hit = static_cast<int>(hits.size());
        if (hit > 0 && hit < perm_n) { return; }   // partly illegal permanent targets: the next window sweeps
        if (hit > 0)
        {
            if (c.window != Window::AfterCast) { return; }
            if (st.player)
            {
                // A pinned spell with a player target too (Searing Blaze): it still resolves at the player (CR 608.2b);
                // the blinked permanents are dropped from its pin. Index targets cannot be dropped: no option.
                if (!st.pin) { return; }
                o.drop_spell_targets = hits;
            }
            else { o.counter = Option::Counter::Graveyard; }   // every target gone: it does not resolve (CR 608.2b)
        }
        else if (perm_n > 0 && !st.pin) { o.remap_spell_targets = true; }
    }
    o.label = LoopLabel(act, t) + (entrant != 0 ? " and " + e->source.m_name.str() + " after its enters trigger" : "")
            + " (" + duelhook::WindowName(c.window) + ")";
    const int wave = ln.w.num, fading = ln.w.fading;
    const std::vector<int> en = ln.en, en_proj = ToProj(ln.en);
    o.resolve = [wave, en_proj, fading](GameState& s) { ActiveLoopSweep(s, wave, en_proj, fading); };
    o.pay = [wave, en](GameState& st) { (void)OwnWaveSeq(st, wave, en, /*blink=*/true, /*check=*/false); };
    if (entrant != 0)
    {
        o.after_resolve = [wave, entrant](GameState& s)
        {
            const int i = FindNum(s, entrant);
            if (i < 0) { return; }
            const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
            if (q.controller_index != s.active_player_index || !CreatureNow(q) || !FadeExileTargetLegal(s, q, 1)) { return; }
            const int wi = FindNum(s, kProj + wave);
            const std::string name = wi >= 0 ? s.battlefield[static_cast<std::size_t>(wi)].card.m_name.str()
                                             : std::string("Parallax Wave");
            (void)FadeExilePermanent(s, 1, kProj + wave, name, entrant, /*linked=*/false);
            (void)SbaKillDeadCreatures(s, "a duel response");
        };
    }
    out.push_back(std::move(o));
}

// ==== S12FIX-EE ITEM 1: A PLAIN WAVE ANSWERS AN ENTERS TRIGGER THAT BENEFITS THE OTHER CREATURES ======================
// set11 S11__EE__Stompy__01 r5 seq 67-70: Natural Order -> Craterhoof Behemoth (X = 8) against our Parallax Wave with 4
// counters, and the Wave did nothing: without the Opalescence loop this menu offered nothing at the enters-trigger window
// (the line `if (c.window == Window::EtbTrigger) return;`), nor anything in response to Natural Order, and every
// block-step exile subset lost. Exiling Hornet Queen and Insects in response to the trigger (or to the Natural Order)
// cuts X from 8 to 4 and EE lives. The USER's exception (2026-12-31 prune item 3, verbatim): *"The only case where you
// might wnat to remove earlier is say if the opponents creature provides some benefit to other creatures via ETB or cost
// reductions."* MENU COMPLETENESS ONLY: pass stays a candidate and wins ties; the window search scores every option.
// MTG_DUEL_EE_WAVE_ETB (default ON; =0 -> the menu as before).
bool WaveEtbOn()
{
    static const bool env = EnvOn("MTG_DUEL_EE_WAVE_ETB", true);
    return env;
}

// The entering creature's own enters trigger benefits its controller's OTHER creatures (read from the card data: a team
// pump that counts creatures, a flat pump / grant to the others). The class the USER named.
bool EtbBenefitsOthers(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return p.etb_team_pump_per_creature || p.etb_other_creatures_pump_power != 0 || p.etb_other_creatures_pump_tough != 0
        || p.etb_other_creatures_grant_vigilance || p.etb_other_creatures_grant_evasion != 0;
}

// A spell that puts a creature card from the library onto the battlefield (Natural Order): the creature it puts enters
// inside the spell's resolution, so no EtbTrigger window opens for it; the spell's after-cast window is the last priority
// before that enters trigger (CR 117.4). The creature is chosen at resolution and is hidden from us (we respond to the
// spell, not to a named creature); the window search scores the exile against the pass.
bool PutsCreatureFromLibrary(const CardDefinition& d)
{
    if (!d.params.tutor_to_battlefield_single) { return false; }
    const auto& ty = d.params.tutor_types;
    return std::find(ty.begin(), ty.end(), "Creature") != ty.end();
}

// The active side's creatures our Wave may target now (active-state numbers), MOST DANGEROUS FIRST: a creature that can
// attack this turn (the pump rides into the attack) before one that cannot, then combat power, then mana value, then card
// number. An ORDER (which k to exile for a given count); every count is offered.
std::vector<int> DangerOrder(const GameState& act)
{
    struct K { int atk; int pw; int mv; int num; };
    std::vector<K> ks;
    const int ai = act.active_player_index;
    for (const Permanent& q : act.battlefield)
    {
        if (q.controller_index != ai || !CreatureNow(q) || !FadeExileTargetLegal(act, q, 1)) { continue; }
        ks.push_back(K{ CanAttackFull(q, act.battlefield, ai) ? 1 : 0, std::max(0, CombatPowerOf(q, act)),
                        q.card.m_mana_cost.ManaValue(), q.card.m_number });
    }
    std::stable_sort(ks.begin(), ks.end(), [](const K& x, const K& y)
    {
        if (x.atk != y.atk) { return x.atk > y.atk; }
        if (x.pw != y.pw) { return x.pw > y.pw; }
        if (x.mv != y.mv) { return x.mv > y.mv; }
        return x.num < y.num;
    });
    std::vector<int> out;
    for (const K& k : ks) { out.push_back(k.num); }
    return out;
}

// The options: for each live Wave, the k most dangerous creatures of theirs (k = min(counters, creatures) down to 1),
// exiled NOW (before the entering creature's trigger resolves, so a creature-counting pump counts fewer). At the
// EtbTrigger window also the same with the ENTERING creature as one of the k: it is exiled right after its trigger
// resolved (PrioritySite::after_resolve: the engine resolves the trigger inline). Exiling it in response means the
// trigger resolves without it (CR 608.2h: X is counted on resolution), so for a creature-counting team pump
// (etb_team_pump_per_creature) the after-resolve part also takes the one point of X it would not have given (each
// creature that received the pump loses +1/+1): the same end state as the exile in response.
void WaveEtbOptions(const duelresp::MenuCtx& c, const std::vector<OwnWave>& waves, const StackEntry* entering,
                    const CardDefinition* entering_def, std::vector<duelresp::Option>& out)
{
    const GameState& act = *c.active;
    const std::vector<int> tg = DangerOrder(act);
    bool entrant_ok = false;
    if (entering != nullptr && entering_def != nullptr)
    {
        Permanent q;
        q.card = entering->source;
        q.controller_index = act.active_player_index;
        q.owner_index = act.active_player_index;
        entrant_ok = CreatureNow(q) && FadeExileTargetLegal(act, q, 1);
    }
    // The entering card as our state will hold it (the projection card Snapshot bakes, as OppExileOption parks its
    // targets): a probe of the active state with the creature on its battlefield.
    Card entrant_proj;
    if (entrant_ok)
    {
        GameState probe = act;
        Permanent q;
        q.card = entering->source;
        q.controller_index = act.active_player_index;
        q.owner_index = act.active_player_index;
        probe.battlefield.push_back(q);
        entrant_ok = false;
        const duel::PublicView xv = duel::Snapshot(probe);
        for (const duel::PubPerm& pp : xv.perms)
        {
            if (pp.perm.card.m_number != kProj + entering->source.m_number) { continue; }
            entrant_proj = pp.perm.card;
            entrant_ok = true;
            break;
        }
    }
    const std::string why = entering != nullptr
        ? "in response to " + entering->source.m_name.str() + "'s enters trigger"
        : "in response to " + SpellName(c);
    for (const OwnWave& w : waves)
    {
        const int kmax = std::min(w.counters, static_cast<int>(tg.size()));
        for (int k = kmax; k >= 1; --k)
        {
            std::vector<int> t(tg.begin(), tg.begin() + k);
            out.push_back(OppExileOption(act, w, t, "Parallax Wave exiles " + NamesOf(act, t) + " " + why,
                                         duelresp::Option::Counter::None));
            out.back().remap_spell_targets = true;
        }
        if (!entrant_ok || w.counters < 1) { continue; }
        const int km = std::min(w.counters - 1, static_cast<int>(tg.size()));
        const int entrant = entering->source.m_number;
        const Card entrant_card = entrant_proj;
        const bool pump_x = entering_def->params.etb_team_pump_per_creature;
        for (int k = km; k >= 0; --k)
        {
            std::vector<int> t(tg.begin(), tg.begin() + k);
            duelresp::Option o = k > 0 ? OppExileOption(act, w, t, "", duelresp::Option::Counter::None)
                                       : duelresp::Option{};
            o.label = "Parallax Wave exiles " + (k > 0 ? NamesOf(act, t) + " and " : std::string())
                    + entering->source.m_name.str() + " " + why;
            o.counter = duelresp::Option::Counter::None;
            o.remap_spell_targets = true;
            const int wave = w.num;
            o.after_resolve = [wave, entrant, pump_x](GameState& s)
            {
                const int i = FindNum(s, entrant);
                const int wi = FindNum(s, kProj + wave);
                if (i < 0 || wi < 0) { return; }
                const Permanent& q = s.battlefield[static_cast<std::size_t>(i)];
                if (q.controller_index != s.active_player_index || !CreatureNow(q) || !FadeExileTargetLegal(s, q, 1))
                { return; }
                Permanent& wp = s.battlefield[static_cast<std::size_t>(wi)];
                if (wp.fade_counters < 1) { return; }
                --wp.fade_counters;
                const std::string name = wp.card.m_name.str();
                if (!FadeExilePermanent(s, 1, kProj + wave, name, entrant, /*linked=*/true)) { return; }
                if (pump_x)
                {
                    for (Permanent& p : s.battlefield)
                    {
                        if (p.controller_index != s.active_player_index || !CreatureNow(p)) { continue; }
                        if (p.temp_power_bonus > 0) { --p.temp_power_bonus; }
                        if (p.temp_tough_bonus > 0) { --p.temp_tough_bonus; }
                    }
                }
                (void)SbaKillDeadCreatures(s, "a duel response");
            };
            // Our state after the turn: one more counter, and the entering card parked with the Wave (it returns when the
            // Wave leaves, CR 610.3c). A cast creature is a card, never a token.
            const auto base_pay = o.pay;
            o.pay = [base_pay, wave, entrant_card](GameState& st)
            {
                if (base_pay) { base_pay(st); }
                const int wi = FindNum(st, wave);
                if (wi < 0) { return; }
                Permanent& wp = st.battlefield[static_cast<std::size_t>(wi)];
                wp.fade_counters = std::max(0, wp.fade_counters - 1);
                duel::ParkLinked(st, wave, entrant_card);
            };
            out.push_back(std::move(o));
        }
    }
}
}  // namespace

unsigned EnchantedEveningDuel::DuelResponseWindows(const GameState& own) const
{
    bool wave = false, grove = false;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index != 0) { continue; }
        const CardDefinition* d = DefOf(p);
        wave = wave || (IsWaveDef(d) && p.fade_counters > 0);
        grove = grove || IsGroveDef(d);
    }
    using duelhook::Window;
    unsigned m = 0;
    // WP10e: the loop live -> the sweep is an option in every window of their turn but the end step (WP9's).
    LoopNow ln;
    if (LoopLive(own, nullptr, ln))
    {
        m |= duelhook::WindowBit(Window::BeginCombat) | duelhook::WindowBit(Window::AfterAttackers)
           | duelhook::WindowBit(Window::AfterBlockers) | duelhook::WindowBit(Window::AfterCast)
           | duelhook::WindowBit(Window::EtbTrigger);
    }
    if (wave || grove) { m |= duelhook::WindowBit(Window::AfterCast) | duelhook::WindowBit(Window::AfterBlockers); }
    if (wave) { m |= duelhook::WindowBit(Window::BeginCombat) | duelhook::WindowBit(Window::AfterAttackers); }
    // S12FIX-EE item 1: a plain Wave's answer to an enters trigger that benefits the other creatures. The window opens
    // for every creature spell with its own enters trigger; the menu is empty (so nothing is searched) unless the
    // entering card is in that class (WaveEtbOptions).
    if (wave && WaveEtbOn()) { m |= duelhook::WindowBit(Window::EtbTrigger); }
    for (const Card& h : own.players[0].hand)
    { if (h.m_name.str() == "Force of Vigor") { m |= duelhook::WindowBit(Window::AfterCast); break; } }
    return m | opresp::CounterMenuWindows(own)    // WP10d: a counterspell, if the list ever holds one (A4: a duel deck)
             | opresp::FetchResponseWindows(own);  // set6 fix A item 5: a held fetch cracked in response
}

void EnchantedEveningDuel::DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const
{
    if (c.active == nullptr || c.owner == nullptr || c.site == nullptr) { return; }
    LoopSweepOption(c, out);       // WP10e: first in the menu
    opresp::CounterMenu(c, out);   // WP10d: card-driven counters (none in the current list)
    ForceMenuOptions(c, *this, out);
    opresp::FetchResponseMenu(c, out);   // set6 fix A item 5: a held fetch cracked in response to a spell that takes it
    const GameState& act = *c.active;
    const GameState& own = *c.owner;
    using duelresp::Option;
    using duelhook::Window;
    if (c.window == Window::EtbTrigger)
    {
        // S12FIX-EE item 1: beyond the loop (which, when live, already sweeps here), a plain Wave answers an enters
        // trigger that benefits the other creatures (Craterhoof Behemoth).
        if (!WaveEtbOn() || c.site->spell == nullptr) { return; }
        const CardDefinition* ed = CardDatabase::Instance().LookupCached(c.site->spell->source);
        if (ed == nullptr || !EtbBenefitsOthers(*ed)) { return; }
        LoopNow ln;
        if (LoopLive(own, &act, ln)) { return; }
        WaveEtbOptions(c, LiveOwnWaves(own, act), c.site->spell, ed, out);
        return;
    }
    const std::vector<OwnWave> waves = LiveOwnWaves(own, act);
    if (c.window == Window::BeginCombat)
    {
        // M1: exile these attack-trigger threats before attackers are declared. Once Emrakul attacks its annihilator
        // trigger exists even if it leaves, and Kalonian Hydra has already doubled its team's counters.
        // S9FIX-EECYC item 1: the list is read from the card's params (annihilator, attack_double_team_counters,
        // attack_exile_defender_top), so Ulamog, the Ceaseless Hunger is here too. Its "exile the top 20 of
        // defending player's library" trigger resolves before the declare-attackers window, so exiling it there
        // (the only Wave option this menu used to give it) was too late: S9__EE__Cyclone__02 r6 seq 91-92 and
        // S9__Cyclone__EE__02 r8 seq 125-131 were both decided by that mill. Menu addition only; pass stays.
        for (const Permanent& q : act.battlefield)
        {
            if (q.controller_index != act.active_player_index || !CreatureNow(q)
                || !FadeExileTargetLegal(act, q, 1)) { continue; }
            const std::string name = q.card.m_name.str();
            const CardDefinition* qd = DefOf(q);
            const bool attack_trigger_threat = name == "Emrakul, the Aeons Torn" || name == "Kalonian Hydra"
                || (qd != nullptr && (qd->params.annihilator > 0 || qd->params.attack_double_team_counters
                                      || qd->params.attack_exile_defender_top > 0));
            if (!attack_trigger_threat) { continue; }
            for (const OwnWave& w : waves)
            {
                const std::vector<int> target{ q.card.m_number };
                out.push_back(OppExileOption(act, w, target, "Parallax Wave #" + std::to_string(w.num)
                                             + " exiles " + name + " before attackers", Option::Counter::None));
            }
        }
        return;
    }
    // Our Groves (own numbers) still on the active side's battlefield.
    std::vector<int> groves;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index == 0 && IsGroveDef(DefOf(p)) && ProjLive(act, p.card.m_number))
        { groves.push_back(p.card.m_number); }
    }
    if (waves.empty() && groves.empty()) { return; }

    // Wave saves of `targets` (own numbers, ordered). EVERY live Wave of ours is offered as the one acting (USER
    // 2026-12-12: "with two Parallax wave one can defend the other"): a Wave among the targets is saved by its own blink
    // (it must leave; CR 400.7: it comes back a new object with fresh counters) or by another Wave exiling it; a Wave
    // exiled by another Wave returns what IT held at once (its own leave trigger), and comes back itself when the acting
    // Wave leaves. `blink_too`: also the blink form. Grove options for a threatened Grove: alone, and with the Wave
    // saving the rest. `drop`: the spell's permanent targets the save makes illegal while it still resolves for a player
    // (Option::drop_spell_targets). Returns the menu positions of the Wave-save options it added.
    // `extra_groves`: threatened Groves that are no Wave target (not a creature: no Opalescence), offered only their
    // sacrifice-for-tutor options (a destroy-all-enchantments sweeper; the Wave saves `targets`, the creatures).
    auto own_saves = [&](std::vector<int> targets, bool all_or_none, bool blink_too, const std::string& why,
                         Option::Counter counter, const std::vector<int>& drop,
                         const std::vector<int>& extra_groves = {})
    {
        std::vector<std::size_t> added;
        OrderByValue(*this, own, targets);
        for (const OwnWave& w : waves)
        {
            // A TARGETED Wave must leave (all_or_none: the targeted case); a Wave a sweeper threatens may stay and die
            // to it -- its leave trigger is what brings the others back -- so there it is simply not its own target.
            const bool self = all_or_none && std::find(targets.begin(), targets.end(), w.num) != targets.end();
            for (int b = 0; b < (blink_too ? 2 : 1); ++b)
            {
                const std::optional<std::vector<int>> seq = SaveSeq(own, w, targets, b == 1, all_or_none, self);
                if (!seq) { continue; }
                const std::string wname = "Parallax Wave";
                std::string label = wname + (seq->empty() ? std::string("") : " exiles " + NamesOf(own, *seq)
                                                                                   + (b == 1 ? " then" : ""));
                if (b == 1) { label += seq->empty() ? " exiles itself (blink)" : " itself (blink)"; }
                added.push_back(out.size());
                out.push_back(OwnSaveOption(w, *seq, b == 1, label + " " + why, counter, drop));
            }
        }
        for (int g : groves)
        {
            if (std::find(targets.begin(), targets.end(), g) == targets.end()
                && std::find(extra_groves.begin(), extra_groves.end(), g) == extra_groves.end()) { continue; }
            GroveNow gn;
            if (!GroveReady(*this, act, own, g, gn)) { continue; }
            // The rest, Waved after the sacrifice (the Grove's shroud grant is gone with it).
            std::vector<int> rest;
            for (int t : targets) { if (t != g) { rest.push_back(t); } }
            const OwnWave* rw = nullptr;
            std::vector<int> rseq;
            if (!rest.empty())
            {
                GameState after = own;
                after.battlefield.erase(after.battlefield.begin() + FindNum(after, g));
                for (const OwnWave& w : waves)
                {
                    OwnWave w2 = w;
                    w2.idx = FindNum(after, w.num);
                    if (w2.idx < 0) { continue; }
                    const bool self = all_or_none && std::find(rest.begin(), rest.end(), w.num) != rest.end();
                    const std::optional<std::vector<int>> r = SaveSeq(after, w2, rest, false, all_or_none, self);
                    if (r) { rseq = *r; rw = &w; break; }
                }
            }
            // A targeted spell must lose EVERY target (all_or_none): the Grove alone only when it is the only one.
            const bool alone_ok = !all_or_none || rest.empty();
            for (const std::string& t : gn.names)
            {
                if (alone_ok)
                {
                    duelresp::Option o = GroveOption(gn, t, nullptr, {}, "Sterling Grove sacrificed (tutor " + t + ") "
                                                     + why, counter);
                    o.drop_spell_targets = drop;
                    out.push_back(std::move(o));
                }
                if (rw != nullptr)
                {
                    duelresp::Option o = GroveOption(gn, t, rw, rseq, "Sterling Grove sacrificed (tutor " + t
                                                     + "), Parallax Wave exiles " + NamesOf(own, rseq) + " " + why,
                                                     counter);
                    o.drop_spell_targets = drop;
                    out.push_back(std::move(o));
                }
            }
            break;   // one Grove (identical Groves: an identity fold)
        }
        return added;
    };

    // WP10e x USER 2026-12-12 (the combo is DEFENSIVE): with the opponent controlling a creature our Wave can target,
    // the driver's always-sweep takes a loop-sweep option unsearched over the hold. So every Wave save below is ALSO
    // offered after the loop sweep, in one option (the sweep exiles their creatures for good and blinks our Wave back
    // with fresh counters; then the save, on the fresh Wave). Flagged wins_ties like the sweep: the driver SEARCHES
    // among the sweep variants (DuelRunner GenericWindow), so the plain sweep stays a candidate -- a removal spell may
    // still be let through when that scores better.
    auto sweep_then = [&](const std::vector<std::size_t>& saves)
    {
        if (out.empty() || !out.front().wins_ties || out.front().counter != Option::Counter::None
            || !out.front().drop_spell_targets.empty())
        { return; }
        const Option sweep = out.front();
        for (std::size_t k : saves)
        {
            const Option save = out[k];
            Option o;
            o.label = sweep.label + ", then " + save.label;
            o.wins_ties = true;
            o.counter = save.counter;
            o.drop_spell_targets = save.drop_spell_targets;
            o.remap_spell_targets = sweep.remap_spell_targets && save.counter == Option::Counter::None
                                 && save.drop_spell_targets.empty();
            const auto r1 = sweep.resolve, r2 = save.resolve;
            o.resolve = [r1, r2](GameState& g) { if (r1) { r1(g); } if (r2) { r2(g); } };
            const auto p1 = sweep.pay, p2 = save.pay;
            o.pay = [p1, p2](GameState& g) { if (p1) { p1(g); } if (p2) { p2(g); } };
            out.push_back(std::move(o));
        }
    };

    // F1 (ee-census-losses D1, Merfolk__EE__05): A LEAVING WAVE SPENDS ITS COUNTERS. When the active side's spell targets
    // our Parallax Wave (a bounce, a destroy, an exile: Sink into Stupor), the Wave leaves as the spell resolves and its
    // fade counters go with it, so they are free to spend NOW. Each of their creatures it exiles returns the moment the
    // Wave leaves (CR 610.3c), as a NEW object (CR 400.7) that has not been under its controller's control since its
    // most recent turn began, so it cannot attack this turn (CR 302.6) -- a main-1 bounce of the Wave then costs the
    // whole attack. Without Opalescence the Wave is no creature and cannot save itself (no blink, SaveSeq), so before
    // this the menu offered nothing at all and the window never opened (Merfolk__EE__05 r4: Sink into Stupor on the
    // Wave, then exactly-lethal 9 from the three creatures it could have exiled).
    // The options: for each targeted live Wave, the k most dangerous targetable creatures of theirs (combat power, then
    // mana value, then card number), k = min(counters, creatures) down to 1. The spell still resolves (Counter::None).
    // MENU COMPLETENESS only: pass stays offered by the driver and wins ties; the search scores each option (a creature
    // that comes back re-triggers its enters abilities, so exiling is not always free). A combined "exile theirs, then
    // blink the Wave" (Opalescence on board) is not listed: with the loop live the WP10e sweep covers it.
    auto leaving_wave_spends = [&](const std::vector<int>& leaving_own, const std::string& why)
    {
        std::vector<std::pair<std::pair<int, int>, int>> tg;   // ((power, mana value), number), most dangerous first
        for (const Permanent& q : act.battlefield)
        {
            if (q.controller_index != act.active_player_index || !CreatureNow(q) || !FadeExileTargetLegal(act, q, 1))
            { continue; }
            tg.push_back({ { std::max(0, CombatPowerOf(q, act)), q.card.m_mana_cost.ManaValue() }, q.card.m_number });
        }
        if (tg.empty()) { return; }
        std::stable_sort(tg.begin(), tg.end(), [](const auto& x, const auto& y)
        {
            if (x.first != y.first) { return x.first > y.first; }
            return x.second < y.second;
        });
        for (const OwnWave& w : waves)
        {
            if (std::find(leaving_own.begin(), leaving_own.end(), w.num) == leaving_own.end()) { continue; }
            const int kmax = std::min(w.counters, static_cast<int>(tg.size()));
            for (int k = kmax; k >= 1; --k)
            {
                std::vector<int> t;
                for (int j = 0; j < k; ++j) { t.push_back(tg[static_cast<std::size_t>(j)].second); }
                out.push_back(OppExileOption(act, w, t, "Parallax Wave exiles " + NamesOf(act, t) + " before it leaves "
                                             + why, Option::Counter::None));
                // s9fix-rules item 2 (S9__Merfolk__EE__00 seq 53-55): the spell still resolves, and its targets are
                // battlefield INDICES that this exile just moved (their creatures sit before our projections), so the
                // driver must re-find them by card number. Without it Sink into Stupor's index read past the Wave,
                // the target check failed (CR 608.2b) and the spell went to the graveyard with the Wave still there.
                out.back().remap_spell_targets = true;
            }
        }
    };

    switch (c.window)
    {
        case Window::AfterCast:
        {
            const StackEntry* e = c.site->spell;
            if (e == nullptr) { return; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(e->source);
            const SpellTargets st = SpellTargetsOf(act, *e);
            if (st.bad) { return; }
            const std::vector<int>& perm_t = st.perm;   // active-state numbers of its permanent targets
            const std::string why = std::string("in response to ") + SpellName(c);
            if (!perm_t.empty())
            {
                const bool all_ours = std::all_of(perm_t.begin(), perm_t.end(), [&](int n)
                    { return n >= kProj && ProjLive(act, n - kProj); });
                if (all_ours)
                {
                    // F1: a targeted Wave of ours spends its counters on their creatures before it leaves.
                    std::vector<int> targeted_own;
                    for (int n : perm_t) { targeted_own.push_back(n - kProj); }
                    leaving_wave_spends(targeted_own, why);
                    // Every permanent target ours. Alone: the save makes every target illegal and the spell does not
                    // resolve (CR 608.2b; the graveyard route). With a player target too (Searing Blaze, USER
                    // 2026-12-12: "Searing Blaze can be confounded this way"): its creature half is dodged and it
                    // still resolves at the player -- only a pinned spell, whose targets are card numbers (an index
                    // target would resolve against indices our exile moved).
                    if (st.player && !st.pin) { return; }
                    const std::vector<int> ours = OwnOf(own, perm_t);
                    if (ours.size() != perm_t.size()) { return; }
                    const std::vector<std::size_t> saves =
                        own_saves(ours, /*all_or_none=*/true, /*blink_too=*/true, why,
                                  st.player ? Option::Counter::None : Option::Counter::Graveyard,
                                  st.player ? perm_t : std::vector<int>{});
                    sweep_then(saves);
                    return;
                }
                if (st.player) { return; }
                // Its own creatures, each one our Wave may target (hexproof / shroud: CR 702.11b, 702.18a).
                const bool all_theirs = std::all_of(perm_t.begin(), perm_t.end(), [&](int n)
                {
                    const int i = FindNum(act, n);
                    if (i < 0) { return false; }
                    const Permanent& q = act.battlefield[static_cast<std::size_t>(i)];
                    return q.controller_index == act.active_player_index && CreatureNow(q)
                        && FadeExileTargetLegal(act, q, 1);
                });
                if (!all_theirs) { return; }
                for (const OwnWave& w : waves)
                {
                    if (w.counters < static_cast<int>(perm_t.size())) { continue; }
                    out.push_back(OppExileOption(act, w, perm_t, "Parallax Wave exiles " + NamesOf(act, perm_t) + " "
                                                 + why, Option::Counter::Graveyard));
                    break;
                }
                return;
            }
            if (d == nullptr) { return; }
            // S12FIX-EE item 1: a spell that puts a creature from the library onto the battlefield (Natural Order). Its
            // creature's enters trigger opens no window of its own, so this is the last priority before it.
            if (WaveEtbOn() && PutsCreatureFromLibrary(*d) && !waves.empty())
            {
                LoopNow ln;
                if (!LoopLive(own, &act, ln)) { WaveEtbOptions(c, waves, nullptr, nullptr, out); }
                return;
            }
            // A sweeper (USER 2026-12-12: "Parallax Wave can guard other enchantments leaving only the two cards
            // Parallax Wave and Opalescence on board"): the Wave exiles what it would kill -- another threatened Wave
            // included ("with two Parallax wave one can defend the other") -- and they come back when it leaves (the
            // sweeper killing it, a creature under Opalescence, brings them back at once).
            std::vector<int> threat, grove_threat;
            for (int n : MassThreat(act, *e, *d))
            {
                if (n < kProj) { continue; }
                const int i = FindNum(own, n - kProj);
                if (i < 0 || own.battlefield[static_cast<std::size_t>(i)].controller_index != 0) { continue; }
                // Only a creature can be exiled by the Wave: a destroy-all-enchantments sweeper (Reverent Silence)
                // also threatens Opalescence, which no Wave can save -- listing it made every save sequence illegal.
                // A threatened Grove that is no creature still has its own answer (sacrifice it for its tutor).
                if (CreatureNow(own.battlefield[static_cast<std::size_t>(i)])) { threat.push_back(n - kProj); }
                else if (std::find(groves.begin(), groves.end(), n - kProj) != groves.end())
                { grove_threat.push_back(n - kProj); }
            }
            if (threat.empty() && grove_threat.empty()) { return; }
            const std::vector<std::size_t> saves =
                own_saves(threat, /*all_or_none=*/false, /*blink_too=*/false, why, Option::Counter::None, {},
                          grove_threat);
            sweep_then(saves);
            return;
        }
        case Window::AfterBlockers:
        {
            if (c.site->atk_idx == nullptr || c.site->blocks == nullptr) { return; }
            const std::vector<int>& atk = *c.site->atk_idx;
            const std::vector<std::vector<int>>& rows = *c.site->blocks;
            std::vector<int> threat;   // active-state numbers of our threatened blockers
            for (std::size_t k = 0; k < rows.size() && k < atk.size(); ++k)
            {
                if (atk[k] < 0 || atk[k] >= static_cast<int>(act.battlefield.size())) { continue; }
                const Permanent& a = act.battlefield[static_cast<std::size_t>(atk[k])];
                const int pw = CombatPowerOf(a, act);
                if (pw <= 0) { continue; }
                for (int b : rows[k])
                {
                    const int bi = FindNum(act, b);
                    if (bi < 0) { continue; }
                    const Permanent& q = act.battlefield[static_cast<std::size_t>(bi)];
                    if (q.controller_index == act.active_player_index || PermanentIndestructible(act, q)) { continue; }
                    if (a.HasKeyword(Keyword::Deathtouch) || pw >= LethalToughness(q, act) - q.damage)
                    { if (std::find(threat.begin(), threat.end(), b) == threat.end()) { threat.push_back(b); } }
                }
            }
            const std::vector<int> ours = OwnNonWave(own, threat);
            if (ours.empty()) { return; }
            (void)own_saves(ours, /*all_or_none=*/false, /*blink_too=*/false, "after blockers (the attacker stays blocked)",
                            Option::Counter::None, {});
            return;
        }
        case Window::AfterAttackers:
        {
            if (c.site->atk_idx == nullptr || waves.empty()) { return; }
            const std::vector<int>& atk = *c.site->atk_idx;
            std::vector<int> atk_nums;
            for (int i : atk)
            {
                if (i >= 0 && i < static_cast<int>(act.battlefield.size()))
                { atk_nums.push_back(act.battlefield[static_cast<std::size_t>(i)].card.m_number); }
            }
            auto pt_sum = [&](const GameState& g)
            {
                long long v = 0;
                for (int n : atk_nums)
                {
                    const int i = FindNum(g, n);
                    if (i < 0) { continue; }
                    const Permanent& a = g.battlefield[static_cast<std::size_t>(i)];
                    v = v * 131 + CombatPowerOf(a, g) * 17 + LethalToughness(a, g);
                }
                return v;
            };
            const long long base = pt_sum(act);
            std::vector<std::pair<int, int>> lords;   // (attack power it adds, its number)
            for (const Permanent& q : act.battlefield)
            {
                if (q.controller_index != act.active_player_index || !CreatureNow(q)) { continue; }
                if (std::find(atk_nums.begin(), atk_nums.end(), q.card.m_number) != atk_nums.end()) { continue; }
                if (!FadeExileTargetLegal(act, q, 1)) { continue; }
                GameState g = act;
                g.battlefield.erase(g.battlefield.begin() + FindNum(g, q.card.m_number));
                if (pt_sum(g) == base) { continue; }
                int dp = 0;
                for (int n : atk_nums)
                {
                    const int i0 = FindNum(act, n), i1 = FindNum(g, n);
                    if (i0 >= 0 && i1 >= 0)
                    {
                        dp += CombatPowerOf(act.battlefield[static_cast<std::size_t>(i0)], act)
                            - CombatPowerOf(g.battlefield[static_cast<std::size_t>(i1)], g);
                    }
                }
                lords.emplace_back(dp, q.card.m_number);
            }
            std::stable_sort(lords.begin(), lords.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
            const OwnWave& w = waves.front();
            for (std::size_t k = 0; k < lords.size() && k < 3; ++k)
            {
                const std::vector<int> t{ lords[k].second };
                out.push_back(OppExileOption(act, w, t, "Parallax Wave exiles " + NamesOf(act, t)
                                             + " (it pumps the attack) after attackers", Option::Counter::None));
            }
            return;
        }
        default:
            return;
    }
}

// ==== F4b: THE WAVE FIRST UNDER LETHAL (ee-census-losses D4; EnchantedEveningDuel.h) ===================================
// EE__Merfolk__07 r5: EE at 5 life facing 8+ power on board cast Enchanted Evening (every NC sample agreed on it), not
// Parallax Wave; and at r3/r4 a Sterling Grove upkeep tutor for the Wave left 3 mana in main 1, so the Wave could not
// be cast that turn, where a sorcery-speed Grove tutor at r3 (in place of Enchantress's Presence) casts it at r4 with
// every land. Among lines the search scores as equal the first scanned wins (DuelBase PlanMoveOrderBack's note), so this
// ORDER puts the Wave lines first exactly when the board says we need them. Premise (public): the opponent's untapped-or-
// not creatures that can attack (power > 0, no defender) total at least our life. ORDER only.
bool EnchantedEveningDuel::PlanMoveOrderFront(const GameState& s, const std::vector<Action>& cands,
                                              const std::vector<int>& sel, bool projected_lethal) const
{
    if (DuelBase<EnchantedEveningProvider>::PlanMoveOrderFront(s, cands, sel, projected_lethal)) { return true; }
    static const bool on_env = EnvOn("MTG_EE_LETHAL_WAVE_FIRST", true);   // DEFAULT ON (an ORDER); per job: heurarm
    if (!heurarm::Flag(heurarm::EE_LETHAL_WAVE_FIRST, on_env) || HumanPlayActive() || DecisionUnpruned() || sel.empty()) { return false; }
    const int me = s.active_player_index;
    int power = 0;
    bool wave_ours = false;
    for (const Permanent& q : s.battlefield)
    {
        if (q.controller_index == me)
        {
            wave_ours = wave_ours || (IsWaveDef(DefOf(q)) && q.fade_counters > 0);
            continue;
        }
        if (!CreatureNow(q) || q.card.HasKeyword(Keyword::Defender)) { continue; }
        power += std::max(0, CombatPowerOf(q, s));
    }
    if (power < s.players[static_cast<std::size_t>(me)].life) { return false; }
    bool wave_in_hand = false;
    for (const Card& h : s.players[static_cast<std::size_t>(me)].hand)
    { wave_in_hand = wave_in_hand || IsWaveDef(CardDatabase::Instance().LookupCached(h)); }
    for (int i : sel)
    {
        if (i < 0 || i >= static_cast<int>(cands.size())) { continue; }
        const Action& a = cands[static_cast<std::size_t>(i)];
        if (a.kind == Action::Kind::CastFromHand && IsWaveDef(CardDatabase::Instance().Lookup(a.card_name.str())))
        { return true; }
        if (!wave_in_hand && !wave_ours && a.kind == Action::Kind::ActivatePermAbility
            && a.ability_mode == Action::AbilityMode::SacTutorTop && a.tutor_target.str() == "Parallax Wave")
        { return true; }
    }
    return false;
}

// ==== THE LAND-DROP PRUNE (USER suggestion 2026-12-19; docs/design/duel-heuristic-prunes.md "a land-drop prune") ========
// The USER (verbatim): "skipping land drops is the kind of thing we can heuristically prune for many decks as there is
// little to no benefit except perhaps against discard decks and when we already have a good set of lands out." A
// heuristic RESTRICTION (the Q3 route: it may fully prune, with supporting data and USER approval), MEASUREMENT ONLY:
// both arms default OFF, and adopting either is the USER's decision (logs/duel/landdrop/findings.md).
//   * Premise (reason 1): EE is the active player, has made no land drop this turn, and holds a land card.
//   * Exceptions, read from public state + our own hand only: (2) the opponent's printed list has hand disruption
//     (OpponentProfile::hand_disruption: a card that makes us discard -- a held land is fodder); (3) "a good set of
//     lands out": our mana sources (eeprune::CensusOf().total: each land 1, an uncracked fetch 1, + each land Aura's
//     extra) reach MTG_EE_LANDDROP_ENOUGH (default 6). Why 6: the deck's dearest card is Enchanted Evening (5) and its
//     lock pieces cost 4 (Opalescence, Parallax Wave); at 6 every single card is castable with a land Aura / 1-drop
//     beside it, and from there the hold reasons the land-tie study found (lands in hand as the mana after an
//     Enchanted Evening + Opalescence wipe, 9 mana; Calming Verse's untapped-land clause) are the turns that matter.
//   * P1 (MTG_EE_LANDDROP_P1): the no-land CAST plans are dropped (NoLandPlanDominated: the enumeration's no-drop
//     family). The pure idle pass is still appended by every host (IdlePassMissing), so "do nothing more" stays at every
//     root: rule-compliant as-is. WHICH land (fetch vs dual vs basic, the Sprawl host, the fetch target, the shock pay)
//     stays searched: every land-drop plan is still enumerated.
//   * P2 (MTG_EE_LANDDROP_P2): P1, AND the pure no-land idle pass is not offered while a land-drop plan is
//     (LandDropBeforeIdlePass): the land drop is treated as made before "do nothing more" is offered; after the land,
//     ending the phase with nothing further (the land-only plan) is still offered. P2 CONFLICTS with the CLAUDE.md hard
//     rule "DO NOTHING MORE IS ALWAYS AN OPTION" as currently worded. It is built ONLY to measure what that pass costs;
//     its adoption is a USER question.
// Both arms are per job (heurarm, a manifest "flags" block) so one pooled batch runs control, P1 and P2 together.
// P1 DEFAULT ON (USER 2026-12-22, duel-open-questions Q6); P2 stays OFF (the hard-rule conflict above).
namespace
{
bool LandDropArmP1()
{
    static const bool env = EnvOn("MTG_EE_LANDDROP_P1", true);   // DEFAULT ON (USER Q6 2026-12-22); =0 -> off
    return heurarm::Flag(heurarm::EE_LANDDROP_P1, env);
}
bool LandDropArmP2()
{
    static const bool env = EnvOn("MTG_EE_LANDDROP_P2");   // DEFAULT OFF (measurement arm; see the hard-rule note above)
    return heurarm::Flag(heurarm::EE_LANDDROP_P2, env);
}
int LandDropEnoughMana()
{
    static const int n = EnvInt("MTG_EE_LANDDROP_ENOUGH", 6);   // the "good set of lands out" threshold (mana sources)
    return n;
}
}  // namespace

int EnchantedEveningDuel::LandDropPruneReason(const GameState& s) const
{
    if (HumanPlayActive() || DecisionUnpruned()) { return 0; }
    const int me = s.active_player_index;
    const Player& ap = s.players[static_cast<std::size_t>(me)];
    if (ap.lands_played_this_turn > 0) { return 0; }
    bool land = false;
    for (const Card& c : ap.hand)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && d->card.IsLand()) { land = true; break; }
    }
    if (!land) { return 0; }
    if (Opp().hand_disruption) { return 2; }
    if (eeprune::CensusOf(s, me).total >= LandDropEnoughMana()) { return 3; }
    return 1;
}

bool EnchantedEveningDuel::NoLandPlanDominated(const GameState& s) const
{
    if (EarlyLandForced(s)) { return true; }   // s11fix-vote item 3b (DuelBase.h)
    if (!LandDropArmP1() && !LandDropArmP2()) { return false; }
    return LandDropPruneReason(s) == 1;
}

bool EnchantedEveningDuel::LandDropBeforeIdlePass(const GameState& s) const
{
    if (EarlyLandForced(s)) { return true; }   // s11fix-vote item 3b (DuelBase.h)
    if (!LandDropArmP2()) { return false; }
    return LandDropPruneReason(s) == 1;
}

// ==== SELF-HARM LAST (set6 review C, 2026-12-26) =========================================================================
// What the review found (logs/duel/set6-review/EE-Cyclone.md, SHORTLIST row C):
//  * Parallax Wave exiled EE's OWN untapped Enchantress's Presence before combat in all three EE wins against Cyclone
//    (EE__Cyclone__00 seq 111, EE__Cyclone__01 seq 86, Cyclone__EE__00 seq 77). Seq 77 threw away a guaranteed kill; that
//    one was the attack projection crediting the exiled attacker (TurnSolver BuildAttackTapCtx, fixed there) and the
//    duel's unscored projected-lethal return (DuelBase::TrustProjectedLethal). The other two were exact ties: "win T7"
//    with or without the activation, and the idle pass, appended after every enumerated plan, lost the tie to the
//    activation that came first.
//  * Oblivion Ring was cast with no opposing nonland permanent, so its mandatory enters trigger exiled our own Utopia
//    Sprawl (Cyclone__EE__00 seq 30): "O-Ring + Sprawl" (v=200) tied "Sprawl" (v=100) at win T6 and won on value.
// The rule: such a plan is tried LAST (Plan::move_tier -1) and, through IdlePassBeforeBackTier, behind the idle pass,
// so an exact tie goes to the line that does not damage our own board. ORDER only: every plan stays on the menu and a
// strictly better one (a Calming Verse protection, a Wave reset, a lethal the activation enables) still wins its pass.
// "Blink-inert": exiling the permanent and getting it back when the Wave leaves changes nothing but this turn's attack.
// NOT inert (never ordered last): the Wave itself (the Opalescence loop), another Wave (releases its exiles), Oblivion
// Ring (its leave trigger returns the opponent's card and its re-entry takes a new one), Sterling Grove (its exile
// unlocks the Wave's self-target), Opalescence and Enchanted Evening (their exile changes what is a creature).
// A plan that also casts Calming Verse is never ordered last: the exile may be protection from its own-side sweep.
namespace
{
bool SelfHarmBackOn()
{
    static const bool env = EnvOn("MTG_EE_SELF_HARM_BACK", true);   // DEFAULT ON (set6 review C); =0 -> pre-fix order
    return heurarm::Flag(heurarm::EE_SELF_HARM_BACK, env);
}
bool BlinkInert(const CardDefinition& d)
{
    const CardParams& p = d.params;
    return !p.etb_exile_nonland_until_leaves && !p.grants_other_enchantments_shroud && !p.fade_exile_target_creature
        && !p.static_animate_other_nonaura_enchantments_mv && !p.static_all_permanents_enchantments;
}
}  // namespace

bool EnchantedEveningDuel::SelfHarmPlan(const GameState& s, const std::vector<Action>& cands, const std::vector<int>& sel)
{
    const int me = s.active_player_index;
    for (int j : sel)
    {
        const Action& a = cands[static_cast<std::size_t>(j)];
        if (a.kind == Action::Kind::CastFromHand && a.def != nullptr
            && a.def->params.destroy_opp_enchantments_then_own_if_untapped_land)
        { return false; }   // Calming Verse: an own exile may be protection from its second half
    }
    for (int j : sel)
    {
        const Action& a = cands[static_cast<std::size_t>(j)];
        if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::FadeExileCreature)
        {
            if (a.sac_victim_id == kWaveLoopSweepPin || a.sac_victim_id == a.sac_source_id) { continue; }
            for (const Permanent& v : s.battlefield)
            {
                if (v.card.m_number != a.sac_victim_id) { continue; }
                if (v.controller_index != me) { break; }
                const CardDefinition* vd = CardDatabase::Instance().LookupCached(v.card);
                if (vd != nullptr && BlinkInert(*vd)) { return true; }
                break;
            }
        }
        else if (a.kind == Action::Kind::CastFromHand && a.def != nullptr && a.def->params.etb_exile_nonland_until_leaves)
        {
            bool opposing = false;
            for (int ti : EtbExileNonlandLegal(s, me, /*source_number=*/0, a.def->card.m_color_mask))
            {
                if (s.battlefield[static_cast<std::size_t>(ti)].controller_index != me) { opposing = true; break; }
            }
            if (!opposing) { return true; }
        }
    }
    return false;
}

// ==== THE WAVE'S ATTACK BEFORE ITS SELF-BLINK (s8fix-eefov item 4, 2026-12-29) =========================================
// S8__Cyclone__EE__02 r7 seq 99-100: under Opalescence our Parallax Wave #31 (cast r4, a 4/4 able to attack) exiled our
// own Sterling Grove (its shroud stops the Wave targeting itself), then itself. It came back with fresh counters as a new,
// summoning-sick object, so EE attacked with two Presences (6) instead of 10. The turn was not lethal: every option read
// "win T8", the self-blink plans (eval -1 each, s7fix-ee item 4) and the pass alike, and the pass is APPENDED after every
// enumerated plan, so the first plan to reach T8 kept the root (FSLineWin's first-reacher rule; the [search] re-solve's
// value tie went the same way). The fixes so far covered only the lethal turn (v12 item 4: IdleBeforeNegativeWinner moves
// the pass ahead of a negative-value wins_this_turn plan) and blink-INERT targets (SelfHarmPlan, above), which exclude the
// Wave itself and Sterling Grove on purpose: those blinks reset the Wave.
// The rule (USER 12-24: EE attacks with an animated Parallax Wave every turn while the combo is live): a plan in which a
// Wave that could attack this turn (CanAttackFull: animated, untapped, not summoning sick) exiles ITSELF or our own
// Sterling Grove is ordered LAST and behind "do nothing more" (IdlePassBeforeBackTier), so an exact tie goes to keeping
// the attack. ORDER only: every plan stays; a reset that the search scores strictly better (a Wave about to fade out, a
// lethal it enables, a sweep it dodges) still wins its pass. A Wave that cannot attack anyway (no Opalescence, summoning
// sick, already tapped by its attack) loses nothing by the reset and is not ordered back. The loop sweep pin is untouched.
// MTG_EE_WAVE_ATTACK_BACK (DEFAULT ON, an ORDER like MTG_EE_SELF_HARM_BACK; =0 -> the int12 order).
namespace
{
bool WaveAttackBackOn()
{
    static const bool env = EnvOn("MTG_EE_WAVE_ATTACK_BACK", true);
    return env;
}
}  // namespace

bool EnchantedEveningDuel::WaveAttackForfeitPlan(const GameState& s, const std::vector<Action>& cands,
                                                 const std::vector<int>& sel)
{
    const int me = s.active_player_index;
    for (int j : sel)
    {
        const Action& a = cands[static_cast<std::size_t>(j)];
        if (a.kind != Action::Kind::ActivatePermAbility || a.ability_mode != Action::AbilityMode::FadeExileCreature
            || a.sac_victim_id == kWaveLoopSweepPin)
        { continue; }
        const Permanent* src = nullptr;
        const Permanent* victim = nullptr;
        for (const Permanent& p : s.battlefield)
        {
            if (p.card.m_number == a.sac_source_id) { src = &p; }
            if (p.card.m_number == a.sac_victim_id) { victim = &p; }
        }
        if (src == nullptr || victim == nullptr || src->controller_index != me || victim->controller_index != me) { continue; }
        if (!CanAttackFull(*src, s.battlefield, me)) { continue; }   // the reset forfeits no attack
        if (victim == src) { return true; }
        const CardDefinition* vd = CardDatabase::Instance().LookupCached(victim->card);
        if (vd != nullptr && vd->params.grants_other_enchantments_shroud) { return true; }   // Sterling Grove
    }
    return false;
}

bool EnchantedEveningDuel::PlanMoveOrderBack(const GameState& s, const std::vector<Action>& cands,
                                             const std::vector<int>& sel, bool projected_lethal) const
{
    if (DuelBase<EnchantedEveningProvider>::PlanMoveOrderBack(s, cands, sel, projected_lethal)) { return true; }
    if (SelfHarmBackOn() && SelfHarmPlan(s, cands, sel)) { return true; }
    return WaveAttackBackOn() && !HumanPlayActive() && !DecisionUnpruned() && WaveAttackForfeitPlan(s, cands, sel);
}

bool EnchantedEveningDuel::IdlePassBeforeBackTier(const GameState& s) const
{
    (void)s;
    return SelfHarmBackOn() || WaveAttackBackOn();
}

// ==== OBLIVION RING HOLD (set6 review C2 follow-up, 2026-12-27) ==========================================================
// The re-run of CEN__Cyclone__EE__00 on the self-harm order showed the order is not enough: at round 3 the mid-turn
// re-solve scored "cast Oblivion Ring" at win T6 against the pass at win T7 (strictly better under the goldfish win-turn
// score: a Presence draw and a future 3/3 under Opalescence), so the O-Ring exiled our own Utopia Sprawl. That cost the
// Sprawl's white mana, so Parallax Wave ({2}{W}{W}) was uncastable on turn 4, and it spent the deck's only answer to
// Unpredictable Cyclone, which killed EE on round 5. The score cannot see the opponent's future targets, which is
// what holding the O-Ring is for. MTG_EE_ORING_HOLD restricts such casts. It removes lines, so it is DEFAULT OFF until
// a held-out A/B and the USER's agreement. Narrow on purpose: it allows the cast whenever any legal target is an
// opposing permanent or one of our own non-inert ones (Parallax Wave or Oblivion Ring resets, Opalescence or
// Enchanted Evening, Sterling Grove), and whenever there is no legal target at all (then it is just an enchantment cast).
namespace
{
bool ORingHoldOn()
{
    static const bool env = EnvOn("MTG_EE_ORING_HOLD", false);   // DEFAULT OFF (lossy; USER-owned adoption)
    return heurarm::Flag(heurarm::EE_ORING_HOLD, env);
}
}  // namespace

bool EnchantedEveningDuel::ORingOnlyHitsOwnInert(const GameState& s, int me)
{
    const std::vector<int> legal = EtbExileNonlandLegal(s, me, /*source_number=*/0,
                                                        EtbExileSourceColors(s, 0, "Oblivion Ring"));   // protection
    if (legal.empty()) { return false; }
    for (int ti : legal)
    {
        const Permanent& p = s.battlefield[static_cast<std::size_t>(ti)];
        if (p.controller_index != me) { return false; }
        const CardDefinition* d = CardDatabase::Instance().LookupCached(p.card);
        if (d == nullptr || !BlinkInert(*d)) { return false; }
    }
    return true;
}

bool EnchantedEveningDuel::RestrictsCollectedActions() const
{
    return ORingHoldOn() || DuelBase<EnchantedEveningProvider>::RestrictsCollectedActions();
}

bool EnchantedEveningDuel::CollectedActionAllowed(const GameState& s, const Action& a, bool is_pre_combat) const
{
    if (!DuelBase<EnchantedEveningProvider>::CollectedActionAllowed(s, a, is_pre_combat)) { return false; }
    if (!ORingHoldOn() || a.kind != Action::Kind::CastFromHand) { return true; }
    const CardDefinition* d = a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name.str());
    if (d == nullptr || !d->params.etb_exile_nonland_until_leaves) { return true; }
    return !ORingOnlyHitsOwnInert(s, s.active_player_index);
}

// ---- THE BUCKET HAND POLICY (EeHandEval.h): discard / bottom from the EE buckets; the keep is a STOPGAP (BucketKeep.h) --
namespace
{
bool EeHandEvalOn()
{
    static const bool env = EnvOn("MTG_DUEL_EE_HANDEVAL", true);
    return heurarm::Flag(heurarm::DUEL_EE_HANDEVAL, env);
}
}  // namespace

std::string EnchantedEveningDuel::DuelMulliganKey() const
{
    return DuelBase<EnchantedEveningProvider>::DuelMulliganKey() + "|eeh=" + eehand::TermsFor(Opp()).Key();
}

// Cleanup discard: the bucket shed order over the whole hand, quotas net of the own board (a land or enchantment in play
// fills its slot), the opponent term raised to 1 for an answer that has an opposing target now; under the lock
// (Evening + Opalescence ours) the 11-26 LOCKED order.
std::vector<int> EnchantedEveningDuel::CleanupDiscardShedOrder(const GameState& s,
                                                               const std::vector<std::string>* required_pieces) const
{
    if (!EeHandEvalOn()) { return DuelBase<EnchantedEveningProvider>::CleanupDiscardShedOrder(s, required_pieces); }
    const int me = s.active_player_index;
    const Player& ap = s.players[static_cast<std::size_t>(me)];
    if (ap.hand.empty()) { return {}; }
    std::vector<Card> board;
    for (const Permanent& p : s.battlefield) { if (p.controller_index == me) { board.push_back(p.card); } }
    const std::vector<int> order = eehand::ShedOrder(ap.hand, board, eehand::TermsNow(Opp(), s, me));
    return CleanupDiscardRankingWithOrder(s, required_pieces, order);
}

std::vector<int> EnchantedEveningDuel::CleanupDiscardCandidates(const GameState& s,
                                                                const std::vector<std::string>* required_pieces) const
{
    if (!EeHandEvalOn()) { return DuelBase<EnchantedEveningProvider>::CleanupDiscardCandidates(s, required_pieces); }
    return CleanupDiscardShedOrder(s, required_pieces);
}

// Keep (STOPGAP until the learned duel keep model): how well this hand fills the buckets against the expected fill of a
// mulligan (EeHandEval.h Decide / BucketKeep.h). The deck is hand + library.
KeepGuard EnchantedEveningDuel::KeepFloorState(const GameState& s, const std::vector<Card>& hand, int mulligan_count,
                                               bool on_the_play) const
{
    if (!EeHandEvalOn())
    { return DuelBase<EnchantedEveningProvider>::KeepFloorState(s, hand, mulligan_count, on_the_play); }
    const Player& ap = s.players[static_cast<std::size_t>(s.active_player_index)];
    std::vector<Card> deck(hand.begin(), hand.end());
    for (const Card& c : ap.library) { deck.push_back(c); }
    return eehand::Decide(deck, hand, mulligan_count, on_the_play, eehand::TermsFor(Opp()));
}

// Bottom: the bucket shed applied to the dealt hand; the shed cards go to the bottom, most expendable first.
bool EnchantedEveningDuel::BottomByProvider(const GameState& s, int count, std::vector<int>& bottom) const
{
    if (!EeHandEvalOn()) { return false; }
    const Player& ap = s.players[static_cast<std::size_t>(s.active_player_index)];
    const int n = static_cast<int>(ap.hand.size());
    if (count <= 0 || count >= n) { return false; }
    const eehand::OppTerms t = eehand::TermsFor(Opp());
    const std::vector<int> keep = eehand::BottomKeep(ap.hand, count, t);
    std::vector<char> kept(static_cast<std::size_t>(n), 0);
    for (int i : keep) { kept[static_cast<std::size_t>(i)] = 1; }
    bottom.clear();
    for (int i : eehand::ShedOrder(ap.hand, {}, t))
    { if (!kept[static_cast<std::size_t>(i)]) { bottom.push_back(i); } }
    return static_cast<int>(bottom.size()) == count;
}

// s12fix-ee item 8: THE FORCE OF VIGOR PITCH FROM THE DISCARD BUCKETS. set11 S11__Merfolk__EE__01 seq 34: the searched
// pitch (SearchPitch: EE's next two turns played out, scored alive / won / DefenderLeaf / resources) exiled Enchantress's
// Presence, the card engine, over Calming Verse, which does nothing against Merfolk. DefenderLeaf prices the race and the
// creature board, not EE's engine, and a playout that casts Presence (and pays a shock for it) can read worse on it
// than one that holds a dead card. The pitch is a discard choice, so it reads the deck's discard bucketing: keep the
// candidate(s) whose removal costs the bucket valuation least (eehand::RemovalLoss over the hand, quotas net of our
// board, the opponent terms raised for an answer with a target now -- exactly the cleanup shed's view); an exact tie
// keeps every tied card for the searched pitch. A RESTRICTION (the caller searches what is left; one card: no search).
// Not in human play. MTG_DUEL_EE_PITCH_BUCKET (default ON, with MTG_DUEL_EE_HANDEVAL); =0 -> every candidate searched.
void EnchantedEveningDuel::DuelPitchRestrict(const GameState& s, int controller, std::vector<int>& cands) const
{
    static const bool env = EnvOn("MTG_DUEL_EE_PITCH_BUCKET", true);
    if (!env || !EeHandEvalOn() || cands.size() < 2 || HumanPlayActive() || DecisionUnpruned()) { return; }
    const Player& me = s.players[static_cast<std::size_t>(controller)];
    std::vector<Card> hand, board;
    for (const Card& c : me.hand) { if (!c.m_is_staged) { hand.push_back(c); } }
    for (const Permanent& p : s.battlefield) { if (p.controller_index == controller) { board.push_back(p.card); } }
    const std::vector<double> loss = eehand::RemovalLoss(hand, board, eehand::TermsNow(Opp(), s, controller));
    auto loss_of = [&](int num)
    {
        for (std::size_t i = 0; i < hand.size(); ++i) { if (hand[i].m_number == num) { return loss[i]; } }
        return 1e18;   // not in the valued hand: never the restriction's pick
    };
    double best = 1e18;
    for (int n : cands) { best = std::min(best, loss_of(n)); }
    if (best >= 1e17) { return; }
    std::vector<int> kept;
    for (int n : cands) { if (loss_of(n) <= best + 1e-9) { kept.push_back(n); } }
    if (!kept.empty()) { cands.swap(kept); }
}

// s12fix-ee item 3: LAND AURAS SPREAD OVER LANDS. set10 item 3 / set11 (S10r__EE__Stompy__01 end state: Wild Growth x4 +
// Utopia Sprawl x2 on one Forest; S10r__Stompy__EE__01: three Wild Growths and a Sprawl on one Temple Garden). Each host
// is a searched cast variant, and a host with Auras on it never folds with a bare one (FoldInterchangeableAuraHosts), but
// the search's leaf does not price the exposure, so equal lines tie and the tie goes to the first host in battlefield
// order -- the oldest land, which already holds every Aura. One answer then takes all of that mana: Stompy's Terastodon
// (destroy up to three noncreature permanents), Merfolk's Spreading Seas / kicked Tide Shaper (the land stops being a
// Forest and Utopia Sprawl falls off, CR 704.5m; S11__EE__Merfolk__01 round 6). This ORDERS the hosts: fewest of our land
// Auras attached first, then battlefield order; for Utopia Sprawl a basic Forest before a nonbasic one (an islandize
// effect and a nonbasic-land punisher both prefer nonbasics). Nothing is removed; a strictly better host still wins.
// MTG_DUEL_EE_AURA_SPREAD (default ON: an order); =0 -> battlefield order.
void EnchantedEveningDuel::LandAuraHostOrder(const GameState& s, int controller, const CardDefinition& aura,
                                             std::vector<int>& land_numbers) const
{
    static const bool env = EnvOn("MTG_DUEL_EE_AURA_SPREAD", true);
    if (!env || land_numbers.size() < 2) { return; }
    auto auras_on = [&](int land)
    {
        int n = 0;
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != controller || p.aura_attached_to != land) { continue; }
            const CardDefinition* d = DefOf(p);
            if (d != nullptr && d->params.is_land_aura) { ++n; }
        }
        return n;
    };
    const bool enchant_forest = !aura.params.land_aura_host_subtype.empty();
    auto nonbasic = [&](int land)
    {
        const int i = FindNum(s, land);
        return i >= 0 && !s.battlefield[static_cast<std::size_t>(i)].card.HasSupertype(Supertype::Basic);
    };
    std::vector<std::pair<std::pair<int, int>, int>> keyed;   // ((auras, nonbasic for an Enchant-Forest aura), land)
    for (int n : land_numbers) { keyed.push_back({ { auras_on(n), enchant_forest && nonbasic(n) ? 1 : 0 }, n }); }
    std::stable_sort(keyed.begin(), keyed.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (std::size_t i = 0; i < keyed.size(); ++i) { land_numbers[i] = keyed[i].second; }
}

// ==== PARALLAX WAVE WINDOWS (prunes-ee task B; EnchantedEveningDuel.h) ================================================
// USER 2026-12-31 item 3, on the proposal "use counters only in the opponent's combat, at the opponent's end step, on
// EE's own Wave attack, or in response to removal of Wave; exile only creatures that matter" (verbatim): "That makes
// sense for most creatures. The only case where you might wnat to remove earlier is say if the opponents creature
// provides some benefit to other creatures via ETB or cost reductions. We should probably have all cards classified with
// information on this to help with prune definitions. Otherwise this seems reasonable."
// WHERE THE WINDOWS ALREADY HOLD. On the opponent's turn our Wave acts only through the WP10b response menu
// (DuelResponseMenu above): begin combat (attack-trigger threats), after attackers (the creatures that pump the attack),
// after blockers (our threatened blockers), in response to a spell (removal of our permanents; a pump / Aura on theirs),
// the loop sweep, and the end step (WP9's sweep). The joint Wave + block search (Blocking.cpp) is their combat; the
// after-blockers exile of blockers on our attack (OpponentResponses ActiveBlockExiles) is our Wave attack. So the
// windows the USER named are already the only opponent-turn uses, and the remaining case is OUR OWN MAIN PHASE, where
// TurnSolver offers one activation per admitted target at every plan step (FadeExileAdmittedTargets). This restricts
// that menu:
//   * opposing creature that BENEFITS OTHER CREATURES (duelroles::BenefitsOtherCreatures: lord / evasion grant, cost
//     reduction for others, free deploy, team mana, an others-ETB watcher; IsLordPermanent catches a Phantasmal Image
//     copying a lord): admitted in either main phase -- the USER's early-removal exception;
//   * an opposing MANA creature (Llanowar Elves; team mana is above): admitted in either main phase -- mana denial for
//     their next turn (a USER question: the USER's exception names ETB and cost-reduction benefits only);
//   * main 1, an untapped opposing creature, while a creature of ours can attack this turn: admitted -- clearing a
//     blocker before our attack is part of the Wave's own attack (an exile after blockers leaves the attacker blocked,
//     CR 509.1h, so the pre-attack exile is the one that gets damage through);
//   * a card the duel roles table does not classify: admitted (fail safe);
//   * any other opposing creature: not admitted on our turn. It stays exilable in their combat, at their end step and
//     in response to their spells, where the menu offers it; a temporary exile on our main phase would only bring it
//     back (with its ETB again, duelroles etb_retrigger_helps_controller) when the Wave leaves.
// Our own targets (the Wave's self-blink, an Opalescence-animated O-Ring / Grove) are untouched, so the loop key that
// re-plans a main stays emitted while the loop is live (the Wave targets itself under Opalescence).
bool EnchantedEveningDuel::WaveWindowsOn()
{
    static const bool env = EnvOn("MTG_EE_WAVE_WINDOWS", false);   // DEFAULT OFF (lossy; USER-owned adoption)
    return heurarm::Flag(heurarm::EE_WAVE_WINDOWS, env);
}

bool EnchantedEveningDuel::WaveOwnTurnTargetAdmitted(const GameState& s, int controller, const Permanent& q)
{
    if (q.controller_index == controller) { return true; }   // our own targets: untouched
    const duelroles::CardRole* r = duelroles::Find(q.card.m_name.str());
    if (r == nullptr) { return true; }                       // unclassified: fail safe
    if (duelroles::BenefitsOtherCreatures(*r)) { return true; }
    // MANA DENIAL: a mana creature exiled on our main is missing for their whole next turn; at their end step it would
    // be one turn later (R14__Stompy__EE__01 r5 seq 70: Elvish Mystic exiled while Worldly Tutor had just put a public
    // Terastodon on top). Kept in the admitted class -- the less lossy reading of the USER's "benefit to other
    // creatures ... cost reductions"; a USER question in logs/duel/prunes-ee.md.
    if (r->Has(duelroles::kMana)) { return true; }
    const CardDefinition* d = DefOf(q);
    if (d != nullptr && IsLordPermanent(*d)) { return true; }   // a copy of a lord (Phantasmal Image)
    if (s.phase == Phase::PreCombatMain && !q.tapped)
    {
        for (const Permanent& p : s.battlefield)
        {
            if (p.controller_index != controller || !CreatureNow(p) || p.tapped) { continue; }
            if (!p.entered_this_turn || p.HasKeyword(Keyword::Haste)) { return true; }   // a possible blocker of our attack
        }
    }
    return false;
}

std::vector<int> EnchantedEveningDuel::FadeExileCreatureTargets(const GameState& s, int controller, const Permanent& src,
                                                                const std::vector<int>& legal) const
{
    std::vector<int> out = DuelBase<EnchantedEveningProvider>::FadeExileCreatureTargets(s, controller, src, legal);
    // spd-prunecyc P3 (MTG_EE_FCAST_WAVE_WINDOWS, DEFAULT OFF): the same rule applied only inside a FORECAST game, i.e.
    // to EE as the opponent model another deck forecasts (set 11: ~70 CPU-h forecasting EE). The census
    // (MTG_DUEL_PRUNE_CENSUS) counts what it would remove there even with both levers off.
    const bool in_fcast = bindlog::t_in_forecast > 0;
    const bool fcast_on = in_fcast && FcastWaveWindowsOn();
    const bool census = in_fcast && spdprune::CensusOn();
    if ((!WaveWindowsOn() && !fcast_on && !census) || HumanPlayActive() || DecisionUnpruned()) { return out; }
    if (s.active_player_index != controller
        || (s.phase != Phase::PreCombatMain && s.phase != Phase::PostCombatMain)) { return out; }
    std::vector<int> kept = out;
    kept.erase(std::remove_if(kept.begin(), kept.end(), [&](int ti)
               {
                   if (ti < 0 || ti >= static_cast<int>(s.battlefield.size())) { return false; }
                   return !WaveOwnTurnTargetAdmitted(s, controller, s.battlefield[static_cast<std::size_t>(ti)]);
               }),
               kept.end());
    if (in_fcast && (fcast_on || census))
    {
        spdprune::Counters& st = spdprune::Stats();
        st.eew_calls.fetch_add(1, std::memory_order_relaxed);
        st.eew_targets_in.fetch_add(static_cast<long long>(out.size()), std::memory_order_relaxed);
        st.eew_targets_out.fetch_add(static_cast<long long>(kept.size()), std::memory_order_relaxed);
        duelprune::NoteCount("ee_fcast_wave_windows", 1, kept.size() < out.size() ? 1 : 0, 0);   // int13k-g: one census report
    }
    if (WaveWindowsOn() || fcast_on) { return kept; }
    return out;
}

bool EnchantedEveningDuel::FcastWaveWindowsOn()
{
    static const bool env = EnvOn("MTG_EE_FCAST_WAVE_WINDOWS");   // DEFAULT OFF (spd-prunecyc P3; a lossy prune)
    return heurarm::Flag(heurarm::EE_FCAST_WAVE_WINDOWS, env);
}
