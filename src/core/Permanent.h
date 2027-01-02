#pragma once
#include "Card.h"
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

struct Counter
{
    enum class Type { PlusOnePlusOne, MinusOneMinusOne, Loyalty, Poison, Depletion, Coin };
    Type type;
    int count = 1;
    bool operator==(const Counter&) const = default;   // (BoardsEqual)
};

// ---------------------------------------------------------------------------------------------
// CounterList -- a fixed-capacity INLINE replacement for the std::vector<Counter> that used to be
// Permanent::counters.
//
// WHY IT EXISTS. That vector was the ONE non-trivially-copyable member of Permanent, and that
// single fact set the cost of the whole engine's hot path. `std::vector<Permanent>` cannot memmove
// a non-trivially-copyable element type, so every erase became a member-wise move-assignment loop
// over 296-byte objects and every reallocation became an element-by-element relocate. Measured on
// the ten worst candidate-B keep cells (perf, 321,972 samples, 2026-09-25):
//
//     25.94% self   std::vector<Permanent>::_M_erase
//     17.61% incl   std::__copy_move_a2<true, Permanent*, Permanent*>   (the erase shift)
//      5.89% incl   Permanent::operator=(Permanent&&)
//      4.61% incl   std::__relocate_a<Permanent*>                       (the realloc path)
//
// Card was already made trivially copyable for exactly this reason (see the InternedName note in
// Card.h: "vector<Card> copy/erase are memcpy/memmove"); Permanent never got the same treatment.
//
// CANONICAL STORAGE: AT MOST ONE ENTRY PER Counter::Type (2026-10-09). A Counter is only
// (type, count), so two +1/+1 entries are game-identical to one entry holding their sum -- counters
// of one kind are interchangeable (CR 122.1); nothing in the rules remembers which effect put which
// counter. Every put goes through Add(), which merges into that type's existing entry and appends
// only for a type not yet present. There is deliberately no push_back: an appending put is the
// defect this replaced.
//
// WHY: .size() and the ordered (type, count) list are read by BuildSimKey, the dominance signature,
// the mana-DFS memo key and several dedup keys. AddPlusCounters always merged, but seven other sites
// appended a raw second +1/+1 entry, so a 5/5 built from three +1 entries keyed differently from the
// same 5/5 built from one +3 entry -- missed transposition and dedup hits, i.e. wasted search. And
// a loop that re-fires a raw site (Melira Pod: sac a persist creature to Carrion Feeder, it returns,
// Celes puts a +1/+1 counter on each creature) appended one entry per iteration until the inline
// array overflowed, where the old overflow path merged them -- so .size() also MOVED mid-game.
// One pooled regression-tier batch logged x5,787,486 of those (2026-10-05).
//
// THE CAPACITY: with canonical storage a permanent holds at most one entry per Type, so kCap only
// has to cover the enum (static_assert below). The overflow path is therefore unreachable; it stays
// instrumented anyway -- it folds into the last entry (never drops a counter on the floor) and bumps
// g_counter_overflows, which the exit-time reporter prints and test/regression.sh FAILS on.
inline std::atomic<std::uint64_t> g_counter_overflows{0};

struct CounterList
{
    // Counter::Type has five values and storage is canonical, so five entries is the most a
    // permanent can hold; the sixth slot is spare (and keeps sizeof(Permanent) where it was).
    static constexpr int kCap = 6;
    // Keep in step with the LAST Counter::Type enumerator.
    static_assert(static_cast<int>(Counter::Type::Coin) < kCap,
                  "CounterList::kCap must cover every Counter::Type (storage is one entry per type)");

    using value_type     = Counter;
    using iterator       = Counter*;
    using const_iterator = const Counter*;

    Counter      m_e[kCap] = {};
    std::int32_t m_n       = 0;

    iterator       begin()        { return m_e; }
    iterator       end()          { return m_e + m_n; }
    const_iterator begin()  const { return m_e; }
    const_iterator end()    const { return m_e + m_n; }
    std::size_t    size()   const { return static_cast<std::size_t>(m_n); }
    bool           empty()  const { return m_n == 0; }
    void           clear()        { m_n = 0; }

    Counter&       operator[](std::size_t i)       { return m_e[i]; }
    const Counter& operator[](std::size_t i) const { return m_e[i]; }

    // Put `n` counters of type `t`: MERGE into the type's existing entry, else append one. `n` is
    // not clamped -- a planeswalker printed with 0 starting loyalty still gets its mirror entry,
    // exactly as the old append did.
    void Add(Counter::Type t, int n)
    {
        for (std::int32_t i = 0; i < m_n; ++i)
        { if (m_e[i].type == t) { m_e[i].count += n; return; } }
        if (m_n < kCap) { m_e[m_n++] = Counter{t, n}; return; }
        g_counter_overflows.fetch_add(1, std::memory_order_relaxed);   // unreachable: see kCap
        m_e[kCap - 1].count += n;   // last resort: never drop a counter on the floor
    }
    void Add(const Counter& c) { Add(c.type, c.count); }

    // The counters as a KEY FRAGMENT: "<type>:<count>," per entry, in Counter::Type order -- exact
    // and independent of the order the types were first put. Any dedup / equivalence key that must
    // tell two bodies' counters apart reads THIS, never size(): size() is the number of counter
    // TYPES present, so it keys a creature with one +1/+1 counter the same as one with five. (While
    // raw sites appended one +1/+1 entry per put, size() happened to equal the total on most boards,
    // and four target-fold keys leaned on that; canonical storage would have made them lossy.)
    std::string KeyFragment() const
    {
        std::string k;
        for (int t = 0; t <= static_cast<int>(Counter::Type::Depletion); ++t)
        {
            for (std::int32_t i = 0; i < m_n; ++i)
            {
                if (static_cast<int>(m_e[i].type) != t) { continue; }
                k += std::to_string(t);
                k += ':';
                k += std::to_string(m_e[i].count);
                k += ',';
            }
        }
        return k;
    }

    // The remove_if/erase idiom at the decrement site passes a suffix [first, end()).
    iterator erase(iterator first, iterator last)
    {
        const std::ptrdiff_t gap = last - first;
        for (iterator s = last, d = first; s != end(); ++s, ++d) { *d = *s; }
        m_n -= static_cast<std::int32_t>(gap);
        return first;
    }
    iterator erase(iterator pos) { return erase(pos, pos + 1); }
    // Complete equality over the LIVE entries [0, m_n) (an entry past m_n is stale after erase; no reader sees it).
    // The mana oracle shares identical boards (BoardsEqual in ai/ManaOracle.cpp).
    bool operator==(const CounterList& o) const { return m_n == o.m_n && std::equal(begin(), end(), o.begin()); }
};

// An overflow must never pass QUIETLY. With canonical storage it cannot happen unless a Counter::Type
// is added past kCap (the static_assert above should catch that first), and its fallback folds into
// an entry of the WRONG type. One inline variable (C++17: exactly one instance program-wide), so
// every binary that links core -- mtg, mtg-test, mtg-analyze -- shouts on the way out if it ever
// happened, and test/regression.sh fails the tier on the line.
namespace counterlist
{
    struct OverflowReporter
    {
        ~OverflowReporter()
        {
            const std::uint64_t n = g_counter_overflows.load(std::memory_order_relaxed);
            if (n != 0)
            {
                std::fprintf(stderr,
                             "[counterlist] OVERFLOW x%llu -- CounterList::kCap (%d) is smaller than "
                             "the number of Counter::Type values; RAISE kCap in Permanent.h.\n",
                             static_cast<unsigned long long>(n), CounterList::kCap);
            }
        }
    };
    inline OverflowReporter g_overflow_reporter;
}

