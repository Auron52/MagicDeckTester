#include "EnchantedEveningDuel.h"
#include "../ManaPayment.h"
#include "../../cards/CardDatabase.h"
#include "../../core/ControlInject.h"
#include "../../core/SpellEffects.h"
#include "../../duel/DuelChannel.h"
#include <algorithm>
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
//   (2) It TARGETS only the active side's creatures (a pump, an Aura): the Wave exiles them; the spell has no legal
//       target. One counter each.
//   (3) It targets no permanent but would REMOVE some of ours as it resolves (a sweeper; read from its card data:
//       damage to each creature, X damage to each creature, Call Forth the Tempest's mana-value damage, destroy each
//       enchantment): the Wave exiles the threatened ones (the most valuable first, as many as the counters pay). If
//       the wipe also kills the Wave (a creature under Opalescence) they come back right after it resolves; else they
//       wait for the Wave to leave. A threatened Sterling Grove may be sacrificed for its tutor instead (each tutor
//       name a separate option; with the rest still Waved, or alone).
//  AFTER BLOCKERS (CR 509.6): our blockers that the attacker they block would kill (its power reaches their toughness
//   less damage, or deathtouch) are exiled by the Wave: the attacker REMAINS BLOCKED (CR 509.1h / 506.4) and deals no
//   damage unless it tramples. No blink here: the returned object would be a new one that is not blocking, and the
//   driver's damage step finds blockers by card number. A threatened blocking Grove may be sacrificed for its tutor.
//  AFTER ATTACKERS: a non-attacking creature of the active side whose leaving changes an attacker's power or toughness
//   (a lord) may be exiled by the Wave before blocks (the existing joint Wave + block search then sees the new board).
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
        if (FindNum(s, t) < 0) { continue; }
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
std::vector<int> SaveSeq(const GameState& own, const OwnWave& w, std::vector<int> targets, bool blink, bool all_or_none)
{
    const std::vector<int> orig = targets;
    std::vector<int> en;
    if (!WaveSelfTargetEnablers(own, 0, w.idx, en)) { return {}; }   // the Wave is no creature, or shroud is permanent
    targets.erase(std::remove_if(targets.begin(), targets.end(), [&](int n)
                  { return n == w.num || std::find(en.begin(), en.end(), n) != en.end(); }), targets.end());
    const int room = w.counters - static_cast<int>(en.size()) - (blink ? 1 : 0);
    if (room < 0) { return {}; }
    if (static_cast<int>(targets.size()) > room)
    {
        if (all_or_none) { return {}; }
        targets.resize(static_cast<std::size_t>(room));
    }
    std::vector<int> seq = en;
    seq.insert(seq.end(), targets.begin(), targets.end());
    // At least one permanent we set out to save is in it (exiling only enablers saves nothing).
    if (std::none_of(seq.begin(), seq.end(), [&](int n) { return std::find(orig.begin(), orig.end(), n) != orig.end(); }))
    { return {}; }
    TapSpeculationScope spec;   // a legality probe: no play events
    GameState g = own;
    if (!OwnWaveSeq(g, w.num, seq, blink, /*check=*/true)) { return {}; }
    return seq;
}

std::vector<int> ToProj(const std::vector<int>& own_nums)
{
    std::vector<int> out;
    for (int n : own_nums) { out.push_back(kProj + n); }
    return out;
}