// The sub-mode of an ActivatePermAbility action. Lives in the CORE layer (not beside Action in the
// ai layer) because the shared resolver below is what both worlds call, and core must not depend
// on ai. TurnSolver's Action::AbilityMode is an alias of this.
enum class PermAbilityMode
{
    None = 0,
    TapDamage,       // {cost}, {T}: deals N damage to each opponent   (Shivan Gorge)
    TapInvestigate,  // {cost}, {T}: Investigate                        (Conservatory / Kitchen)
    TapDraw,         // {cost}, {T}: Draw a card                        (Mariposa Military Base)
    SacDraw,         // {cost}, Sacrifice this: Draw a card             (Clue Token -- no {T})
    // {cost}: Target opponent loses N life and you gain N life  (Essence Depleter)
    // NO {T} and NO sacrifice, so unlike every mode above it is REPEATABLE without limit within a
    // turn -- the activation count is bounded only by available mana. That is what makes it this
    // deck's real kill: unbounded mana converts straight into life loss with no untap required.
    Drain,
    // {cost}: Target opponent exiles the top card of their library  (Dimensional Infiltrator)
    // Same structure as Drain -- no {T}, no sacrifice, so repeatable within a turn and bounded only
    // by mana. The kill it converts unbounded mana into is a DECK-OUT rather than damage, which is
    // why it needs its own win-recognition path (opponentdeck::TakeFromTop sets opponent_decked).
    ExileTop,
    // {cost}: Put an ice counter on target permanent  (Rimefeather Owl, cost "{2}" -- {1}{S} with
    // the snow pip written generic). No {T}, no sacrifice -> repeatable, the Drain/ExileTop shape.
    // Only useful against a NON-snow permanent (every permanent the Snow deck plays is already
    // snow; the live targets are opponent spawns and a Marit Lage token), so the enumeration caps
    // the K axis by the non-snow permanent count.
    IceCounter,
    // {cost}: Another target creature gains lifelink until end of turn  (Heliod, Sun-Crowned,
    // "{1}{W}"). No {T}, no sacrifice -> repeatable within a turn, bounded only by mana. Sets the
    // target's temp_lifelink (until-EOT). In a lifegain-watcher deck each lifelink damage event is
    // a life-gain EVENT (a counter on every Pridemate/Voice, an Archangel team pump), which is the
    // whole reason to pay for it; the life itself is goldfish-inert.
    GrantLifelink,
    // Remove three spore counters from this creature: create a 1/1 green Saproling  (the Thallid
    // family -- Thallid, Thallid Shell-Dweller, Sporesower Thallid, Psychotrope Thallid, Utopia
    // Mycon; CardParams::spore_saproling_cost). NO {T} and NO sacrifice, so like Drain/ExileTop it
    // is REPEATABLE within a turn and legal on a summoning-sick body (CR 302.6 restricts only {T}
    // abilities). It is the first mode whose cost is COUNTERS rather than mana, which is why the
    // activation count K is bounded by spore_counters / cost and why it must NOT be routed through
    // SpendRepeatActivations -- that helper bails on a zero mana-value cost precisely to stop a
    // free repeatable sink from non-terminating.
    SporeSaproling,
    // {cost}: Create N tokens  (Slimefoot, the Stowaway, "{4}: Create a 1/1 green Saproling
    // creature token"; CardParams::pay_token_cost). NO {T} and NO sacrifice, so it is the
    // Drain/ExileTop/GrantLifelink shape: REPEATABLE within a turn, legal on a summoning-sick body
    // (CR 302.6 restricts only {T} abilities), and the activation count K is bounded solely by
    // available mana -- a pure mana sink.
    //
    // STRUCTURALLY UNLIKE CardParams::tap_token_cost (Sliver Hive), and the difference is the whole
    // reason this is a separate mode: that one has {T} in its cost, which would wrongly make this
    // once-per-untap AND illegal the turn Slimefoot lands. Unlike SporeSaproling the cost IS mana,
    // so it routes through SpendRepeatActivations safely (that helper bails at a zero mana value
    // precisely to stop a free repeatable sink from non-terminating; {4} has mana value 4).
    PayToken,
    // Remove a fade counter from this enchantment: create a Saproling whose P/T equal the number
    // of fade counters left on it  (Saproling Burst; CardParams::fade_saproling_cost). The
    // SporeSaproling shape -- the cost is COUNTERS, not mana, so it must NOT route through
    // SpendRepeatActivations (that helper bails at a zero mana value to stop a free repeatable
    // sink from non-terminating); it takes the counter-bounded twin SpendFadeActivations instead.
    //
    // K IS A GENUINE OPTIMUM HERE, not a "take the maximum" axis. K activations leave C-K counters,
    // so the turn yields K bodies of (C-K)/(C-K) -- total power K*(C-K), maximised near C/2 --
    // and popping everything mints a pile of 0/0s that die to the toughness SBA on the spot.
    FadeSaproling,
    // {cost}: This deals N damage to each creature and each player  (Pyrohemia, "{R}: ... 1 damage";
    // CardParams::ping_all_cost / ping_all_amount). NO {T} and NO sacrifice -> the Drain/PayToken
    // shape: REPEATABLE within a turn and bounded only by mana, and the cost is mana, so it routes
    // through SpendRepeatActivations. EACH activation is its own damage EVENT (one Tamanoa trigger,
    // one Dina drain per activation) via PerformDamageEachCreatureAndPlayer. K decides which of our
    // own creatures die, so it is a genuinely searched axis (ManaSinkActivationCounts' full range).
    // Appended LAST so every existing mode's numeric value (plan signatures, ActKey slots) is kept.
    PingAll,
    // {cost}, {T}, Exile this: Search your library for any number of creature cards, put them onto
    // the battlefield, then shuffle. Activate only if you have N or more life  (Bilbo, Birthday
    // Celebrant, "{2}{W}{B}{G}", N = 111; CardParams::life_gated_put_creatures_cost /
    // activate_min_life). A {T} mode (summoning sickness applies), once per game (the source is
    // exiled as part of the cost). WHICH creatures is a DecisionProvider choice at resolution
    // (PutCreaturesFromLibraryPicks) and a multi-pick decision in human play. Appended last.
    LifeGatedPutCreatures,
    // {cost}, {T}, Sacrifice this land: You gain 2 life for each creature you control  (Blighted
    // Steppe, "{3}{W}"; CardParams::sac_lifegain_per_creature_cost / sac_lifegain_per_creature).
    // A {T} mode, so once per untap -- and because the {T} half is paid BEFORE the mana half
    // (SetPermTapped, CR 602.2a) the land can never tap for mana toward its own activation. The
    // SACRIFICE is part of the COST (CR 601.2h/602.1), so the land is in the GRAVEYARD before the
    // ability resolves; it is a LAND, so FireSacrificeWatchers fires but the creature-dies watchers
    // must NOT (see the resolver's note on why SacrificePermanentAt is the wrong route).
    // "Each creature you control" is OUR SIDE ONLY, and the gain is ONE life-gain EVENT of 2xN --
    // never N events of 2 (CR 119.10), which is what makes it worth N counters on an Ageless Entity
    // instead of 2. Appended LAST so every existing mode keeps its numeric value (plan signatures,
    // ActKey slots).
    SacLifePerCreature,
    // {T}: You gain 1 life for each Elf on the battlefield  (Wellwisher;
    // CardParams::tap_lifegain_cost / tap_lifegain_per_subtype / tap_lifegain_count_all). The first
    // mode whose cost is {T} and NOTHING ELSE -- tap_lifegain_cost is an all-zero ManaCost, which
    // the payment path already handles (the FadeSaproling / Kaldring {0} precedent). A {T} mode, so
    // summoning sickness applies (CR 302.6) and it is once per untap. X is counted AT RESOLUTION,
    // so every Elf the plan cast earlier this turn counts; "on the battlefield" is BOTH players'
    // (tap_lifegain_count_all), exactly Priest of Titania's mana_per_creature_count_all. ONE
    // GainLife of the full amount, same CR 119.10 reason as the mode above. Appended LAST.
    TapLifegain,
    // {cost}: Look at the top N cards of your library; you may reveal a <type> card with mana value
    // M or less and put it into your hand; the rest to the bottom in a random order  (Recruitment
    // Officer, "{3}{W}", N = 4, creature, M = 3; CardParams::activated_dig_*). NO {T} and NO
    // sacrifice -> REPEATABLE within a turn and legal on a summoning-sick body (CR 302.6), so it is in
    // PermAbilityTaps' exclusion list. Unlike the other repeatable sinks it is NEVER given a K-count
    // block: each activation's PICK is its own decision and must be searched (the etbdig pin), so a
    // second activation is reached through the put-in-hand breakpoint re-solve, one at a time.
    // Resolution shares PerformEtbDig's body (PerformLookTakeDig). Appended LAST.
    ActivatedDig,
    // [{cost}, ]{T}, Sacrifice this: Search your library for <land search>, put it/them onto the
    // battlefield [tapped], then shuffle  (Evolving Wilds, Terramorphic Expanse -- cost "" -- and
    // Myriad Landscape, "{2}"; CardParams::land_search_activation_* + the land_search_* search spec).
    // A {T} mode (summoning sickness applies to a land too only through CanTapNow -- lands are never
    // sick), once per source: the source is SACRIFICED as part of the cost, so it never gets a K
    // block. The {T} is paid BEFORE the mana half (SetPermTapped, CR 602.2a), so Myriad can never tap
    // itself for its own {2}. Resolution: ApplyLandSearchActivation (src/core/LandSearch.h) ->
    // PerformLandSearch with the in-plan land-search pin. Appended LAST.
    SacLandSearch,
    // Remove N quest counters from this and sacrifice it: Search your library for <land search>...
    // (Khalni Heart Expedition, N = 3; CardParams::land_search_activation_remove_quest). NO {T}: the
    // cost is COUNTERS plus the sacrifice, so it is legal the turn the Expedition enters and while
    // tapped -- listed in PermAbilityTaps' exclusion list. Once per source (sacrificed). Its emission
    // is a counter-gated block beside the spore outlet's (not the ModeSpec mana tables), with an
    // out-of-band ActKey slot so a mid-plan landfall that brings it to N opens breakpoint site 9.
    // Appended LAST.
    QuestSacLandSearch,
    // Reconfigure's UNATTACH half (Lizard Blades, CardParams::reconfigure_cost; CR 702.151a):
    // "[Cost]: Unattach this permanent. Activate only if this permanent is attached to a creature and
    // only as a sorcery." NO {T} (in PermAbilityTaps' exclusion list), live only while attached
    // (PermAbilitySourceLive), and ONCE per plan -- emitted as an out-of-band single action beside the
    // QuestSacLandSearch block, never through the ModeSpec tables (whose {T}-less rows get a K-count
    // block). Its attach half is the Equip action. Appended LAST.
    ReconfigureUnattach,
    // {5}, {T}: Create a Blood token. This ability costs {1} less to activate for each Vampire you
    // control  (Voldaren Estate; CardParams::tap_blood_cost / tap_blood_cost_less_per_subtype). A {T}
    // mode on a LAND (the Conservatory shape): the {T} is paid BEFORE the mana half, so the Estate can
    // never pay its own cost. The reduction is counted AT ACTIVATION (TapBloodCostNow, recomputed by
    // both trailing passes), so the plan's own earlier Vampire casts make it cheaper. Appended LAST.
    TapBlood,
    // {1}, {T}, Discard a card, Sacrifice this token: Draw a card  (the "Blood Token" named token def;
    // CardParams::blood_draw_cost). A {T} mode (absent from PermAbilityTaps' exclusion list); an
    // artifact is never summoning sick, so a Blood made this turn cracks now. WHICH card is discarded
    // is a SEARCHED pin (Action::discard_name, one variant per distinct hand name). Appended LAST.
    BloodDraw,
    // Tap five untapped Vampires you control: Gain control of target creature. It becomes a Vampire in
    // addition to its other types  (Captivating Vampire; CardParams::steal_tap_count / _subtype /
    // steal_adds_subtype; Vampires B). NO {T} on the source -- the cost taps OTHER permanents (the
    // source may be one of them, summoning-sick or not: CR 302.6 restricts only {T}/{Q} abilities), so
    // it is in PermAbilityTaps' exclusion list. WHICH creature and WHICH five bodies are SEARCHED
    // (Action::enchant_target + the interned tap spec, StealPin); the cost is paid by the shared
    // PayTapSubtypeCost inside ApplyPermAbility in both worlds. Emitted out of band (never a K block).
    // Appended LAST.
    TapSubtypeSteal,
    // {B}: Transform this creature. Activate only if you control five or more Vampires  (Bloodline
    // Keeper; CardParams::transform_*; Vampires B). NO {T} -- legal while summoning-sick or tapped --
    // so in PermAbilityTaps' exclusion list. One-shot (the back face carries no transform). The face
    // swap keeps the permanent (CR 701.28 / 712.8: same object, no ETB). Appended LAST.
    TransformSelf,
    // [{X}]{cost}, {T}: Target creature gets +N/+M [for each X] [and gains trample] until end of turn
    // (Kessig Wolf Run, "{X}{R}{G}, {T}: ... +X/+0 and gains trample"; CardParams::tap_target_pump_*).
    // A {T} mode on a LAND (the Shivan Gorge shape): the {T} is paid BEFORE the mana half, so the land
    // never pays toward its own cost. TARGET (Action::sac_victim_id) and X (Action::chosen_x -- an {X}
    // value here, NOT an activation count: a {T} mode is once per untap) are SEARCHED, emitted out of
    // band (never the ModeSpec K block); the shared resolver reads both off TapTargetPumpPinScope.
    // Appended LAST.
    TapTargetPump,
    // {4}: Put a +1/+1 counter on this creature  (Walking Ballista; CardParams::self_counter_cost). NO {T}
    // and NO sacrifice -> the Drain/PayToken shape: REPEATABLE within a turn, legal on a summoning-sick
    // body (CR 302.6), K bounded by mana (ManaSinkActivationCounts). The counter is a "put" through
    // PutPlusCounters; it is NOT a life-gain event. Appended LAST.
    PayCounterSelf,
    // Remove a +1/+1 counter from this creature: It deals N damage to any target  (Walking Ballista;
    // CardParams::remove_counter_ping_damage). The cost is a COUNTER (the SporeSaproling shape, never
    // SpendRepeatActivations); no {T}. Target rides CounterPingTargetPinScope (0 = opponent face).
    // Resolution: ResolveCounterPing (inline death before the damage, LKI lifelink -> ONE GainLife).
    // Appended LAST.
    CounterPing,
    // THE HELIOD + BALLISTA LOOP (Walking Ballista with lifelink + a lifegain_target_own_counter permanent
    // + >= 2 counters): ping, gain 1, Heliod's counter back on the Ballista, repeat until the opponent is
    // dead. ONE action on the Ballista source whose cost is the grant ({1}{W}) and/or the {4} top-up the
    // loop still needs (PingLoopExtraCost); emitted only while PingLoopLiveNow -- a proven kill, executed
    // ping by ping (RunPingLoop). Appended LAST.
    PingLoop,
    // {B}, Sacrifice six creatures named <this card>: Search your library for a Demon creature card, put
    // it onto the battlefield, then shuffle  (Shadowborn Apostle; CardParams::sac_named_count /
    // sac_named_activation_cost + the card's tutor_* search spec; Shadowborn INT-2). NO {T} -- sick and
    // tapped copies are legal victims, the source may be one of them, repeatable while six copies remain
    // -- so in PermAbilityTaps' exclusion list. WHICH six (a readiness-count pin, Action::sac_victim_id)
    // and WHICH Demon (Action::tutor_target) are SEARCHED; both ride SacNamedPinScope into the shared
    // resolver in ApplyPermAbility. Emitted out of band (never a K block). Appended LAST.
    SacNamedTutorPut,
    // Nylea: mana-only, repeatable target creature +2/+2 until end of turn.
    TargetPump,
    // Voyaging Satyr in human play: tap source to untap a chosen land.
    UntapLand,
    FigureTwo,
    FigureFour,
    FigureEight,
    // Cephalid Coliseum: threshold, {U}, {T}, sacrifice; target player draws three,
    // then discards three. Target choice is carried by Action::draw_target.
    ThresholdLoot,
    // Steelbane Hydra: "{2}{G}, Remove a +1/+1 counter from this creature: Destroy target artifact or
    // enchantment." No {T}; the counter is part of the cost. Target carried on Action::sac_victim_id
    // (installed as the TapTargetPumpPin at both apply sites).
    CounterDestroyArtEnch,
    // MORPH / MEGAMORPH -- TURN THIS FACE-DOWN PERMANENT FACE UP (CR 702.37e). NOT an activated ability:
    // a SPECIAL ACTION (CR 116.2b) -- no stack, no response -- modelled on this enum because the plan,
    // payment and liveness machinery for "pay a cost, change one of our permanents" is the activation
    // route. Nothing in any pool reads activated abilities (Pithing Needle, "abilities cost more"), so
    // the reuse is inert (disclosed, R7). The cost is the REAL card's morph_cost / megamorph_cost
    // (Action::cost), NO {T} -- legal while tapped or summoning-sick -- so in PermAbilityTaps' exclusion
    // list. The face swap keeps the PERMANENT (CR 708.8: pumps, counters, damage, sickness persist; no
    // ETB). Megamorph adds a +1/+1 counter (CR 702.37b); "when turned face up" triggers fire after.
    // TWO MODES = the flip's POSITION in a main-phase plan (the searched / dominance-folded axis):
    //   TurnFaceUp     -- LEAD: before every cast of the plan (TurnSolver::ApplyFaceUpLeadActs, both worlds);
    //   TurnFaceUpLate -- TRAIL: in the trailing activation pass, after the casts (a "when turned face up"
    //                     card only -- Den Protector regrows a pump the plan cast first).
    // Being two modes, every activation signature that keys ability_mode tells them apart. Appended LAST.
    TurnFaceUp,
    TurnFaceUpLate,
    SelfBounce,       // Oboro, Palace in the Clouds: {1}: return itself to owner's hand
    TapTutorPut,  // Seahunter: {3}, {T}: put a Merfolk permanent from library
    // {1}, {T}, Tap an untapped Gate you control: Create a Treasure token  (Heap Gate; CardParams::
    // tap_treasure_cost / tap_treasure_tap_other_subtype; Maze's End I4). A {T} mode on a LAND: the source's
    // {T} is paid first, then the OTHER permanent's tap (PayActivationOtherTap, both worlds), then the mana.
    // Appended LAST.
    TapTreasure,
    // {T}: This creature deals N damage to itself  (Stuffy Doll, N = 1; CardParams::self_ping_damage /
    // the derived empty self_ping_cost). A {T} mode with NO mana half (Wellwisher's shape): summoning
    // sickness applies (CR 302.6), once per untap. Resolution is ONE damage event through the shared
    // creature-damage pipeline (dmgrx::DealDamageBatch), so the Doll's "whenever this creature is dealt
    // damage" reflection triggers off it. Appended LAST (plan signatures, ActKey slots).
    SelfPing,
    // {T}: This creature deals N damage to target player or planeswalker / any target  (Goblin Fireslinger,
    // Cinder Pyromancer, Vulshok Sorcerer; CardParams::tap_ping_damage). HUMAN PLAY ONLY: the MANUAL
    // activation (USER 2026-11-21: "leave the auto-tap, but add the option to manually tap"). The search
    // never emits it -- every ping there is a sound fold (SpellEffects.h TAP PINGERS: the end-step sweep,
    // Pyromancer's response ping, the lethal finish, the Browbeat pre-ping), so a manual one is dominated
    // and would only add branching. It reaches a menu only through TurnSolver's AppendHumanManualPingPlans
    // (one standalone plan per ready pinger, appended after every other plan). Resolution is the shared
    // ResolveTapPing(..., ask_human=true), so it asks the same board-click `target` as every other ping.
    // A {T} mode (summoning sickness applies). Appended LAST.
    TapPing,
    // {R}{G}, {T}: Choose target Beast creature you control and target creature an opponent controls. Those
    // creatures fight each other  (Contested Cliffs; CardParams::tap_fight_cost / _requires_subtype; Beasts B).
    // A {T} mode on a LAND (the TapTargetPump shape: {T} paid first, once per untap). BOTH targets are
    // SEARCHED (Action::sac_victim_id = ours, Action::enchant_target = theirs), emitted out of band (never a
    // K block); the shared resolver reads both off TapFightPinScope. Appended LAST.
    TapFight,
    // {1}, Sacrifice this enchantment: Search your library for an enchantment card, reveal it, then shuffle
    // and put that card on top  (Sterling Grove; CardParams::sac_tutor_top_cost / sac_tutor_top_types). NO {T}
    // (legal the turn it enters; in PermAbilityTaps' exclusion list), once per source (sacrificed). WHICH card
    // is SEARCHED: one Action per tutor candidate (Action::tutor_target, the SacNamedPin target in both
    // trailing passes); the resolver is ResolveSacTutorTop, which the upkeep window shares. Appended LAST.
    SacTutorTop,
    // Remove a fade counter from this enchantment: Exile target creature  (Parallax Wave; CardParams::
    // fade_exile_target_creature). NO {T}, no mana (legal the turn it lands; repeatable; in PermAbilityTaps'
    // exclusion list); the counter is the COST. The TARGET is SEARCHED: one Action per admitted target (the
    // Steelbane shape: Action::sac_victim_id, read through TapTargetPumpPinScope), the Wave itself included under
    // Opalescence. The shared resolver is ResolveFadeExileCreature. Appended LAST.
    FadeExileCreature,
    // {4}{G}{G}: Until end of turn, each Elf creature you control has base power and toughness 5/5
    // (Allosaurus Shepherd; CardParams::team_base_pt_cost / _power / _tough / _subtype). A LAYER 7b
    // base set (CR 613.4b) on every matching creature the controller has AT RESOLUTION (CR 611.2c),
    // stored as an until-end-of-turn delta in temp_power_bonus / temp_tough_bonus so every 7c effect
    // (lords, pumps, +1/+1 counters -- CR 613.4c) still applies on top; Permanent::temp_base_set marks a
    // creature already set so a second activation does not stack (re-setting 5/5 is a no-op). NO {T}:
    // repeatable, legal while summoning-sick, so in PermAbilityTaps' exclusion list. A single emission
    // (never a K block: a second activation only reaches Elves that entered since). Appended LAST.
    TeamBasePT,
    // Tap an untapped <subtype> you control: Draw a card  (Azami, Lady of Scrolls, subtype Wizard;
    // CardParams::tap_subtype_draw_subtype; W1-1 F). NO {T} on the source -- the cost taps ONE other permanent of
    // the subtype (the source may be it, summoning-sick or not: CR 302.6 restricts only {T}/{Q} abilities), so it is
    // in PermAbilityTaps' exclusion list. Captivating Vampire's tap-cost machinery with n = 1: WHICH body is SEARCHED
    // (an interned StealTapSpec on Action::steal_spec, one variant per body class -- FREE bodies fold, ATTACK bodies
    // keyed by identity, a duel FREE body by blocking identity), paid by the shared PayTapSubtypeCostN inside
    // ApplyPermAbility in both worlds. One activation per source per plan; a further one is reached through the
    // draw's site-10 re-solve. Appended LAST.
    TapSubtypeDraw,
    // {cost}: Draw a card  (Triskaidekaphile, "{3}{U}"; CardParams::pay_draw_cost; W1-1 F). NO {T}, no sacrifice:
    // repeatable, legal while summoning-sick (PermAbilityTaps' exclusion list). Like ActivatedDig it is NEVER a
    // K-count block: each draw reveals a card the rest of the main may want to cast, so a second activation is reached
    // through the draw's site-10 re-solve, one at a time. Appended LAST.
    PayDraw,
    // {T}: Return target legendary creature to its owner's hand  (Karakas; CardParams::tap_bounce_legendary_creature;
    // W1-1 F). A {T} mode with NO mana half (an all-zero cost, the Wellwisher shape) on a LAND whose mana ability
    // shares the {T}. The TARGET is SEARCHED (Action::sac_victim_id, read through TapTargetPumpPinScope -- the
    // Steelbane / Parallax Wave shape): one action per identity class of legal target, either side, over
    // BounceScope::LegendaryCreature. Appended LAST.
    TapBounceLegend,
    // ---- W1-4 (control-deck write-ahead batch): artifact activations, all appended LAST. ----
    // {3}, {T}, Sacrifice this artifact: It deals damage equal to the number of charge counters on it to any target
    // (Shrine of Burning Rage; CardParams::sac_counter_damage_cost). A {T} mode (an artifact is never summoning-sick
    // unless animated). The TARGET is SEARCHED on Action::sac_victim_id (0 = the opponent's face, > 0 = a creature /
    // planeswalker m_number), installed as CounterPingTargetPinScope's pin by both trailing passes (IsW14TargetedMode).
    // Damage = the counters as the sacrifice is paid (last-known information). Resolver: ResolveSacCounterDamage.
    SacCounterDamage,
    // {T}: Put a charge counter on this artifact  (Ratchet Bomb; CardParams::tap_add_charge_self). A {T} mode, no mana,
    // no target; a plain put through PutChargeCounters (doubler-aware). Ratchet Bomb's searched X is WHEN the bomb
    // stops ticking and detonates (one of the two {T} modes per untap -- the per-source activation family).
    TapChargeSelf,
    // {T}, Sacrifice this artifact: Destroy each nonland permanent with mana value equal to the number of charge
    // counters on it  (Ratchet Bomb; CardParams::tap_sac_destroy_nonland_mv_eq_charge). X = the counters as the
    // sacrifice is paid (LKI); the destroy set is read on resolution, EITHER side. Resolver: ResolveRatchetDetonate.
    SacDestroyNonlandMvCharge,
    // {T}, Sacrifice this artifact: Exile all cards from target player's graveyard  (Tormod's Crypt; CardParams::
    // tap_sac_exile_target_player_graveyard). TARGET PLAYER searched on Action::sac_victim_id (0 = the opponent,
    // -1 = ourselves), the CounterPingTargetPinScope pin. Resolver: ResolveSacExileGraveyard.
    SacExileGraveyard,
    // Pay N life: This artifact deals N damage to any target  (Aetherflux Reservoir, N = 50; CardParams::
    // pay_life_damage). NO {T}, no mana: in PermAbilityTaps' exclusion list (repeatable, legal the turn it lands).
    // The life is a COST (CR 119.4: payable only with life >= N). TARGET searched exactly as SacCounterDamage's.
    // Resolver: ResolvePayLifeDamage.
    PayLifeDamage,
    // P1b (control decks, the typed destroy-target route's ACTIVATIONS; SpellEffects.h "P1b"). Each resolves through
    // P1a's ResolveDestroyTargetSpec with a spec built in code (ActivatedDestroySpecOf). The TARGET is SEARCHED: one
    // ActivatePermAbility per admitted identity class (Action::sac_victim_id, read through TapTargetPumpPinScope --
    // the Steelbane / Karakas shape). Appended LAST (plan signatures, ActKey slots, availability bits).
    //   SacDestroyLand     -- "{T}, Sacrifice this land: Destroy target [nonbasic] land" (Strip Mine, Wasteland). A {T}
    //                         mode with no mana half (the Karakas all-zero cost); once per source (sacrificed).
    //   SacDestroyTarget   -- "{cost}, Sacrifice this creature: Destroy target artifact or enchantment" (Sylvok
    //                         Replica). NO {T} (legal the turn it enters; in PermAbilityTaps' exclusion list).
    //   DestroyArtifactMvX -- "{X}{X}{1}: Destroy target noncreature artifact with mana value X" (Gorilla Shaman). NO
    //                         {T}, no sacrifice: repeatable, each activation its own decision (no K block).
    SacDestroyLand,
    SacDestroyTarget,
    DestroyArtifactMvX,
    // GRANDEUR -- Discard another card named <this>: <effect>  (CR 702.103; P10: Oriss, Samite Guardian --
    // CardParams::grandeur_cant_cast_and_attack; Linessa, Zephyr Mage -- grandeur_bounce_each_type). The WHOLE cost is
    // a DISCARD of another card with this permanent's name from hand (PayGrandeurCost, SpellEffects.h): no {T}, no
    // mana, so it is legal while summoning-sick or tapped and REPEATABLE, bounded by the copies in hand -- in
    // PermAbilityTaps' exclusion list. WHICH copy is discarded is a sound identity fold (identical cards). The TARGET
    // PLAYER is SEARCHED (Action::draw_target: 0 = the controller, 1 = its opponent), installed as
    // ThresholdLootTargetScope's target by both trailing passes; the activation COUNT K rides Action::chosen_x
    // (1..copies in hand), the extra K-1 paid by SpendGrandeurActivations in both worlds. Appended LAST.
    Grandeur,
    // GRANDEUR whose effect is a land search  (Korlash, Heir to Blackblade: "Search your library for up to two Swamp
    // cards, put them onto the battlefield tapped, then shuffle"; CardParams::grandeur_land_search_count /
    // grandeur_land_search_subtype). Same cost and K as Grandeur; its own mode because the search consumes the
    // in-plan land-search pins (Plan::land_search_pins, one ordinal per activation -- WHICH Swamps is searched).
    // A trailing activation (never TurnSolver::IsLandSearchActivation's position axis). Appended LAST.
    GrandeurLandSearch,
    // {X}<cost>, {T}: Return target creature with mana value X to its owner's hand  (Linessa, Zephyr Mage, "{X}{U}{U}";
    // CardParams::tap_bounce_creature_mv_x_cost). A {T} mode (summoning sickness applies). The TARGET is SEARCHED
    // (Action::sac_victim_id through TapTargetPumpPinScope, the Karakas shape) and X is DERIVED from it (the target's
    // mana value, carried in Action::chosen_x and the pin's x, so the cost Action::cost = {X} + <cost> is known at
    // enumeration). Resolution re-checks that the target is still a creature with mana value X (CR 608.2b).
    // Appended LAST.
    TapBounceMvX,
    // {1}{U}, {T}: Put target artifact card from your graveyard on top of your library  (Academy Ruins; W1-5,
    // CardParams::gy_to_top_activation_cost / gy_to_top_types). A {T} mode on a LAND (the TapTreasure shape: the {T}
    // is paid BEFORE the mana half, so Ruins never pays for itself, CR 602.2a), once per untap. The TARGET is
    // SEARCHED: one Action per distinct eligible graveyard NAME, carried on Action::tutor_target (the SacNamedPin
    // target, both worlds) and re-validated before anything is paid (a pinned card that left: a clean no-op). The
    // shared move is MoveGraveyardCardToLibraryTop (Mystic Sanctuary's). Appended LAST.
    TapGyToTop,
    // {2}, {T}: You may copy the exiled card. If you do, you may cast the copy without paying its mana cost
    // (Isochron Scepter, P13; CardParams::imprint_copy_cast_cost, the imprint on Permanent::lens_imprinted_land).
    // A {T} mode (taps by default: NOT in PermAbilityTaps' exclusion list). The cast is NOT a resolver effect:
    // both apply worlds intercept this mode at their ApplyPermAbility call and cast the copy there (executor:
    // EffectHandler::PushFreeCast with StackEntry::cast_copy + resolve_stack; rollout: the apply_one free-cast
    // recursion, the copy removed after it resolves), because the cast needs each world's own cast machinery.
    // Offered only for an imprint ImprintCopyCastSupported admits; the copy's target is the Action's searched
    // pin (tutor_target "@burn/..", scry_pin). Appended LAST.
    ImprintCopyCast,
    // {T}: Target [nonland] permanent becomes an artifact in addition to its other types until end of turn  (Liquimetal
    // Coating "any", Liquimetal Torque "nonland"; CardParams::tap_grant_artifact_type_target; P15). A {T}-only ability
    // (the Karakas shape; Torque shares its {T} with its mana ability), target SEARCHED (one action per identity class of
    // legal target, either side, carried in Action::sac_victim_id). Resolution sets Permanent::coated_artifact_eot and
    // refreshes the type statics (layer 4). Appended LAST.
    TapGrantArtifact,
    // P18: "{cost}, {T}, Discard a card: <effect>" (Jaya Ballard, Task Mage's three abilities; Plargg, Dean of Chaos's
    // rummage -- CardParams::tap_discard_abilities). A {T} mode (taps: NOT in PermAbilityTaps' exclusion list;
    // summoning sickness applies). WHICH ability, its TARGET, the Rings of Brighthearth copy and the Monument to
    // Endurance modes ride Action::tutor_target ("@tda/...", TapDiscardPin, installed by TapDiscardPinScope in both
    // trailing passes); the DISCARD is Action::discard_name and the madness answer Action::madness_* (the A2 / A1
    // outlet contract). Resolver: ApplyPermAbility's TapDiscardAbility case (ResolveTapDiscardEffect). Appended LAST.
    TapDiscardAbility,
    // W1-6: "{cost}, {T}: Proliferate." (Karn's Bastion; CardParams::tap_proliferate_cost). A {T} mode (taps: NOT in
    // PermAbilityTaps' exclusion list). WHICH candidates is the searched ProliferateMenu RANK, one action per rank
    // (Action::chosen_x = rank + 1), installed by TapProliferatePinScope in both trailing passes; resolver:
    // ApplyPermAbility's TapProliferate case (ChooseProliferateSubset + ApplyProliferate). Appended LAST.
    TapProliferate,
    // W1-8 (Confusion sideboard artifacts). The four ride ONE pin carrier, W18PinScope (SpellEffects.h; Action::chosen_x
    // and Action::tutor_target, installed by both trailing passes for IsW18Mode), and one liveness / emission family
    // (TurnSolver.cpp W18ActivationLive / EmitW18Activations). Appended LAST, in this order.
    //   TapSacXTreasures        -- Treasure Vault: "{X}{X}, {T}, Sacrifice this land: Create X Treasure tokens." X is the
    //                              SEARCHED chosen_x (0..what the other sources pay), priced per variant
    //                              (ChargeDecisionUnits), never capped. Taps.
    //   TapPlayerExileGyCard    -- Relic of Progenitus: "{T}: Target player exiles a card from their graveyard." The target
    //                              player is chosen_x (1 = the opponent, 2 = ourselves); OUR pick (the self target) is
    //                              tutor_target, the opponent's pick is the opponent's (a fixed rule in a goldfish). Taps.
    //   ExileSelfExileAllGyDraw -- Relic of Progenitus: "{1}, Exile this artifact: Exile all graveyards. Draw a card." NO
    //                              {T}; the source leaves by EXILE as a cost (ExileSourceAsCost, PermAbilityExilesSelf).
    //   StoneBrainExtirpate     -- The Stone Brain: "{2}, {T}, Exile The Stone Brain: Choose a card name. Search target
    //                              opponent's graveyard, hand, and library for up to four cards with that name and exile
    //                              them. ..." Sorcery speed; the NAME is tutor_target ("NAME:<n>", the P16 Needle pin) and
    //                              the per-zone take is chosen_x (StoneBrainTakeCode). Taps; exile as a cost.
    TapSacXTreasures,
    TapPlayerExileGyCard,
    ExileSelfExileAllGyDraw,
    StoneBrainExtirpate,
    // P1b (Discard Land Destruction, 2026-12-28): "{cost}, {T}: Destroy target land. If that land was nonbasic, untap
    // this creature." (Helldozer, tap_destroy_land_cost). A {T} mode (NOT in PermAbilityTaps' exclusion list: summoning
    // sickness applies); the target rides Action::sac_victim_id like every IsTypedDestroyAbilityMode. Appended LAST.
    TapDestroyLand,
    // Gorgons (Keepsake Gorgon / Hythonia the Cruel): "{cost}: Monstrosity N. (If this creature isn't monstrous, put N
    // +1/+1 counters on it and it becomes monstrous.)" + "When this creature becomes monstrous, <trigger>"
    // (CardParams::monstrosity_cost / monstrosity_counters / monstrous_destroy_*; resolver ResolveMonstrosity,
    // SpellEffects.h "GORGONS: MONSTROSITY"). NO {T} (in PermAbilityTaps' exclusion list): legal while summoning-sick or
    // tapped, at instant speed. Once per OBJECT in practice: Permanent::monstrous makes a second activation a no-op, so
    // it is never offered. Keepsake's trigger TARGET rides Action::sac_victim_id (TapTargetPumpPinScope's target);
    // Hythonia's doomed-mana pre-float pin (1 = float, 2 = no float, 0 = unpinned) rides chosen_x (the pin's x).
    // Appended LAST so every existing mode's numeric value (plan signatures, ActKey slots) is kept.
    Monstrosity,
    // Gorgons (Xathrid Gorgon; implementer i4): "{2}{B}, {T}: Put a petrification counter on target creature. It gains
    // defender and becomes a colorless artifact in addition to its other types. Its activated abilities can't be
    // activated." (CardParams::tap_petrify_target_cost; resolver ResolveTapPetrify, SpellEffects.h "GORGONS: PETRIFY").
    // A {T} mode (taps: NOT in PermAbilityTaps' exclusion list; summoning sickness applies, CR 302.6). The TARGET is
    // SEARCHED (one action per identity class of legal creature, either side) and rides Action::sac_victim_id
    // (TapTargetPumpPinScope's target). Appended LAST so every existing mode's numeric value is kept.
    TapPetrify,
    // Gorgons (Sisters of Stone Death; implementer i4): "{G}: Target creature blocks Sisters of Stone Death this turn if
    // able." (CardParams::target_must_block_self_cost; resolver ResolveMustBlockSelf, SpellEffects.h "GORGONS: SISTERS").
    // NO {T} (in PermAbilityTaps' exclusion list): legal while summoning-sick / tapped / attacking, repeatable while mana
    // lasts. The TARGET is SEARCHED and rides Action::sac_victim_id (TapTargetPumpPinScope's target).
    TargetMustBlockSelf,
    // Gorgons (Sisters of Stone Death; implementer i4): "{2}{B}: Put a creature card exiled with Sisters of Stone Death
    // onto the battlefield under your control." (CardParams::return_exiled_with_self_cost; resolver
    // ResolveReturnExiledWith). NO {T}. WHICH linked card is SEARCHED: its exile m_number rides Action::sac_victim_id
    // (TapTargetPumpPinScope's target). Both appended LAST so every existing mode's numeric value is kept.
    ReturnExiledWithSelf,
};
// Gorgons (Sisters of Stone Death): the two pinned activations (target creature / linked exile card on sac_victim_id).
// Read beside IsTapPetrifyMode at every pin / signature / label site that lists the target-carrying modes.
inline bool IsSistersPinnedMode(PermAbilityMode m)
{ return m == PermAbilityMode::TargetMustBlockSelf || m == PermAbilityMode::ReturnExiledWithSelf; }
// Gorgons: the petrify activation (Xathrid Gorgon). Its own predicate, read beside IsMonstrosityMode at every pin /
// signature / label site that lists the target-carrying modes.
inline bool IsTapPetrifyMode(PermAbilityMode m) { return m == PermAbilityMode::TapPetrify; }
// W1-8: the modes whose pins ride W18PinScope (chosen_x + tutor_target), and the ones whose COST exiles the source
// ("Exile this artifact" / "Exile The Stone Brain": face up, never the graveyard -- ExileSourceAsCost, never
// SacrificeSourceAsCost, so Karn, the Great Creator's -2 exile half can return the card).
inline bool IsW18Mode(PermAbilityMode m)
{
    return m == PermAbilityMode::TapSacXTreasures || m == PermAbilityMode::TapPlayerExileGyCard
        || m == PermAbilityMode::ExileSelfExileAllGyDraw || m == PermAbilityMode::StoneBrainExtirpate;
}
inline bool PermAbilityExilesSelf(PermAbilityMode m)
{
    return m == PermAbilityMode::ExileSelfExileAllGyDraw || m == PermAbilityMode::StoneBrainExtirpate;
}
// P1b: is `m` one of the typed destroy-target ACTIVATIONS (its target rides Action::sac_victim_id)? One predicate for
// every pin / signature / label site that lists the target-carrying modes.
// Gorgons: the Monstrosity activation (Keepsake Gorgon / Hythonia the Cruel). Its own predicate (NOT folded into
// IsTypedDestroyAbilityMode, whose readers assume a typed destroy activation's spec / resolver); every pin / signature /
// label site that lists the target-carrying modes reads it beside that one.
inline bool IsMonstrosityMode(PermAbilityMode m) { return m == PermAbilityMode::Monstrosity; }
inline bool IsTypedDestroyAbilityMode(PermAbilityMode m)
{
    return m == PermAbilityMode::SacDestroyLand || m == PermAbilityMode::SacDestroyTarget
        || m == PermAbilityMode::DestroyArtifactMvX || m == PermAbilityMode::TapDestroyLand;
}
// Is `m` one of the two morph turn-face-up modes?
inline bool IsTurnFaceUpMode(PermAbilityMode m)
{ return m == PermAbilityMode::TurnFaceUp || m == PermAbilityMode::TurnFaceUpLate; }
// W1-4: the activations whose searched TARGET rides Action::sac_victim_id into CounterPingTargetPinScope (0 = the
// opponent / its face, -1 = the controller, > 0 = a permanent's m_number) -- Shrine of Burning Rage, Tormod's Crypt,
// Aetherflux Reservoir. Every plan-signature / dominance key and both pin installs read this ONE predicate.
inline bool IsW14TargetedMode(PermAbilityMode m)
{
    return m == PermAbilityMode::SacCounterDamage || m == PermAbilityMode::SacExileGraveyard
        || m == PermAbilityMode::PayLifeDamage;
}

// Does this mode's cost include {T}? THE single source of truth, because three separate sites used
// to open-code `mode != SacDraw` -- and every one of them would have silently tapped Essence
// Depleter and Dimensional Infiltrator on each activation, destroying the repeatability that makes
// them win conditions at all, AND blocking activation on a summoning-sick or attacking body (both
// legal: CR 302.6 restricts {T} abilities and attacking, neither of which applies here).
inline bool PermAbilityTaps(PermAbilityMode m)
{
    return m != PermAbilityMode::SacDraw
        && m != PermAbilityMode::SacTutorTop          // Sterling Grove: "{1}, Sacrifice" -- no {T}
        && m != PermAbilityMode::FadeExileCreature    // Parallax Wave: "remove a fade counter" -- no {T}
        && m != PermAbilityMode::SelfBounce
        && m != PermAbilityMode::Drain
        && m != PermAbilityMode::ExileTop
        && m != PermAbilityMode::IceCounter
        && m != PermAbilityMode::GrantLifelink
        && m != PermAbilityMode::TargetPump
        && m != PermAbilityMode::SporeSaproling
        && m != PermAbilityMode::PayToken
        && m != PermAbilityMode::FadeSaproling
        && m != PermAbilityMode::PingAll
        && m != PermAbilityMode::ActivatedDig         // Recruitment Officer: "{3}{W}:" -- no {T}
        && m != PermAbilityMode::QuestSacLandSearch   // Khalni Heart Expedition: counters + sac, no {T}
        && m != PermAbilityMode::ReconfigureUnattach  // Lizard Blades: "{2}: unattach" -- no {T}
        && m != PermAbilityMode::TapSubtypeSteal      // Captivating Vampire: taps five OTHER bodies
        && m != PermAbilityMode::TransformSelf        // Bloodline Keeper: "{B}: Transform" -- no {T}
        && m != PermAbilityMode::PayCounterSelf       // Walking Ballista: "{4}: put a counter" -- no {T}
        && m != PermAbilityMode::CounterPing          // Walking Ballista: "remove a counter: 1 damage"
        && m != PermAbilityMode::CounterDestroyArtEnch // Steelbane Hydra: "{2}{G}, remove a counter: destroy"
        && m != PermAbilityMode::PingLoop             // the Heliod + Ballista loop (pings, no {T})
        && m != PermAbilityMode::SacNamedTutorPut
        && m != PermAbilityMode::FigureTwo
        && m != PermAbilityMode::FigureFour
        && m != PermAbilityMode::FigureEight
        && m != PermAbilityMode::TeamBasePT           // Allosaurus Shepherd: "{4}{G}{G}:" -- no {T}
        && m != PermAbilityMode::TapSubtypeDraw       // Azami: taps ANOTHER Wizard (or itself), no {T} symbol
        && m != PermAbilityMode::PayDraw              // Triskaidekaphile: "{3}{U}: Draw a card" -- no {T}
        && m != PermAbilityMode::PayLifeDamage        // Aetherflux Reservoir: "Pay 50 life:" -- no {T} (W1-4)
        && m != PermAbilityMode::Grandeur             // P10 grandeur: the cost is a discard -- no {T}
        && m != PermAbilityMode::GrandeurLandSearch   // P10 Korlash's grandeur: the same discard cost -- no {T}
        && m != PermAbilityMode::TurnFaceUp           // morph: a special action, no {T} (CR 702.37e)
        && m != PermAbilityMode::TurnFaceUpLate
        && m != PermAbilityMode::SacDestroyTarget     // P1b Sylvok Replica: "{G}, Sacrifice this creature" -- no {T}
        && m != PermAbilityMode::DestroyArtifactMvX   // P1b Gorilla Shaman: "{X}{X}{1}:" -- no {T}
        && m != PermAbilityMode::ExileSelfExileAllGyDraw    // W1-8 Relic of Progenitus: "{1}, Exile this artifact" -- no {T}
        && m != PermAbilityMode::Monstrosity                // Gorgons: "{5}{B}{B}: Monstrosity 1" -- no {T}
        && m != PermAbilityMode::TargetMustBlockSelf        // Gorgons: Sisters' "{G}: target creature blocks" -- no {T}
        && m != PermAbilityMode::ReturnExiledWithSelf;      // Gorgons: Sisters' "{2}{B}: put a creature card" -- no {T}
    // SacLandSearch (Evolving Wilds / Myriad Landscape) is deliberately ABSENT: its cost has {T}.
    // SacLifePerCreature (Blighted Steppe) and TapLifegain (Wellwisher) are deliberately ABSENT --
    // this is an EXCLUSION list, so anything not named here taps, which is what both want. Adding
    // either would make its ability repeatable within a turn and legal on an already-tapped (or
    // summoning-sick) source, i.e. unbounded life off a single Wellwisher.
}