duelresp::Option OwnSaveOption(const OwnWave& w, const std::vector<int>& seq, bool blink, const std::string& label,
                               duelresp::Option::Counter counter)
{
    duelresp::Option o;
    o.label = label;
    o.counter = counter;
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
    bool ench = false;
    if (d.params.damage_all_creatures > 0) { dmg = d.params.damage_all_creatures; }
    else if (d.params.x_damage_each_creature_and_player) { dmg = e.chosen_x.value_or(0); }
    else if (d.params.damage_opp_creatures_mv_cast) { dmg = act.mv_cast_this_turn - d.card.m_mana_cost.ManaValue(); }
    else if (d.params.destroy_all_enchantments) { ench = true; }
    if (dmg <= 0 && !ench) { return out; }
    for (const Permanent& p : act.battlefield)
    {
        if (p.controller_index == act.active_player_index || p.HasKeyword(Keyword::Indestructible)) { continue; }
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

std::string SpellName(const duelresp::MenuCtx& c)
{
    return c.site != nullptr && c.site->spell != nullptr ? c.site->spell->source.m_name.str() : std::string("the spell");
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
    // The entering creature (EtbTrigger): exiled after its trigger resolved, unless it has hexproof.
    int entrant = 0;
    if (c.window == Window::EtbTrigger && e != nullptr && !e->source.HasKeyword(Keyword::Hexproof))
    { entrant = e->source.m_number; }
    if (t.empty() && entrant == 0) { return; }
    Option o;
    o.wins_ties = true;
    // The spell's permanent targets against what the loop removes (their creatures; our Wave and enablers blinked).
    if (e != nullptr)
    {
        std::vector<int> removed = t;
        removed.push_back(kProj + ln.w.num);
        for (int n : ln.en) { removed.push_back(kProj + n); }
        int perm_n = 0, hit = 0;
        bool other = false;
        for (const Target& tg : e->targets)
        {
            if (tg.type != Target::Type::Permanent) { other = true; continue; }
            if (tg.permanent_index < 0 || tg.permanent_index >= static_cast<int>(act.battlefield.size())) { return; }
            ++perm_n;
            const int n = act.battlefield[static_cast<std::size_t>(tg.permanent_index)].card.m_number;
            if (std::find(removed.begin(), removed.end(), n) != removed.end()) { ++hit; }
        }
        if (hit > 0 && (hit < perm_n || other)) { return; }   // partly illegal: the next window sweeps
        if (hit > 0)
        {
            if (c.window != Window::AfterCast) { return; }
            o.counter = Option::Counter::Graveyard;   // every target gone: it does not resolve (CR 608.2b)
        }
        else if (perm_n > 0) { o.remap_spell_targets = true; }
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
    if (wave) { m |= duelhook::WindowBit(Window::AfterAttackers); }
    return m | opresp::CounterMenuWindows(own);   // WP10d: a counterspell, if the list ever holds one (A4: a duel deck)
}

void EnchantedEveningDuel::DuelResponseMenu(const duelresp::MenuCtx& c, std::vector<duelresp::Option>& out) const
{
    if (c.active == nullptr || c.owner == nullptr || c.site == nullptr) { return; }
    LoopSweepOption(c, out);       // WP10e: first in the menu
    opresp::CounterMenu(c, out);   // WP10d: card-driven counters (none in the current list)
    const GameState& act = *c.active;
    const GameState& own = *c.owner;
    using duelresp::Option;
    using duelhook::Window;
    if (c.window == Window::BeginCombat || c.window == Window::EtbTrigger) { return; }   // WP10b offers nothing there
    const std::vector<OwnWave> waves = LiveOwnWaves(own, act);
    // Our Groves (own numbers) still on the active side's battlefield.
    std::vector<int> groves;
    for (const Permanent& p : own.battlefield)
    {
        if (p.controller_index == 0 && IsGroveDef(DefOf(p)) && ProjLive(act, p.card.m_number))
        { groves.push_back(p.card.m_number); }
    }
    if (waves.empty() && groves.empty()) { return; }

    // Wave saves of `targets` (own numbers, ordered), each Wave in turn until one can (a restriction: two Waves at once
    // are rare). `blink_too`: also the blink form. Grove options for a threatened Grove: alone, and with the Wave
    // saving the rest.
    auto own_saves = [&](std::vector<int> targets, bool all_or_none, bool blink_too, const std::string& why,
                         Option::Counter counter)
    {
        OrderByValue(*this, own, targets);
        for (const OwnWave& w : waves)
        {
            bool any = false;
            for (int b = 0; b < (blink_too ? 2 : 1); ++b)
            {
                const std::vector<int> seq = SaveSeq(own, w, targets, b == 1, all_or_none);
                if (seq.empty()) { continue; }
                out.push_back(OwnSaveOption(w, seq, b == 1, std::string("Parallax Wave exiles ") + NamesOf(own, seq)
                                            + (b == 1 ? " then itself (blink)" : "") + " " + why, counter));
                any = true;
            }
            if (any) { break; }
        }
        for (int g : groves)
        {
            if (std::find(targets.begin(), targets.end(), g) == targets.end()) { continue; }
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
                    rseq = SaveSeq(after, w2, rest, false, all_or_none);
                    if (!rseq.empty()) { rw = &w; break; }
                }
            }
            // A targeted spell must lose EVERY target (all_or_none): the Grove alone only when it is the only one.
            const bool alone_ok = !all_or_none || rest.empty();
            for (const std::string& t : gn.names)
            {
                if (alone_ok)
                {
                    out.push_back(GroveOption(gn, t, nullptr, {}, "Sterling Grove sacrificed (tutor " + t + ") " + why,
                                              counter));
                }
                if (rw != nullptr)
                {
                    out.push_back(GroveOption(gn, t, rw, rseq, "Sterling Grove sacrificed (tutor " + t
                                              + "), Parallax Wave exiles " + NamesOf(own, rseq) + " " + why, counter));
                }
            }
            break;   // one Grove (identical Groves: an identity fold)
        }
    };

    switch (c.window)
    {
        case Window::AfterCast:
        {
            const StackEntry* e = c.site->spell;
            if (e == nullptr) { return; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(e->source);
            std::vector<int> perm_t;   // active-state numbers of its permanent targets
            bool other_t = false;
            for (const Target& t : e->targets)
            {
                if (t.type != Target::Type::Permanent) { other_t = true; continue; }
                if (t.permanent_index < 0 || t.permanent_index >= static_cast<int>(act.battlefield.size()))
                { other_t = true; continue; }
                const int n = act.battlefield[static_cast<std::size_t>(t.permanent_index)].card.m_number;
                if (std::find(perm_t.begin(), perm_t.end(), n) == perm_t.end()) { perm_t.push_back(n); }
            }
            const std::string why = std::string("in response to ") + SpellName(c);
            if (!perm_t.empty())
            {
                // Only a spell all of whose targets the response makes illegal: a partly-legal spell would resolve
                // against battlefield indices our exile moved (the engine's targets are indices).
                if (other_t) { return; }
                const bool all_ours = std::all_of(perm_t.begin(), perm_t.end(), [&](int n)
                    { return n >= kProj && ProjLive(act, n - kProj); });
                if (all_ours)
                {
                    const std::vector<int> ours = OwnNonWave(own, perm_t);
                    if (ours.size() != perm_t.size()) { return; }   // a Wave is a target: not answered here
                    own_saves(ours, /*all_or_none=*/true, /*blink_too=*/true, why, Option::Counter::Graveyard);
                    return;
                }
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
            const std::vector<int> threat = OwnNonWave(own, MassThreat(act, *e, *d));
            if (threat.empty()) { return; }
            own_saves(threat, /*all_or_none=*/false, /*blink_too=*/false, why, Option::Counter::None);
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
                    if (q.controller_index == act.active_player_index || q.HasKeyword(Keyword::Indestructible)) { continue; }
                    if (a.HasKeyword(Keyword::Deathtouch) || pw >= LethalToughness(q, act) - q.damage)
                    { if (std::find(threat.begin(), threat.end(), b) == threat.end()) { threat.push_back(b); } }
                }
            }
            const std::vector<int> ours = OwnNonWave(own, threat);
            if (ours.empty()) { return; }
            own_saves(ours, /*all_or_none=*/false, /*blink_too=*/false, "after blockers (the attacker stays blocked)",
                      Option::Counter::None);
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