struct Permanent
{
    Card card;
    // ---- HOT BLOCK: the fields a per-permanent BOARD SCAN reads, packed into one cache line --------
    int  controller_index          = 0;   // index into GameState::players
    int  owner_index               = 0;   // index into GameState::players
    bool tapped               = false;
    // "LookupCached(card) is KNOWN to return nullptr for this permanent" -- i.e. its name is not in
    // the card DB at all, which is the ordinary case for a TOKEN (see the tokens-have-no-definition
    // note on CreateTokenOnce). Purely a SHORT-CIRCUIT for the many board walks whose first act is
    //     const CardDefinition* d = LookupCached(p.card); if (!d) { continue; }
    // -- it lets them skip the call and reach the same `continue`, so it can only ever reproduce
    // the existing behaviour.
    //
    // DEFAULTS FALSE = "not known", i.e. do the lookup, i.e. today's behaviour. That direction is
    // the whole safety argument, exactly as for GameState's ETB presence gates: a permanent created
    // by any site that does not set this flag keeps the full path, so a missed creation site costs
    // a lookup rather than dropping a trigger. Only ever set it true where the lookup has actually
    // been done and came back null.
    //
    // WHY IT IS WORTH A BOOL: the per-enter watcher walk is O(board width), boards on a Saproling
    // deck reach 200+ permanents, and a 150-game Fungus run walks 2.9 BILLION permanents that way
    // (measured 2026-09-23) -- of which all but a handful are tokens that resolve to nothing. The
    // DB lookup is already memoized down to a sentinel compare, but it is an out-of-line call; a
    // bool on the permanent we are already iterating is not.
    bool      def_absent             = false;
    bool      is_token             = false; // created by a token-making effect (CreateToken). Lathliss's
                                            // "nontoken Dragon" gate reads this so a created 5/5 Dragon
                                            // token re-pings Scourge but never re-triggers Lathliss
                                            // (loop-safe). Set true in every CreateToken path.
    bool      entered_this_turn    = false;  // summoning sickness tracker
    // §2a FRESH-HOLD EXEMPTION (MTG_ETB_TREASURE_SPEND; USER 2026-09-26: "D3 is definitely wrong
    // and should be fixed"). The global fresh-hold (PaySacSpendableNow) banks a pay-sac source that
    // entered THIS turn -- a doctrine written for GOLD RUSH, a mana-NEGATIVE Treasure-minting SPELL.
    // A Treasure made for FREE by an enter trigger (Corsair Captain) or a permanent converted in
    // place by Kitesail Larcenist (TreasurifyPermanent) is not that shape, and real Magic lets it be
    // cracked at once. Set ONLY on those two routes and ONLY with the lever on, so every deck that
    // never makes such a Treasure (Mirrorwing's Gold Rush Treasures included) never carries it.
    // Only meaningful alongside entered_this_turn, and cleared with it at the untap step, so a key
    // that folds it (only when set) splits nothing past the turn it was made.
    bool      fresh_hold_exempt    = false;
    // Summoning sickness tracks how long you have CONTROLLED a permanent, not how long it has been
    // on the battlefield (CR 302.6), so gaining control resets it independently of entered_this_turn.
    // Needed because the two can disagree: a scheduled opponent spawn is created with
    // entered_this_turn = false ("treated as already present"), so a stolen one would otherwise be
    // able to attack THE SAME TURN it was stolen. USER, 2026-08-16: "note that they do have
    // summoning sickness when they are stolen". Cleared with entered_this_turn at turn start; haste
    // still overrides, exactly as for a freshly-cast creature.
    bool      gained_control_this_turn = false;
    bool      marked_for_destruction = false;
    bool      is_animated          = false; // land animated as a creature (e.g. Mutavault); reset each cleanup
    // Does this animation confer the types its EFFECT NAMED, rather than every creature type?
    //
    // Mutavault's ability reads "becomes a 2/2 creature with all creature types" (CR 205.3b), and the
    // engine encoded that meaning INTO `is_animated` itself: ~30 sites treat an animated permanent as
    // matching every subtype lord. Gideon, Ally of Zendikar's +1 breaks that equivalence -- he becomes
    // a 5/5 Human Soldier ALLY, so a Knight lord must NOT reach him. In a Knight deck that difference
    // is worth +4/+4 he is not entitled to (four Knight Exemplars), all of it flattering the arm that
    // plays him, which is exactly the measurement bias a disclosure is supposed to prevent.
    //
    // DEFAULT FALSE, and set ONLY by a typed animation, so every all-types read becomes
    // `is_animated && !animated_printed_types` and is byte-identical for Mutavault and for every deck
    // that animates nothing. The two existing animation sites (ManaPayment's greedy pass and
    // TurnSolver's human-play AnimateLand) therefore need no change at all -- which is the point of
    // choosing this polarity over a default-true "all types" flag.
    //
    // Read ONLY through AnimatedAllTypes() below; never test it directly at a lord site. Reset at both
    // cleanup sites in lockstep with is_animated (CR 514.2), since it qualifies an until-EOT state.
    // Beside is_animated in the 2026-09-25 cache layout.
    bool      animated_printed_types = false;
    bool      temp_haste           = false; // "gains haste until end of turn" (Expedite, incl. its
                                            // Zada/Mirrorwing copies). Read by CanAttackFull AND
                                            // CanTapNow (haste lifts the {T} restriction too, CR
                                            // 302.6 -- a hasted fresh dork may tap for mana). Reset
                                            // at BOTH cleanup sites (GameEngine::CleanupStep +
                                            // TurnSolver::SimulateEndAndStartNextTurn) in lockstep;
                                            // folded into the sim key. Never set outside the
                                            // grants_temp_haste payload -> byte-identical elsewhere.
    bool      temp_lifelink        = false; // "gains lifelink until end of turn" (Heliod, Sun-Crowned's
                                            // {1}{W}). Read by CreatureHasLifelink. Reset at BOTH cleanup
                                            // sites in lockstep; folded into the sim key only when set.
                                            // Never set outside PermAbilityMode::GrantLifelink ->
                                            // byte-identical elsewhere.
    bool      temp_double_strike   = false; // "gain double strike until end of turn" (Valiant Knight's
                                            // {3}{W}{W}, a TEAM grant over team_pump_subtypes). Read
                                            // ONLY by CreatureHasDoubleStrike -- the single shared
                                            // oracle all three damage sites consult -- so it cannot be
                                            // honoured in combat but missed by the search's projection.
                                            // Reset at BOTH cleanup sites in lockstep; folded into the
                                            // sim key only when set. Unlike temp_haste this changes NO
                                            // eligibility (it is not a CanAttack/CanTapNow input), so
                                            // it needs no CanAttackFull wiring. Never set outside the
                                            // team_pump_grants_double_strike payload -> byte-identical
                                            // elsewhere. Placed beside temp_lifelink in the 2026-09-25
                                            // cache layout (a bool in the cold bool run), not in the
                                            // scan-hot first 192 bytes.
    bool      temp_vigilance       = false; // "gain vigilance until end of turn" (End-Raze Forerunners'
                                            // ETB team grant, etb_other_creatures_grant_vigilance).
                                            // Read ONLY by CreatureHasVigilance (the attack-tap
                                            // sites + the dork attack/hold providers). Reset at BOTH
                                            // cleanup sites in lockstep; folded into the sim key only
                                            // when set; a BOUNDARY ASSERTION in Dominance (refused in
                                            // AtCleanBoundary beside temp_double_strike). Never set
                                            // outside that payload -> byte-identical elsewhere.
    // UNTIL-END-OF-TURN EVASION for control-mode BLOCKING only (CardParams::kEvTrample / kEvFlying / kEvMenace /
    // kEvUnblockable bits: Merfolk Sovereign's "can't be blocked this turn", Decimator's team trample, Berserk,
    // Harbin's team flying, ...). Written ONLY through GrantTempEvasion, which is a no-op while
    // GameState::ctrl_block == 0, so it is 0 in every goldfish / 2HG / viewer game; read ONLY by
    // ctrlblock::EvasionOf. Reset at BOTH cleanup sites in lockstep (CR 514.2); folded into the sim keys only when
    // set; a BOUNDARY ASSERTION in Dominance beside temp_vigilance.
    std::uint8_t temp_evasion      = 0;
    bool      temp_indestructible  = false; // Boros Charm; battlefield-only until cleanup
    // P3 (Everybody Lives!): "All creatures gain hexproof ... until end of turn". Honoured by HasKeyword(Hexproof), so
    // every opposing-target legality site sees it; cleared with temp_indestructible (both cleanups, zone change);
    // folded where temp_indestructible is. Only CardParams::mass_temp_hexproof sets it (Loran's Escape's
    // grants_temp_hexproof stays recorded-only): false -- byte-identical -- for every existing deck.
    bool      temp_hexproof        = false;
    // EXERT (CR 701.38, Amonkhet): "it doesn't untap during your next untap step". Set when an
    // ability whose cost includes exerting this permanent is activated (CardParams::tap_token_exerts
    // -- Basri, Tomorrow's Champion), and CONSUMED by the next untap step of its controller, which
    // leaves it tapped and clears the flag. Modelled as a one-shot flag rather than a counter
    // because "your NEXT untap step" is exactly one skip, however many times it is set in a turn.
    // Honoured in BOTH worlds and they are a lockstep pair: GameEngine::UntapStep and
    // TurnSolver::SimulateEndAndStartNextTurn, alongside the Rimescale Dragon ice lock, which is the
    // same shape (a per-permanent reason not to untap). Read only at untap steps, so it lives in
    // the cold bool run of the 2026-09-25 cache layout, not beside `tapped` in the hot block.
    bool      skip_next_untap      = false;
    // COLOSSIFICATION'S ETB TAP, RESPONDED TO WITH THE HOST'S OWN MANA ABILITY (CR 605.3a / 117.1d:
    // with "tap enchanted creature" on the stack the controller may activate the host's {T} mana
    // ability in response; the mana floats until the end of the PHASE, CR 106.4). Modelled as a
    // deferred tap: ResolveAuraEnterTapHost leaves an untapped, able-to-tap mana-dork host UNTAPPED
    // with this flag set, so the payer may still tap it for mana for the rest of this main phase
    // (choosing its colour -- and honouring a creature-only restriction -- at payment time, which a
    // pre-floated colour could not). It is NOT a legal attacker (CanAttackFull refuses it), and
    // ApplyPendingEtbTaps taps it at the end of the phase (beginning of combat, both worlds) if the
    // payer never did. Cleared by the untap step. Folded into every sim key / dominance fold beside
    // skip_next_untap (gated on set -> byte-identical for every deck without the param).
    bool      etb_tap_pending      = false;
    bool      exile_at_end         = false; // Twinflame token: "exile those tokens at the beginning
                                            // of the next end step." Swept (battlefield -> exile) at
                                            // BOTH end-of-turn sites in lockstep; folded into the
                                            // sim key. Never set outside token_copy_of_target ->
                                            // byte-identical elsewhere.
    // EATEN BY THE IN-FLIGHT PAYMENT as sac-outlet fodder (Utopia Mycon / Skirk Prospector --
    // see SacOutletPayEnabled). A payment cannot erase mid-flight (the source loops hold
    // `Permanent&` and derive the reserved-mask index from `&p - battlefield.data()`), so the
    // "tap" of a fodder creature only MARKS it and CommitPaySacSacrifices does the real
    // sacrifice on each success path -- the §2a Treasure contract exactly.
    // A DEDICATED FLAG rather than reusing `tapped`, which is what §2a does, because a Treasure
    // is never tapped by anything else and a SAPROLING IS: it attacks. Committing on `tapped`
    // would eat every attacker the moment a second-main payment ran. Always false outside a
    // payment attempt (set and cleared inside one, restored by PermPaySnap on every failure
    // path), and never set at all while the lever is off -> byte-identical.
    bool      pay_sac_eaten          = false;
    // DAMAGE-EVENT MARK of an in-flight mana tap (Prevent Damage, core/DamageEvents.h). A tap for
    // mana during a payment cannot fire its triggers there (a payment backtracks, and the mana
    // cache replays), so it RECORDS them on the permanent and dmgev::FlushDamageEvents resolves
    // them once the payment has committed: bit0 = a LAND was tapped for mana (Manabarbs), bit1 =
    // the pain was PREVENTED (Purity), bits 2..7 = the pain amount dealt to us (Tamanoa). Restored
    // by PermPaySnap on every failure path exactly like pay_sac_eaten, carried by every whole-
    // battlefield snapshot, and ZERO at every decision boundary (a flush clears it;
    // MTG_DMG_EVENT_VERIFY asserts it). Never written while dmg_events_armed is false.
    uint8_t   mana_tap_mark          = 0;
    // FLEX LABEL of this permanent's last tap inside a whole-turn prepay solve (MTG_PREPAY_WILD_TRUE;
    // BtFlexPack, SpellEffects.h): how many of the units it made, in which colour the solve booked them, and the
    // SET of colours the tapped mode could have made instead (a dual's two, Birds' five). SCRATCH: written only while the prepay collects
    // (t_bt_flex_collect) and read only by that same call, for the permanents it newly tapped -- whose label its
    // own solve (or the mana cache's replay of it) has just written. Never read anywhere else, so never folded.
    uint8_t   mana_flex              = 0;
    bool      echo_resolved       = false; // Echo (Mogg War Marshal, Stingscourger; CardParams::echo_cost).
                                            // "At the beginning of your upkeep, if this came under your
                                            // control since your last upkeep, sacrifice it unless you pay
                                            // its echo cost." Instead of flagging it at every enter site,
                                            // this starts false and the FIRST upkeep its controller takes
                                            // after it entered flips it true after resolving the pay-or-
                                            // sacrifice decision -- so no later upkeep re-charges echo. Only
                                            // read for a permanent whose card has a non-empty echo_cost, so
                                            // it is inert (never inspected) for every non-echo deck ->
                                            // byte-identical.
    // Tezzeret, Betrayer of Flesh / Gorgons (2026-12-28, int11 merge): made a ONE-BIT field (was a whole bool) so the
    // bit-field run below has room for Permanent::tez_animated_44 AND Permanent::monstrous (and the Xathrid
    // petrification bits) in the 5 bytes this bool + the run's old 4 bytes held (sizeof(Permanent) 344 unchanged:
    // Dominance.h static_assert). Semantics unchanged; nothing takes its address.
    bool      storage_hold_this_turn : 1 = false; // #6 human-play tap-vs-charge: when the non-clairvoyant
                                           // human elects to HOLD a charged storage land this turn (build
                                           // the battery rather than burst now), this flags it not-live
                                           // (StorageSourceLive returns false) so it is never tapped for
                                           // mana -> stays untapped -> charges +1 at end of turn. Set only
                                           // via the human StorageHoldChooser; reset each UntapStep. Never
                                           // set autonomously -> byte-identical for the search/rollout.
    bool      loyalty_activated_this_turn : 1 = false; // one loyalty ability per walker per turn
                                           // (CR 606.3); reset at BOTH untap sites (lockstep).
    // BIT-FIELDS since Beasts E perf (2026-11-22): this flag and loyalty_activated_this_turn above were
    // plain bools; as 1-bit fields they join the storied_draw_used_this_turn run below (it had 2 bits
    // free), which frees the 2 bytes oil_counters now uses -- see the note there.
    bool      colored_cast_lifegain_used_this_turn : 1 = false; // Ancient Cornucopia's once-each-turn
                                           // colored-cast lifegain fired already this turn. Set in
                                           // FireOnCastTriggers (both cast paths), reset at BOTH untap
                                           // sites (GameEngine::UntapStep + TurnSolver's per-turn reset)
                                           // -- rollout/executor lockstep or [fd-diverge].
    // Kili the Resourceful's "This ability triggers only once each turn." PER PERMANENT, because
    // the restriction is a property of the ABILITY (the Nykthos Paragon precedent below): a used
    // copy NO LONGER TRIGGERS, rather than triggering and resolving to nothing. FLIPS MID-TURN,
    // so it needs the full fold treatment its neighbour has -- fungibility, sim key, dominance and
    // the payment parity check -- not just BuildSimKey.
    //
    // THREE 1-BIT FIELDS IN ONE BYTE (Vampires A2, 2026-10-18): Kili's flag and the two below share the
    // byte Kili's bool used to occupy, so sizeof(Permanent) stays 304 (two plain bools crossed an
    // alignment boundary and cost +8 per permanent, measured -- GameState deep copy is a hotspot). A
    // bit-field reads and assigns exactly like a bool at every site; only `&field` / offsetof would
    // notice, and nothing takes either.
    bool      storied_draw_used_this_turn : 1 = false;
    // "Activate only once each turn" (CR 602.5b) on an ACTIVATED ability, PER OBJECT (Stromkirk
    // Condemned, CardParams::activate_once_each_turn): set when the activation is made, reset at OUR
    // untap step in BOTH worlds (GameEngine::UntapStep + TurnSolver's per-turn reset). FLIPS MID-TURN,
    // so it carries the full fold treatment (BuildSimKey bit, PermIsPlainForFoldImpl refusal,
    // FungibilityKey, dominance::Build, LandfallTargetFoldKey, RemovalSelfTargetFoldKey, the payment
    // parity check) -- a used Condemned and an unused one are not interchangeable. Never set for any
    // other deck -> every key gated on it is byte-identical elsewhere.
    bool      once_per_turn_used   : 1 = false;
    // "If this is the second time this ability has resolved this turn" (Scythecat Cub's landfall,
    // CardParams::landfall_target_second_doubles; 2026-10-23). PER OBJECT: `once` = it has resolved at
    // least once this turn, `twice` = at least twice -- so a resolution finding once && !twice is the
    // second, the one that doubles. Two more bits of the same byte (sizeof(Permanent) stays 304). Set in
    // ResolveLandfallTargetCounters, reset at OUR untap step in BOTH worlds (GameEngine::UntapStep +
    // TurnSolver's per-turn reset). FLIPS MID-TURN, so it carries the once_per_turn_used fold treatment
    // (BuildSimKey bits, PermIsPlainForFoldImpl refusal, FungibilityKey, dominance::Build,
    // LandfallTargetFoldKey, RemovalSelfTargetFoldKey, the payment parity check). Never set for a card
    // without the param -> byte-identical elsewhere.
    bool      landfall_resolved_once  : 1 = false;
    bool      landfall_resolved_twice : 1 = false;
    // "for each time it has attacked this turn" (Moraug, Fury of Akoum's static; 2026-10-23): how many times
    // this creature was DECLARED as an attacker this turn (CR 508.1 -- a token put onto the battlefield
    // attacking never was, CR 508.4), a 3-bit count in the last three bits of the same byte (sizeof stays
    // 304), read and written ONLY through AttacksThisTurn / NoteAttackDeclared below. SATURATES AT 7: an
    // eighth attack in one turn can only follow seven unblocked attacks by the same creature, each worth at
    // least the +1, 1 + 2 + ... + 7 = 28 >= 20 -- the passive opponent is dead before it (a 30-life 2HG team
    // could in principle survive seven attacks by a 0-power body; disclosed). Bumped at declare-attackers in
    // both worlds only for a deck holding an attack-count reader (GameState::deck_has_extra_combat), reset at
    // OUR untap step in both worlds, and FLIPS MID-TURN, so it carries the once_per_turn_used fold treatment.
    bool      attacks_b0 : 1 = false;
    bool      attacks_b1 : 1 = false;
    bool      attacks_b2 : 1 = false;
    // Enduring Innocence returned by its own dies trigger "as an enchantment (not a creature)"
    // (CardParams::dies_return_as_noncreature_enchantment). The 8th bit of the byte above, so sizeof
    // stays put. Set once at the return (PutCardOntoBattlefield) and never cleared: the permanent's
    // Creature type is removed on its card copy, and this bit makes that difference visible to every
    // key that folds per-permanent flags but not the type mask (BuildSimKey, dominance::Build, the
    // fungibility / fold keys, the payment parity check). Never set for any other card.
    bool      enduring_noncreature : 1 = false;
    int  AttacksThisTurn() const
    { return (attacks_b0 ? 1 : 0) | (attacks_b1 ? 2 : 0) | (attacks_b2 ? 4 : 0); }
    void SetAttacksThisTurn(int n)
    {
        n = n < 0 ? 0 : (n > 7 ? 7 : n);
        attacks_b0 = (n & 1) != 0; attacks_b1 = (n & 2) != 0; attacks_b2 = (n & 4) != 0;
    }
    void NoteAttackDeclared() { SetAttacksThisTurn(AttacksThisTurn() + 1); }
    // DERIVED conditional haste (Bloodghast: "has haste as long as an opponent has 10 or less life";
    // CardParams::haste_if_opp_life_at_most). Read by CanAttackFull (both overloads) and CanTapNow
    // beside temp_haste, and RECOMPUTED (set AND cleared) by RefreshOppLifeHaste -- at the permanent's
    // entry and at the beginning of combat in both worlds -- never written by anything else, so it
    // cannot collide with temp_haste's owners. A function of the permanent's definition and the
    // opponent's life, both already in every key, so it is folded nowhere.
    bool      cond_haste           : 1 = false;
    // Incandescent Soulstoke's put: "Sacrifice it at the beginning of the next end step." A delayed
    // trigger, swept at BOTH end-step sites in lockstep through the shared SacrificePermanentAt (dies /
    // LTB fire, unlike the Twinflame exile). Folded into every sim key beside exile_at_end. Never set
    // outside tap_put_sac_at_end_step. A 1-bit field.
    //
    // NINE BITS NOW (rebase 2026-10-23): the Scythecat Cub and Moraug bits filled the byte above to eight, so
    // this ninth bit starts a second byte -- and the plain bool that followed would then have cost a THIRD
    // (+8 after alignment: 312, caught by Dominance.h's size assert). lifegain_counters_used_this_turn is
    // therefore a 1-bit field too, sharing this second byte: two bytes, the same footprint as the eight-bit
    // byte plus the old plain bool, sizeof(Permanent) 304. Nothing takes either field's address.
    bool      sac_at_end_step      : 1 = false;
    bool      lifegain_counters_used_this_turn : 1 = false; // Nykthos Paragon's "Do this only once each
                                           // turn" on "whenever you gain life, you may put that many
                                           // +1/+1 counters on each creature you control". PER
                                           // PERMANENT, not per name (Scryfall ruling 2: multiple
                                           // Paragons each get one use) -- which is why the deck runs
                                           // four, and why this is a Permanent field rather than a
                                           // per-player one. Set in FireLifegainWatchers when the use
                                           // is actually SPENT (declining does not consume it, ruling
                                           // 1); once set the ability no longer triggers at all
                                           // (ruling 3). Reset at BOTH untap sites (GameEngine::
                                           // UntapStep + TurnSolver's per-turn reset) -- lockstep or
                                           // [fd-diverge]: reset in only one and the rollout projects
                                           // a turn where four Paragons re-fire and the executor does
                                           // not. UNLIKE the flag above this one FLIPS MID-TURN, so it
                                           // is folded into BuildSimKey (and thus the mid-turn
                                           // breakpoint and dedup keys) as well as FungibilityKey /
                                           // dominance::Build / PermIsPlainForFoldImpl.
    // Berserk's delayed trigger (CardParams::trick_destroy_at_end_if_attacked): "At the beginning of the
    // next end step, destroy that creature if it attacked this turn." Set by the shared trick payload,
    // swept at BOTH end-step sites (DestroyAttackedAtEndStep, lockstep): destroyed iff AttacksThisTurn()
    // > 0 (GameState::deck_tracks_attacks arms the count), otherwise cleared. A third bit of this second
    // byte (sizeof unchanged). FLIPS MID-TURN: folded wherever sac_at_end_step is. Never set for any
    // other card -> byte-identical.
    bool      destroy_at_end_if_attacked : 1 = false;
    // Ilharg, the Raze-Boar's put (CardParams::attack_put_return_at_end_step, Boars I5a): "Return that creature
    // to your hand at the beginning of the next end step." Set on the put body by FireAttackPutFromHand, swept at
    // BOTH end-step sites (PerformEndStepDelayedReturns, lockstep). A fourth bit of this second byte (sizeof
    // unchanged). FLIPS MID-TURN: folded wherever destroy_at_end_if_attacked is. Never set for any other card.
    bool      return_at_end_step   : 1 = false;
    // UNEARTH (CR 702.84a; CardParams::unearth_cost -- Hellspark Elemental): this OBJECT was returned by
    // its unearth ability. Two consequences, both keyed on this bit: "exile it at the beginning of the
    // next end step" (PerformEndStepUnearthExiles, top of BOTH end-step sites in lockstep) and "if it
    // would leave the battlefield, exile it instead of putting it anywhere else" (the CR 614 replacement
    // at the shared SacrificePermanentAt). PER OBJECT on purpose: any zone change makes a new Permanent
    // with the bit clear, so an effect that itself exiles the creature and later returns it (champion)
    // returns a new object no longer under unearth (Scryfall ruling). Another bit of this second byte
    // (sizeof unchanged). FLIPS MID-TURN: folded wherever sac_at_end_step is. Never set for any other
    // card -> byte-identical elsewhere.
    bool      unearthed            : 1 = false;
    // Allosaurus Shepherd's team base P/T set (PermAbilityMode::TeamBasePT): this creature's base P/T is
    // already SET until end of turn (layer 7b), and the set is carried as a delta inside temp_power_bonus /
    // temp_tough_bonus. Read ONLY by that resolver, so a second activation skips it instead of adding the
    // delta twice. Reset with the until-EOT bonuses at every cleanup site (lockstep). Another bit of this
    // second byte (sizeof unchanged). FLIPS MID-TURN: folded wherever unearthed is. Never set for any other
    // card -> byte-identical elsewhere.
    bool      temp_base_set        : 1 = false;
    // P9 REGENERATION SHIELDS (CR 701.15): "Regenerate [permanent]" creates a replacement effect that protects it THE
    // NEXT TIME it would be destroyed THIS TURN -- instead, tap it, remove all damage marked on it and remove it from
    // combat (701.15a/b). One shield per resolved regeneration; each replaces ONE destruction (a destroy effect, or the
    // lethal-damage / deathtouch-damage state-based action, CR 704.5g/h). It never saves from toughness 0 or less
    // (704.5f), a sacrifice, exile, bounce or -X/-X, and a "can't be regenerated" effect skips it (701.15c). A 2-bit
    // SATURATING count (0..3; a fourth shield in one turn on one permanent is never worth buying), two more bits of
    // the byte temp_base_set opened, read and written ONLY through RegenShields / SetRegenShields below (sizeof
    // unchanged). Granted by core GrantRegenShield, consumed by core ConsumeRegenShield (SpellEffects.h, the P9 block
    // beside PermanentIndestructible), cleared at EVERY cleanup site in lockstep with temp_base_set (CR 514.2: the
    // shield lasts until end of turn). FLIPS MID-TURN: folded wherever temp_base_set is, nonzero-gated, so every game
    // that never regenerates keeps its exact prior keys. Zero for every permanent until a regeneration resolves.
    bool      regen_shield_b0      : 1 = false;
    bool      regen_shield_b1      : 1 = false;
    int  RegenShields() const { return (regen_shield_b0 ? 1 : 0) | (regen_shield_b1 ? 2 : 0); }
    void SetRegenShields(int n)
    {
        n = n < 0 ? 0 : (n > 3 ? 3 : n);
        regen_shield_b0 = (n & 1) != 0; regen_shield_b1 = (n & 2) != 0;
    }
    // PREMERGE: P9's 2 regen bits + P15's 3 + P18's 3 Monument bits share this bit-field run (P15 counts 20 bits with
    // its own, so 25: a FOURTH byte); measure sizeof(Permanent) at first compile (Dominance.h / DuelWire.cpp asserts).
    // The no-greedy / rules closure's cant_regen_this_turn (after monument_b2) makes it 26 bits: still the fourth byte.
    // P15 (layer 4; RefreshTypeStatics): Liquimetal Coating / Torque's "becomes an artifact in addition to its other
    // types until end of turn" on THIS object (CR 400.7: a new object if it changes zones). The refresh applies it as
    // Card::kTsAddedArtifact; both cleanup sites clear it (CR 514.2). Another bit of this byte (sizeof unchanged).
    // FLIPS MID-TURN and decides what artifact removal can target: folded into the sim keys and asserted absent at the
    // clean boundary, beside temp_vigilance. Never set without a tap_grant_artifact_type_target card.
    bool      coated_artifact_eot  : 1 = false;
    // P15 hook for Karn, the Great Creator's +1 (P16 owns the ability): "Until your next turn, up to one target
    // noncreature artifact becomes an artifact creature with power and toughness each equal to its mana value." Set
    // for the Karn controller (p0 / p1); the refresh applies Creature (layer 4) and base P/T = mana value (7b, at
    // Permanent::ts_anim_stamp); ExpireMvAnimations clears it at the beginning of that player's next turn. Two more bits
    // of this byte. Survives cleanup (not an end-of-turn duration): folded into the sim / dominance keys when set.
    bool      mv_animated_p0       : 1 = false;
    bool      mv_animated_p1       : 1 = false;
    // P18: MONUMENT TO ENDURANCE's "choose one that hasn't been chosen this turn", PER OBJECT (each Monument tracks its
    // own modes): bit 0 = draw, bit 1 = Treasure, bit 2 = drain already chosen this turn. Three more bits of the byte
    // temp_base_set opened (it holds that one bit, so sizeof(Permanent) is unchanged). Read and written ONLY through
    // MonumentModesChosen / SetMonumentModesChosen. Set by ResolveDiscardModalTriggers, reset at OUR untap step in
    // BOTH worlds (GameEngine::UntapStep + TurnSolver's per-turn reset). FLIPS MID-TURN, so it carries the
    // once_per_turn_used fold treatment (BuildSimKey bits, PermIsPlainForFoldImpl refusal, FungibilityKey,
    // dominance::Build, the fold Fold, the payment parity check, DuelWire). Never set for any other card.
    bool      monument_b0          : 1 = false;
    bool      monument_b1          : 1 = false;
    bool      monument_b2          : 1 = false;
    // P9 rules closure (wip/ctl-nogreedy, 2026-12-25): "A creature dealt damage this way can't be regenerated this turn"
    // (Jaya Ballard, Task Mage's 3-damage ability, CardParams::TapDiscardAbilityParam::no_regen). Set on the creature when
    // that damage is DEALT to it (ResolveTapDiscardEffect), read by the regeneration chokepoint (RegenShieldUp: no shield
    // is used, CR 701.15c) and by every paid-regeneration offer, cleared at EVERY cleanup site in lockstep with the
    // shields. One more bit of the run monument_b2 sits in (25 -> 26 bits, still the fourth byte: sizeof unchanged).
    // FLIPS MID-TURN: folded wherever RegenShields is, set-gated. Never set without a no_regen ability.
    bool      cant_regen_this_turn : 1 = false;
    int  MonumentModesChosen() const
    { return (monument_b0 ? 1 : 0) | (monument_b1 ? 2 : 0) | (monument_b2 ? 4 : 0); }
    void SetMonumentModesChosen(int m)
    { monument_b0 = (m & 1) != 0; monument_b1 = (m & 2) != 0; monument_b2 = (m & 4) != 0; }
    // W3-OFF: Maze of Ith (CardParams::maze_untap_prevent_attacker): "Prevent all combat damage that would be dealt to
    // and dealt by that creature this turn." PER OBJECT (Maze names one attacking creature). Set only by the shared
    // ResolveMazeOfIth (a duel window; Maze is never activated in goldfish: the passive opponent never attacks, and
    // on our own attacker it is dominated there), read by ResolveCombatDamage (both shapes) and the block
    // projections (ctrlblock::CombatDamageToItPrevented / MazeShielded), cleared with the until-EOT state at every
    // cleanup site (CR 514.2). The 18th consecutive 1-bit bool of this run (loyalty_activated_this_turn ..
    // maze_shield_eot: three bytes, which temp_base_set's 17th bit had already opened -- sizeof unchanged; room for six
    // more). FLIPS MID-TURN: folded wherever temp_base_set is (BuildSimKeyBase, FoldPhysicalCards, FungibilityKey, the
    // fold refusals and signatures) and refused at dominance's clean boundary. Never set outside a duel ->
    // byte-identical.
    bool      maze_shield_eot      : 1 = false;
    // P24 (Veil of Summer): "permanents you control gain hexproof from blue and from black until end of turn" (CR
    // 702.11d) -- a Card::Bit(Color) mask (bits W U B R G), set on each permanent its controller controls AT RESOLUTION
    // (CR 611.2c: a later entrant gets nothing) and cleared at cleanup lockstep with temp_hexproof (every site). Five
    // more one-bit fields in the bitfield run above (25 bits used before them, so they fit the same 4th byte on GCC and
    // MSVC alike: sizeof(Permanent) unchanged -- COMPUTED, the integrator confirms). Read and written ONLY through
    // TempHexproofFromMask / SetTempHexproofFromMask; read by HexproofFromColorsBlocks (SpellEffects.h). Folded where
    // temp_hexproof is (only when set) and carried on the duel wire. 0 for every permanent of every other deck.
    bool      hexfrom_w            : 1 = false;
    bool      hexfrom_u            : 1 = false;
    bool      hexfrom_b            : 1 = false;
    bool      hexfrom_r            : 1 = false;
    bool      hexfrom_g            : 1 = false;
    // TEZZERET, BETRAYER OF FLESH -2 (2026-12-28): "Target artifact becomes an artifact creature. If it isn't a
    // Vehicle, it has base power and toughness 4/4." PERMANENT (no duration). Set by ApplyTezAnimation at resolution;
    // the type-statics refresh applies layer 4 Creature (prior types kept, CR 205.1b: a land stays a land) and layer
    // 7b base P/T 4/4 (a Vehicle keeps its printed P/T) at Permanent::ts_anim_stamp, so counters / pumps / anthems
    // apply on top and a newer Humility / Living Plane 1/1 wins. A zone change ends it (CR 400.7: the bit is on the
    // battlefield object only). FUTURE-DETERMINING: folded wherever mv_animated_p0 is (sim keys, equality, dominance,
    // the payment parity check) and carried on the duel wire. Never set without a Tezzeret -> byte-identical.
    bool      tez_animated_44      : 1 = false;
    // Gorgons (Keepsake Gorgon / Hythonia the Cruel): MONSTROUS (CR 701.37b) -- a designation of THIS OBJECT, not an
    // ability: it survives ability loss and type change, and a new object after a zone change starts without it (CR
    // 400.7; every entry constructs a fresh Permanent). Set only by ResolveMonstrosity (both worlds) and by the duel
    // responder's resolve_own; never cleared. It makes a second Monstrosity a no-op (CR 701.37a), so the activation is
    // never offered once set. FUTURE-DETERMINING and permanent: folded NONZERO-gated into every per-permanent state key
    // (BuildSimKeyBase, FoldPhysicalCards, FungibilityKey, BoardSignature, dominance::Build, the fold refusals, the
    // payment parity check) and carried on the duel wire. One more bit of this run (storage_hold_this_turn joined the
    // run to make room: 34 bits in 5 bytes from offset 167, sizeof unchanged -- MEASURED with -fsyntax-only offsetof).
    // Never set for any other deck -> byte-identical.
    bool      monstrous            : 1 = false;
    // Gorgons (Vraska the Unseen +1): "Until your next turn, whenever a creature deals combat damage to Vraska, destroy
    // that creature." PER OBJECT (CR 400.7: a new Vraska is a new object), set by ApplyLoyaltyAbility's
    // walker_deterrent_until_next_turn, cleared at its CONTROLLER's next untap (ExpireWalkerDeterrents: GameEngine::
    // UntapStep + TurnSolver::SimulateEndAndStartNextTurn, lockstep). Read by Combat.cpp RouteAttackerToWalker (records
    // the attacker; FlushWalkerDeterrent destroys it after the step's state-based actions). Lasts across the opponent's
    // turn, so it crosses the duel channel (DuelWire + Snapshot: the opponent's attack search sees it on the projection,
    // which is def_absent -- Combat reads the BIT, never the def). FUTURE-DETERMINING: folded set-gated wherever
    // mv_animated_p0 / monstrous are. One more bit of this run (bit 35 of the 40 in the 5 bytes from offset 167, after the Gorgons merge): sizeof unchanged.
    // Never set for any other deck -> byte-identical.
    bool      walker_dmg_destroys  : 1 = false;
    // Gorgons (Reaper of the Wilds, implementer 3): "{B}: This creature gains deathtouch until end of turn." An until-EOT
    // grant (CardParams::activate_self_deathtouch_cost), set only by the duel's instant-speed options (OffTurnResponses.inc;
    // never offered in goldfish: the passive opponent never blocks). Read by Permanent::HasKeyword(Deathtouch) and
    // CreatureHasDeathtouch (combat damage, block projections, the duel projection), cleared at every cleanup site lockstep
    // with temp_hexproof, folded NONZERO-gated wherever maze_shield_eot is (it flips mid-turn), refused at dominance's
    // clean boundary, carried on the duel wire. One more bit of this run (bit 36 of the 40 bits in its 5 bytes after the Gorgons merge -- sizeof
    // unchanged; the parent re-measures after merging the other implementers' bits). false for every other deck.
    bool      temp_deathtouch      : 1 = false;
    // Gorgons (Xathrid Gorgon; implementer i4): PETRIFIED -- the EFFECT of Xathrid's activation on THIS object: "It gains
    // defender and becomes a colorless artifact in addition to its other types. Its activated abilities can't be
    // activated." INDEFINITE (Gatherer 2012-07-01: it does not end when Xathrid leaves or when the counter is removed),
    // so a per-object bit separate from the counter; a new object after a zone change starts without it (CR 400.7).
    // Applied by the type-statics refresh (layer 4 Artifact via Card::kTsAddedArtifact, layers 5 / 6 via
    // Card::kTsPetrified) and read by the P16 activation chokepoints (ActivationBlockedBy / ManaAbilityBlocked: MANA
    // abilities included). Set only by ResolveTapPetrify (both worlds, the duel responder) and the duel channel's
    // MsgKind::Petrify; never cleared on the battlefield. FUTURE-DETERMINING: folded NONZERO-gated into every
    // per-permanent state key and carried on the duel wire. Never set for any other deck -> byte-identical.
    bool      petrified            : 1 = false;
    // Gorgons (Xathrid Gorgon): the PETRIFICATION COUNTERS on it (the counter, distinct from the effect above: removing it
    // ends nothing). Two bits, saturating at 3 (no card in any pool puts more than one per activation; the count only
    // reaches TotalCountersOn and the viewer). Bits 38-39 of this run after the Gorgons merge (petrified is bit 37; 39 of 40 used): sizeof(Permanent) unchanged.
    std::uint8_t petrification_counters : 2 = 0;
    std::uint32_t TempHexproofFromMask() const
    {
        return (hexfrom_w ? 1u : 0u) | (hexfrom_u ? 2u : 0u) | (hexfrom_b ? 4u : 0u) | (hexfrom_r ? 8u : 0u)
             | (hexfrom_g ? 16u : 0u);
    }
    void SetTempHexproofFromMask(std::uint32_t m)
    {
        hexfrom_w = (m & 1u) != 0; hexfrom_u = (m & 2u) != 0; hexfrom_b = (m & 4u) != 0; hexfrom_r = (m & 8u) != 0;
        hexfrom_g = (m & 16u) != 0;
    }
    // "As this permanent enters, choose a color" (Coldsteel Heart), CardParams::etb_choose_color.
    // The colour is LOCKED FOR THE PERMANENT'S LIFETIME -- it is a per-OBJECT property, which is
    // exactly why it cannot live on the CardDefinition like every other `produces`: four Coldsteel
    // Hearts are four independent choices, and a re-entering one chooses afresh (new object).
    // -1 = unchosen (a definition with the param that somehow entered off the FireOwnEtbTriggers
    // path); readers fall back to the definition's produces there, i.e. the pre-2026-09-08
    // behaviour, so an unset value degrades to the old over-permissive model rather than to an
    // illegal one. Values are Color enum ordinals. Read ONLY via EffectiveProducesFor and the
    // payer's per-permanent colour resolution -- both param-gated, so this is never inspected for
    // any other deck -> byte-identical.
    int8_t    chosen_color         = -1;
    uint8_t   garth_chosen_mask    = 0;    // Garth One-Eye: bit i = name i already chosen by THIS
                                           // permanent object (per WotC ruling; a second/returned
                                           // Garth starts fresh). Bit order in CardParams::
                                           // garth_copy_ability's comment.
    // Rick, Steadfast Leader (Greymond): "As this enters, choose two abilities from among first
    // strike, vigilance, and lifelink." Locked per OBJECT at the universal enter cascade (a
    // re-entering Rick chooses afresh); bits are kChosenKw* (CardDatabase.h). 0 = chose nothing,
    // which is every other permanent -> byte-identical. Sits in the pad byte before
    // chosen_subtype_id, so sizeof(Permanent) does not move. Folded into the sim / dominance keys
    // NONZERO-gated.
    uint8_t   chosen_keyword_mask  = 0;
    // Stuffy Doll: "As this creature enters, choose a player" (CardParams::etb_choose_player) -- the
    // PLAYER INDEX its reflection deals damage to (ReflectTo::ChosenPlayer), locked per OBJECT at the
    // universal enter cascade (dmgrx::EtbChoosePlayer; a re-entering Doll chooses afresh). -1 = chose
    // nothing, which is every other permanent -> byte-identical. Sits in the pad byte after
    // chosen_keyword_mask, so sizeof(Permanent) does not move. Exact-match per-object state: folded
    // into the sim / dominance keys only when >= 0.
    // ALSO THE ENCHANTED PLAYER of an "Enchant player" Aura (P14, CardParams::enchant_player: Curse of Death's Hold,
    // Curse of Misfortunes, Overwhelming Splendor, Paradox Haze; CR 303.4a / 702.5a): the PLAYER INDEX the Aura is
    // attached to, set in the pre-push window of every enter path that can bring one (the cast resolution in both
    // worlds, the Misfortunes put) and never changed while it stays on the battlefield (a player does not leave a
    // two-player game short of losing it, so CR 303.4d / 704.5m never detach it here). The same exact-match
    // per-object player index as the Doll's, so it rides EVERY fold the Doll's already has (dominance::Build, the sim /
    // dedup / signature keys, the duel wire's "chosen_player"); no card is both, and every Doll reader is gated on the
    // Doll's own reflect params. Read through EnchantedPlayerOf (SpellEffects.h), which also checks the definition.
    // DUEL: an absolute index in ITS state, so the projection into the other side's state flips it
    // (DuelChannel.cpp Snapshot, beside the land-Aura host mapping).
    int8_t    chosen_player        = -1;
    // "As this permanent enters, choose a creature type" (Urza's Incubator). The chosen type is
    // carried here as an INTERNED SUBTYPE ID (SubtypeRegistry), fixed at ETB and never changed, so
    // the card is generic -- the type is a property of the DECK it is played in, not baked into
    // cards.json. Chosen by the shared DominantCreatureSubtypeId at the universal enter cascade,
    // identically in the executor and the rollout. 0 = kNone = this permanent chooses nothing,
    // which is every card but the Incubator -> byte-identical everywhere else.
    uint16_t  chosen_subtype_id     = 0;
    // Oil counters (Migloz, Maze Crusher, Beasts E 2026-11-21; CardParams::enters_with_oil_counters puts them
    // AS IT ENTERS, at the universal enter cascade). Spent ONLY as activation COSTS (CR 602.2b): the searched
    // +2/+2 pump (ActivatePump mode 7), vigilance+menace (mode 8) and the destroy (CounterDestroyArtEnch).
    // FUTURE-DETERMINING (it decides which activations a later turn can pay), so it is folded into every sim /
    // dominance / legend key NONZERO-gated, and listed in ForEachDedicatedCounterField so "each counter"
    // readers and a future PROLIFERATE see it. Inert (never inspected) for every other deck.
    // INT16, IN THE PAD BEFORE paired_with (Beasts E perf, 2026-11-22): as a plain int after hone_counters it
    // grew sizeof(Permanent) 328 -> 336 (+8 bytes on every permanent of every GameState deep copy and board
    // scan, for every deck). Here, with the two bools above folded into bit-fields, sizeof is 328 again.
    // Every put goes through PutOilCounters, which clamps to the int16 range (a goldfish game holds a handful).
    int16_t   oil_counters          = 0;
    // SOULBOND pair (CR 702.46b, Silverblade Paladin): the PARTNER's card.m_number, 0 = unpaired.
    // Set only on the permanent that HAS soulbond (the equipped_to pattern -- one side holds the
    // link). READ-TIME VERIFIED by SoulbondPartnerIndex: every read re-checks the partner is still
    // on the battlefield under the same controller, so there are ZERO detach sites to maintain and
    // a pair broken by the partner leaving is correct by construction. m_number is unique per copy
    // and never reused, so a stale value cannot re-resolve onto a different creature. Folded into
    // the sim key / transposition key gated on NONZERO, so every deck without soulbond keeps its
    // exact prior keys. NOT until-EOT -- it survives cleanup, so it is deliberately absent from
    // both cleanup resets and from AtCleanBoundary (see the Dominance.h note). Sits with the other
    // cold ints after the 2026-09-25 cache layout, outside the scan-hot first 192 bytes.
    int       paired_with          = 0;
    int       damage               = 0;    // reset each cleanup step
    int       temp_power_bonus     = 0;    // accumulated "until end of turn" boosts; reset each cleanup
    int       temp_tough_bonus     = 0;
    int       equipped_to          = 0;    // Equipment (Lightning Greaves): card.m_number of the
                                           // creature this Equipment is attached to; 0 = unattached.
                                           // Mirrors aura_attached_to, but an Equipment merely FALLS
                                           // OFF when its host leaves (CR 301.5c) -- the executor SBA
                                           // zeroes it; it is never sacrificed for a missing host.
    // Aura attachment (Bogles / hexproof-auras). For an Aura enchantment on the battlefield,
    // this is the card.m_number of the creature it enchants (0 = not an Aura / unattached).
    // A STABLE per-copy id is used deliberately rather than a `Permanent*` back-pointer: the
    // battlefield is a std::vector deep-copied per search node and reallocated on push_back, so a
    // raw pointer would dangle. (There WAS such a stub, `Permanent* attached_to`, never read by
    // anything; removed 2026-09-25 with the cache-layout pass.) The aura's power/
    // toughness/lifelink grant is applied to the creature with this m_number at the combat sites
    // (AuraBonusFor / CreatureHasLifelink, SpellEffects.h). Copied with the permanent.
    int       aura_attached_to     = 0;
    int       islandize_target    = 0; // Tide Shaper: linked land id while this creature remains
    CounterList counters;   // was std::vector<Counter>; see CounterList above for why
    // ---- COLD: per-card resources and display state; never touched by a whole-board walk -----------
    // Accumulated "when this creature dies this turn" damage owed to its controller from delayed
    // triggers (Searing Blood: 3 per copy). Two Searing Bloods on one creature leave 6 pending; it
    // all fires when the creature dies (CR 603.7). Reset each cleanup with damage.
    int       pending_death_trigger = 0;
    int       charge_counters      = 0;    // Aether Vial charge counter count
    int       verse_counters       = 0;    // Aria of Flame verse counter count
    // SAGA lore counters (CR 714). A Saga enters with one (CR 714.2a -- an as-enters replacement,
    // so chapter I fires on the turn it lands) and gains one after its controller's draw step
    // (CR 714.2b, the post-2022 timing printed on the card; pre-2022 Sagas said "at your precombat
    // main phase" -- the mtg-rules skill still quotes the OLD wording, but the printed oracle text
    // governs). Sacrificed once the final chapter has resolved (CR 714.4). Advanced by
    // AdvanceSagas() in BOTH worlds, and folded into the dominance key: a Saga on chapter I and the
    // same Saga on chapter III are DIFFERENT states, so omitting it would collide the memo.
    int       lore_counters        = 0;
    int       storage_counters     = 0;    // storage-counter land battery (Dwarven Hold, Mercadian
                                           // Bazaar): accumulated over idle turns; an untapped charged
                                           // storage land taps to burst {R} x storage_counters (zeroing
                                           // them), NOT sacrificed. See CardParams::storage_land.
    int       loyalty              = 0;    // Planeswalker loyalty (source of truth; the generic
                                           // Counter{Loyalty} entry is a display mirror for the
                                           // viewer badge). Set from loyalty_start on entry; only
                                           // changes via our own activations (the passive opponent
                                           // never attacks or damages a walker).
    int       ice_counters         = 0;    // Ice counters (Rimefeather Owl's {1}{S} activation is the
                                           // only source). Read ONLY by the snow helpers (IsSnowPermanent
                                           // under an ice_counters_are_snow source) and the
                                           // ice_counters_dont_untap untap gate -- both param-gated, so
                                           // it is inert (never inspected) for every other deck ->
                                           // byte-identical.
    int       age_counters         = 0;    // Cumulative upkeep (Varchild's War-Riders; CardParams::
                                           // cumulative_upkeep_opp_token): one added at each of the
                                           // controller's upkeeps, and the upkeep cost is paid once per
                                           // counter. Only read for a permanent whose card sets a
                                           // cumulative-upkeep param, so it is inert (never inspected)
                                           // for every other deck -> byte-identical.
    int       spore_counters       = 0;    // Spore counters (the Thallid family: CardParams::
                                           // spore_upkeep_self / spore_upkeep_each_fungus add them at
                                           // upkeep, spore_saproling_cost removes three to make a
                                           // Saproling). A DEDICATED int rather than a Counter{} entry,
                                           // deliberately: EffectivePower/EffectiveToughness iterate the
                                           // counters vector and are the hottest functions in the engine,
                                           // and this is THE deck with 40-token boards -- a Spore entry on
                                           // every Thallid would pay an extra iteration there for a value
                                           // that never changes P/T. Read ONLY under a spore_* param, so
                                           // it is inert (never inspected) for every other deck ->
                                           // byte-identical. FUTURE-DETERMINING (it decides how many
                                           // Saprolings a later turn yields), so it MUST be folded into
                                           // BuildSimKey and BoardSignature under a nonzero gate -- see
                                           // the storage-counter key-hole note in TurnSolver.cpp.
    int       fade_counters        = 0;    // Fade counters (Saproling Burst; CardParams::
                                           // fading_counters puts them on AS THE PERMANENT ENTERS,
                                           // one comes off at each of the controller's upkeeps, and
                                           // fade_saproling_cost removes one to make a token).
                                           // FADING COUNTS DOWN AND THE SACRIFICE IS ON FAILURE TO
                                           // REMOVE (CR 702.32), so Fading 7 takes SEVEN decrements
                                           // and is sacrificed on the EIGHTH upkeep. Same dedicated-
                                           // int rationale as spore_counters above (kept out of the
                                           // counters vector, which EffectivePower iterates), and
                                           // the same sim-key obligation -- it is FUTURE-DETERMINING
                                           // twice over: it decides how many activations remain AND
                                           // it IS the power and toughness of every token the
                                           // permanent has already made.
    int       created_by_number    = 0;    // Token PROVENANCE: the m_number of the permanent whose
                                           // ability created this token, or 0 for every token that
                                           // predates this field. Only Saproling Burst sets it, and
                                           // it is read at exactly two places -- the P/T refresh
                                           // when its source's fade counters change, and the
                                           // leaves-the-battlefield sweep that destroys "all tokens
                                           // created with this enchantment". Inert (never inspected)
                                           // for every other deck -> byte-identical.
    int       quest_counters       = 0;    // Quest counters (Beastmaster Ascension; CardParams::
                                           // quest_counter_per_attacker adds one per DECLARED attacker,
                                           // quest_anthem_threshold switches on the team pump at 7+).
                                           // Same dedicated-int rationale and the same byte-identity and
                                           // sim-key obligations as spore_counters above.
    int       hone_counters        = 0;    // Hone counters (Dwalin, Weaponmaster; CardParams::
                                           // hone_counters_on_enter_or_attack puts one on EACH
                                           // Equipment you control, attached or not, on Dwalin's
                                           // enter AND on its attack). Each grants +1/+0 to the
                                           // equipped creature -- the bonus is intrinsic to the
                                           // COUNTER, not to Dwalin, so it is summed inside
                                           // EquipBonusFor and is automatically right for any
                                           // future hone source. An UNATTACHED honed Equipment
                                           // banks the bonus and cashes it on a later equip.
                                           // Same dedicated-int rationale and the same byte-identity
                                           // and sim-key obligations as spore_counters above.
    // Brutal Cathar: "exile target creature an opponent controls UNTIL THIS CREATURE LEAVES THE
    // BATTLEFIELD." card.m_number of the exiled card, parked in GameState::exile; 0 = none. It
    // survives transformation (transforming is not leaving -- the Moonrage Brute face keeps it) and
    // is returned to the battlefield under its owner when this permanent leaves (ReturnLinkedExile).
    // Sits in the pad before copy_printed_name (sizeof unchanged). Folded NONZERO-gated.
    int       linked_exile_number  = 0;
    // TIME counters from VANISHING (CR 702.63; Keldon Marauders, CardParams::vanishing_counters): put AS
    // THE PERMANENT ENTERS at the universal enter cascade, one removed at each of the controller's
    // upkeeps (PerformUpkeepVanishing), sacrificed when the LAST one comes off. A dedicated int (the
    // fade_counters rationale: kept out of the counters vector EffectivePower iterates). FUTURE-
    // DETERMINING -- it decides which upkeep sacrifices the body (and fires its leave trigger) -- so it
    // is folded into every state key that carries fade_counters, NONZERO-gated so every other deck keeps
    // its exact prior key. Sits in the 8-byte slot before lens_imprinted_land (sizeof 328 -> 336, see
    // the Dominance.h note). Read only for a card with vanishing_counters -> inert elsewhere.
    int       time_counters        = 0;
    // P15 TIMESTAMPS for the layer-7b base-P/T sets (CR 613.7; RefreshTypeStatics): ts_stamp is this permanent's
    // timestamp as a SOURCE of a 7b set (Opalescence, Humility, Living Plane), ts_anim_stamp the timestamp of the Karn +1
    // effect applying TO it. 0 = unstamped. Stamped lazily by the refresh -- only while a 1/1-kind source or a Karn
    // animation is on the battlefield, so a game with Opalescence alone never writes one -- from
    // NextTypeStaticStamp: turn_number * 256 + a per-turn sequence above every live stamp, so within one process a
    // later entry is a larger stamp. After time_counters (no pad was left there: sizeof 336 -> 344, see the
    // Dominance.h note). NOT FOLDED into any key: it only orders 7b sets, whose result is the
    // card's P/T, which every key already folds (disclosed: two boards equal in P/T but with the opposite order of an
    // Opalescence and a Humility would merge, and diverge only when the newer one leaves).
    std::uint16_t ts_stamp         = 0;
    std::uint16_t ts_anim_stamp    = 0;
    // Gorgons (Sisters of Stone Death; implementer i4): a TARGETED BLOCKING REQUIREMENT on THIS creature -- the
    // card.m_number of the creature it "blocks this turn if able" (Sisters' "{G}: Target creature blocks Sisters of Stone
    // Death this turn if able", CR 509.1c). 0 = none. A full int (the source can be a token >= 1000 or a duel projection
    // >= 700000). Set only by ResolveMustBlockSelf (both worlds; a projection in the duel attacker's state, which is the
    // state every block declaration of that combat is computed in -- locally or through the split's exported state, so
    // it rides the duel wire); obeyed by ctrlblock::RequirementsObeyed / RulePlan / EnumerateDeclarations; cleared at
    // cleanup in lockstep with maze_shield_eot (GameEngine CleanupStep, the rollout's twin, the lookahead's resets). A
    // requirement naming an attacker that is not attacking is void (CR 509.1c: only the attacking creatures matter).
    // Sits in the 4-byte pad after ts_anim_stamp (offset 324, MEASURED with an offsetof probe): sizeof stays 344.
    // FUTURE-DETERMINING within the turn: folded NONZERO-gated beside maze_shield_eot in every state key. Never set for
    // any other deck -> byte-identical.
    int           must_block_source = 0;
    // WK-D1 DAUNTLESS BODYGUARD (docs/design/duel-idea-wk-engine.md): "As this creature enters, choose another creature you
    // control" -- the chosen creature's card.m_number, 0 = none (no choice made: goldfish, or nothing to choose). Set only
    // by EtbChooseGuardedCreature on a permanent with CardParams::as_enters_choose_guarded_creature, in a duel
    // (GuardChoiceLive). READ-TIME VERIFIED by GuardChosenIndex (still ours, still a creature), so zero detach sites. NOT
    // until-EOT (it survives cleanup). A full int: a projection's number is >= 700000. Folded NONZERO-gated, EXACT-MATCH,
    // into every key paired_with reaches, and on the duel wire (crossed like an Aura host). NO PAD WAS LEFT (the layout
    // is packed through must_block_source at 324, measured): sizeof 344 -> 352, and the 4 bytes after this member are
    // now pad (the next int member goes there for free). Never set for any other card -> every key byte-identical.
    int           guard_chosen     = 0;
    // THE PER-PERMANENT IMPRINT SLOT: the name of the card this permanent's optional imprint trigger exiled.
    // Extraplanar Lens: a land; P13 (CardParams::etb_imprint_hand_nonland / etb_imprint_instant_max_mv): the hand
    // card Semblance Anvil (any nonland card) or Isochron Scepter (an instant, MV <= 2) exiled. Empty means the
    // trigger was declined or its target was no longer legal. Every reader with Lens-only semantics also checks
    // the source's lens_imprint_land param, so the slot is shared; it is already folded into every state key,
    // the dominance fold, the interchangeability tests, DuelWire and the viewer JSON (exact-match state: two
    // otherwise identical imprint permanents with different imprints play differently). The name keeps its
    // historical spelling so none of those sites moves.
    InternedName lens_imprinted_land;
    // Sakashima's Protege (CardParams::enter_as_copy_of_entrant): when the enter swap replaced the
    // entering card with the copied permanent's PRINTED card (CR 706.2), this holds the PRINTED
    // name of the card that was cast ("Sakashima's Protege"). DISPLAY-ONLY: set at both worlds'
    // swap sites, read solely by the viewer's board serializer (JsonBattlefield emits it as
    // "printed") so a copy is distinguishable on the board -- without it two Protege-copies of
    // Boarding Party render as two more Boarding Parties and the player cannot find them
    // (user-reported 2026-09-03). Never read by game logic: the copy IS the copied card, and
    // per-copy identity already rides card.m_number. Empty for every non-copy permanent.
    InternedName copy_printed_name;

    int  EffectivePower()     const;
    int  EffectiveToughness() const;

    // Does this permanent currently have EVERY creature type? True only for a Mutavault-style land
    // animation (CR 205.3b, "with all creature types"), which is what lets ANY subtype lord reach it.
    // False for a typed animation (Gideon, Ally of Zendikar's +1 -> a Human Soldier Ally): that is a
    // creature, and an affects_all_creatures anthem like Benalish Marshal still pumps it, but a
    // Knight-only or Sliver-only lord must not.
    //
    // THE ONE PREDICATE for that question -- every lord/haste/count site passes this as its
    // `all_creature_types` argument. Do not re-derive it from is_animated inline: `is_animated` alone
    // is the older, conflated meaning, and the whole point of animated_printed_types is that the two
    // questions ("is it a creature?" and "does it have all creature types?") are no longer the same.
    bool AnimatedAllTypes() const { return is_animated && !animated_printed_types; }
    bool HasKeyword(Keyword keyword) const
    {
        return card.HasKeyword(keyword) || (keyword == Keyword::Indestructible && temp_indestructible)
            || (keyword == Keyword::Hexproof && temp_hexproof)    // P3
            || (keyword == Keyword::Deathtouch && temp_deathtouch);   // Gorgons: Reaper of the Wilds' {B}
    }

    // A permanent can attack if it is an untapped creature (or animated land) without
    // Defender that is not summoning sick (CR 302.6, CR 508.1).
    // Animated permanents (is_animated) always have haste from their animation effect.
    // For lord-granted haste (e.g. Cloudshredder Sliver), use CanAttackFull() in
    // SpellEffects.h which has access to the full battlefield.
    bool CanAttack() const
    {
        if (!card.IsCreature() && !is_animated)
        {
            return false;
        }
        if (tapped)
        {
            return false;
        }
        if (card.HasKeyword(Keyword::Defender))
        {
            return false;
        }
        if (is_animated) { return true; }   // animation grants haste
        return !(entered_this_turn || gained_control_this_turn) || card.HasKeyword(Keyword::Haste);
    }

    // A permanent can be tapped for an activated ability unless it is a summoning-sick
    // creature. Non-creatures are never affected by summoning sickness (CR 302.6).
    bool CanTap() const
    {
        if (!card.IsCreature())
        {
            return true;
        }
        return !(entered_this_turn || gained_control_this_turn) || card.HasKeyword(Keyword::Haste);
    }
    // Complete memberwise equality (the mana oracle shares identical boards; see BoardsEqual).
    bool operator==(const Permanent&) const = default;
};

inline int Permanent::EffectivePower() const
{
    int p = card.m_power.value_or(0) + temp_power_bonus;
    for (const Counter& c : counters)
    {
        if (c.type == Counter::Type::PlusOnePlusOne)  { p += c.count; }
        if (c.type == Counter::Type::MinusOneMinusOne) { p -= c.count; }
    }
    return p;
}

inline int Permanent::EffectiveToughness() const
{
    int t = card.m_toughness.value_or(0) + temp_tough_bonus;
    for (const Counter& c : counters)
    {
        if (c.type == Counter::Type::PlusOnePlusOne)  { t += c.count; }
        if (c.type == Counter::Type::MinusOneMinusOne) { t -= c.count; }
    }
    return t;
}
