#pragma once
#include "../core/GameState.h"
#include "../core/LiteralManaTaps.h"
#include "../core/AttackDefenders.h"
#include "../cards/CardDatabase.h"
#include "PlanContext.h"   // PlanTraits (ComputePlanTraits below); header is Action-free on purpose
#include "SearchBudget.h"
#include "../core/MadnessTypes.h"   // MadnessPin (Action's madness pin helpers)
#include "../core/EnvFlags.h"      // EnvOn (MTG_PUMP_HAND_CAP)
struct SuspendArrivalCtx;   // SpellEffects.h (the executor's suspended-tutor resolution node)
#include <chrono>
#include <functional>
#include <memory>
#include <limits>
#include <optional>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <unordered_map>

class TranspositionTable;  // per-decision SimulateToEnd memo (see TranspositionTable.h)
class GameLogger;         // ApplyLandSearchActs: the executor's logger (null in the rollout)


// A single atomic play the active player can make in a main phase. Unifies the
// formerly-separate action sources (hand cast, Aether Vial activation, Land's Edge
// discard, graveyard retrace) so enumeration, evaluation and execution each handle
// one collection rather than several parallel special cases.
//
// The valuation scalars (eval, direct_damage, ...) are populated by CollectActions
// at enumeration time and read by the subset evaluators; the apply/execute paths
// re-derive costs and effects from the card definition, so they ignore those fields.
// THE DURING-CAST SUB-DECISION PINS OF A BREAKPOINT CONTINUATION (2026-10-02).
// A plan's searched sub-decisions (which Ponder disposition, which tutor target, which ETB-dig card,
// ...) are PLAN-level pins, installed once for the OUTER plan's apply. A breakpoint continuation is
// itself a plan chosen from a list, but its pins were never installed: every sub-decision cast
// inside a continuation fell to the provider's heuristic pick -- a greedy choice inside the search
// window (USER HARD RULE 2026-09-30, docs/design/no-greedy-in-search-window.md). Measured cost:
// hinata s7007 gi75 lost a turn at d8 b0 because "Preordain -> Ponder, SHUFFLE" was inexpressible
// (the continuation's Ponder always took the heuristic's keep).
// Only the pins consumed WHILE the continuation's own casts resolve belong here. Whole-plan payment
// policy (tapmode / fresh-spend) and pins consumed after the apply (cleanup discard, Vial charge,
// combat triggers, Land's Edge, sweep) stay with the outer plan.
// It rides the committed line on the FIRST recorded action of the continuation (Action::cont_pins),
// so the executor's replay installs exactly what the search scored (ContPinScope, ContPinScope.h).
struct ContPins
{
    int etbdig     = -1;   // Plan::etbdig_choice
    int saga_ch1   = -1;   // Plan::saga_ch1_choice
    int ponder     = -1;   // Plan::ponder_choice
    int etbcounter = -1;   // Plan::etbcounter_choice
    int tutor      = -1;   // Plan::tutor_choice
    int scry       = -1;   // Plan::scry_choice (the continuation's own land drop)
    int bounce     = -1;   // Plan::bounce_choice (the continuation's own Karoo drop)
    std::vector<int> sac;  // Plan::sac_pins
    std::vector<int> land_search;   // Plan::land_search_pins (the continuation's own land searches)
    std::vector<int> champion;      // Prophets ETB choices inside a continuation
    std::vector<int> incinerator_targets;
    std::vector<int> reflect_targets;   // Plan::reflect_targets (the continuation's own sweeper's reflections)
    std::vector<int> look_top;      // Plan::look_top_pins (the continuation's own Risen Reef looks / orders)
    std::vector<int> dredge;        // physical graveyard card number per optional draw; 0 = normal draw
    int put_bounce = -1;   // Plan::bounce_choice as the put-Karoo pin (a Genesis Wave the continuation
                           // casts; PutBouncePinOf -- -1 when its own drop is the Karoo)
    int putback    = -1;   // Plan::putback_choice (a Brainstorm the continuation casts)
    int looktake   = -1;   // Plan::looktake_choice (a Dig Through Time the continuation casts)
    // Plan::mihail_pay_choice: the continuation's OWN optional cast-trigger payments (Leaf-Crowned Visionary's
    // pay {G} to draw, Emperor Mihail II's pay {1}), one bit per trigger of ITS casts in resolution order. Unlike
    // the thread-local pins above it lives in GameState (scripted_mihail_pay_choice + its ordinal), so
    // ContPinScope installs it on the state it is handed (LOCKSTEP #21, docs/design/rollout-executor-lockstep.md).
    MihailPayChoices mihail;
    // Plan::cast_trigger_target_choice: the continuation's OWN per-instance cast-trigger tuple (Raggadragga's untap-pump,
    // Hullbreaker / Brinelin bounces, Venser's emblem, Aether Channeler's modes). AppendSubdecisionAxes fans it inside a
    // continuation derivation (cont_axes_only), but until Flicker fix 25 no scope installed it, so every such variant
    // resolved on the OUTER pin's leftover digits -- an inert duplicate of the base continuation, i.e. the front picked
    // inside the search window. Installed at the continuation's own ordinal (its digit 0 = its first instance), as the
    // executor's searched re-solve installs a re-solve plan's tuple (adopt_resolve_post_apply).
    std::int64_t cast_trigger = -1;
    bool Any() const
    {
        return etbdig >= 0 || saga_ch1 >= 0 || ponder >= 0 || etbcounter >= 0 || tutor >= 0
            || scry >= 0 || bounce >= 1 || !sac.empty() || !land_search.empty() || put_bounce >= 1
            || putback >= 0 || looktake >= 0 || !look_top.empty() || !dredge.empty() || !incinerator_targets.empty()
            || !reflect_targets.empty()
            || !champion.empty() || mihail.IsPinned() || cast_trigger >= 0;
    }
};

struct ObservedBreakpointFrame;
struct PlanTrailFlips;   // SpellEffects.h (Morph INT-6: the plan's trail flips, TurnSolver::PlanTrailFlipsFor)

// The line hold a recorded continuation cast was paid under (Action::rec_line_hold).
struct LineHoldStamp
{
    ManaCost unpaid;               // g_line_unpaid_cost
    bool     opens_unseen = false; // g_line_opens_unseen
    // ...and the line-keep rung's seed in force (MTG_CONT_LINE_KEEP): g_line_reducer_credit, g_line_noncreature_mv,
    // g_line_keep_bound. keep_set = stamped at a cast (the replay installs it then); false on a land's float demand.
    bool     keep_set = false;
    int      keep_credit = 0;
    int      keep_nc_mv = 0;
    int      keep_bound = 0;
    // ...and the sequence in force (MTG_CONT_LINE_SEQ; g_line_seq): a shared copy of its list, the cursor before the
    // cast's own step, and whether it was still valid. seq_set = a sequence was bound (else the replay binds none).
    bool     seq_set = false;
    bool     seq_valid = false;
    int      seq_next = 0;
    std::shared_ptr<const std::vector<Action>> seq;
};

struct Action
{
    enum class Kind
    {
        CastFromHand,        // cast a spell from hand
        CastFromGraveyard,   // Retrace: cast from graveyard, discarding a land as an additional cost
        ActivateVial,        // Aether Vial: put a creature from hand onto the battlefield
        DiscardToLandsEdge,  // discard `discard_lands` lands from hand to a Land's Edge for damage
        PlayLand,            // play `card_name` as the turn's land drop (recorded in a draw
                             // breakpoint so commit-the-line replay reproduces a land revealed
                             // and played post-draw, e.g. a Light Up the Stage land)
        DigDraw,             // activate a surplus-land card-draw ability to dig toward action
                             // (Treasure Hunt): cycle a land from hand (dig_sacrifice=false) or
                             // {cost},{T},Sacrifice a land in play (dig_sacrifice=true). Draws one
                             // card, then re-solves the phase exactly like a DrawUntilNonland draw
                             // engine, so a dug Treasure Hunt is cast the same turn.
        Suspend,             // Lotus Bloom "Suspend 3-{0}": pay {0} and move card_name from hand to
                             // Player::suspended_cards with three time counters (arrives turn+3). NOT
                             // a cast; adds no storm, no mana this turn. hand_index = the card's hand
                             // slot. cost = {0}. Emitted only when suspend_time_counters > 0.
        SacForMana,          // Lotus Bloom "{T}, Sacrifice: add 3 of one color": tap + SACRIFICE the
                             // battlefield source (sac_source_id = its card.m_number) and float
                             // ritual_float mana of chosen_float_color into state.floating_mana. cost
                             // = {0} (the cost is tap+sac). Emitted only when sac_for_mana_amount > 0;
                             // one variant per candidate colour (mutually exclusive per source).
        TapForTokens,        // Krenko, Mob Boss "{T}: Create X 1/1 Goblins, X = Goblins you control":
                             // tap the source (sac_source_id = its card.m_number); at apply, create
                             // (controlled matching-subtype permanents) tokens. cost = {0} (tap only).
                             // Emitted only when tap_creates_tokens_per_controlled_subtype is set.
        TapMillToughness,    // Phenax grants each controlled creature {T}: target player mills
                             // cards equal to current toughness. sac_source_id is the creature;
                             // player_target is 0 (self) or 1 (opponent).
        PharikaExile,       // {B}{G}: creature card in either graveyard -> owner Snake token
        BronzePut,          // {2}{R}: red/artifact creature from hand -> end-step sacrifice
        BankManaTap,        // Kruphix: optional mana-source tap before a phase boundary
        SacCreatureOutlet,   // Skirk Prospector / Siege-Gang / Pashalik: pay sac_creature_cost + Sacrifice
                             // one controlled creature with sac_creature_requires_subtype (sac_source_id),
                             // then apply the outlet payload (float mana / face damage / create tokens).
                             // The sacrificed creature fires OnCreatureDies. cost = sac_creature_cost.
        Channel,             // Twinshot Sniper "Channel -- {1}{R}, Discard this: 2 damage to any target":
                             // a from-HAND ability. Pay channel_cost + discard card_name (hand_index) ->
                             // channel_damage to the opponent face. cost = channel_cost.
        GarthActivate,       // Garth One-Eye: tap Garth (sac_source_id), choose the un-chosen name
                             // carried on tutor_target, conjure + CAST the copy as the ability
                             // resolves. cost = the copy's mana cost (Braingeyser: {U}{U} + the
                             // auto-maxed X as generic, X on chosen_x). One per Garth per plan.
        ActivateLoyalty,     // Planeswalker: activate loyalty ability #loyalty_ability of the walker
                             // (sac_source_id = its card.m_number). cost = {0} (the cost is the
                             // loyalty delta, paid inside ApplyLoyaltyAbility). One per walker per
                             // plan (exclusivity clause) and per turn (loyalty_activated_this_turn).
        Equip,               // Lightning Greaves: pay equip_cost_generic (as a.cost; {0} for Greaves)
                             // and attach the Equipment (sac_source_id = its card.m_number) to a
                             // controlled creature (sac_victim_id = the host's card.m_number).
                             // Sorcery-speed; variants of one Equipment are mutually exclusive per
                             // plan via the shared sac_source_id.
        GraveyardReturnAbility, // Haven of the Spirit Dragon: "{2}, {T}, Sacrifice this land: Return
                             // target Dragon creature card from your graveyard to your hand." Pay
                             // gy_return_cost (a.cost) + tap and SACRIFICE the source (sac_source_id
                             // = its card.m_number); the chosen target rides tutor_target, with one
                             // Action per distinct legal graveyard card NAME so the search picks
                             // among them (and the viewer shows them all) rather than taking the
                             // first match. One activation per source per plan (shared sac_source_id).
        GraveyardPlayAbility, // Kaldring, the Rimestaff: "{T}: You may play target snow permanent
                             // card from your graveyard this turn. If you do, it enters tapped."
                             // Tap the source (sac_source_id = its card.m_number, NOT sacrificed);
                             // the chosen target rides tutor_target with one Action per distinct
                             // legal graveyard NAME (the Haven convention). a.cost = the played
                             // card's OWN mana cost for a NONLAND (paid by the caller); a LAND
                             // costs no mana but consumes the turn's land drop (checked at
                             // enumeration AND re-checked at apply -- stranded = full no-op).
                             // The enters-tapped rider is applied inside the shared
                             // ApplyGraveyardPlayAbility. One activation per source per plan
                             // (shared sac_source_id exclusivity).
        GraveyardExileAbility, // Deathrite Shaman abilities 2/3: pay the colored cost ({B}/{G}) + tap
                             // the source (sac_source_id = its card.m_number), exile the first
                             // matching graveyard card, then drain 2 (gy_exile_mode 1) or gain 2
                             // (gy_exile_mode 2). Mutually exclusive with the source's mana tap via
                             // the shared {T} (the apply is a no-op if the source is already tapped).
        AttachAllEquipment,  // Balan, Wandering Knight "{1}{W}: Attach all Equipment you control to
                             // Balan": pay attach_all_equipment_cost (a.cost), then route EVERY
                             // controlled Equipment not already on Balan through the shared
                             // ApplyEquip (so Grafted Wargear's re-host sacrifice fires
                             // identically to a normal Equip; equip costs are BYPASSED -- this is
                             // an attach, Colossus Hammer's {8} is irrelevant). sac_source_id =
                             // Balan's card.m_number. No tap, usable while summoning-sick,
                             // instant-speed collapsed to the main phase (approved). One per Balan
                             // per plan; gated on >= 1 equipment not already attached to him.
        PutFromHandAbility,  // Stoneforge Mystic "{1}{W}, {T}: put an Equipment card from your hand
                             // onto the battlefield": pay tap_put_from_hand_cost (a.cost) + tap
                             // the source (sac_source_id, CanTapNow -- summoning-sick gated). The
                             // named hand card (card_name = the put card, tutor_target unused)
                             // enters UNATTACHED through the shared enter cascade (Puresteel's
                             // draw fires). One variant per distinct matching hand card name,
                             // mutually exclusive per source via sac_source_id.
        JitteModeAbility,    // Umezawa's Jitte's non-combat modes (user-directed 2026-08-13):
                             // remove one charge counter from the Jitte (sac_source_id) for
                             // gy_exile_mode 1 = "target creature gets -1/-1 until end of turn"
                             // (sac_victim_id = the target creature's card.m_number; kills a
                             // toughness-1 spawn via the SBA) or mode 2 = "you gain 2 life".
                             // cost = {0} (the cost is the counter). The +2/+2 pump mode is NOT
                             // this action -- it is spent inside combat (JitteDamageMath).
        ActivateRevealTop,   // Call of the Wild "{2}{G}{G}: Reveal the top card of your library. If
                             // it's a creature card, put it onto the battlefield. Otherwise, put it
                             // into your graveyard." sac_source_id = the enchantment; chosen_x = the
                             // searched activation COUNT K (cost pre-scaled to K x the printed
                             // activation cost). Applied in the trailing pass (after main casts,
                             // pre-combat), K sequential reveals per action (clairvoyant top).
        ActivatePump,        // A MAIN-PHASE activated pump whose cost the combat-time firebreathing
                             // converter cannot price. sac_source_id = the source; chosen_x = the
                             // activation COUNT K (cost pre-scaled to K x the unit cost, the Call
                             // of the Wild pattern); gy_exile_mode selects the shape:
                             //   1 = SELF pump with a DISCARD rider (Burning-Fist Minotaur
                             //       "{1}{R}, Discard a card: this gets +2/+0"). Not left to
                             //       ApplyFirebreathing because its greedy damage-per-mana ratio
                             //       cannot price a CARD -- and in this deck an emptied hand is
                             //       itself a payoff (Neheb's hand-size anthem), so the tradeoff
                             //       is exactly the kind of judgment the search must own.
                             //   2 = TEAM pump that also grants HASTE (Sethron, Hurloon General
                             //       "{2}{B/R}: Minotaurs you control get +1/+0 and gain menace
                             //       and haste"). Haste has to land BEFORE attackers are declared,
                             //       which a combat-time converter structurally cannot do.
                             // The mana-only half of a team pump stays in ApplyFirebreathing too
                             // (leftover combat mana); activating both is legal -- the ability is
                             // repeatable -- and no mana is double-spent.
        AnimateLand,         // Mutavault "{1}: This land becomes a 2/2 creature with all creature
                             // types until end of turn." sac_source_id = the land; cost =
                             // animate_cost. HUMAN PLAY ONLY: autonomously this is a greedy
                             // post-cast mana sink (AnimateLandsShared) that fires whenever there is
                             // spare mana, which is fine for the AI but leaves a human unable to ask
                             // for it OR to decline it -- the ability had no plan action at all, so
                             // no verb, no board affordance, nothing (user report #1). Applied in the
                             // trailing pass, pre-combat, so the animated land can attack.
        TapForTokenPay,      // Sliver Hive "{5}, {T}: Create a 1/1 colorless Sliver creature token.
                             // Activate only if you control a Sliver." sac_source_id = the land;
                             // cost = tap_token_cost. Same story and same fix as AnimateLand above:
                             // ActivateTapTokensShared spends spare mana on it greedily and a human
                             // could neither request nor refuse it.
        UntapCreature,       // Wirewood Lodge "{G}, {T}: Untap target Elf." sac_source_id = the
                             // land; cost = untap_creature_cost. Applied in the trailing pass:
                             // taps the source and untaps the highest-yield TAPPED matching
                             // creature (disclosed weakly-dominant auto-target); a no-op (cost
                             // unpaid) when the source is tapped or no matching creature is tapped.
                             // sac_victim_id != 0: the RETOKEN variant (2026-12-06) -- untap THAT
                             // tap-token Elf (Imperious Perfect), which then makes its token again;
                             // cost = the Lodge's + the token's (CanApplyUntapCreatureRetoken).
        ActivateBlink,       // Eldrazi Displacer "{2}{C}:" / Emiel the Blessed "{3}:" -- exile
                             // another target creature and return it. sac_source_id = the outlet,
                             // sac_victim_id = the blinked creature (a real search axis: one
                             // variant per legal target), chosen_x = how many times.
                             //
                             // UNLIKE every other K-count activation (ActivateRevealTop,
                             // ActivatePump), `cost` is ONE activation, NOT K pre-scaled -- because
                             // this loop is SELF-FUNDING: blinking a Peregrine Drake untaps five
                             // lands, so iteration k+1 is paid for by iteration k. Pre-scaling
                             // would price a 20-iteration go-off at 20x its entry cost and prune
                             // the only line the deck wins with. The apply loop pays per iteration
                             // and BREAKS when one cannot be paid, so a K the board cannot sustain
                             // costs plan-ranking quality, never phantom mana or a phantom win.
        ActivatePermAbility, // "{cost}, {T}: <effect>" on a permanent you control (and the Clue
                             // token's tap-free "{2}, Sacrifice this: Draw a card").
                             // sac_source_id = the source; ability_mode selects which effect:
                             // Shivan Gorge's damage, Conservatory/Kitchen's investigate,
                             // Mariposa's draw, a Clue's sacrifice-to-draw.
        ActivatePod,         // Birthing Pod "{1}{G/P}, {T}, Sacrifice a creature: search for a
                             // creature with MV exactly 1 more, put onto the battlefield, shuffle.
                             // Only as a sorcery." sac_source_id = the Pod, sac_victim_id = the
                             // sacrificed creature (a real searched axis: one variant per
                             // equivalence-classed victim), tutor_target = the fetched name (one
                             // variant per legal MV+1 library name, plus the no-fetch sentinel
                             // "(no fetch)" -- saccing with nothing to get is legal and can be the
                             // play when the death itself is the payoff). cost = pod_activation_cost;
                             // the {T} bounds it to one activation per Pod per untap.
        GraveyardExileGrow,  // Scavenging Ooze "{G}: Exile target card from a graveyard. If it was
                             // a creature card, +1/+1 counter + gain 1 life." REPEATABLE (no {T});
                             // sac_source_id = the Ooze, tutor_target = the exiled graveyard card
                             // NAME (a searched choice -- exiling own creatures strips Reveillark
                             // targets, so it is not fungible; one action per distinct name).
                             // cost = gy_exile_grow_cost per activation.
        ComboRoute,          // THE MECHANICAL COMBO OFF ROUTE (EdfComboRouteApply): one standalone action,
                             // emitted only when its trial on this board kills; the apply is all-or-nothing.
        Eternalize,          // Timeless Witness "Eternalize {5}{G}{G} ({5}{G}{G}, Exile this card from
                             // your graveyard: Create a token that's a copy of it, except it's a 4/4
                             // black Zombie Human Shaman with no mana cost. Eternalize only as a
                             // sorcery.)" A GRAVEYARD activation with no battlefield source: card_name
                             // = the graveyard card, hand_index = -1, cost = eternalize_cost. The
                             // token's own ETB fires (FireOwnEtbTriggers, unpinned -> the provider's
                             // graveyard pick / the human's dig chooser). Appended LAST.
        AttachAllFreeEquipment, // "Attach every FREE, UNATTACHED Equipment you control to one host"
                             // -- ONE action covering N attaches. sac_victim_id = the host,
                             // sac_source_id = 0 (all variants share ONE mutual-exclusion family:
                             // attaching everything to A and then to B is just "to B"), cost = {0}
                             // by construction. NOT Balan: this has no source permanent and no
                             // printed ability behind it, so it may never bypass an equip cost --
                             // every bundled piece must already cost {0} (Puresteel metalcraft),
                             // re-checked per piece AT APPLY, and a piece that stopped being free
                             // is simply skipped.
                             //
                             // EMITTED ONLY UNDER HumanPlayActive(). It exists because N
                             // independent equip digits can never all fit the viewer's plan-space
                             // bound -- 14 loose pieces x ~4 hosts is 4^14 against 65,536 -- so the
                             // valve must drop equip groups and "every action is reachable one
                             // click at a time" stops being true (USER 2026-10-02: *"I can't equip
                             // various equipment"*, then *"Maybe equip all free to x"*). One group
                             // of (1 + hosts) members replaces that product. Autonomous play needs
                             // none of this: it already collapses mass-equipping greedily
                             // (AUTO-EQUIP, which itself stands down under human play), so the
                             // human-play gate keeps the search byte-identical BY CONSTRUCTION
                             // rather than by measurement.
        AuraSwap,            // Arcanum Wings "Aura swap {2}{U}: Exchange this Aura with an Aura card in
                             // your hand" -- the MAIN-PHASE window (the in-combat one is the
                             // Plan::combat_aura_swap_choice pin). sac_source_id = the swap
                             // permanent's card.m_number; card_name = the hand Aura brought in
                             // (hand_index -1, resolved by name at apply); cost = aura_swap_cost.
                             // Resolved by the shared ApplyAuraSwap (executor + rollout). One per
                             // swap permanent per plan (a swapped Wings is back in hand), mutually
                             // exclusive via sac_source_id. WHICH Aura: the provider's damage-max
                             // pick (USER ruling 2026-10-05, proven against MTG_AURA_SWAP_BRANCH);
                             // human play offers every legal Aura. Appended LAST.
        ActivateUntap,       // ACTIVATED UNTAPPERS (AccomplishedAlchemist chunk C2a): Crab Umbra
                             // (shape 1, "{2}{U}: Untap enchanted creature"), Galvanic Alchemist's
                             // soulbond grant (2, "{2}{U}: Untap this creature" on both halves of
                             // the pair), Staff of Domination (3, "{3}, {T}: Untap target creature",
                             // its "{1}: Untap this artifact" paid ahead of each repeat while it is
                             // tapped) and Seedcradle Witch (4, "{2}{G}{W}: target creature gets
                             // +3/+3 until end of turn. Untap that creature."). gy_exile_mode = the
                             // shape (ActivatedUntapShape), sac_source_id = the ability's source,
                             // sac_victim_id = the TARGET (a searched axis: one variant per legal
                             // creature -- never an auto-pick), chosen_x = how many activations
                             // (DecisionProvider::UntapActivationCounts). `cost` is ONE activation,
                             // the ActivateBlink convention: untapping a mana creature refunds its
                             // yield, so the loop is self-funding and the shared resolver
                             // (ApplyActivatedUntap, both worlds) pays per activation and stops at
                             // the first it cannot pay. Applied in the trailing pass.
        Unearth,             // UNEARTH (CR 702.84a; CardParams::unearth_cost -- Hellspark Elemental):
                             // "{cost}: Return this card from your graveyard to the battlefield. It
                             // gains haste. Exile it at the beginning of the next end step or if it
                             // would leave the battlefield. Unearth only as a sorcery." A GRAVEYARD
                             // activation, not a cast: card_name = the graveyard card, hand_index = -1,
                             // sac_source_id = that copy's m_number (the fold's source key; copies are
                             // interchangeable, so equiv_tag folds them to a canonical prefix and a
                             // plan may unearth k of n), cost = unearth_cost. Resolved by the shared
                             // ApplyUnearth in the trailing pass of both worlds. Appended LAST.
        CompanionToHand,     // Kaheera: pay {3} at sorcery speed, consume the chosen sideboard
                             // copy and put it in hand. chosen_x=1 also casts it in this main phase;
                             // that compound line is searched alongside the hand-only option.
        MainPreparation,     // Internal recorded continuation: owned priority prefix, never a menu action.
    };

    // ActivatePermAbility sub-mode. Defined in the CORE layer (core/Permanent.h) because the shared
    // resolver ApplyPermAbility takes it and core must not depend on ai; aliased here so call sites
    // read as Action::AbilityMode. A named enum rather than a reused gy_exile_mode int so the plan
    // signature and the family key read as what they are.
    using AbilityMode = PermAbilityMode;

    // The three name fields are InternedName, not std::string (2026-08-12): an Action is copied,
    // moved, sorted and destroyed ~10 per plan x 113M plans in a 60-game Mirrorwing label batch,
    // and any name over the 15-char SSO limit ("Mirrorwing Dragon", "Goblin Instigator") made
    // EVERY such copy heap-allocate -- Action/Plan churn was ~1/3 of a heavy phase-A game's gdb
    // samples. InternedName is one pointer: trivially copyable, no alloc, no dtor work; every
    // read site sees the same text via the implicit const std::string& conversion (comparisons /
    // streaming / .empty()/.c_str() covered in NameRegistry.h). Byte-identical: values unchanged,
    // and no site orders by the POINTER (the one lexicographic sort compares .str()).
    Kind        kind           = Kind::CastFromHand;
    // VAMPIRES B (2026-10-18): Captivating Vampire's SEARCHED TAP SET -- the interned id of the
    // identity-folded five-body multiset an ActivatePermAbility TapSubtypeSteal taps (StealTapSpec,
    // SpellEffects.h; the target rides enchant_target). 0 = none / unpinned (human play asks). Placed
    // HERE, in the 4-byte hole after `kind`, so sizeof(Action) stays 480. The id's VALUE depends on
    // interning order, so every key folds its CONTENT (StealSpecFold), never the id.
    int         steal_spec     = 0;
    InternedName card_name;            // source card (creature name for ActivateVial)
    int         hand_index     = -1;   // hand index of the source/creature at enumeration time
    // INTERCHANGEABLE-SOURCE FOLD (MTG_FOLD_ACT_SOURCES). Nonzero = this activation's source was
    // PROVED at enumeration time to be indistinguishable from any other source carrying the same
    // tag, so the subset enumerator may treat "which copy taps" as settled and explore only how
    // MANY tap. 0 = never fold (the default, and what every action that is not a proved-plain
    // ActivatePermAbility carries). USER 2026-09-09: "It doesn't matter whether you tap Scrying
    // Sheets 1, 2, 3 or 4 first. They are interchangeable" -- AND the constraint that makes it a
    // TAG rather than a name match: "in other decks they may not be interchangeable due to land
    // auras or other effects. It is because there are none of those in the lands or in the deck
    // that this works." So interchangeability is a per-decision PROPERTY OF THE STATE, computed by
    // ActivationEquivTag, never an assumption from the card's identity.
    int         equiv_tag     = 0;
    // This action's ordinal within its equivalence class (0-based, enumeration order), assigned by
    // FinalizeFoldTags. The enumerator admits only the CANONICAL PREFIX of each class -- ords
    // 0..k-1 -- so "which k of the n copies" stops being a decision while "how many" stays fully
    // expressible. Stored rather than re-derived because the check runs per enumerated SUBSET:
    // with the hand-cast half of the fold most candidates carry a tag, and rescanning every earlier
    // candidate to find the class predecessors would cost more than the fold saves.
    int         equiv_ord     = 0;
    ManaCost    cost;                  // effective mana cost (enumeration feasibility only)
    bool        sacrifice_land = false;// additional cost: sacrifice a land (e.g. Shard Volley)
    int         discard_lands  = 0;    // Retrace = 1; for DiscardToLandsEdge = lands to discard
    int         vial_bf_index  = -1;   // ActivateVial: battlefield index of the tapped Vial
    bool        dig_sacrifice  = false;// DigDraw: true = sacrifice a land in play (sac-draw, e.g.
                                       // Fiery Islet); false = cycle a land from hand (e.g. Lonely
                                       // Sandbar). card_name = the source land; cost = its
                                       // cycling_cost / sacrifice_draw_cost.
    // Kind::PlayLand ONLY -- the land sub-decisions the SEARCH made, carried across the
    // record/replay boundary so commit-the-line reproduces the land it actually played.
    //
    // WHY THESE EXIST. bp_play_searched_land plays a continuation's land with the plan's FULL
    // triple (fetch_target, land_face, rad_mode) and used to record only `card_name`; AIEngine's
    // replay_recorded then replayed it as `TryPlaySpecificLand(state, a.card_name)` -- front face,
    // no fetch target, default rad. Every OTHER land-play site in the executor passes the triple
    // (`plan.land_face` / `extra.land_face`); this one path silently dropped it. The searched land
    // and the replayed land were then DIFFERENT LANDS, and anything the search bought with the
    // difference was unpayable on replay.
    //
    // MEASURED: auras gi20 / gi428. The search played Branchloft Pathway's BACK face (Boulderloft,
    // {W}) and recorded a Hyena Umbra {W} cast behind it; replay played the FRONT face ({G}), so
    // the recorded cast stranded in hand. The committed line predicted a T4 kill at opp -3, the
    // realised turn dealt 9 less and won on T5 -- and no depth or budget recovered it, because
    // nothing about it is a search-effort problem. See docs/design/auras-put-in-hand-turn-loss.md.
    InternedName land_face;             // MDFC face the search chose ("back" = the back face)
    InternedName land_fetch_target;     // fetchland: the searched library target
    int         land_rad_mode  = -1;    // LandPlayOptions::rad_mode as the search chose it
    // ...and the land's SOURCE ZONE (Plan::land_from_top, Courser of Kruphix): the library TOP rather
    // than a hand copy. Same reason as the three above -- the record must carry the WHOLE land choice,
    // or the replay plays a hand copy the search never played.
    bool        land_from_top  = false;
    int         land_exile_number = 0; // exact native-exile land; mutually exclusive with top
    bool        cast_from_top  = false; // This cast uses the exact current library top, not a hand copy.
    int         cast_card_number = 0;  // physical source when top/permission variants require exact identity
    int         free_mana_source_number = 0; // One with the Multiverse's physical permanent; no global credit.
    int         exile_cast_source_number = 0; // Exact native-exile object with a live per-card grant.

    bool        alt_cost       = false;// CastFromHand via an alternative cost (Invigorate /
    bool        awaken         = false; // Part the Waterveil: alternative mana cost and target land.
                                       // Skyshroud Cutter / Reverent Silence): pay no mana and
                                       // instead make the opponent gain alt_lifegain life (-> that
                                       // much damage with Tainted Remedy). cost is empty.
    int         alt_lifegain   = 0;    // opponent lifegain paid as the alt cost (see alt_cost)
    InternedName tutor_target;          // CastFromHand of a tutor: the specific library card to
                                       // fetch. When the heuristic is UNSURE, CollectActions emits
                                       // one variant per candidate (same hand_index -> mutually
                                       // exclusive) so the search picks; one variant when it is
                                       // sure. Empty for non-tutors (PerformTutor falls back to
                                       // the heuristic's top pick).
    AbilityMode ability_mode   = AbilityMode::None;  // ActivatePermAbility sub-mode; None elsewhere
    int         ritual_float   = 0;    // Hinata combo: gross floating mana this cast adds when it
                                       // resolves (Reality Spasm refloat / Irencrag burst), stamped
                                       // at enumeration (CollectActions, where the def is in hand)
                                       // so Solve/EnumeratePlans credit it WITHOUT a per-node card
                                       // lookup. 0 for every non-ritual action (all other decks).
    ManaPool    rock_mana;             // Same-turn mana-rock ramp: the mana a non-creature mana rock
                                       // (Sol Ring -> {C}{C}) taps for once cast, stamped at
                                       // enumeration so Solve/EnumeratePlans credit it (by real
                                       // colour) toward the rest of the subset. Total()==0 for every
                                       // non-rock action. See RockRampEnumEnabled.
    int         chosen_x       = 0;    // CastFromHand of an {X} spell: the X value chosen at
                                       // enumeration. The provider (XCandidates) narrows the X
                                       // range; CollectActions emits one variant per candidate
                                       // (sharing hand_index -> mutually exclusive) so the search
                                       // picks. cost already includes the X generic; chosen_x is
                                       // carried so the cast (rollout AND executor) scales the
                                       // effect (X damage) identically. 0 = not an X spell.
    int         splice_count   = 0;    // Desperate Ritual "Splice onto Arcane {1}{R}": the SEARCHED
                                       // number of OTHER splice_onto_arcane copies revealed + spliced
                                       // onto THIS base cast (0..#other copies in hand). CollectActions
                                       // emits one variant per k (sharing hand_index -> mutually
                                       // exclusive) so the search picks. cost AND float are scaled by
                                       // (k+1) at enumeration (a.cost/a.ritual_float) and re-scaled
                                       // IDENTICALLY at apply (rollout apply_one + executor
                                       // CastSpellFromHand/EffectHandler) off this same k -> lockstep.
                                       // The spliced copies STAY IN HAND (never removed) -> reusable.
                                       // 0 for every non-splice action (all other decks). A per-plan
                                       // legality guard (SubsetHasIllegalSplice) rejects the physically
                                       // impossible over-splice combinations.
    InternedName chosen_float_color;    // The REUSABLE "N mana of one CHOSEN colour" dimension
                                       // (Lotus Bloom's SacForMana; Apex of Power's "add ten of one
                                       // colour" will reuse it). CollectActions emits one plan VARIANT
                                       // per candidate colour ("W"/"U"/"B"/"R"/"G"); the chosen colour
                                       // is stamped here and read at resolution by AddChosenColorFloat
                                       // (which routes to state.floating_mana.<colour>). Empty = no
                                       // chosen-colour float (every non-Lotus/Apex action).
    int         sac_source_id  = 0;    // SacForMana: the sacrificed battlefield source's card.m_number
                                       // (a stable per-instance id). Used to keep the colour variants
                                       // of ONE source mutually exclusive in the subset enumeration
                                       // (you can sac a given Lotus only once). 0 for every other kind.
                                       // TapForTokens / SacCreatureOutlet: the OUTLET permanent's id
                                       // (Krenko / Skirk / Siege-Gang / Pashalik).
    int         sac_victim_id  = 0;    // SacCreatureOutlet: the sacrificed creature's card.m_number
                                       // (the chosen Goblin fed to the outlet). 0 for every other kind.
    // HAND GO-OFF (MTG_EDF_HAND_GOFF): an ActivateBlink whose source and/or target is a card the
    // SAME PLAN casts. bit0 = the outlet (card_name / sac_source_id) must be cast in this plan,
    // bit1 = the payload (victim_name / sac_victim_id) must be. Zero for every other action, so the
    // subset rule that reads it (SubsetHasStrandedHandBlink) is inert unless a hand go-off was
    // emitted. The apply re-resolves either piece BY NAME when its number is not on the battlefield
    // (the cast may have taken a different copy of the same name -- the hand-Pod precedent).
    int         needs_cast_mask = 0;
    InternedName victim_name;           // ActivateBlink: the payload's name (for the re-resolve).
                                       // ALSO a discard-cost SacCreatureOutlet's SAME-PLAN victim
                                       // (Falkenrath Pit Fighter, needs_cast_mask bit1): a Vampire the
                                       // plan itself casts / Vial-puts, resolved by name at apply.
    // VAMPIRES A2 (2026-10-18): the SEARCHED DISCARD of a discard-cost activation -- Falkenrath Pit
    // Fighter (SacCreatureOutlet with sac_outlet_discard_cost), Stromkirk Condemned (ActivatePump mode
    // 4), the Blood token (ActivatePermAbility BloodDraw). The NAME of the hand card discarded: one
    // variant per DISTINCT name (two Swamps are one variant -- a sound identity fold), so the search,
    // not a ranking, decides which card goes (it decides whether a Bloodghast returns, which land stays,
    // and -- cluster A1 -- whether a madness creature is cast). Empty = unpinned: asked at resolution
    // (human play only; an unpinned autonomous apply inside the window is counted and must read 0).
    // FOLDED into plan_signature / ActionFoldSig / BpCandFingerprint / PlanDomKey (gated on non-empty,
    // so every other deck keeps its exact keys) -- a sub-decision missing from the signature silently
    // collapses to the first variant (the Gamble tutor_target lesson). The ONLY 8-byte field the A2
    // work adds: sizeof(Action) 472 -> 480 (no padding hole holds a pointer; measured 2026-10-18).
    // Cluster A1 adds its madness pin beside it (design_A1 §2.5: madness_choice / conv counts / mv).
    InternedName discard_name;
    int         sac_count      = 1;    // SacCreatureOutlet: how many creatures this activation sacs.
                                       // 1 (default) = the single-victim action (uses sac_victim_id).
                                       // >1 = the multi-sac BURST (Siege-Gang saccing the swarm for
                                       // sac_count*damage lethal): the apply loops the canonical victim
                                       // pick sac_count times; cost/direct_damage are pre-scaled by k.
    bool        pooled_sac     = false; // MTG_SAC_OUTLET_POOL: this SacForMana is one COUNT variant of
                                       // a POOLED family (N >= 2 interchangeable outlets collapsed onto
                                       // the oldest one's sac_source_id). Read only by
                                       // CollectMultiVariantSacSources, which groups count-variants of a
                                       // pooled family but must NOT group an ordinary source's
                                       // single-sac + burst pair -- those also differ in sac_count, and
                                       // grouping them reordered goblins' enumeration (14 d0 games, 11
                                       // worse). False for every action while the lever is off.
    // VAMPIRES A2: Voldaren Estate's Blood ability (ActivatePermAbility TapBlood) COST VARIANT -- the
    // number of Vampire creatures the SAME plan adds before THIS activation runs in the executed order
    // (its casts / Vial puts, and the trailing activations that run ahead of it -- a Bloodline Keeper
    // token tap; defect M, 2026-10-18), which this variant's a.cost assumes ({5} - (Vampires now + k),
    // floor 0). The subset must add exactly that many, or at least that many on the top variant (k+16)
    // (SubsetVampOutletInvalid rule 3); the apply pays the TRUE cost at activation (TapBloodCostNow).
    // 0 for every other action. In padding (sizeof(Action) unchanged by it).
    std::int8_t vamp_casts_needed = 0;
    // VAMPIRES A1 (2026-10-18): the SEARCHED MADNESS answer of a discard-cost activation (rides beside
    // discard_name -- one discard per activation). madness_choice: -1 unpinned (no madness possible at
    // emission, or human play: asked at resolution); 0 decline; k >= 1 cast with the discarded card's
    // (k-1)-th distinct madness cost, its convoke bodies paying the COVER `madness_arm` (MadnessCoverPack:
    // what the bodies pay, realised on the board at the trigger -- defect D1; MadnessPin, core/MadnessTypes.h).
    // madness_mv: that option's mana (after convoke) folded into `cost` as GENERIC, so the subset walk
    // reserves it; the three trailing-pass pay sites pay `cost - madness_mv` in the outlet's own context
    // (OutletOwnCost) and the madness trigger pays the exact coloured cost as a creature spell. Folded
    // into plan_signature / ActionFoldSig / BpCandFingerprint / PlanDomKey beside discard_name (gated on
    // madness_choice >= 0, so every other deck keeps its exact keys).
    std::int8_t madness_choice = -1;
    std::int8_t madness_arm    = 0;
    std::int8_t madness_mv     = 0;
    // VAMPIRES sweep item B (2026-10-18): a CREATURE-SPELL convoke arm (Markov Baron) that counts bodies
    // the SAME plan puts onto the battlefield first -- this many pip-coloured / other creature arrivals
    // (hand casts, Vial puts) must precede the cast (the subset rule requires them; ConvokeArrivalsFirst
    // orders the cast after them in both worlds). They are INCLUDED in convoke_green / convoke_other.
    // 0 for every other action (and every other deck).
    std::int8_t convoke_plan_pip   = 0;
    std::int8_t convoke_plan_other = 0;
    // "TARGET PLAYER gains N life" (CardParams::cast_lifegain_target_player -- Heroes' Reunion, Rest
    // for the Weary): WHICH player this cast targets. 0 = us (the caster -- the only variant the
    // default prune keeps, and the value of every other action), 1 = the opponent. A SEARCHED axis:
    // CollectActions emits the opponent variant when DecisionProvider::OffersLifegainOpponentTarget
    // (or MTG_UNPRUNED) admits it; it rides CastRiders to apply_one and to the executor's StackEntry,
    // and is folded into plan_signature / ActionFoldSig only when nonzero, so every other key is
    // unchanged. In the padding after the int8 block above (sizeof(Action) unchanged).
    std::int8_t player_target      = 0;
    // ILHARG'S DEATH "MAY" (CardParams::dies_to_library_position, Boars I5b item 3): what THIS cast does with an
    // Ilharg it kills -- the emerge victim it sacrifices, or the legend-rule loser its resolution makes. 0 = the
    // cast kills no such creature (every other action), 1 = put it into its owner's library third from the top,
    // 2 = leave it in the graveyard. A SEARCHED axis: the DIES-TUCK post-pass (CollectActions) twins every cast
    // that kills one; it rides CastRiders into both cast paths (a DiesTuckPinScope over the cast) and the
    // executor's StackEntry (the resolution's legend rule), and is folded into plan_signature / ActSig /
    // ActionFoldSig only when nonzero, so every other key is unchanged. 3 / 4 are the same answers (tuck / leave)
    // for a legendary copy whose duplicate is only in HAND (no copy on the battlefield yet): the death happens only
    // if the SAME plan casts another copy first, so plan_signature tags 3 / 4 only in that case -- the twins of a
    // plan casting one copy carry an inert rider and fold onto one plan (a sound identity fold).
    // Atsushi's modal death trigger (CardParams::dies_choice_*, 2027-01-02) rides the same field: odd = Treasures,
    // even = exile the top two to play. A cast kills at most one creature with either clause.
    std::int8_t dies_tuck          = 0;
    // LEGEND-RULE KEEP (CR 704.5j, Boars I5b item 4): which copy THIS cast's legend rule keeps when the cast is a
    // legendary card and another same-name permanent of ours is on the battlefield at its resolution. 0 = no
    // legend rule (every other action) / unpinned (the provider's LegendKeepIndex -- the playout policy beyond
    // the horizon), 1 = keep the OLDEST copy (the new one dies), 2 = keep the NEWEST (the cast copy survives,
    // the older one dies). A SEARCHED axis: the LEGEND-KEEP pass (CollectActions) twins a legendary cast with a
    // same-name permanent already on the battlefield, and AppendSubdecisionAxes fans a plan that casts two copies
    // of one legend (every cast of that name in the plan carries the same answer, so execution order cannot
    // matter). Rides CastRiders into both cast paths (a LegendKeepPinScope over the cast) and the executor's
    // StackEntry (the resolution); folded into plan_signature / ActSig / ActionFoldSig only when nonzero.
    std::int8_t legend_keep        = 0;
    // A SPELL'S OWN SCRY (CardParams::cast_scry on a solo-target trick -- Loran's Escape's "Scry 1"; Stuffy Doll step
    // 9d, USER 2026-11-17: "It should be searched and typically overridden by a provider"): which candidate of
    // TopDispositionCandidates(Scry) the cast's scry takes at RESOLUTION. -1 = unpinned (the provider's disposition,
    // == candidate 0, every other action and human play); k >= 1 = the k-th alternative. CollectActions twins the
    // cast when the look it can predict (the library top at enumeration) has an alternative the provider's
    // ScryVerdict does not prune; a stale width clamps at resolution (a duplicate line, never a lost one). Rides
    // CastRiders into both worlds' resolution (a ScriptedTopChoice over ResolveSoloTargetTrick) and the executor's
    // StackEntry; folded into plan_signature / ActionFoldSig / the effect signature only when set.
    std::int8_t scry_pin           = -1;
    // DELVE (CardParams::delve -- Treasure Cruise / Dig Through Time, Donate 2026-12-09): how many cards the cast
    // EXILES from our graveyard to pay generic. -1 = the MAX at the moment of the cast (every eligible card, capped at
    // the generic -- EffectiveSpellCost's price, and the only value a rollout leaf or a non-delve action carries);
    // k >= 0 = exactly k (clamped to the live max), the rest paid in mana (Action::cost carries DelveAddBack). A
    // SEARCHED axis: CollectActions' delve post-pass twins the max cast with one variant per smaller k
    // (DecisionProvider::DelveCountCandidates orders/restricts; the sound MTG_DELVE_MAX_FOLD keeps only the max when
    // nothing else can ever read the graveyard). Rides CastRiders into both worlds' cast paths (PayDelve); folded
    // into plan_signature (#DV) / ActSig / ActionFoldSig / the effect signature when set.
    std::int8_t delve_exile        = -1;
    // LIBRARY-SEARCH CASTS (CardParams::cast_from_library_while_searching; Panglacial Wurm): how many copies this
    // action's land search casts from the library. Set on a SacLandSearch activation or on the hand cast of a
    // land_search_on_resolve spell; Action::cost carries the search's own cost plus that many Wurms, one joint bill
    // (AddLibrarySearchCastCost). A SEARCHED axis: 0 = "cast none" and is the untouched base action. Every plan
    // identity folds it when set, or a line with a Wurm would merge with the same line without one.
    std::int8_t library_casts      = 0;
    // LURRUS OF THE DREAM-DEN (CardParams::gy_cast_permanent_max_mv, 2026-11-10): a CastFromGraveyard
    // cast made under a graveyard CAST PERMISSION -- the permission source's card.m_number (a deck card
    // number, so it fits). -1 for every other action, including a retrace cast (which carries
    // discard_lands instead). Rides CastRiders to both worlds' cast paths, which re-check
    // GyCastPermissionLegal before paying and spend the permission once paid. Its variants share ONE
    // activation family per source (ActivationFamilyKey), so a plan casts at most one card per permission.
    std::int16_t gy_cast_source_id = -1;
    int         gy_exile_mode  = 0;   // GraveyardExileAbility: 1 = exile instant/sorcery -> opponent
                                       // loses N (Deathrite {B}); 2 = exile creature -> gain N ({G}).
    int         loyalty_ability = -1;  // ActivateLoyalty: index into the walker's loyalty_abilities.
    bool        free_cast      = false; // Maelstrom Archangel: this CastFromHand variant spends one
                                       // banked free cast (GameState::free_casts_available) instead
                                       // of paying mana (a.cost cleared; sac_source_id = the bank
                                       // SLOT id -1000-slot so two free casts never share a slot).
                                       // Emitted by CollectActions' free-variant post-pass only when
                                       // the counter is > 0 (the post-combat main).
    int         phyrexian_life = 0;    // PHYREXIAN pips ({G/P} -- Birthing Pod's cast AND its
                                       // ActivatePod activation): the LIFE this variant pays in
                                       // place of mana (2 per pip, CR 107.4f). The variant's
                                       // `cost` is emitted ALREADY STRIPPED of the life-paid pips
                                       // (ManaCost::StripPhyrexianForLife -- the convoke idiom:
                                       // payment machinery untouched), so every recompute site
                                       // (apply_one, CastSpellFromHand, BatchPrepayMainCasts, the
                                       // condemn stamper) must re-apply the same strip, and the
                                       // apply/executor deduct the life AFTER the mana payment
                                       // succeeds (never below 1 life -- emission + apply both
                                       // gate on life > phyrexian_life). Mana-vs-life is a REAL
                                       // search branch (paying life frees a source for the rest
                                       // of the turn -- the T3 cast-Pod-and-activate line), so
                                       // CollectActions' phyrexian post-pass emits one extra
                                       // variant per life-paid pip count, sharing the base's
                                       // group key (mutually exclusive). 0 = pay full mana.
    int ascension_copy_count = -1; // -1 = take all offered copies; >=0 = searched count for harmful copies
    std::int8_t browbeat_flip = 0;     // BROWBEAT PRE-PING SUB-DECISION (Creature Burn, 2026-11-20): 1 = this
                                       // cast of an opp_may_take_damage_instead_of_draw spell resolves with the
                                       // OTHER opponent outcome at the least cost (BrowbeatFlipPrePings: fire
                                       // the fewest tap pings to make it decline, or withdraw the fewest
                                       // Pyromancer response pings to make it take). CollectActions emits it as
                                       // a mutually exclusive variant beside the base for a deck with a tap
                                       // pinger (GameState::deck_has_tap_ping). Folded into every plan/action
                                       // signature, set-gated. 0 for every other action and every other deck.
    int         twobrid_colored = 0;   // TWOBRID pips ({2/B} -- Beseech the Queen): how many of the
                                       // cast's twobrid pips this variant pays with their COLOURED
                                       // side ({B}) instead of {2}. `cost` is emitted already
                                       // converted (ManaCost::PayTwobridWithColor), and every
                                       // recompute site re-applies the same conversion (the
                                       // phyrexian_life sites, lockstep). CollectActions' twobrid
                                       // post-pass emits one variant per k. 0 = all generic.
    int         convoke_green = 0;    // Chord of Calling (CastFromHand + params.convoke): how many
    int         convoke_other = 0;     // GREEN / non-green creatures this cast taps for convoke.
                                       // The action's `cost` is emitted ALREADY REDUCED by their
                                       // contribution (green body -> a {G} pip or {1}; other -> {1}
                                       // only), so the payment machinery is untouched; the apply
                                       // pre-pass (ApplyConvokeTaps, both worlds) taps the actual
                                       // bodies -- deterministic shared order, free bodies first.
                                       // A CREATURE spell (Markov Baron: "green" = its PIP colour)
                                       // taps AT THE CAST instead (ConvokeCastTaps, SpellEffects.h)
                                       // and is reduced by the bodies ACTUALLY tapped.
    int         soulfire_own_targets = 0;
                                       // Soulfire Eruption: searched COUNT of own creatures to add
                                       // as extra targets (0..#own creatures). CollectActions emits
                                       // one variant per value (sharing hand_index -> mutually
                                       // exclusive) so the search weighs deeper dig + cheaper
                                       // Hinata cost against the mana-value damage to those
                                       // creatures. SoulfireDig picks WHICH (expendable first,
                                       // Hinata last). 0 for every non-Soulfire action.
                                       // (Solo-target tricks reuse it as Twinflame's strive count.)
    int         mint_gain        = 0;  // MTG_MINT_CREDIT_EXACT: the Treasures THIS cast variant
                                       // mints on the current board (creates_treasures x the
                                       // trick's instance count for ITS target -- magnet fan +
                                       // Heroism copies; SoloTrickInstances). Stamped at emission,
                                       // read by the odometer mana gates, the pricing twins and
                                       // the funding ladder, the way ritual_float / rock_mana are.
                                       // 0 for every non-minting action and with the lever off.
    bool        mint_hand_magnet = false;
                                       // ...and the minting cast targets a SAME-PLAN hand magnet
                                       // (cast before it), so its mint is spendable this turn even
                                       // though no magnet is on the battlefield yet.
    bool        mint_magnet      = false;
                                       // ...and the minting cast's target is a copy magnet at all
                                       // (battlefield or same-plan hand: SoloTrickTargetIsMagnet),
                                       // so a same-plan Heroism's bodies are fanned onto -- the
                                       // SamePlanHeroismMint width. Stamped beside mint_gain.
    int         crackle_targets  = -1;
                                       // Crackle with Power (scale_x Hinata discount): searched COUNT
                                       // of extra beneficial targets BEYOND the opponent face
                                       // (0..cap of opp creatures + own non-Hinata creatures + self if
                                       // 5X<life + Hinata last). Total targets = 1 + count; the Hinata
                                       // discount DERIVES from it (= min(X, 1+count)) instead of the old
                                       // auto-max. The cast (rollout AND executor) deals 5X to each
                                       // chosen creature/self and kills the lethal ones (SBA), so they
                                       // leave the target pool for later spells.
                                       // SENTINEL -1 = legacy (auto-max discount, NO faithful kill) --
                                       // the DEFAULT, so any action that isn't an explicit Crackle
                                       // count-variant behaves exactly as before. 0 would mean "declared
                                       // zero extras" -> discount min(X,1)=1, drastically overpricing
                                       // Crackle and hiding the combo from the search (the gi26 bug).
    int         max_casts_after  = -1;
                                       // Irencrag Feat: after this cast resolves the controller may
                                       // cast at most this many MORE spells this turn. -1 = no limit.
                                       // Solve::consider rejects a subset with more than this many
                                       // spells ordered after it (by CastOrderRank). Set only for the
                                       // restricting ritual; -1 for every other action.
    int         enchant_target   = 0;  // Aura cast: the card.m_number of the creature this Aura enters
                                       // attached to. CollectActions emits one CastFromHand variant per
                                       // legal creature target (sharing hand_index -> mutually exclusive),
                                       // so the search picks WHICH creature carries the aura (the clock
                                       // depends on it: summoning sickness + Kor's per-aura self-buff).
                                       // Threaded to resolution via apply_one (rollout) and cast_by_name ->
                                       // CastSpellFromHand -> StackEntry (executor). 0 = not an aura.
    std::string trick_hand_target; // Solo-target trick whose target is a SAME-PLAN HAND creature:
                                       // that creature's card NAME (enchant_target still carries its
                                       // m_number). Set at emission so the per-subset legality filter
                                       // (SubsetHasMissingTrickTarget) is a name compare instead of a
                                       // zone scan (it profiled at 3.7%). Empty = battlefield target
                                       // (always legal) or not a trick.
                                       // ALSO the Magnetic Theft CREATURE target when it is a same-plan
                                       // hand creature (same meaning, same filter -- the subset must
                                       // cast a creature of that name).
    bool        trick_put_target = false; // Target enters through a same-plan PutFromHandAbility;
                                       // that activation must resolve before this cast.
    int         attach_equip_id  = 0;  // MAGNETIC THEFT (CardParams::attach_target_equipment, "Attach
                                       // target Equipment to target creature"): the EQUIPMENT target's
                                       // card.m_number; the CREATURE target rides enchant_target (the
                                       // solo-trick precedent). CollectActions emits one CastFromHand
                                       // variant per legal (Equipment, creature) pair after sound
                                       // identity folds (sharing hand_index -> mutually exclusive), so
                                       // the SEARCH picks the pair; plan_signature keys it (#MT) so the
                                       // dedup cannot collapse pairs. Threaded to resolution through
                                       // the consume-once CastRiders (apply_one's cast_riders in the
                                       // rollout; AIEngine::m_cast_riders -> StackEntry::attach_equip_id
                                       // in the executor), both into ResolveAttachTargetEquipment.
                                       // 0 = not an attach spell.
    int         draw_target      = 0;  // "TARGET PLAYER draws X" (CardParams::draw_target_player, Stroke
                                       // of Genius): 0 = we draw, 1 = the OPPONENT draws (the
                                       // opponentdeck::ForcedDraw deck-out). A SEARCHED axis --
                                       // CollectActions' DrawX branch emits one variant per (target, X)
                                       // sharing hand_index, so the search picks; every signature folds
                                       // it (gated on nonzero, so no other deck's key moves). Threaded to
                                       // resolution through the consume-once CastRiders (apply_one's
                                       // cast_riders -> PerformDrawX in the rollout; AIEngine::
                                       // m_cast_riders -> the Player entry.targets -> ResolveDrawX).
                                       // Two more users, same 0 = us convention: Garth One-Eye's
                                       // conjured Braingeyser (GarthActivate; nonzero = the opponent
                                       // draws chosen_x, ApplyGarthActivate's braingeyser_target) and
                                       // Unite the Coalition, where it is a COUNT -- how many of the
                                       // split's draw picks target the opponent (StackEntry::
                                       // modal_opp_draw_picks in the executor). Both opponent targets
                                       // are enumerated by the engine and pruned to a lethal count by
                                       // DecisionProvider::OpponentDrawCandidates (USER 2026-11-17).
    InternedName attach_equip_hand;    // ...and the Equipment target's NAME when it is a same-plan HAND
                                       // cast (cast the Hammer, then Theft it onto the Duelist): the
                                       // subset must cast an Equipment of that name
                                       // (SubsetHasStrandedAttachSpell). Empty = battlefield Equipment.
    int         attach_equip_hand_ord = 0;
                                       // ...and WHICH hand copy attach_equip_id pins: its ordinal among
                                       // the hand copies of that name (hand order, 0 = the first). The
                                       // k-th cast of a name takes the first copy still in hand (both
                                       // worlds), so the copy of ordinal i materialises on the (i+1)-th
                                       // cast: the subset must cast > i of them and the Theft resolves
                                       // after that cast (ApplyAttachSpellDependencyOrder). Redundant
                                       // with attach_equip_id + the hand, hence in no signature.
    bool        evoke            = false;
                                       // EVOKE (Reveillark, CR 702.75; user-directed 2026-09-05):
                                       // this CastFromHand pays CardParams::evoke_cost instead of
                                       // the printed cost, and the entered permanent SELF-
                                       // SACRIFICES after its enter cascade (shared
                                       // SacrificePermanentAt -> the LTB fires as on any leave).
                                       // Emitted as an EXTRA variant sharing hand_index (the
                                       // bestow idiom below), only when a printed power<=2
                                       // creature card is in the graveyard (else strictly
                                       // dominated by the cheaper hard cast). Recompute sites
                                       // must swap in evoke_cost (the phyrexian/convoke lockstep
                                       // list); plan_signature carries #E.
    bool        emerge           = false;
                                       // EMERGE (Decimator of the Provinces, CR 702.119; Boars I4):
                                       // this CastFromHand pays CardParams::emerge_cost reduced by the
                                       // victim's printed MV (generic only) and SACRIFICES that victim
                                       // as the cost -- the victim's m_number rides soulfire_own_targets
                                       // (the sac-additional-cost carrier), a same-plan hand victim also
                                       // rides trick_hand_target. One variant per victim class, sharing
                                       // hand_index with the hard cast (SAC-ANY-CREATURE post-pass).
                                       // Bill = EmergeCastCost; a victim question reads
                                       // CastSacsCreature(params, emerge). plan_signature carries #EM.
    bool        adventure        = false;
                                       // ADVENTURE (CR 715 -- Brightcap Badger // Fungus Frolic):
                                       // this CastFromHand is the ADVENTURE mode -- pay the
                                       // adventure half's cost and resolve ITS text, then the
                                       // physical card goes to staged_cards (the castable exile)
                                       // rather than the graveyard, so the creature half can be
                                       // cast from there later. CollectActions emits BOTH modes as
                                       // variants sharing hand_index (the bestow idiom below), so
                                       // the SEARCH decides -- neither dominates: the adventure is
                                       // cheaper and gives two bodies NOW, the hard cast gives a
                                       // 3/4 and its static grant a turn sooner. Gated on
                                       // !m_is_staged, which is what makes "already adventured"
                                       // unrepeatable without any new state. false = ordinary cast.
    bool        bestow           = false;
                                       // BESTOW (Gnarled Scarhide, CR 702.103): this CastFromHand is
                                       // the AURA mode -- pay CardParams::bestow_cost instead of the
                                       // printed cost, and resolve the "<name> (Bestowed)" aura face
                                       // the DB synthesizes rather than the creature. enchant_target
                                       // carries the host. CollectActions emits BOTH modes as
                                       // variants sharing hand_index (mutually exclusive), so the
                                       // SEARCH decides -- neither dominates (the creature mode is
                                       // cheaper and is itself a lord-buffed Minotaur; the aura mode
                                       // dodges summoning sickness and pumps a creature that can
                                       // attack NOW). false = the ordinary creature cast.
    bool        kicked           = false;
                                       // KICKER (CR 702.33 -- Saproling Migration "Kicker {4}"):
                                       // this CastFromHand PAYS THE KICKER, so it costs printed +
                                       // kicker (CR 601.2b, {1}{G} + {4} = {5}{G}) and resolves the
                                       // "<name> (Kicked)" face the DB synthesizes -- four tokens
                                       // instead of two. Mechanically it is the bestow field above
                                       // with an ADDITIVE cost instead of a replacing one; that is
                                       // the only difference, and getting it backwards would make
                                       // the kicked mode cheaper than the unkicked one.
                                       // CollectActions emits BOTH modes as variants sharing
                                       // hand_index (mutually exclusive), so the SEARCH decides --
                                       // neither dominates and the choice is NOT gated on a
                                       // heuristic like "only when mana is spare" (the no-greedy
                                       // rule): unkicked is two mana for two bodies, the best
                                       // unconditional rate in the Fungus pool, while kicked is six
                                       // for four and competes for exactly the turn-4/5 mana that
                                       // casts Saproling Burst or a Doubling Season. Under one
                                       // Season that is 8 bodies against 4. false = unkicked.
    std::int8_t kick_count       = 0;
                                       // MULTIKICKER / SQUAD (Joraga Warcaller, Galadhrim Brigade): with
                                       // kicked == true on a card carrying multikicker_cost / squad_cost,
                                       // the number of kicks K (1..kMaxMultikick); the cast resolves the
                                       // "<name> (Kicked xK)" face (KickedFaceFor). One variant per K,
                                       // sharing hand_index, so the SEARCH picks K. 0 for a single-kicker
                                       // card and every unkicked cast. Every signature / key / equality
                                       // that distinguishes kicked distinguishes this.
    std::int8_t face_down        = 0;
                                       // 1 = face-down cast; 2 = face-down cast TURNED FACE UP AT ONCE --
                                       // the hand-source LEAD flip, realized at resolution (right after its
                                       // own enter cascade, before any later cast), its morph cost added to
                                       // the cast's bill so the batch prepay sees the whole of it.
                                       // MORPH (CR 702.37a): this CastFromHand is the FACE-DOWN cast --
                                       // pay {3} (an alternative cost) and resolve the DB-synthesized
                                       // "<name> (Face-down)" vanilla 2/2 face. Offered beside the hard
                                       // cast for every morph / megamorph card (the search decides);
                                       // a def swap at both cast sites (rollout apply_one, executor
                                       // CastSpellFromHand) via CastRiders. Every cast signature that
                                       // distinguishes kicked distinguishes this. false = ordinary cast.
    int         trick_redirect   = 0;  // SPELLSKITE ("{U/P}: Change a target of target spell or ability
                                       // to this creature"; CardParams::redirects_spell_target_to_self):
                                       // on a solo-target trick CAST aimed at own creature A
                                       // (enchant_target), the m_number of the Spellskite the cast is
                                       // redirected to. The cast's cost carries one extra {U/P} pip
                                       // (AddSpellRedirectPip; the phyrexian post-pass emits the 2-life
                                       // twin). Threaded to ResolveSoloTargetTrick through CastRiders
                                       // (rollout apply_one; executor StackEntry::trick_redirect).
                                       // 0 = no redirect (every other action).
    std::shared_ptr<const ContPins> cont_pins;
                                       // Set ONLY on the first recorded action of a breakpoint
                                       // continuation whose plan carried during-cast pins (see
                                       // ContPins). The executor's record replay installs them for
                                       // that continuation. Null everywhere else (copy = no atomics).
    int         ponder_keep      = -1;
                                       // Ponder-style cast_reorder: the SEARCHED keep-vs-shuffle
                                       // call. CollectActions emits TWO variants (1 = keep top N in
                                       // the provider's order, 0 = shuffle them away), sharing
                                       // hand_index -> mutually exclusive, so the search plays both
                                       // out and picks. -1 = not a reorder spell (legacy heuristic
                                       // path in ReorderTopOrShuffle).
    int         devour_count     = -1;
                                       // DEVOUR (CR 702.81, Mycoloth "Devour 2"): how many creatures
                                       // this cast sacrifices AS IT ENTERS, giving it devour x k
                                       // +1/+1 counters. A REAL SEARCHED AXIS rather than a heuristic,
                                       // because k changes the board for the whole rest of the turn
                                       // (fewer attackers, less sac fodder for Utopia Mycon and
                                       // Psychotrope Thallid) and compounds at every later upkeep --
                                       // Mycoloth pays one Saproling per +1/+1 counter, forever. So
                                       // CollectActions emits one variant per k sharing hand_index ->
                                       // mutually exclusive, exactly like splice_count/replicate_count,
                                       // and plan_signature keys it (param-gated) so the name-only
                                       // dedup cannot collapse every k to the first enumerated -- the
                                       // documented tutor-target failure mode.
                                       // k = 0 IS LEGAL AND MUST STAY ENUMERATED ("you MAY sacrifice
                                       // any number"); declining is often right, since the bodies are
                                       // usually worth more attacking.
                                       // SENTINEL -1 = not a devour cast.
    std::int32_t seed_pay_split  = 0;
                                       // A searched CYCLE SEED's PAYMENT SPLIT (MTG_CYCLE_SEED_PAY_SPLIT,
                                       // ledger Q61): WHICH sources pay the seed's all-generic cycling
                                       // cost, as a packed multiset of source colour SIGNATURES
                                       // (SeedPaySplits / SeedPaySplitHoldMask, ManaPayment.h). A seed
                                       // pays BEFORE its site-4 continuation exists, so the payer alone
                                       // could spend the colours the continuation needs (two Cyclones,
                                       // three Mountains: the {2} took two Mountains and the other
                                       // Cyclone's {R}{R} was unpayable at ANY budget). 0 = the payer
                                       // decides (every non-seed action, human play, the lever off).
                                       // Folded beside devour_count only when non-zero, so every key is
                                       // byte-identical with the lever off.
    int         replicate_count  = -1;
                                       // REPLICATE (CR 702.56, Hatchery Sliver + every Sliver spell it
                                       // grants it to): how many EXTRA token copies this cast pays for.
                                       // The dimension exists because replicate TAPS REAL SOURCES, so
                                       // the count competes with the rest of the turn -- it is priced
                                       // into a.cost here (effective cast cost + k x the PRINTED cost,
                                       // CR 702.56a) so the whole-turn solve pays cast + replicate in
                                       // ONE BatchPrepayMainCasts bill instead of letting a greedy sink
                                       // spend the mana a later cast was holding (user report #2/#3:
                                       // the Sliver's coloured pip stranded, then Thrumming Hivepool
                                       // dropped). CollectActions emits one variant per k sharing
                                       // hand_index -> mutually exclusive, exactly like splice_count.
                                       // SENTINEL -1 = NOT DECLARED: resolution keeps the greedy-max
                                       // default (autonomous play, every rollout, and every deck
                                       // without replicate) -- so ground truth is untouched by
                                       // construction. >= 0 = pinned by the plan; resolution makes
                                       // exactly k copies and does NOT consult the human chooser
                                       // (the choice was already made where the person could see it).
                                       // Fanned in every searched mode (USER no-greedy rule
                                       // 2026-09-30), also for a cast after a SAME-PLAN Hatchery
                                       // (MTG_REPLICATE_PENDING) and keyed by the autonomous dedup
                                       // (MTG_REPLICATE_SIG); never offered to the greedy picker.
    LiteralManaTapPins ritual_taps; // owned literal choices for this untap ritual only
    InternedName remand_by;            // REMAND RIDER (CardParams::counters_target_spell_to_hand). Non-empty
                                       // = this CastFromHand of card_name (X) is immediately answered by a
                                       // Remand-type card of this NAME from hand, targeting X on the stack
                                       // -- the only legal target against a passive opponent (CR 115.1).
                                       // One combined action: cost = X's cost + the Remand's (both paid in
                                       // ONE bill at X's payment, the splice idiom), X's cast-time block
                                       // runs (storm, Phyrexian life, FireOnCastTriggers / FireProwess),
                                       // then the Remand's (its own storm + cast triggers), then the
                                       // Remand resolves: X returns to its owner's hand UNLESS it can't be
                                       // countered (CardParams::cant_be_countered -- then X resolves
                                       // normally after it), and the Remand draws a card. Executor
                                       // (AIEngine::CastSpellFromHand) and rollout (apply_one) take it as
                                       // a CastRiders field and resolve it through ONE shared body,
                                       // CastAndResolveRemand (ManaPayment.h) -- lockstep.
                                       // Emitted by CollectActions' REMAND post-pass; hand_index stays X's
                                       // slot (so every hand_index reader sees the card that is CAST), and
                                       // the odometer groups the variants by the REMAND's slot instead
                                       // (remand_slot, PlanGroupKey). Empty for every other action.
    int         remand_slot      = -1; // ...the hand index of the Remand copy the variant spends (the
                                       // odometer group key and the canonical-order key of the subset
                                       // guard; never read at apply, which takes the Remand BY NAME --
                                       // copies are interchangeable). -1 = not a remand variant.
    InternedName remand_chain_by;      // REMAND-ON-REMAND (Cyclone remand ceiling >= 2, USER 2026-10-28).
                                       // Non-empty only on a remand variant: a Remand of THIS name (A) is
                                       // cast targeting X, then remand_by (B) is cast targeting A. B
                                       // resolves first: A returns to its owner's hand, B draws a card;
                                       // then X RESOLVES NORMALLY (nothing countered it). Cost = X + A + B
                                       // in one bill; three casts (storm, cast triggers). Needs two Remand
                                       // copies in hand at apply (else the rider is void: X cast plainly).
                                       // Shared body: CastAndResolveRemandChain (ManaPayment.h), both
                                       // worlds. Admitted per deck by DecisionProvider::AdmitRemandOnRemand.
    InternedName pitch_name;           // PITCH EVOKE (CardParams::evoke_exile_color -- Fury "Evoke--Exile
                                       // a red card from your hand"). Non-empty only on an evoke variant
                                       // of such a card: the NAME of the hand card exiled as the cost. One
                                       // variant per distinct legal name (the search, and the human, pick
                                       // it); copies of one name are interchangeable, so the apply worlds
                                       // take any copy BY NAME other than the cast card. Folded into every
                                       // plan signature when set. Rides CastRiders::pitch_name to both
                                       // cast sites.
    int         pitch_slot       = -1; // ...the hand index of the LAST copy of that name (never the cast
                                       // card itself): the subset guard's key (kDupPitch) -- a plan may
                                       // not also cast that very copy, nor pitch it twice. The last copy,
                                       // so a plan that casts the first copy and pitches the second stays
                                       // inside the hand-cast canonical prefix. -1 = not a pitch variant.

    // Valuation / win-check scalars (mirror the former per-function Candidate fields).
    int  eval                  = 0;
    int  direct_damage         = 0;
    bool is_noncreature        = true;
    int  card_mv               = 0;
    int  vial_attack_power     = 0;    // power this turn if a hasted Vial drop (wins_this_turn)
    int  haste_attack_power    = 0;    // power this turn if this is a HARD-CAST haste creature. Same
                                       // role as vial_attack_power for the other way a creature can
                                       // attack the turn it arrives; without it the this-turn attack
                                       // projection silently misses a cast Goblin Guide / Monastery
                                       // Swiftspear. Stamped once by CollectActions (both enumerators
                                       // share it), 0 for every non-creature / summoning-sick cast.
    // GREEDY SELF-HASTE RIDER (MTG_GREEDY_SELF_HASTE; Solve only -- the d0 runner and the horizon playout): an
    // ActivatePump mode-6 action (Flinthoof Boar's "{R}: haste") for a self_haste_cost creature still IN HAND, the
    // hand slot whose cast it hastes. A subset may hold it only together with that cast (SubsetHasUncastHasteRider);
    // the trailing pass of both apply worlds activates it once the cast has landed. -1 = not a rider.
    int  haste_rider_hand      = -1;
    // Goblin Tomb Raider (static_artifact_haste) cast with NO durable artifact on board: its hasty
    // attack power IF the same subset also puts a durable artifact onto the battlefield
    // (adds_durable_artifact on another selected action). Credited into haste_cast_atk only then.
    int  cond_artifact_haste_power = 0;
    // This cast / Vial put adds a DURABLE artifact (nontoken, not a sac-for-mana/sac-draw source:
    // Aether Vial, Metallic Mimic, Adaptive Automaton) -- see ControlsAtLeastNDurableArtifacts.
    bool adds_durable_artifact = false;
    bool haste_prowess         = false;// ... and it has prowess, so the plan's noncreature casts pump
                                       // it too (canonical cast order puts prowess creatures first).
    bool is_draw               = false;// DrawSpell / DrawX (Plan-B draw-early variants)
    bool has_spectacle         = false;// has a spectacle alternate cost (Plan-B)
    // SURGE-PRICED variant (CardParams::surge_cost) emitted while no spell has been cast this turn: its cost is
    // the surge cost, legal only beside another cast ordered first (SubsetHasUnenabledSurge). In the padding
    // after the bools above (sizeof(Action) unchanged). false for every other action.
    bool surge_pending         = false;
    // The uncredited variant of a land-put cast whose credited picks are SIBLING variants (LandSearchCreditGroups):
    // its in-plan pins offer only the picks no sibling covers. Read by the enumeration's pin fan alone.
    bool land_put_plain        = false;
    bool is_draw_until_nonland = false;// Treasure Hunt (Solve's LE/TH combo valuation)
    int  discard_land_damage   = 0;    // if this card IS a Land's Edge being cast (Solve)

    // THRUMMING STONE / RIPPLE PINS (Shadowborn INT-3; CastFromHand only). The searched answers to the
    // ripple chain this cast starts, carried by CastRiders into BOTH worlds' cast site, which stamps them
    // into GameState::ripple_script (SpellEffects.h "RIPPLE" has the semantics and the fold proofs).
    //   ripple_pinned      -- the enumerator attached a script (false = the playout policy decides).
    //   ripple_reveals     -- F1 names: the per-NAME reveal budget (0..T); kRippleContinue (-2) on every
    //                         copy but the first (the copies share the first copy's budget); -1 unused.
    //   ripple_take_cap    -- take-dominated matches (Apostle-class) allowed; -1 = all (the only value
    //                         the enumerator emits: the USER pruned the Apostle decline); >= 0 hand-built.
    //   ripple_mask        -- non-F1 names: DON'T-REVEAL bits over the chain's fanned triggers.
    //   ripple_decline     -- DECLINE bits over the searched-class matches, by match ordinal.
    //   ripple_free_tutor  -- packed 4-bit (rank+1) tutor picks of the chain's free tutor casts.
    //   ripple_free_victim -- packed 4-bit (rank+1) sacrifice victims of the chain's free sac casts.
    // Folded into BOTH plan signatures (#RP). Defaults = no ripple pin (every other deck).
    bool          ripple_pinned      = false;
    std::int8_t   ripple_reveals     = -1;
    std::int8_t   ripple_take_cap    = -1;
    std::uint8_t  ripple_mask        = 0;
    std::uint8_t  ripple_decline     = 0;
    std::uint16_t ripple_free_tutor  = 0;
    std::uint16_t ripple_free_victim = 0;
    // 1 = this variant's chain needs a ripple GRANTER cast by the same plan (the Stone is only in hand);
    // SubsetHasMissingTrickTarget rejects it otherwise. 0 = valid with or without one.
    std::int8_t   ripple_granter_req = 0;
    // The part of ritual_float that is the ripple CHAIN's free rituals (INT-8, the 2d review's finding 7), so
    // an ORDER walk (ManaPayment's FirstUnpayablePos family) credits it only when a ripple granter is on our
    // battlefield or cast EARLIER in the walked order. The order-free bounds keep crediting the whole
    // ritual_float (an upper bound, so their pruning stays sound). Derived from the variant's pins + the
    // enumeration state, so no plan signature needs it. 0 for every non-ripple action.
    std::int8_t   ripple_chain_float = 0;

    // Cached card definition for `card_name`, resolved ONCE by CollectActions (where the
    // name is assigned) so the hot subset evaluators (consider's max_casts_after loop, the
    // combo-line scan, CapGroupsBySituationalRank) read the pointer instead of re-hashing the
    // name string per node. Behaviour-identical to Lookup(card_name) -- same result, just no
    // repeated hashtable find (callgrind 2026-06-26: string-keyed Lookup ~3.5% of a Hinata d2
    // game). Transient enumeration scratch like the eval scalars; never enters a TT key/output.
    const CardDefinition* def  = nullptr;

    // Commit-the-line (MTG_FULL_DEPTH) faithful replay of DYNAMIC draw turns: the
    // exact casts the search's draw-breakpoint re-solve made right AFTER this card's
    // resolution revealed new cards (DrawSpell staging / DrawUntilNonland / the
    // cascade target it free-cast). Recorded by ApplyPlanDirect when building the
    // committed line, in execution order, nested (a recorded cast that is itself a
    // draw engine carries its own breakpoint_casts). AIEngine replays this script
    // verbatim instead of re-solving, so the realised turn matches the searched one
    // (the re-solve diverged on land-drop/mana state -> phantom wins). Empty for
    // non-draw cards and for decks/turns with no breakpoint. See
    // project-full-depth-search (TH oracle class).
    std::vector<Action> breakpoint_casts;
    // LOCKSTEP #8 (MTG_BP_REPLAY_COST; docs/design/rollout-executor-lockstep.md): the PlanTraits
    // the rollout PAID this recorded cast under -- its scope's mana_casts and the pump-target hold
    // that was live. The replay computes its traits from the records of ONE nesting level, but the
    // rollout's scope was the whole continuation it planned: a two-cast continuation whose first
    // cast opens a nested breakpoint realises the second cast INSIDE that nest, so the record nests
    // it and the replay's outer level reads mana_casts=1 where the rollout paid under 2 -- the
    // one-shot hold then fires only on the replay side (Mirrorwing seed 3100 T4: Anger paid off
    // the pumped Hierarch instead of the Treasure, five pumps realised nothing; committed T4 kill,
    // realised no win). 0 = not recorded (legacy record / lever off): the replay keeps its own.
    int rec_mana_casts  = 0;
    int rec_pump_target = 0;
    // Realized records can be a strict subset of a plan, or an inline continuation paid
    // under inherited traits. Preserve the actual full scope for casts and searched cycles.
    // Unengaged = legacy/unrecorded; engaged nullptr = explicitly no traits. The separate
    // rec_pump_target also records zero, overriding any surrounding pump hold.
    std::optional<std::shared_ptr<const PlanTraits>> rec_payment_traits;
    // ...and the LINE HOLD it was paid under: g_line_unpaid_cost and g_line_opens_unseen (ManaPayment.h) as the
    // rollout's payment of this recorded cast began. A breakpoint continuation's cast section binds its own line
    // (ApplyPlanDirect's apply_continuation_plan), and its casts may be realised one nesting level down, so the
    // records alone cannot rebuild it; replay_recorded installs this value for the cast and keeps it through the
    // rest of that cast section, as the rollout's scope did. Null = legacy record: the replay keeps its own.
    std::shared_ptr<const LineHoldStamp> rec_line_hold;
    UpkeepResponseScriptRef rec_main_preparation; // complete forecast prefix; real replay re-solves each current choice
    // Which MAIN-LEVEL breakpoint of the apply produced this TOP-LEVEL breakpoint record (0 = the
    // first). The executor replays each recorded segment at the matching main-level breakpoint.
    // Before 2026-09-30 the whole top-level list replayed at the FIRST one, which is right only
    // when every record came from it: a plan whose first continuation is EMPTY (the EMPTY arm, or a
    // default continuation that casts nothing) and whose later breakpoint does act replayed that
    // later continuation too early (treasure_hunt s2002 gi208: the recorded Frostboil + third Hunt
    // ran after the FIRST Hunt, the base plan's second Hunt then could not pay, T4 kill -> T5).
    // Nested records (breakpoint_casts) keep 0 -- they replay under their own recorded cast.
    int rec_bp_ord = 0;
    // Realized owned admission tap, recorded before this continuation's casts.
    // Ordinary trailing BankManaTap records retain their existing placement.
    bool rec_orchard_collection_prefix = false;
    // A SITE-9-AFTER-DEFERRED SEGMENT (MTG_SITE9_AFTER_DEFERRED): the top-level records one site-9 continuation that
    // followed a deferred continuation appended to the deferred continuation's sink, stamped with the continuation
    // traits that continuation was applied under (one shared object per continuation, so pointer identity is the
    // segment boundary). The rollout applied each such continuation in its own section -- its casts, then its board
    // activations, before the next continuation began -- so the executor's replay_recorded must close the previous
    // segment (dispatch its activations) at the boundary instead of pooling every segment's activations into ONE
    // trailing pass (whose provider sort reorders them: Accomplished Alchemist s3043/s3090, Staff untap loops ahead of
    // the Ezuri pumps they interleaved with, the Alchemist left tapped, committed T4 kill realised T5). Null = not an
    // s9d segment (the continuation's own records and every other record).
    std::shared_ptr<const PlanTraits> rec_s9d_seg;

    // Memberwise equality (C++20 defaulted: EVERY member, so a field added later is compared without
    // anyone remembering to). The one consumer is the combat-pin main-phase share in
    // SolveWithLookahead (Plan::operator==), which must prove a variant IS its base plan but for the
    // combat pins; a member compared by identity (cont_pins, def) only makes the test stricter.
    bool operator==(const Action&) const = default;
};

// Internal control transfer after an actual human main loses priority. An owned
// cast, when present, has not been announced yet; the caller must first unwind
// the old plan's payment and resolution scopes. A preview may validate that cast
// on a quiet copy, but cannot certify an unexecuted requested suffix.
struct HumanMainPriorityBoundary
{
    std::optional<Action> cast;
    bool requested_suffix = false;
};

// VAMPIRES A1: the part of a discard-cost activation's `cost` the OUTLET itself pays -- `cost` minus the
// madness option's mana folded in as generic (Action::madness_mv). Every trailing-pass pay site of the
// three outlet kinds (both worlds) pays THIS; the madness trigger pays its own exact coloured cost.
// Identity for every action that carries no madness cast pin (madness_mv == 0).
inline ManaCost OutletOwnCost(const Action& a)
{
    ManaCost c = a.cost;
    if (a.madness_mv > 0) { c.generic = std::max(0, c.generic - a.madness_mv); }
    return c;
}
// BURNING-FIST'S DISCARD IS A COST (mode 1, firebreathing_discard): "{1}{R}, Discard a card: +2/+0". An activation
// with no card to discard cannot be activated (CR 602.2b, 601.2h), so it must not be paid for either. The search
// enumerates K activations off the hand it SEES; a cast earlier in the same line can empty that hand before the
// trailing pass reaches the pump, and both pay sites used to pay all K x {1}{R} and then let ApplyActivatePump stop
// at the empty hand -- {1}{R} per missing card spent on nothing (Minotaur mana-clean: 32 ORACLE-GAPs rest on it).
// The number of activations the hand can still pay for: min(K, hand size) for mode 1, K for every other mode.
// MTG_PUMP_HAND_CAP=0 restores the old pay-all-K.
inline int PumpPayableActivations(const GameState& s, int controller, const Action& a)
{
    const int k = std::max(1, a.chosen_x);
    // MIGLOZ'S OIL IS A COST TOO (mode 7, Beasts E): "{2}, Remove two oil counters" -- the activations the source's
    // oil still covers, so an earlier spend of the same oil in this line is never followed by {2} paid for nothing.
    // Not behind MTG_PUMP_HAND_CAP (that lever is the discard rider's legacy pay-all-K; there is no legacy here).
    if (a.gy_exile_mode == 7)
    {
        const int per = (a.def != nullptr) ? std::max(1, a.def->params.firebreathing_remove_oil_counters) : 2;
        int oil = 0;
        for (const Permanent& p : s.battlefield)
        { if (p.controller_index == controller && p.card.m_number == a.sac_source_id) { oil = p.oil_counters; break; } }
        return std::min(k, oil / per);
    }
    static const bool s_on = EnvOn("MTG_PUMP_HAND_CAP", true);
    if (!s_on || a.gy_exile_mode != 1) { return k; }
    return std::min(k, static_cast<int>(s.players[controller].hand.size()));
}
// The cost of `n` activations of a mode-1 pump (n < K), built exactly as the enumerator builds K's (per-activation
// firebreathing_cost x n, hybrid entries replicated). Only called with no madness pin folded in (madness_mv == 0).
inline ManaCost PumpCostForActivations(const Action& a, int n)
{
    const ManaCost per = a.def->params.firebreathing_cost.value();
    ManaCost c = per;
    c.generic *= n; c.white *= n; c.blue *= n; c.black *= n; c.red *= n; c.green *= n; c.colorless *= n;
    c.hybrid_count = 0;
    for (int rep = 0; rep < n; ++rep)
    {
        for (int hi = 0; hi < per.hybrid_count && c.hybrid_count < 6; ++hi)
        { c.hybrid_pair[c.hybrid_count++] = per.hybrid_pair[hi]; }
    }
    return c;
}
inline MadnessPin MadnessPinOf(const Action& a) { return MadnessPin{ a.madness_choice, a.madness_arm }; }
// Vampires B. // A hand-source activation (needs_cast_mask bit0) names the hand copy's number; the cast may have taken
// a different copy of the same name, so the apply re-resolves BY NAME (the hand-Pod / hand go-off
// precedent): the lowest-numbered permanent of that name we control that entered this turn.
inline int ResolveHandSourceActivation(const GameState& state, const Action& a)
{
    // Shadowborn Apostle (SacNamedTutorPut): the effect does not reference its source, so any copy of the
    // name we control is the source (an identity fold; SpellEffects.h ResolveSacNamedSourceId is the same
    // rule) -- the action's own copy while it is still ours, else the lowest-numbered copy.
    if (a.kind == Action::Kind::ActivatePermAbility && a.ability_mode == Action::AbilityMode::SacNamedTutorPut)
    {
        int best = 0;
        for (const Permanent& p : state.battlefield)
        {
            if (p.controller_index != state.active_player_index || p.card.m_name != a.card_name) { continue; }
            if (p.card.m_number == a.sac_source_id) { return a.sac_source_id; }
            if (best == 0 || p.card.m_number < best) { best = p.card.m_number; }
        }
        return best != 0 ? best : a.sac_source_id;
    }
    if ((a.needs_cast_mask & 1) == 0 || a.kind != Action::Kind::ActivatePermAbility) { return a.sac_source_id; }
    const int me = state.active_player_index;
    int best = 0;
    for (const Permanent& p : state.battlefield)
    {
        if (p.controller_index != me) { continue; }
        if (p.card.m_number == a.sac_source_id) { return a.sac_source_id; }
        if (p.card.m_name == a.card_name && p.entered_this_turn && (best == 0 || p.card.m_number < best))
        { best = p.card.m_number; }
    }
    return best != 0 ? best : a.sac_source_id;
}
// The definition an Action casts (its cached def, else the database entry by name) -- the convoke apply
// sites read the card's convoke rules (pip colour; Chord's legacy rules) off it.
inline const CardDefinition* ActionCastDef(const Action& a)
{ return a.def != nullptr ? a.def : CardDatabase::Instance().Lookup(a.card_name); }

// Timing follows the selected spell face, including an instant Adventure whose
// physical card is a creature in its source zone.
inline bool ActionHasInstantTiming(const Action& action)
{
    if (action.face_down != 0) { return false; }
    const CardDefinition* definition = ActionCastDef(action);
    if (!definition) { return false; }
    if (action.adventure && !definition->params.adventure_face_name.empty())
    { definition = CardDatabase::Instance().Lookup(definition->params.adventure_face_name); }
    return definition && (definition->card.IsInstant() || definition->card.HasKeyword(Keyword::Flash));
}

// CAST RIDERS -- the per-cast values a plan action hands to ONE cast that are NOT positional parameters
// of the executor's cast_by_name / cast_alt or the rollout's apply_one (each already takes ~20): Magnetic
// Theft's Equipment target, Mycoloth's devour count, Beseech's coloured twobrid pips, Search for
// Tomorrow's land-put credit, a walker's same-cast loyalty activation and Maelstrom Archangel's
// banked free cast.
//
// CONSUME-ONCE, ONE BODY FOR BOTH WORLDS. Every plan-execution site arms them with Of(action)
// immediately before the cast; the cast entry TAKES them (copies them out, resets the slot) as its
// FIRST statement, before any early return. So a cast that does not happen -- card not in hand, held
// for a deferred karoo, cut by a breakpoint truncation, unknown, over the Irencrag budget, unpayable,
// an illegal target -- can never hand a value to a later cast that arms nothing of its own (cast_alt,
// the dig rebuy, the Aura recast, the held-Aura release, a cascade hit). Holders: AIEngine::
// m_cast_riders (taken by cast_by_name and cast_alt, passed to CastSpellFromHand) and ApplyPlanDirect's
// cast_riders (taken at apply_one's head). Before this the two worlds reset different subsets on
// different returns: the executor kept Theft's target and the devour count across a cast_by_name miss
// (the rollout consumed both), the rollout kept four of the five across a breakpoint truncation and a
// karoo hold, and the executor never armed them for an alt-cost cast at all (the rollout did).
// Each field's default is the Action's own "not this kind of cast" value.
// Is this cast a "draw X" whose cards land in OUR hand (Stroke of Genius at ourselves, or any draw_x
// spell without a target-player choice)? Such a cast is a PLAIN CANTRIP for the breakpoint machinery
// (site 3: the drawn cards are re-solved with the turn's remaining mana) -- and an opponent-targeted
// one is NOT (nothing new reaches our hand). The ONE predicate every twin reads: ApplyPlanDirect's
// resolution branch, IsPlainCantrip, BpSiteMask and the executor's equip_bp_truncates.
inline bool IsSelfDrawXCast(const CardDefinition& d, int draw_target)
{
    return d.tmpl == CardTemplate::DrawX && (!d.params.draw_target_player || draw_target == 0);
}

// A SEARCHED CYCLE seed (CollectActions, Unpredictable Cyclone phase 3): a hand-cycle DigDraw carried by
// NAME (hand_index -1) WITH its definition, Curator's scry pin in devour_count and Cyclone's free-cast pin in
// ponder_keep. Neither the human-play standalone dig action (AppendHumanPlayDigPlans) nor a recorded DigDraw
// (the breakpoint script) carries `def`, so neither ever reads as a seed.
inline bool IsCycleSeed(const Action& a)
{
    return a.kind == Action::Kind::DigDraw && !a.dig_sacrifice && a.hand_index < 0 && a.def != nullptr;
}
// A HUMAN-PLAY cycle seed on a deck whose provider does NOT search its cycles (QR1, HumanPlayCycleSources) carries
// hand_index kHumanGenericCycleSeedHand (-2) instead of -1: still a seed everywhere (every reader tests
// hand_index < 0), but distinguishable from the standalone dig plan's action and its breakpoint variants, which
// can carry a back-filled def and so read as seeds too. EnumerateMainPlans' OrderHumanCycleSeedPlans keys on it.
constexpr int kHumanGenericCycleSeedHand = -2;
inline bool IsHumanGenericCycleSeed(const Action& a)
{
    return IsCycleSeed(a) && a.hand_index == kHumanGenericCycleSeedHand;
}
inline const Action* CycleSeedOf(const std::vector<Action>& acts)
{
    for (const Action& a : acts) { if (IsCycleSeed(a)) { return &a; } }
    return nullptr;
}

// SPELLSKITE's activation cost, {U/P}, carried on the redirected trick cast (Action::trick_redirect):
// one blue PHYREXIAN pip added to the cast's bill, in the same representation a printed {U/P} has
// (colour baked into the flat count + one phyrexian slot), so the shared phyrexian machinery prices
// it: the enumeration's post-pass emits the 2-life twin (Action::phyrexian_life) and every cost
// RECOMPUTE site strips the life-paid pip after this add. Every recompute site (the two cast sites
// and the three sequencing/prepay sites that already strip phyrexian life) calls this BEFORE its
// strip, so enumeration, rollout and executor bill the same thing. A trick has no printed phyrexian
// pip, so the slot is always free.
// MORPH: the bill of a face-down cast (Action::face_down) of the card whose def is `d` (the real card, or
// its synthesized face): {3} (CR 702.37a, an alternative cost -- no cost modifier applies to it; none exists
// in a morph pool, disclosed G7), plus the morph / megamorph cost when the same cast is turned face up at
// once (face_down == 2). The ONE expression every cost site uses (enumeration, the recompute sites, both
// cast sites) -- lockstep by construction.
inline ManaCost FaceDownCastCost(const CardDefinition& d, int face_down)
{
    ManaCost c;
    c.generic = 3;
    if (face_down < 2) { return c; }
    const CardDefinition* r = d.params.face_down_real_name.empty()
        ? &d : CardDatabase::Instance().Lookup(d.params.face_down_real_name);
    if (r == nullptr) { return c; }
    const std::optional<ManaCost>& m = r->params.morph_cost ? r->params.morph_cost : r->params.megamorph_cost;
    return m ? c.PlusAdditionalCost(*m) : c;
}

inline void AddSpellRedirectPip(ManaCost& c)
{
    if (c.phyrexian_count >= 2) { return; }
    c.blue += 1;
    c.phyrexian_color[c.phyrexian_count++] = static_cast<std::uint8_t>(Color::Blue);
}

struct CastRiders
{
    bool     cast_from_top   = false;
    int      cast_card_number = 0;
    int      free_mana_source_number = 0;
    int      exile_cast_source_number = 0;

    bool     miracle         = false;   // exact first-drawn card, offered only in its trigger window
    bool     awaken          = false;
    int      loyalty_ability = -1;   // Action::loyalty_ability on a walker CAST (the rollout's activation;
                                     // the executor's walker_cast_activation reads the Action, gated on
                                     // the cast having been paid)
    int      devour_count    = -1;   // Action::devour_count (Mycoloth)
    int      twobrid_colored = 0;    // Action::twobrid_colored (Beseech the Queen)
    int ascension_copy_count = -1; // Action::ascension_copy_count
    std::int8_t browbeat_flip = 0;   // Action::browbeat_flip (Browbeat's pre-ping sub-decision)
    int      attach_equip_id = 0;    // Action::attach_equip_id (Magnetic Theft's Equipment target)
    ManaPool land_put{};             // Action::rock_mana on a LandSearchPutsUntapped cast (Search for Tomorrow)
    int      draw_target     = 0;    // Action::draw_target (Stroke of Genius: 0 self, 1 opponent)
    bool     free_cast       = false;   // Action::free_cast: spend one banked Maelstrom Archangel charge
                                        // AT PAYMENT if the bank holds one (the rollout's apply_one; the
                                        // executor passes Action::free_cast to cast_by_name positionally
                                        // and spends at the same point in CastSpellFromHand)
    LiteralManaTapPins ritual_taps; // owned literal choices for this untap ritual only
    InternedName remand_by;             // Action::remand_by: answer this cast with a Remand of that name
                                        // (the rollout's apply_one and the executor's CastSpellFromHand)
    int      player_target   = 0;       // Action::player_target (Heroes' Reunion / Rest for the Weary:
                                        // 0 = we gain, 1 = the opponent gains) -- read at resolution by
                                        // ApplyCastLifegain in both worlds
    InternedName pitch_name;            // Action::pitch_name: the hand card a pitch evoke exiles as its
                                        // cost (Fury); empty for every other cast
    InternedName remand_chain_by;       // Action::remand_chain_by: Remand-on-Remand (A targets X, remand_by
                                        // targets A; X resolves, A back to hand)
    bool     free_remand     = false;   // the remand_by rider rides a FREE walk cast (Unpredictable
                                        // Cyclone's take-and-Remand): only the Remand is paid. Set by the
                                        // walk itself, never by CastRiders::Of (no plan Action carries it)
    // The ripple chain pins (Action::ripple_*; Shadowborn INT-3) -- stamped into GameState::ripple_script
    // by the cast site (StampRippleScript) of BOTH worlds.
    bool          ripple_pinned      = false;
    std::int8_t   ripple_reveals     = -1;
    std::int8_t   ripple_take_cap    = -1;
    std::uint8_t  ripple_mask        = 0;
    std::uint8_t  ripple_decline     = 0;
    std::uint16_t ripple_free_tutor  = 0;
    std::uint16_t ripple_free_victim = 0;
    // Action::gy_cast_source_id (Lurrus): the cast leaves the GRAVEYARD under that permission. Both
    // worlds' cast paths re-check GyCastPermissionLegal before paying and spend it once paid.
    int      gy_cast_source_id = -1;
    // Action::trick_redirect (Spellskite): the redirect target of a solo-target trick, 0 = none.
    int      trick_redirect    = 0;
    // Action::face_down (morph): the FACE-DOWN cast -- {3} and the "<name> (Face-down)" face.
    std::int8_t face_down      = 0;
    // Action::kick_count (multikicker / squad): which "(Kicked xK)" face the kicked cast swaps in.
    std::int8_t kick_count     = 0;
    // Action::emerge (Decimator of the Provinces): pay EmergeCastCost and sacrifice the pinned victim
    // (own_targets) BEFORE the cast triggers fire -- both worlds' cast paths read it here.
    bool     emerge            = false;
    // Action::dies_tuck (Ilharg's death "may"): installed as GameState::dies_tuck_pin over the cast by both
    // worlds' cast paths, and stamped on the executor's StackEntry for the resolution.
    std::int8_t dies_tuck      = 0;
    // Action::legend_keep (CR 704.5j keep, Boars I5b item 4): installed as the legend-keep pin over the cast by both
    // worlds' cast paths, and stamped on the executor's StackEntry for the resolution.
    std::int8_t legend_keep    = 0;
    // Action::scry_pin (a spell's own searched scry, Loran's Escape): installed as a ScriptedTopChoice over the
    // trick's resolution by both worlds (rollout apply_one; executor StackEntry -> EffectHandler). -1 = unpinned.
    std::int8_t scry_pin       = -1;
    // Action::delve_exile (Treasure Cruise / Dig Through Time): -1 = exile the live max, k >= 0 = exactly k
    // (clamped). Both worlds' cast paths add DelveAddBack to the recomputed cost and PayDelve once paid.
    std::int8_t delve_exile    = -1;
    // Action::library_casts (Panglacial Wurm): copies cast from the library during this spell's land search. Both
    // worlds add AddLibrarySearchCastCost to the recomputed bill and resolve under a LibrarySearchCastScope.
    std::int8_t library_casts  = 0;

    bool operator==(const CastRiders&) const = default; // oracle test snapshot, every rider

    static CastRiders Of(const Action& a)
    {
        CastRiders r;
        r.library_casts     = a.library_casts;
        r.delve_exile       = a.delve_exile;
        r.cast_from_top = a.cast_from_top;
        r.ritual_taps = a.ritual_taps;
        r.cast_card_number = a.cast_card_number;
        r.free_mana_source_number = a.free_mana_source_number;
        r.exile_cast_source_number = a.exile_cast_source_number;

        r.emerge            = a.emerge;
        r.dies_tuck         = a.dies_tuck;
        r.legend_keep       = a.legend_keep;
        r.scry_pin          = a.scry_pin;
        r.face_down         = a.face_down;
        r.kick_count        = a.kick_count;
        r.trick_redirect    = a.trick_redirect;
        r.gy_cast_source_id = a.gy_cast_source_id;
        r.awaken = a.awaken;
        r.loyalty_ability = a.loyalty_ability;
        r.devour_count    = a.devour_count;
        r.twobrid_colored = a.twobrid_colored;
        r.browbeat_flip   = a.browbeat_flip;
        r.ascension_copy_count = a.ascension_copy_count;
        r.attach_equip_id = a.attach_equip_id;
        r.land_put        = a.rock_mana;
        r.free_cast       = a.free_cast;
        r.remand_by       = a.remand_by;
        r.remand_chain_by = a.remand_chain_by;
        r.player_target   = a.player_target;
        r.draw_target     = a.draw_target;
        r.pitch_name      = a.pitch_name;
        r.ripple_pinned      = a.ripple_pinned;
        r.ripple_reveals     = a.ripple_reveals;
        r.ripple_take_cap    = a.ripple_take_cap;
        r.ripple_mask        = a.ripple_mask;
        r.ripple_decline     = a.ripple_decline;
        r.ripple_free_tutor  = a.ripple_free_tutor;
        r.ripple_free_victim = a.ripple_free_victim;
        return r;
    }
    // Copy out and reset: the ONLY way a cast reads them.
    CastRiders Take()
    {
        CastRiders r = *this;
        *this = CastRiders{};
        return r;
    }
};

// Finds the optimal set of spells to cast in one main phase by exhaustive
// subset enumeration (O(2^|hand|), tractable for hand sizes up to ~15).
//
// Evaluation accounts for tempo: creatures are valued at power * expected
// remaining attacks, not just immediate damage. This prevents the solver
// from always preferring burn over board development.
//
// Sacrifice-land spells are always placed last in the execution order so
// that other spells have already tapped their lands before the sacrifice
// fires, minimising the real cost of the additional cost.
// =================================================================================================
// NO GREEDY INSIDE THE SEARCH WINDOW -- A FATAL TRIPWIRE, NOT A FLAG
// =================================================================================================
//
// *** USER DIRECTIVE 2026-10-01, and it is the REASON this is an abort rather than a counter: ***
//   "I want to end this with code deletion. I don't want it coming on again."
//   "It has been a long time since I started pushing agents to remove this and it keeps recurring.
//    One of the agents even mentioned throwing an error or aborting if we hit greedy in the search
//    window. I think I would like to do that as I am seriously tired of this coming back."
//   "It needs to cause a full failure to run if it happens anywhere." / "So that we are forced to
//    fix it."
//
// THE RULE. `TurnSolver::Solve()` is the greedy one-shot plan chooser -- it picks a main-phase play
// without searching. The governing doctrine (USER 2026-09-05, verbatim in
// docs/design/greedy-in-the-searched-window-status.md) permits greedy in exactly four places:
// beyond the search horizon, this-turn combo go-off heuristics, mana allocation, and non-dork
// attack decisions. Only the FIRST of those can reach this function, so the invariant is simply:
//
//     TurnSolver::Solve() may be entered only where the search has NO depth left to spend.
//
// WHY A COUNTER WAS NOT ENOUGH, which is the whole point. greedysite below already counted this and
// printed it, behind MTG_M2_YIELD_STATS -- off by default. A diagnostic nobody runs cannot stop a
// regression, and the history here is three separate re-introductions (the per-deck interior-m2
// opt-ins, deleted 2026-09-05; the bp-continuation fallbacks, deleted 2026-09-17; and the rollout
// second main, deleted 2026-10-01). Each was removed, each came back as a new code path, and each
// was invisible until someone went looking. This makes the invariant unskippable.
//
// WHY THE DEPTH IS A FRAME AND NOT ONE GLOBAL. The question "is there depth left" is LOCAL: the
// playout's per-turn solve legitimately runs at `turn_depth` (search_leaf_depth, normally 0) while
// an outer SolveWithLookahead frame still holds depth 5. Keying on the outermost frame would abort
// every run on a legal playout. So every function that carries a search depth opens a Frame with
// ITS OWN depth, and the guard reads the innermost -- which is the depth the dispatching site is
// actually operating at. kNoSearch means no search frame is on the stack at all (the live
// executor's own turn), where greedy is the normal d0 play path.
//
// IF THIS TRIPS: do not silence it and do not add a flag to bypass it. The dispatch site it names
// is a main-phase decision inside the searched window; route it through the search (the ladder is
// in searched-second-main-unconditional.md), or -- with USER APPROVAL, never an agent's call --
// stop considering that phase at all. Those are the only two sanctioned outcomes, per USER
// 2026-10-01: "We either do not consider the main at all, or we search it."
#include "../core/GreedyWindow.h"   // namespace greedywindow (moved there verbatim; core resolvers read it)

// MANA-ORACLE / ACT-DROP AUDIT (mana-clean gate claude-queue-20261120b, 1 Drop Burn ORACLE-GAP 4,881): a trailing
// face / self Grim Lavamancer ping (GraveyardExileAbility mode 3) that did not resolve was never reported as a dropped
// activation, so the oracle read the engine as realising the whole plan and flagged ORACLE-GAP where the engine had
// dropped the ping (e.g. {Fireblast, suspend Rift Bolt, gy-exile Lavamancer}: Fireblast took the Mountain whose {R}
// the ping needed). NoteGraveyardDamageDrop names it to the act-drop sink (armed only by the oracle / plan dump) and
// the MTG_ACT_DROP_AUDIT counters; both apply worlds call it from their trailing pass. g_gy_damage_hoist_probe is set
// around the pre-cast HOIST (SpectacleGraveyardDamageFirst), whose failure only defers the ping to the trailing pass.
// Reporting only: no play reads either, so every game is byte-identical with the oracle off.
extern thread_local bool g_gy_damage_hoist_probe;
void NoteGraveyardDamageDrop(const GameState& state, const Action& a);
// ...and its twin for a GraveyardReturnAbility (Haven of the Spirit Dragon) that did not activate: unpaid, its source
// tapped for mana earlier in the plan or gone, or no legal target left. Unreported, the oracle read such a plan as
// realised whole (Dragons gate claude-queue-20261125a ORACLE-GAP). Reporting only, like the above.
void NoteGraveyardReturnDrop(const GameState& state, const Action& a);

// CAST-CAP CENSUS (MTG_CAST_CAP_TRACE=1, default off; reporting only -- no play reads it). Counts every place the
// turn's cast cap (Irencrag Feat, GameState::casts_remaining_this_turn) removed or refused something, per site, and
// prints the totals at exit, so a batch says whether a deck's play ever reaches one (the hand-loop skip and the
// end-of-collect filter at a SPENT cap, an order that breaches the cap, a subset over a LIVE cap, and the two apply
// worlds' execution-time refusal). Atomic: a threaded batch aggregates.
namespace castcap {
enum Site { HandSkip = 0, CollectFilter, OrderBreach, BaseBreach, SubsetSolve, SubsetEnum, ApplyRefuse, ExecRefuse, kSites };
void Note(Site site);
}

class TurnSolver
{
public:
    // ---- HUMAN PRE-TAP (viewer only; MTG_HUMAN_PRE_TAP, default ON) ---------------------------
    // "I think we probably need an alternative fallback for the user, so they can tap and pay mana
    //  as they desire ... for fixing poorly allocated taps or mana usage while still being able to
    //  give good feedback on the mana usage by the engine." -- USER, EldraziDisplacerFlicker 2026-09.
    //
    // ONE pre-tap: tap the permanent `name`#`num` for one specific face `color`, into
    // state.floating_mana, BEFORE the line's payments run. Because every payment path spends
    // floating mana first (TapForCostSharedOnce's SpendFloatingTowardCost, before it taps
    // anything), a human who pre-taps exactly the sources they want has DICTATED that part of the
    // allocation; whatever they leave untapped is still the engine's to allocate. So this is a
    // FALLBACK, not a new default -- with no pre-taps declared the engine's allocator is untouched
    // and every apply is byte-identical.
    //
    // `position` is how many of the human's DECLARED ordered entries run before this tap, so a tap
    // can sit mid-line ("crack the Clue, tap Kitchen for {G}, then blink"). It rides the same
    // `--cast-order` full-order list the action sequence does (AIEngine::ReorderPlanCasts), which
    // is also what makes a saved reference replay a pre-tapped line unchanged: the viewer records
    // that list per main-phase decision and the reference checks reconstruct it verbatim.
    //
    // `color` is a Color cast to int, or -1 for "not stated" -- which is REJECTED rather than
    // guessed (see ApplyHumanPreTap): a silently-fixed pre-tap is exactly the mis-allocation this
    // feature exists to let the human correct.
    //
    // `aura_colors` is the second half of the same choice, and it exists because a land Aura can be
    // a CHOICE too: Fertile Ground / Trace of Abundance add "an additional one mana of any color"
    // when the enchanted land taps, and CR 106.1b makes that colour a decision at resolution, not a
    // property of the permanent. Before this the human picked the LAND's face and the Aura's mana
    // silently arrived as `wild` -- a pool unit of a kind the user's own doctrine says only the
    // SEARCH may hold ("Generic mana exists only in COSTS"). One entry per any-colour Aura on the
    // host, POSITIONALLY matched against AnyColorLandAuras (battlefield order). EMPTY means "not
    // stated", which keeps today's `wild` credit and is what makes every already-saved reference
    // replay unchanged; a STATED colour that the Aura cannot make is rejected, never guessed, on the
    // same argument as `color` above.
    //
    // `combo` is a MULTI-LETTER face (`tap=Izzet Signet#5:UR`, `tap=Cascade Bluffs#9:UU`): the exact
    // mana a mana-CONVERSION source's fed activation adds (USER 2026-10-22: "change the Tap Mana
    // feature to allow me to use artifact and creature sources"). A filter's output is several units
    // at once, and Cascade Bluffs' {U}{U} / {U}{R} / {R}{R} is a choice the rules leave to the
    // player, so one letter cannot name it. Colours in token order (matched as a MULTISET, so `:RU`
    // means the same as `:UR`); `color` stays -1 for a combo. EMPTY for every single-letter token --
    // i.e. every token any reference has ever recorded, which therefore parses exactly as before.
    struct PreTap
    {
        std::string name;        // the permanent's card name (display + the wildcard match key)
        int         num   = 0;   // Card::m_number -- WHICH copy. 0 = "any untapped copy of `name`"
        int         color = -1;  // static_cast<int>(Color) of the face to tap for; -1 = unstated
        int         position = 0;// declared ordered entries that precede it (LineSpec leaves it 0)
        std::vector<int> aura_colors;   // one Color-as-int per ANY-COLOUR land Aura on the host
        std::vector<int> combo;         // a multi-letter face (>= 2 Color-as-int); empty otherwise
        bool sac_crack = false;         // oracle-only: an on-demand land's crack, distinct from its plain tap
        bool sac_fodder = false;        // oracle-only: EAT this body through the live §2b sac-for-mana outlet
                                        // (Skirk Prospector, Utopia Mycon) -- the payer's kind-5 source, not a tap
        int  feed_color = -1;           // oracle-only: the floating unit (Color-as-int) that pays a fed generic
                                        // converter's {1} feed (Ferrous Lake); -1 = the float payer's own pick
        bool operator==(const PreTap&) const = default;
    };

    // MULTI-LAND PLANS (Grozoth G9, USER 2026-12-26; MTG_MULTI_LAND_PLANS): a land a plan plays LAND-FIRST, BEFORE
    // its own land drop (Plan::land_to_play), when an extra drop (Exploration, Azusa, Fastbond) is open at the plan's
    // root. Each entry carries the land's whole searched choice (the land-entry pin rides entry_pin exactly as
    // Plan::rad_mode does for the plan's own land). Only a PREFIX-ELIGIBLE land (MultiLandPrefixEligible: a land whose
    // definition reads no land and carries no fanned choice) is ever a prefix. See EnumeratePlansWithLandUncached's
    // multi-land block and docs/design/analysis-Grozoth.md G9.
    struct PreLand
    {
        std::string name;
        std::string fetch_target;
        std::string face;
        int         entry_pin = -1;
        bool operator==(const PreLand&) const = default;
    };

    // Owned admission segment. This is neither an observed-phase entry nor a
    // captured tail: the whole plan still executes from its real original entry.
    // Immutable values survive copies, canon continuation tagging and cache hits.
    struct OrchardCollectionPrefix
    {
        std::vector<Action> taps;
        std::vector<int> hand_numbers; // physical post-trigger hand used by tail collection
        int next_token_number = 0;
        bool operator==(const OrchardCollectionPrefix&) const = default;
    };
    // Collection-local storage sharing; logical per-reference cache prices remain unchanged.
    class OrchardCollectionPrefixPool
    {
        std::unordered_map<std::uint64_t, std::vector<std::shared_ptr<const OrchardCollectionPrefix>>> m_bound;
    public:
        std::shared_ptr<const OrchardCollectionPrefix> Intern(std::shared_ptr<const OrchardCollectionPrefix> prefix);
    };
    struct OrchardCollectionPrefixRef
    {
        std::shared_ptr<const OrchardCollectionPrefix> value;
        explicit operator bool() const { return static_cast<bool>(value); }
        const OrchardCollectionPrefix* operator->() const { return value.get(); }
        const OrchardCollectionPrefix& operator*() const { return *value; }
        OrchardCollectionPrefixRef& operator=(std::shared_ptr<const OrchardCollectionPrefix> v)
        { value = std::move(v); return *this; }
        bool operator==(const OrchardCollectionPrefixRef& other) const
        {
            return value == other.value || (value && other.value && *value == *other.value);
        }
    };

    struct MainSetupPrefix;
    struct MainSetupPrefixRef
    {
        std::shared_ptr<const MainSetupPrefix> value;
        explicit operator bool() const { return static_cast<bool>(value); }
        const MainSetupPrefix* operator->() const { return value.get(); }
        const MainSetupPrefix& operator*() const { return *value; }
        bool operator==(const MainSetupPrefixRef& other) const;
    };

    struct Plan
    {
        // The set of plays to execute this main phase. Execution order is canonical
        // (ActivateVial -> hand casts -> sacrifice-land casts -> graveyard casts ->
        // Land's Edge discards), applied by ApplyPlanDirect / AIEngine::TakeTurn.
        std::vector<Action> actions;
        OrchardCollectionPrefixRef orchard_collection_prefix;
        // A fully materialized, no-reveal setup followed by a recollected tail.
        // Actions execute flat, while payment context switches exactly once.
        MainSetupPrefixRef main_setup_prefix;
        int  value          = -1;   // -1 = nothing castable
        // EnumeratePlansWithLand scratch: the provider's land-drop key among equal plans
        // (DecisionProvider::LandPlanTieKey), stamped just before that function's final sort and read
        // only by it. -1 = no provider opinion. Never part of any signature or key.
        int  land_tie_key   = -1;
        bool wins_this_turn = false;

        // COMBO OFF (human menu only): this plan is the standalone go-off whose TRIAL APPLY was
        // actually run and actually won (EnumerateMainPlans' `verified` branch -- ApplyPlanDirect
        // then OpponentHasLost). It is the ONLY thing entitled to say "wins this turn".
        //
        // WHY IT EXISTS. `verified` used to be a local that never left the enumerator, so both
        // label sites keyed on the ACTION alone (`chosen_x > 3`) and cheerfully stamped
        // "-- COMBO OFF: wins this turn" onto a plan whose trial apply had never run. That is not
        // a corner case: the verify is skipped whenever the provider's cheap projection says a kill
        // is out of reach (`plausible == false`), and on a sink-less board it always does, because
        // ScanHandSinks is human-play-gated and so the projection cannot see the Living Wish ->
        // Essence Depleter route the COUNT was sized on. The surviving plan is then the deliberately
        // retained BANK (the 2026-09-08 best_bank branch) wearing a winner's label -- EDF seed 10 T4
        // "blink Peregrine Drake x9 -- COMBO OFF: wins this turn" ran its nine blinks and left the
        // opponent on 20 (user-reported 2026-09-09), and seed 2's x23 bank says it too.
        //
        // Default false, set only on the verified branch, read only by --claude-play output. The
        // search never reads it and no digest keys on it, so autonomous play is byte-identical.
        bool combo_off_verified = false;

        // ...and the DISPLAY half, which is a different question and now has a different answer.
        // USER, 2026-09-10: *"we simply do not get the Combo Off button in enough cases"* and
        // *"we should just come up with some rules that -> combo off is possible"*. So the button
        // is shown when the provider's RULE TABLE (DecisionProvider::ComboOffPossible -- board
        // inventory only, no search) says a go-off is possible from here; `combo_off_verified`
        // stays the strictly stronger claim that a trial apply actually ran and actually won, and
        // is the only thing entitled to print "wins this turn". A plan carrying `offered` but not
        // `verified` runs the go-off on click and, if it does not win, says so loudly rather than
        // pretending (AIEngine's combo_off branch emits the failure event).
        //
        // Both flags are human-menu only and neither is read by the search or any digest.
        bool combo_off_offered  = false;
        // Search alternative: the payer may crack Lake before the next eligible bill. Kept in the
        // byte after combo_off_offered so the Plan's layout does not grow.
        std::int8_t early_ondemand_crack = -1;
        // SEARCHED DEFENSE OF THE HEART PUT LIST (MTG_DOTH_AXIS, 2026-10-29): the NEXT upkeep's put lists, packed
        // exactly as GameState::scripted_doth_put (a rank per trigger ordinal into the resolution-time option
        // list, rank 0 = the provider's pick, + the count of ordinals it covers); -1 = write nothing. Written
        // write-when-set by WritePostApplyStatePins and consumed at that upkeep in both worlds. Chosen where
        // the search crosses the turn boundary (the BOUNDARY FAN, TurnSolver.cpp BoundaryFan: one crossing
        // per option, the provider's first so it wins ties) and recorded on the plan of the turn that crossed.
        // An int32 in the 5-byte hole after combo_off_offered (gdb ptype /o: 36; sizeof(Plan) unchanged).
        std::int32_t doth_put_choice = -1;
        // Which rule fired, for the viewer label, the logs and the fixture harness.
        std::string combo_off_rule;

        // Pump-waste tie-break flag (SubsetPumpWasted): this plan casts a target_own_creature
        // alt payload (Invigorate) whose pump cannot be used -- no ready attacker, or the
        // plan's own payment must tap the pump's target. Consequence is ORDERING ONLY:
        // MoveOrderPlans sorts flagged plans after their siblings (below wins_this_turn,
        // above value), so among horizon-TIED wins the first-verified-win commit prefers the
        // line the tuned auto-fire hold would pick; a strictly better flagged line still
        // wins its pass. Derived deterministically from (state, actions) at enumeration.
        bool pump_waste     = false;

        // Attack-forfeit tie-break flag (SubsetAttackForfeit): this plan's paid casts cannot
        // be covered without tapping the best own attacker, so committing it forfeits this
        // turn's attack. Same architecture and same ORDERING-ONLY consequence as pump_waste
        // (sorted after it in MoveOrderPlans): among horizon-tied plans, prefer the line that
        // keeps the attack live; a strictly better flagged line still wins its pass. Built for
        // the AL split's non-pump dump residual (antilife-main-phase-split.md, gi113 class:
        // "Remedy now, tapping Hierarch, combat passes" tied with "attack now, Remedy next
        // turn" and move-order committed the forfeit). MTG_ATK_FORFEIT_GATE, default OFF
        // pending measurement + user review.
        bool atk_forfeit    = false;
        // SEARCHED ECHO (MTG_ECHO_AXIS, 2026-10-29): the NEXT upkeep's echo pay-vs-decline, packed exactly as
        // GameState::scripted_echo (an invert mask over the obligations by ordinal + the count of ordinals it
        // covers); -1 = write nothing. Written write-when-set by WritePostApplyStatePins and consumed at that
        // upkeep in both worlds. The axis (AppendSubdecisionAxes) stamps a plan that leaves an obligation the
        // state's pin does not cover with the provider's answer ("follow", mask 0) and emits one clone per
        // non-empty subset of those new ordinals with the answer inverted, so pay AND decline are both
        // searched and the provider only orders them. An int16_t in the 2-byte hole after atk_forfeit
        // (gdb ptype /o: 74; sizeof(Plan) unchanged).
        std::int16_t echo_choice = -1;

        // Searched dork attack/hold choice (MTG_DORK_ATK_SEARCH): -1 = not contested at this
        // node (natural heuristic combat, the default); 0 = contested, search chose the
        // natural HOLD; 1 = contested, search chose RELEASE (held dorks attack). Carried on
        // the committed line's m1 plan and pinned into the executor's DeclareAttackers
        // (AIEngine m_atk_release_pin -- the discard-pin pattern), so the realised combat is
        // the one the scored line simulated.
        int  atk_dork_release = -1;

        // Cast-ordering search (C): when true, ApplyPlanDirect executes the non-sacrifice
        // hand casts in `actions` VECTOR ORDER instead of the canonical enabler-first
        // bucketing -- so the search can explore orderings the canonical heuristic batches
        // wrong (e.g. enabler/destroy-all-payload interleaving: Tainted Remedy -> Reverent
        // Silence -> Tainted Remedy -> Reverent Silence, where casting both Remedies first
        // lets the first Reverent wipe both). Default false => canonical order (byte-
        // identical). Set only by the gated ordering enumeration (MTG_SEARCH_ORDER /
        // MTG_UNPRUNED), which dedups orderings by end-of-phase state.
        bool searched_order = false;
        // Preserve the reverse Worldfire Skerry cantrip sibling as a distinct
        // plan without changing signatures of other decks' searched orders.
        bool wf_skerry_ponder_before_brainstorm = false;

        // (Plan::vial_after_casts -- the searched before/after-the-casts Vial-put axis -- is GONE:
        // a Vial put is sequenced like a CAST of its card in both apply worlds, USER 2026-10-06.)
        // SEARCHED SOULBOND DECLINE (USER 2026-10-06, WhiteKnights): this plan casts a soulbond
        // creature (Silverblade Paladin) and DECLINES to pair it ("you MAY pair", CR 702.46b).
        // Enumerated as a twin of the base plan ONLY when every legal partner on the board is below
        // 2 power (a lone 1/1 token) -- "you could have only a 1/1 token unpaired and a paladin
        // enter. In that case it could make sense to search" -- so pair-now vs wait-for-a-real-
        // partner is scored, not guessed. Never in human play (the viewer's pairing dialog is the
        // decision there). Folded into the plan hash, SamePlan and the dedup signature; applied
        // lockstep by ApplyPlanDirect and AIEngine::TakeTurn via PlanSoulbondDeclineScope.
        bool soulbond_decline = false;

        // UNBRANCHED-CANON CONTINUATION (set only by TurnSolver::BpUnbranchedCanon, the shared
        // canonical default at a breakpoint the plan does not branch on). Such a continuation is an
        // UNCHALLENGEABLE default -- cands.front(), with no EMPTY sibling at that occurrence -- so its
        // board ACTIVATIONS (trade-offs: sacrifice into an outlet, a Pod, an equip) are not applied by
        // the continuation-activation dispatch (ApplyPlanDirect's apply_continuation_activations and
        // AIEngine's committed-line mirror, lockstep); its casts still are, exactly as before 97dec4b3.
        // A searched pick (bp_choice variant / node child) never carries the flag. See
        // docs/design/combined-gt-2026-10-04.md (minotaur s5005 gi971).
        bool cont_canon = false;

        // HUMAN-DECLARED ACTION ORDER (viewer only; MTG_HUMAN_LINE_ORDER). searched_order pins the
        // order of the hand CASTS only -- board activations still run in ApplyPlanDirect's trailing
        // pass, i.e. after every cast and among themselves in whatever order the ENUMERATOR emitted
        // them (battlefield index order, which is just the order the permanents happened to enter).
        // That is what made "crack the Clue to draw, THEN blink Emiel to untap the land" inexpressible
        // in one line on EldraziDisplacerFlicker: the Clue sorts after Emiel, so the human had to
        // commit two separate lines and eat an extra decision point (USER 2026-09-10, "the order is
        // off for Emiel activations and Kitchen activations ... Ideally the order I provide would be
        // followed as-is. It's up to me to make sure the order is correct.").
        //
        // When true, ApplyPlanDirect walks `actions` ONCE in vector order and dispatches each one
        // where it stands -- casts and board activations interleaved -- instead of casts-then-
        // trailing-pass. Set ONLY by AIEngine's --cast-order side channel (ReorderPlanCasts) under
        // HumanPlayActive(); the search never sets it, so every rollout / autonomous / GT apply is
        // byte-identical. Deliberately absent from PlanSignature and PlansEqual for the same reason:
        // it is not part of the search's plan space.
        bool human_action_order = false;
        // THE HUMAN'S WHOLE SEQUENCE (viewer only; the "**" --cast-order list, USER 2026-10-22: "The
        // viewer should use exactly the order I give. Same for everything else in the viewer.").
        // human_action_order sequences casts, Vial puts and the IsTrailingActivation kinds; every
        // other kind the human can queue ran in a canonical pass of its own (the land first, sac-land
        // casts / retrace / Land's Edge / Krenko after the casts, a declared sac-for-mana / suspend /
        // convoke tap / land-search crack before them). With human_sequence set,
        //   * actions[0, human_seq_len) are the human's queued steps IN QUEUE ORDER, each dispatched
        //     where it stands whatever its kind (ApplyPlanDirect's apply_human_step);
        //   * actions[human_seq_len, end) are the plan's actions the human did NOT queue (an implicit
        //     self-sacrifice mana source): mana/suspend kinds before the first step, the rest after
        //     the last one (TurnSolver::ApplyHumanSequencePin states the rule);
        //   * human_land_step is the land drop's step index (the land is a step, so a pre-tap's
        //     `position` counts it): -1 = the land is not positioned (land-first, as always).
        // Set ONLY by TurnSolver::ApplyHumanSequencePin from AIEngine's side channel under
        // HumanPlayActive(); the search never sets it. Absent from PlanSignature / PlansEqual for the
        // reason human_action_order is.
        bool         human_sequence  = false;
        std::int8_t  human_land_step = -1;
        std::uint8_t human_seq_len   = 0;
        // HUMAN LINE JOINT PAY (viewer only; MTG_HUMAN_LINE_JOINT_PAY, Morph INT-14). Set ONLY by
        // PrepareHumanCommit (AIEngine.cpp) on a "**" sequence whose as-queued apply comes up SHORT on some
        // step (a cast drop or a failed activation payment) while the same apply with this set pays every
        // step: ApplyPlanDirect then pays the WHOLE line -- every cast's and every activation's mana --
        // in ONE joint solve before the walk (TurnSolver::HumanLineJointPrepay) and each step drains its own
        // share of the float. USER 2026-11-13: "our mana handling should be smart enough to address
        // shortfalls in part of the plan". Absent from PlanSignature / PlansEqual (not in the search's plan
        // space; a payment instruction like human_pre_taps).
        bool         human_joint_pay = false;

        // HUMAN PRE-TAPS (viewer only; MTG_HUMAN_PRE_TAP) -- see TurnSolver::PreTap. Applied by
        // ApplyPlanDirect at each entry's declared `position` in the ordered walk, so the mana is
        // in the float before the payment that should spend it. Set ONLY by AIEngine's
        // --cast-order side channel (ReorderPlanCasts) under HumanPlayActive(); the search never
        // sets it, so every rollout / autonomous / GT apply is byte-identical. Deliberately absent
        // from PlanSignature and PlansEqual, for the same reason human_action_order is: it is not
        // part of the search's plan space, it is a payment instruction riding on top of one.
        std::vector<PreTap> human_pre_taps;

        // HUMAN QUEUED-CONTINUATION UNTAP DEMAND (viewer only; MTG_UNTAP_LINE_DEMAND) -- a bitmask
        // over static_cast<int>(Color) naming the colours the human's REMAINING queued line still
        // wants, declared by a `need=<COLOURS>` entry in the --cast-order full-order list. Bound
        // around the apply (HumanUntapNeedScope) so EtbUntapLands can divert ONE untap pick toward
        // a land that serves the continuation -- the macro case, where the continuation is known
        // exactly. 0 for every plan that declared none, which is every autonomous apply and every
        // rollout, so they are byte-identical. Absent from PlanSignature/PlansEqual for the same
        // reason human_pre_taps is: it is an instruction riding on a plan, not part of the search's
        // plan space.
        int human_untap_need = 0;
        // (Placed after human_untap_need, in the 4-byte hole before would_drop: no size cost.)
        // SEARCHED LANDFALL TARGET (2026-10-15; Phylath, World Sculptor's "put four +1/+1 counters on
        // target Plant you control"). -1 (default) == the provider's front class at every targeted
        // landfall trigger; k >= 1 == the class ranked k in DecisionProvider::LandfallCounterTargetOrder
        // over the identity-folded legal targets (LandfallTargetFoldKey), computed AT EACH TRIGGER's
        // resolution state and clamped. A WHOLE-TURN POLICY, not a consumed pin (the Emiel
        // etbcounter_choice precedent: one variant per class rank per base plan, so the cost stays
        // additive): installed by both worlds for the turn (ScriptedLandfallTarget, turn-scoped) and
        // folded into the solve memo key while live. Emitted by AppendSubdecisionAxes only for a deck
        // whose list holds a targeted landfall card, and only for plans in which a land can enter.
        int landfall_target_choice = -1;

        // Casts this ORDERING declares but provably cannot make -- filled only by the cast-ordering
        // enumeration, by watching the apply on its scoring copy. It is a LABEL, never a filter: two
        // orderings of one cast set can differ entirely in what actually resolves (Living Wish before
        // Trace of Abundance spends the board's only white, so Trace is dropped), and the dropping
        // one sorts first, so a human picking by summary picks the line that silently does less.
        // Surfaced as the decision JSON's `drops`. Empty for every plan that makes all its casts,
        // and for every deck that never runs the ordering search -> byte-identical there.
        std::vector<std::string> would_drop;

        // Land drop folded into the plan (searched alongside spells). When
        // land_decided is true the executor plays exactly land_to_play this turn
        // ("" == a deliberate defer / no land available); when false the land was
        // not searched (depth-0 static Solve plans) and the executor falls back to
        // the greedy land heuristic. Folding the land into the plan keeps the land
        // choice consistent between the real game and the lookahead rollout — the
        // rollout re-searches lands every turn exactly as the real game does.
        bool        land_decided = false;
        // (Placed beside land_decided, in the padding before land_to_play: no size cost.)
        // SEARCHED LAND-DROP POSITION (2026-10-15, the Landfall deck): WHERE in this plan's cast
        // sequence the land is played. It used to be a bool (land_after_casts: first, or after ALL the
        // casts); it is now a position, because "cast Khalni Heart Expedition, play the land (a quest
        // counter), THEN cast Rampant Growth with the new land's mana" and "cast Avenger of Zendikar,
        // play the land (its counters), THEN cast Khalni with the land's mana" put the land in the
        // MIDDLE of the sequence -- lines the two-valued axis could not express at any budget.
        //
        //   kLandSlotFirst (0, default) -- before every cast: the historical order, byte-identical.
        //   kLandSlotAfterCasts (-1)    -- after ALL the plan's main casts (the old land_after_casts
        //                                  == true; the `landafter=` verb, unchanged), through the
        //                                  Karoo deferral path in both worlds.
        //   k >= 1                      -- right after the k-th cast of this plan's cast section that
        //                                  puts a landfall or land-play watcher onto the battlefield
        //                                  (TurnSolver::PutsLandfallWatcher), counted in DISPATCH order,
        //                                  before the next cast -- so every later cast can spend the
        //                                  land's mana. If fewer than k such casts are dispatched, the
        //                                  land falls back to the after-all-casts point (never lost).
        //
        // Positions are only ever right AFTER a watcher cast because those are the only ones the
        // land's timing can matter at: moving a land later past a NON-watcher cast triggers the same
        // watchers and gives the land's mana to fewer casts. A position-k plan also dispatches its
        // tied-rank watcher casts ahead of tied non-watchers (LandSlotWatchersFirst: only the
        // otherwise-arbitrary plan-order tie-break moves, never a provider rank), so "Khalni, land,
        // Rampant Growth" is reachable whichever card the hand happened to list first.
        //
        // EMITTED ONLY where the order can matter (a deck with a landfall or Horn watcher, a plan
        // that casts that watcher -- GameState::deck_has_landfall keeps other decks byte-identical):
        //   -1: cloned from each DEFERRED-drop plan (casts enumerated, so affordable, WITHOUT the land)
        //       once per offered land option;
        //   k : cloned from each LAND-FIRST plan (casts enumerated WITH the land's mana) once per
        //       watcher cast it holds -- so a k-plan's hand_index values index the POST-drop hand,
        //       exactly like its land-first base (PlanCastsEnumeratedPostDrop).
        // Every land-first plan stays enumerated alongside, so the axis is lossless. Composes with the
        // other land sub-decisions (fetch_target / land_face / rad_mode / scry_choice / bounce_choice
        // and land_from_top ride to the deferred play). Human play: `landafter=` (-1) and the
        // `landat=<k>` modifier (after the line's k-th cast; CheckLine maps it to the watcher count).
        //
        //   <= -2 (KAROO PLANS ONLY, MTG_KAROO_POSITION, 2026-10-22) -- a Karoo is played AFTER the
        //       casts by default (land_slot 0 on a Karoo plan means that, the karoo_deferred rule);
        //       TurnSolver::KarooSlotBefore(r) plays it right BEFORE the r-th dispatched action that
        //       TurnSolver::KarooSlotCounts (an observer of the land entering), so "Selesnya Sanctuary,
        //       then Rest for the Weary for 8 before combat" is a line. Cloned from each Karoo plan once
        //       per counted action it holds; the bounce returns (and floats, if untapped) a land at that
        //       point. Human play: `land=<Karoo>;landat=<k>` (k casts before it, 0 = first).
        int8_t      land_slot = 0;
        // (Placed after land_slot, in the same padding before land_to_play: no size cost --
        // which is exactly why kPlanDomAssertedSize cannot notice it; the census key carries it by hand.)
        // THE LAND'S SOURCE ZONE (2026-10-15, Courser of Kruphix: "You may play lands from the top of
        // your library"). false (default) == land_to_play names a HAND copy, as always; true == it
        // names the library TOP, which must still be that card when the drop is played (both worlds'
        // PlayLandByName / TryPlaySpecificLand refuse a mismatch rather than substitute a hand copy --
        // a silent swap is the auras-gi20 divergence class). EVERY site that carries land_face carries
        // this too (record / replay / continuation / deferred play), and every plan identity key folds
        // it: a top Forest and a hand Forest leave different libraries and hands, so they are
        // different lines, BRANCHED and never folded. Composes with land_slot (a top land played
        // after a cast) and the other land sub-decisions. Human play: the `landtop=` line verb.
        bool        land_from_top = false;
        // MULTI-LAND COVER, VERIFIED (Grozoth G10; see MultiLandCoversDrop). Set ONLY by the generation pass that built
        // this plan's list (MultiLandVerifyCover, at the end of MultiLandAppend), and only after it FOUND in that same
        // list every two-land line the cover claims ("this plan's lands + Y, then its casts" for every land option Y
        // left in hand). The static test alone was not enough: a breadth cap (CapGroupsBySituationalRank) on the
        // post-X sub-board, or a group-wave tranche (where no composite is built), can drop that line while the plan
        // itself survives, and the suppressed breakpoint was then the only route to it. A DERIVED bit: a function of
        // the plan and its root list. A plan built anywhere else keeps false, which opens the breakpoint exactly as
        // before (the superset direction). Sits in padding (no size change).
        bool        ml_cover = false;
    int         land_exile_number = 0; // exact native-exile land; mutually exclusive with top
        std::string land_to_play;
        // MULTI-LAND PLANS (see PreLand): lands played land-first, in order, BEFORE land_to_play. Empty for every plan
        // of a deck without an open extra drop (and whenever MTG_MULTI_LAND_PLANS=0), so those plans are unchanged.
        std::vector<PreLand> pre_lands;

        // Fetchland search target (Pass 2 of the real-fetch model): when land_to_play is a
        // fetchland and FetchCandidates returned MORE THAN ONE legal target, the land
        // enumeration emits one Plan variant per candidate, each carrying the chosen target
        // here so the rollout (PlayLandByName -> PerformFetch) and the realised game
        // (TryPlaySpecificLand) fetch the SAME land. Empty == use the heuristic's top pick
        // (the single-candidate / Pass-1 case). Parallels Action::tutor_target for the
        // [[heuristic-then-search]] "heuristic narrows, search decides" land choice.
        std::string fetch_target;

        // Modal double-faced LAND (Pathway) face choice: when land_to_play is an MDFC land
        // (params.mdfc_back_name set), the land enumeration emits one Plan variant per face,
        // each carrying "" / "front" (play the front, e.g. Branchloft {G}) or "back" (play the
        // back, e.g. Boulderloft {W}) here. PlayLandByName / TryPlaySpecificLand swap the entering
        // permanent's identity to the chosen face so its colour locks. Empty == front (default /
        // non-MDFC). Parallels fetch_target: a plan-level land sub-decision, searched not narrowed.
        std::string land_face;

        // Land ETB scry/surveil disposition (Temple of Epiphany etb_scry, Thundering Falls
        // etb_surveil): which candidate of TopDispositionCandidates that look takes. -1 (default)
        // == the provider heuristic decides at resolution, byte-identical to no branch. k >= 0 ==
        // the land enumeration emitted one Plan variant per candidate and the search -- not
        // ScryKeepOnTop -- picks. The disposition resolves INLINE inside the land's ETB, so it
        // cannot be an Action; it is pinned for the apply instead (ScriptedTopChoice), exactly as
        // bp_choice pins a breakpoint continuation. Parallels fetch_target / land_face: a
        // plan-level land sub-decision, searched rather than narrowed.
        // See docs/design/searched-scry-disposition.md.
        int scry_choice = -1;

        // Mariposa Military Base's "you may have this land enter tapped; if you do, you get two rad
        // counters". -1 (default) == DECLINE, which is what the engine did unconditionally before
        // 2026-09-02 and keeps every other deck byte-identical. 0 / 1 == the land enumeration
        // emitted one Plan variant per mode and the SEARCH picks, on the user's instruction: "We
        // probably shouldn't always decline the rad counters, since it draws more cheaply with them
        // out." A hardcoded answer either way is a greedy heuristic standing where a searched
        // decision belongs.
        //
        // Both sides of the trade are modelled, which is the precondition for searching it at all:
        // the counters discount the land's own {5} draw by {1} each, and they carry the rad MILL
        // (ApplyRadMill) that costs life and eats the counters. Carried into the drop through
        // LandPlayOptions::rad_mode by BOTH worlds. Parallels fetch_target / land_face /
        // scry_choice: a plan-level land sub-decision, searched rather than narrowed.
        int rad_mode = -1;

        // SEARCHED KAROO BOUNCE (MTG_BOUNCE_SEARCH; USER 2026-10-08). When land_to_play is a Karoo
        // (etb_bounce_land), which land its ETB returns: -1 (default) == the provider's front pick at
        // the bounce; k >= 1 == candidate k of DecisionProvider::BounceSearchCandidates on the state
        // AT THE BOUNCE (after this plan's casts paid -- which lands are spent is what decides it).
        // AppendSubdecisionAxes emits one variant per further candidate and the SEARCH picks; both
        // worlds install it around the Karoo play (ScriptedBounceChoice). Parallels scry_choice /
        // tutor_choice: a resolution-time pick bound by index, clamped at resolution.
        int bounce_choice = -1;
        // ...and which BASE plan a bounce variant was cloned from (0 = not part of a bounce fan). The
        // base and its variants share it. METADATA for the bounce fold (MTG_BOUNCE_FOLD): never read by
        // an apply, in no dedup key -- it lets a candidate loop recognise siblings without a content
        // comparison, which is exact because a variant is a clone differing only in bounce_choice.
        int bounce_group = 0;

        // ETB-dig pick (Acclaimed Contender's "look at the top 5, put a Knight into your hand"):
        // which candidate of the provider's ranked EtbDigCandidates the dig takes. -1 (default) ==
        // the provider's top pick, byte-identical to no branch. k >= 0 == the enumeration emitted one
        // Plan variant per candidate and the SEARCH picks. Like scry_choice, the dig resolves INLINE
        // inside the creature's ETB, so it cannot be an Action; it is pinned for the apply instead
        // (ScriptedEtbDig). The dug card goes to HAND and is not castable this turn, so the pick
        // cannot interact with the rest of this turn's subset -- the same property that makes the
        // tutor axis additive rather than an approximation of a cross product.
        int etbdig_choice = -1;

        // Searched TUTOR pick by INDEX (MTG_TUTOR_AXIS_RESOLVE=1): which candidate of the
        // provider's TutorCandidates ranking -- computed AT RESOLUTION, on the true mid-plan state
        // (land played, prefix casts applied, the source on the battlefield, its mana actually
        // spent) -- the fetch takes. -1 (default) == the provider's top pick at that same state,
        // byte-identical to no branch. This is the index-bound form of Action::tutor_target: the
        // name-bound axis ranks every plan's alternatives against one shared PRE-land turn-start
        // state (the located defect -- see the fan-out in EnumeratePlansWithLand), while an index
        // defers the ranking to the state the line actually produces, exactly as scry_choice /
        // etbdig_choice / ponder_choice already do. Pinned for the apply (ScriptedTutor); the
        // first tutor resolution consumes it. The fetched card goes to HAND (or top) and is not
        // castable this turn, so the pick cannot interact with the rest of this turn's subset --
        // the same property that makes the name axis additive.
        int tutor_choice = -1;

        // Searched SAC-LAND TARGET by index (MTG_SAC_AXIS): which candidate of the provider's
        // SacrificeLandCandidates ranking -- computed AT RESOLUTION, on the true mid-plan state
        // (a mid-plan fetch can add a land the turn-start board never held) -- each
        // sacrifice-a-land additional cost (Crop Rotation, Shard Volley) takes. One entry PER
        // SAC ORDINAL in this plan's canonical execution order, because the winning deviation
        // can be the SECOND sacrifice of a turn (cg30: CR#1's default is right, CR#2 must spare
        // the Orchard). Empty (default) == every sacrifice takes the provider's front,
        // byte-identical to no branch; entry k >= 0 pins that ordinal to
        // ranked[min(k, size-1)] (clamp = the tutor axis's duplicate-not-whiff rule); entry -1
        // is per-ordinal inert. Pinned for the apply (ScriptedSacLand list+cursor);
        // PerformSacrificeLandCost consumes one entry per call. Without this axis the sac
        // target was heuristic-only, so no depth or budget could represent the line where a
        // spawn land survives -- the cg30 unrecoverable-regression class.
        // See docs/design/searched-choice-audit.md.
        std::vector<int> sac_pins;

        // SEARCHED LAND-SEARCH PICKS (core/LandSearch.h). Which complete pick of the provider-ordered
        // LandSearchPicks list -- computed AT RESOLUTION -- each land search takes:
        //   land_search_pins -- the in-plan resolutions (Rampant Growth / Search for Tomorrow /
        //     Cultivate resolving, Primeval Titan's ETB, an Evolving Wilds / Myriad Landscape / Khalni
        //     Heart Expedition activation), ONE ENTRY PER LAND-SEARCH ORDINAL in canonical apply order:
        //     the sac_pins shape exactly (ScriptedLandSearch list + cursor; ConsumeScriptedLandSearchPin
        //     takes one entry per resolution; -1 / past the end = the provider's front; k >= 0 =
        //     picks[min(k, size-1)]). Empty == every search takes the front, byte-identical to no axis.
        //   attack_land_search_choice -- Primeval Titan's ATTACK trigger, PACKED per attacking Titan
        //     (kLandSearchPinBits bits each, low first; -1 = unpinned). Decided in main, consumed at
        //     declare-attackers, so it rides GameState::scripted_attack_land_search (the bruna_gather
        //     route).
        //   upkeep_land_search_choice -- Search for Tomorrow cast off suspend at the NEXT upkeep, PACKED
        //     per arrival; rides GameState::scripted_upkeep_land_search (the saga_target / Vial route).
        // Folded into the plan hash, SamePlan, IsApplyEmptyPlan, PlanIsAxisVariant, the census key and
        // (live) the sim / dedup keys.
        std::vector<int> land_search_pins;
        int attack_land_search_choice = -1;
        int upkeep_land_search_choice = -1;
        // SEARCHED LOOK-TOP PINS (Risen Reef + Flamekin Harbinger, 2026-10-18; core/SpellEffects.h
        // ConsumeScriptedLookTopLandPin / ...OrderPin). TWO per-ordinal streams in one list, the
        // land_search_pins shape: LAND entries (< kLookTopOrderBase) steer each "the top card is a
        // land" look-top resolution in apply order (0 = battlefield tapped, 1 = hand, -1 = the
        // provider's LookTopLandToBattlefield); ORDER entries (>= kLookTopOrderBase) steer each entry
        // whose own top-tutor met pending look-top triggers (kLookTopOrderBase + 1 + k = k look-tops
        // before the tutor; kLookTopOrderBase = the provider's default). Empty == every decision takes
        // the provider's default, byte-identical to no axis. A DURING-CAST axis (ContPins::look_top).
        // Folded into the plan hash, SamePlan, IsApplyEmptyPlan, PlanIsAxisVariant, the census key,
        // the dominance Xaxes key and (live) the breakpoint key.
        std::vector<int> look_top_pins;
        std::vector<int> champion_pins; // one resolution-time choice per Prophets ETB this apply
        std::vector<int> dredge_pins; // one physical card number per in-plan optional draw, 0 = normal
        std::vector<int> keranos_targets; // one live target rank per in-plan nonland reveal
        std::int16_t next_draw_dredge_choice = -1; // draw step after this turn's boundary
        // MORPH: the searched opponent-end-step flip (GameState::scripted_eot_face_up, a rank into the
        // EotFaceUpMenu, rank 0 = the provider's front); -1 = write nothing. Recorded by the BoundaryFan's face-up
        // axis on the plan of the turn that crossed; written write-when-set by WritePostApplyStatePins. In the
        // int16 hole after next_draw_dredge_choice (sizeof(Plan) unchanged).
        std::int16_t eot_face_up_choice = -1;
        // The EMERIA / CURSE OF MISFORTUNES UPKEEP PIN (documented below, beside looktake_choice), an int32_t in the
        // 4-byte hole after eot_face_up_choice (sizeof(Plan) unchanged, gdb ptype /o 2026-12-25).
        std::int32_t upkeep_gy_reanimate_choice = -1;
        // Maze's End I3: the CROSSING LAND PUTS pin (Manabond's end-step yes/no + each dumped land's as-enters
        // choice, then Burgeoning's which-land per trigger), recorded where the turn's line crossed the boundary
        // (BoundaryFan's crossing-land digit) -> GameState::scripted_crossing_lands. -1 = none recorded.
        std::int64_t crossing_land_choice = -1;
        // END-STEP BLINK (Flicker 2026-12-18; Teleportation Circle / Soulherder / Thassa): the packed per-ordinal
        // ranks (kEndStepBlinkPinBits each) -> GameState::scripted_endstep_blink, consumed at THIS turn's end step
        // (PerformEndStepBlinks, both worlds). Set by the post-dedup plan fan or recorded where the line crossed
        // the boundary (BoundaryFan's end-step blink digit). -1 = none.
        std::int64_t endstep_blink_choice = -1;
        // The Shrine decisions of the next upkeep and first main (BoundaryFan's Shrine digit) ->
        // GameState::scripted_shrine_crossing. -1 = none recorded.
        std::int64_t shrine_crossing_choice = -1;
        std::vector<int> next_draw_dredge_pins; // all eligible boundary draws, in event order
        int next_klothys_choice = -1; // resolution-time graveyard card and mana mode
        int next_keranos_choice = -1; // resolution-time damage target
        std::vector<int> incinerator_targets; // stable target id per actual queued trigger ordinal
        // Damage-reflection trigger targets (core/DamageReflection.h, dmgrx::t_pins): one stable target id
        // (player p = -1 - p, a permanent its m_number) per reflection CHOICE (a target list of size > 1)
        // in resolution order. Empty == every choice takes the list's front. A DURING-CAST axis
        // (ContPins::reflect_targets), fanned by AppendSubdecisionAxes on reflect_armed decks only.
        std::vector<int> reflect_targets;
        // bp_pre -- the FOURTH breakpoint axis beside bp_choice / bp_at / bp_all: the earlier entries
        // of a deviation SEQUENCE (MTG_BP_DEV_SEQ; docs/design/bp-empty-arm-deferred-site.md 6.1).
        // bp_pre[i] is the continuation choice at
        // class-on occurrence i < bp_at -- a rank or a sentinel, exactly what bp_choice holds -- or -1:
        // untargeted, so that occurrence plays as every untargeted one does (the nested canon). The
        // pair (bp_pre, bp_choice@bp_at) therefore carries several simultaneous deviations, which is
        // what the bp_at axis alone (one deviation per apply) cannot express. Only the wave walker
        // ever sets it, on a compound variant built off an already-scored variant, so it is empty on
        // every other plan and every reader below sees exactly the old single deviation. Ignored when
        // bp_choice < 0 or bp_all. Read through TurnSolver::BpChoiceAt, by the rollout and all three
        // executor twins alike.
        std::vector<int> bp_pre;
        //   combat_crack_choice -- crack Khalni Heart Expedition(s) IN COMBAT, after Primeval Titan's
        //     attack trigger filled them and before damage (a bitmask over the Expeditions eligible at
        //     that point, battlefield order; -1 = no crack). Rides GameState::
        //     scripted_combat_land_search_crack; the cracks' land picks continue the attack stream.
        int combat_crack_choice = -1;
        //   combat_transform_choice -- Bloodline Keeper's {B} transform IN COMBAT (Vampires B), after
        //     Mavren Fein's attack token made the fifth Vampire and before damage: a bitmask over the
        //     transform sources we control at that point, battlefield order; -1 = hold. Rides GameState::
        //     scripted_combat_transform (ApplyCombatTransforms). Folded wherever combat_crack_choice is.
        std::int8_t combat_transform_choice = -1;
        // Militia's Pride: number of declared nontoken attacker triggers for which to pay {W}.
        // -1 = no search pin; 0 = decline all. The shared combat resolver consumes it.
        std::int16_t militia_pride_pay_choice = -1;
        // Well of Lost Dreams (Clerics D): the searched TOTAL X paid over THIS turn's combat lifelink gain events
        // (the count fold: nothing is cast between them and the payment is generic). -1 = unpinned (decline in the
        // search window; the playout's spare policy beyond it). Rides GameState::scripted_well_combat_pay; folded
        // wherever militia_pride_pay_choice is (value-gated: != -1). A combat pin (PlanHasCombatPin).
        std::int8_t well_combat_pay = -1;
        MihailPayChoices mihail_pay_choice; // optional {1} in trigger order (Well: X budget per Well event)
        // Ilharg, the Raze-Boar's attack put (Boars I5a): -1 = no pin (the provider's AttackPutDefault), -2 = decline,
        // > 0 = the CARD NUMBER of the creature card to put (a number, not a rank: a cast between plan time and combat
        // re-ranks the hand -- the Flinger reasoning). Rides GameState::scripted_attack_put. Folded wherever
        // militia_pride_pay_choice is (VALUE-gated: != -1). A positive pin may carry kAttackPutTuckBit (GameState.h):
        // Ilharg's death "may" for the legend-rule loser the put makes (I5b item 3) -- bit = tuck, no bit = leave.
        std::int16_t attack_put_choice = -1;
        // THE TURN'S LEGEND-RULE KEEP (CR 704.5j, Boars LK 2026-11-13): 0 = no pin (the provider's LegendKeepIndex),
        // 1 = keep the OLDEST copy, 2 = keep the NEWEST, for every legend rule of this turn that no name-scoped rider
        // (Action::legend_keep, kAttackPutKeepNewBit) decides: a legendary land drop, a put, a nested free cast, a
        // token / copy entrant, a reanimation. Fanned by AppendSubdecisionAxes' LEGEND-KEEP TURN FAN (the base is
        // stamped 1, the twin 2) only where the turn can reach such a group (LegendKeepTurnFanLive). Rides
        // GameState::scripted_legend_keep (WritePostApplyStatePins, both worlds). Folded VALUE-gated (!= 0) wherever
        // attack_put_choice is, and an axis variant (PlanIsAxisVariantExceptOrder): a twin whose turn met no group
        // lands on its base's state.
        // 3 = keep the new Three Tree City after floating the old one's free {C} before the drop.
        std::int8_t legend_keep_turn = 0;
        // THE NEXT UPKEEP's legend-rule keep (Boars LK3): an upkeep-only route (Marit Lage's Slumber's token, an
        // Emeria / Defense of the Heart put, an upkeep arrival) fires before any plan of its turn, so it rides the
        // boundary: a BoundaryFan digit (rank 0 = 3, covered and the provider's own pick, so ties keep it; then 1 keep
        // the oldest / 2 keep the newest, whichever the provider did not pick), recorded only where the crossing's
        // upkeep met a legend group whose copies differ. Rides bits 2-3 of GameState::scripted_legend_keep
        // (SetLegendKeepUpkeepPin, write-when-set); -1 = none chosen.
        std::int8_t upkeep_legend_keep_choice = -1;
        // THE LAND-SEARCH ACTIVATIONS' POSITION in the cast sequence (follow-up (b) of the land-search
        // design, 2026-10-15; re-expressed in Plan::land_slot's position semantics when the land drop
        // became a position). Every board activation runs in the TRAILING pass, after the plan's
        // casts, so "crack Evolving Wilds / Myriad Landscape / Khalni Heart Expedition, THEN cast
        // Avenger of Zendikar / Phylath" (one more land -> one more Plant from the ETB count) was not
        // one plan, and neither was "cast Avenger, crack (its Plants get the landfall counter), THEN
        // cast Phylath (which counts the crack's land too)". The plan's land-search activations
        // (SacLandSearch / QuestSacLandSearch -- TurnSolver::IsLandSearchActivation) run, together,
        // at ONE position, encoded exactly as Plan::land_slot encodes the land's:
        //
        //   kLandSlotAfterCasts (-1, DEFAULT) -- the trailing pass, as always: byte-identical.
        //   kLandSlotFirst (0)                 -- the PRE-CAST pass (Lotus/Suspend point, before the
        //                                         batch prepay and every cast; after a land-first drop).
        //   k >= 1                             -- right after the k-th TurnSolver::PutsLandfallWatcher
        //                                         action of the plan's own cast section (dispatch
        //                                         order), AFTER the land when land_slot == k too (a
        //                                         Khalni the land just filled is then crackable), before
        //                                         the next cast. A k never reached falls back to the
        //                                         trailing pass (never lost). LandSlotWatchersFirst
        //                                         orders a position plan's tied casts, as for the land.
        //
        // Both worlds realize it through ONE body (TurnSolver::ApplyLandSearchActs) at the same
        // points -- ApplyPlanDirect's pre-cast pass / slot_hook / trailing pass and AIEngine::TakeTurn's
        // twins -- and the trailing pass then skips them (WithoutLandSearchActs). Fanned only for a
        // plan holding both such an activation and a cast whose ETB counts lands (see the axis in
        // AppendSubdecisionAxes); every other plan keeps -1.
        int8_t land_search_act_slot = -1;
        // A held fetch used before this turn's land drop (for example, to let
        // Drowned Catacomb see the fetched Island/Swamp). The activation is
        // still the slot-0 prefix; this bit moves that prefix before the drop.
        bool land_search_before_land = false;
        // SEARCHED COMBAT LANDFALL TARGET (2026-10-17; placed after land_search_act_slot, in its padding --
        // measured no size cost). The RANK every targeted landfall trigger (Phylath) takes for the lands
        // THIS turn's combat puts -- Primeval Titan's attack fetch and the in-combat Khalni crack. Distinct
        // from landfall_target_choice, the MAIN-phase policy (installed for the apply only): one shared
        // rank would have made "rank k in main, the front in combat" inexpressible. A state pin like the
        // crack mask: written write-when-set (TurnSolver::WritePostApplyStatePins) into
        // GameState::scripted_combat_landfall_target, read in combat by both worlds' land entries.
        // -1 = the provider's front. Emitted by AppendSubdecisionAxes beside an attacking Titan with a
        // targeted landfall watcher on the battlefield or cast by the plan; width <= 4.
        int8_t combat_landfall_target_choice = -1;
        // SEARCHED BANKED HOLD (MTG_FB_HOLD_SEARCHED, 2026-10-20; the next byte of the same padding). The
        // combat pump's hold of a depletion / storage land (MTG_FB_HOLD_BANKED) is a decision -- spend the
        // bank on this combat's pump, or keep it for a later turn -- that the engine's verdict
        // (FbHoldBankedThisCombat) used to take at every node. The verdict now ORDERS the two sides: -1
        // (default) == the verdict, byte-identical to no branch; 0 == the verdict, explicitly (a plan on a
        // state already holding a flip); 1 == the OTHER side. Read only where the hold is contested (a
        // banked source up, the full pump not lethal). Copied onto GameState::scripted_fb_hold (decided in
        // main, consumed at the combat pump -- the bruna_gather_choice route). Emitted by
        // AppendSubdecisionAxes on a pre-combat list whose state has an untapped banked source and a
        // firebreathing / team-pump source on the battlefield or in hand.
        int8_t fb_hold_choice = -1;
        // SEARCHED CAST-TRIGGER TARGETS (2026-10-27; Ulamog, the Ceaseless Hunger's "exile two target
        // permanents", Ulamog, the Infinite Gyre's "destroy target permanent"). -1 (default) == the
        // provider's front option at every targeted cast trigger; k >= 1 == the option ranked k
        // (CastTriggerTargetOption: multisets of N identity-folded classes in
        // DecisionProvider::CastTriggerTargetOrder's order), computed AT EACH TRIGGER's state and clamped.
        // A WHOLE-TURN POLICY (the landfall_target_choice shape): installed by both worlds for the turn
        // (ScriptedCastTriggerTarget, keyed on GameState::TurnSeq) and folded into every plan key while
        // live. Emitted by AppendSubdecisionAxes for plans that cast a targeted cast-trigger card from
        // hand, every option (no width cap -- a cap would make the later options unfindable at any budget).
        // int16_t: a two-target option list on a wide board exceeds 127. int32_t since Boars I4c: Raggadragga's
        // PER-INSTANCE ranks pack one digit per trigger instance (UntapPumpRankPack, SpellEffects.h). int64_t since
        // Flicker fix 27: a tuple too long for the 27-bit V1 form packs as V2 (CttPackV2, per-digit widths).
        int64_t cast_trigger_target_choice = -1;
        // SEARCHED DEMON TRIGGERS (Shadowborn INT-2): Reaper from the Abyss's end-step morbid destroy TARGET
        // (bits 0-7) and Abhorrent Overlord's upkeep sacrifice VICTIM (bits 8-15), each PACKED per trigger
        // ordinal (kDemonPinBits bits, low first) as a RANK into the trigger's resolution-time class list
        // (DemonTriggerClassReps; clamped). -1 = unpinned = every trigger takes its list's front. Decided in
        // this turn's main phase; rides GameState::scripted_demon_trigger (WritePostApplyStatePins): the end
        // step consumes the low byte, the NEXT upkeep the rest. In the 2-byte hole after the field above
        // (gdb ptype /o, 2026-11-03: no size change); folded into the census Xaxes key by hand.
        std::int16_t demon_trigger_choice = -1;
        std::vector<int> prophets_sac_choice; // one victim/decline per combat-damage trigger

        // HOLD-vs-TAP of this turn's mana creatures. 0 (default) == the shipped heuristic (reserve
        // every mana creature for the whole turn, and sort them last in the tap backtracker);
        // 1 == spend them like any other source. Pinned for the apply (ScriptedTapMode) and NOT
        // consumed by its first reader -- every payment in the turn must see the same mode.
        //
        // This axis exists because the decision is irreducibly situational and every static
        // encoding of it lost: whether a body is worth more untapped than the mana it makes depends
        // on whether anything pumps it, whether it swings for damage, and how finite the
        // alternative source is. Gated on UnprunedGate::TapReserve -- default off, so the shipped
        // heuristic is unchanged and this costs nothing until the audit asks for it.
        int tapmode_choice = 0;

        // FRESH-MINT release (MTG_FRESH_SPEND_AXIS). 0 (default) == the §2a fresh-hold doctrine
        // (a magnetless same-turn Treasure is a bank, invisible to payment and pools); 1 == this
        // variant prices and pays with the fresh mint spendable. Whole-plan static pin
        // (ScriptedFreshMode), tapmode's twin. A freshmode variant is ADMISSIBLE only when its
        // simulated combat wins the turn it applies (FSLineWin discards the rest): spending
        // vs banking is a speculative next-turn comparison the search misprices (train: global
        // release 73 slower / 31 faster), but when the line kills NOW the bank is worth zero and
        // the comparison is exact (mw136's T5 Gold-Rush -> Libation X+1 exact lethal).
        int freshmode_choice = 0;

        // Goblin Lackey put (combat_damage_puts_subtype_from_hand): which candidate of the
        // provider's ranked CombatCheatCandidates the trigger puts onto the battlefield. -1
        // (default) == the provider's top pick, byte-identical to no branch. Unlike scry_choice and
        // etbdig_choice this is copied onto GameState::scripted_cheat_choice rather than pinned by a
        // scoped guard, because it is decided in the main phase and consumed in the COMBAT-DAMAGE
        // step -- a guard around the plan apply would be gone before the trigger fires.
        int lackey_choice = -1;

        // SURTLAND FLINGER attack-trigger fling: the CARD NUMBER of the creature to sacrifice,
        // -2 = DECLINE, -1 (default) == the ranked default (FlingVictimCandidates' front), which
        // is byte-identical to no branch. Copied onto GameState::scripted_fling_victim rather
        // than pinned by a scoped guard, for the same reason as lackey_choice: it is decided in
        // the main phase and consumed in the DECLARE-ATTACKERS step, after the apply has
        // returned. A card NUMBER rather than a rank, because a lord entering between plan-time
        // and combat re-ranks the candidate list and a rank would then resolve to the wrong body.
        int fling_victim_choice = -1;

        // TECTONIC GIANT modal attack trigger: 0 = "3 damage to each opponent", 1 = "exile the
        // top two, play one", -1 (default) == ResolveAttackModalMode, byte-identical to no
        // branch. Same state-pin route and reason as fling_victim_choice. PACKED per trigger ordinal
        // (MTG_TECTONIC_ORDINALS; SpellEffects.h TectonicPackModes) when the plan's combat can hold
        // more than one modal attacker -- ordinal 0 alone is the historical 0 / 1.
        int tectonic_mode_choice = -1;

        // ...and WHICH of the two exiled cards mode B keeps. -1 (default) == the ranked pick
        // (highest mana value, tie-break lower card number), byte-identical to no branch.
        // This is a SUB-DECISION OF MODE B, not an independent axis: it is meaningless under mode
        // A, so the fan-out emits {modeA}, {modeB,keep0}, {modeB,keep1} rather than a 2x2 product.
        // Motivated by a concrete cost -- sweep GI=7 had the ranked default take Fire Diamond when
        // Mountain was strictly better and would have been the search's fourth land.
        int tectonic_keep_choice = -1;

        // BRUNA, LIGHT OF ALABASTER attack-trigger gather: which entry of the provider's ranked
        // BrunaGatherCandidates SUBSET list the trigger takes. -1 (default) == the front (the
        // provider's exact dominance collapse: take every additive Aura), byte-identical to no
        // branch. Copied onto GameState::scripted_bruna_gather (decided in main, consumed at
        // declare-attackers -- the tectonic_mode_choice route).
        int bruna_gather_choice = -1;

        // ARCANUM WINGS in-combat aura swap: the CARD NUMBER of the Aura-swap permanent to activate
        // after attackers are declared, -1 (default) = no combat swap. The Aura it brings in is the
        // provider's damage-max pick at resolution (USER ruling 2026-10-05). Copied onto
        // GameState::scripted_combat_aura_swap, same route as above.
        int combat_aura_swap_choice = -1;
        // RAUBAHN, BULL OF ALA MHIGO attack-trigger attach ("attach up to one target Equipment you
        // control to target attacking creature"): which entry of FireAttackAttachEquipment's list --
        // every rules-legal (Equipment, attacking creature) pair plus "attach nothing", identity-
        // folded, ORDERED by the provider's AttackAttachCandidates -- the trigger takes. -1 (default)
        // == the front, byte-identical to no branch. Copied onto GameState::scripted_attack_attach
        // (decided in main, consumed at declare-attackers -- the bruna_gather_choice route).
        int attack_attach_choice = -1;
        // THUNDERKIN AWAKENER attack return ("return target Elemental creature card ... tapped and
        // attacking"): PACKED per attack-trigger ordinal (kAttackReanimatePinBits each), a RANK into that
        // trigger's resolution-time AttackReanimateOptions list (SpellEffects.h); -1 == every trigger takes
        // its front. Copied onto GameState::scripted_attack_reanimate (decided in main, consumed at
        // declare-attackers -- the attack_attach_choice route).
        int attack_reanimate_choice = -1;
        // ELDER GARGAROTH's "choose one" attack trigger (token / life / draw): PACKED 2 bits per attack-trigger
        // ordinal (AttackChoosePackModes, SpellEffects.h; field 0 = unpinned, m + 1 = mode m); -1 == every trigger
        // takes the provider's front. Copied onto GameState::scripted_attack_choose_mode (decided in main,
        // consumed at declare-attackers -- the attack_reanimate_choice route).
        int attack_choose_mode_choice = -1;
        // GARRUK'S HARBINGER's combat-damage dig pick: PACKED 4 bits per combat-time dig-trigger ordinal
        // (CombatDigPackRanks, SpellEffects.h; field 0 = unpinned, r + 1 = RANK r into the provider's EtbDigCandidates
        // at resolution, clamped); -1 == every dig takes the provider's front. Copied onto GameState::scripted_combat_dig
        // (decided in main, consumed at combat damage -- the lackey_choice route). Never a decline: taking weakly
        // dominates declining in this goldfish (the viewer still offers the printed "may").
        int combat_dig_choice = -1;
        // Set only on the depth<=0 HORIZON LEAF plan (SolveWithLookahead): the one plan the
        // future-turn rollout combat-swap pin applies to (MTG_ROLLOUT_AURA_SWAP). Never keyed,
        // compared or serialised -- a rollout-local marker.
        bool horizon_leaf = false;
        // Dig Through Time's first look-seven/take-two choice (0..20; -1 = provider default).
        // Its own ScriptedLookTake pin is independent of Brainstorm's put-back pin. The
        // int8 value occupies the byte after horizon_leaf, leaving sizeof(Plan) unchanged.
        std::int8_t looktake_choice = -1;
        // SEARCHED EMERIA UPKEEP RETURN ("At the beginning of your upkeep, if you control seven or more
        // Plains, you may return target creature card from your graveyard to the battlefield"). PACKED
        // per trigger ordinal (kUpkeepReanimatePinBits bits each, low first; -1 = unpinned = every
        // trigger returns its list's front): each field is a RANK into GyReanimateCandidateNames built
        // at the trigger's own resolution (out-of-range ranks clamp to the last option, duplicate-not-
        // whiff) or kUpkeepReanimateDecline ("you may"). Decided in this turn's main phase, consumed at
        // the NEXT upkeep, so it rides GameState::scripted_upkeep_gy_reanimate (the Search for Tomorrow
        // upkeep_land_search_choice shape). DECLARED after eot_face_up_choice (above): an int32_t since
        // 2026-12-25 (Curse of Misfortunes shares it; 7 ordinals x 4 bits), in the 4-byte hole there (gdb
        // ptype /o: sizeof(Plan) unchanged); folded into the census Xaxes key by hand.
        // Next upkeep's paid tutor-to-top choice: 0 hold, positive index into the
        // live payable source/target menu. The boundary fan chooses it before draw.
        std::int16_t upkeep_tutor_choice = -1;
        UpkeepResponseScriptRef upkeep_responses;
        // Consumed BEFORE this main phase plan's land/casts, never at the next upkeep.
        UpkeepResponseScriptRef main_preparation;
        // Herald's Horn's next-upkeep take/leave mask (GameState::scripted_upkeep_horn; -1 = none chosen).
        std::int64_t upkeep_horn_choice = -1;
        std::int8_t miracle_choice = -1; // first-draw optional cast: 0 decline, 1 cast
        // Provider MOVE-ORDER front tier (DecisionProvider::PlanMoveOrderFront; Morph INT-8 (E): plans that
        // cast or regrow a Berserk-shape doubler are tried first). ORDERING ONLY, sorted below atk_forfeit and
        // above value in MoveOrderLess; derived deterministically from (state, actions) at enumeration.
        // In the 1-byte hole after miracle_choice (layout probe: sizeof(Plan) unchanged at 656).
        // +1 = PlanMoveOrderFront (tried first), -1 = PlanMoveOrderBack (tried last; Stuffy Doll arm W), 0 = neither.
        std::int8_t move_tier = 0;
        // Profane Tutor's off-suspend fetch at the NEXT upkeep (MTG_PROFANE_RESOLVE_FAN), packed per tutor-search
        // ordinal: chosen by the BOUNDARY FAN where the search crosses into that upkeep and recorded on the plan of
        // the turn that crossed (never a main-phase axis variant); written to GameState::scripted_suspend_tutor.
        std::int16_t suspend_tutor_choice = -1;

        // Ponder-style REORDER disposition: which candidate of TopDispositionCandidates(Reorder) the
        // reorder takes. -1 == the provider heuristic, byte-identical to no branch. The FULL set
        // (every order + the shuffle): the rest of the order is the next turns' draws, which the
        // line search sees (a top-card-only narrowing lost hinata gi230/gi13 a turn). Pinned for the
        // apply via ScriptedReorder -- a SEPARATE pin from scry_choice, which the first look of any
        // kind consumes.
        int ponder_choice = -1;

        // BRAINSTORM PUT-BACK (CardParams::put_back_from_hand): which candidate of PutBackCandidates
        // (SpellEffects.h -- every distinct ordered selection of hand classes, provider-ordered) the
        // FIRST put-back of this plan's apply takes. -1 == candidate 0, the provider's default, so an
        // unpinned plan is byte-identical. Computed at RESOLUTION from the real post-draw hand; the
        // fan sizes it off the post-draw hand the search can predict, and the index clamps (a stale
        // width costs a duplicate variant, skipped post-apply). Pinned via ScriptedPutBack; a
        // DURING-CAST pin, so a breakpoint continuation carries its own (ContPins::putback).
        int putback_choice = -1;
        // ...and which BASE plan a put-back variant was cloned from (0 = not part of a put-back fan) --
        // the bounce_group / dig_group shape: METADATA for the put-back fold (PutBackFoldMemo), never
        // read by an apply, in no dedup key. Stamped on the variants by the fan and on the base after
        // every axis has cloned, so no later clone inherits it.
        int putback_group = 0;
        // OPTIONAL ETB COUNTER PAYMENT (Emiel the Blessed's "you may pay {G/W}"): -1 (default) ==
        // the provider's answer (DecisionProvider::PaysOptionalEtbCounter); 0 = decline at every
        // such trigger in this plan, 1 = pay whenever affordable. The axis emits the variant
        // opposite the provider's default, so the search -- not a rule -- decides whether the
        // counters are worth the mana this turn. One decision per plan (all triggers alike).
        int etbcounter_choice = -1;

        // END-OF-MAIN-1 SWEEP (Grove drip under a Remedy; Prevent Damage pain taps under a gain
        // engine): -1 (default) == the rule (sweep unless a castable card could want the lands in
        // main 2); 0 = never sweep; 1 = sweep even if main 2 might want the mana. The axis emits the
        // 1 variant, so "damage now vs mana for main 2" is the SEARCH's call, not the rule's.
        int sweep_choice = -1;

        // LAND'S EDGE FIRE COUNT (end-of-main discard of lands for damage): -1 (default) == the
        // provider's LandsEdgeFireCount; k >= 0 = discard min(k, lands then in hand). Consumed at
        // the SAME end-of-main point the provider count used (after breakpoint continuations and
        // digs have drawn), in ApplyPlanDirect and the executor alike -- so it is a pin, not an
        // appended action, which would fire before those draws. Replaces the executor-only
        // heuristic-vs-fire-all rollout trial that the search never saw.
        int le_fire_choice = -1;

        // CLEANUP DISCARD (hand over its size limit at end of turn): which candidate of the
        // provider's ranked CleanupDiscardCandidates this turn's first shed takes. -1 (default) ==
        // the provider's top pick, byte-identical to no branch.
        //
        // The EXECUTOR already searches this decision (AIEngine::ChooseDiscard rolls out every hand
        // card and keeps the win-optimal ones). The ROLLOUT did not -- SimulateEndAndStartNextTurn
        // sheds the heuristic's card, so every line the search scored assumed that shed. This axis
        // is what lets a plan be scored against a DIFFERENT one. Copied onto
        // GameState::scripted_discard_choice rather than pinned by a scoped guard, for the same
        // reason as lackey_choice: cleanup runs after ApplyPlanDirect returns.
        int discard_choice = -1;

        // AETHER VIAL upkeep charge (0 = hold, 1 = charge). -1 (default) == the provider heuristic
        // (WantVialCharge), byte-identical to no branch.
        //
        // The decision is two-sided and MULTI-TURN: the Vial deploys a creature whose mana value
        // EQUALS its counter count, so holding at k keeps a free MV-k deploy while charging trades it
        // for MV-(k+1) from next turn on. Reaching a 3- or 5-drop takes several consecutive charges.
        // That is exactly what the retired out-of-band probe (MTG_SEARCHED_VIAL) could not see: it
        // rolled BOTH answers out under a continuation that never charges again, so the arms differed
        // by at most one deploy and tied. As a plan axis the branch re-fans at every level of the
        // recursion, so a multi-charge climb is a reachable line. Copied onto
        // GameState::scripted_vial_charge rather than pinned by a scoped guard, for the same reason
        // as discard_choice -- and one turn further out, since the upkeep is next turn's.
        int vial_charge_choice = -1;

        // SEARCHED SAGA CHAPTER TARGET (World War Hulk's II and III, "target creature you
        // control"): a RANK into SagaChapterTargetCandidates, resolved at the chapter's own
        // resolution. -1 (default) == that list's front, i.e. DefaultSagaChapterTarget, byte-
        // identical to no branch.
        //
        // USER 2026-09-17b: *"Technically they are decisions like that of Aether Vial"* and
        // *"we should still design it as searched-with-heuristics like everything else"*. The Vial
        // reference is exact, not an analogy: this is the SAME turn-boundary problem and takes the
        // SAME answer -- the pick rides GameState::scripted_saga_target rather than a scoped guard,
        // because the chapter fires at the NEXT turn's draw step, long after the plan apply
        // returned. Sized off the CURRENT board plus one for headroom, since the board the chapter
        // actually sees is next turn's and generally wider (the sac-land axis's rule).
        //
        // Worth stating plainly, because it is the reason this is a small axis and not a big one:
        // the heuristic is right nearly always here (*"The decision is quite easy for the search"*)
        // -- a race against a passive opponent wants the biggest body that can still swing. The
        // axis exists so the choice is not the one bare heuristic in an engine whose doctrine is
        // branch-by-default, and so the rare case it IS wrong (chapter II's counters are PERMANENT,
        // so a body about to be eaten by Natural Order is the wrong home) is reachable.
        int saga_target_choice = -1;

        // SEARCHED ABIDING GRACE END-STEP MODE + TARGET ("At the beginning of your end step, choose
        // one -- you gain 1 life; or return target creature card with mana value 1 from your
        // graveyard to the battlefield"). PACKED per trigger ordinal (kGracePinBits bits each, low
        // first; -1 = unpinned = every trigger takes its option list's front): each field is a RANK
        // into GraceOptions (SpellEffects.h) built at the trigger's own resolution, out-of-range
        // ranks clamping to the last option (duplicate-not-whiff, the saga rule). The saga-target
        // shape exactly: the decision fires AFTER the plan apply has returned (this turn's end step),
        // so the pick rides GameState::scripted_grace_choice, consumed by the SHARED
        // PerformEndStepAbidingGrace in both worlds (no AIEngine member). The search branches over
        // mode AND target; only beyond the horizon does the unpinned front pick apply.
        int grace_choice = -1;
        int athreos_coin_choice = -1; // physical end-step target rank; -1 inherits state

        // SEARCHED SAGA CHAPTER I FREE CAST (World War Hulk I: "the next red or green creature
        // spell you cast this turn can be cast without paying its mana cost"). A RANK into
        // PerformSagaFreeCast's cand_slots, or kSagaCh1Decline. -1 (default) == that function's
        // trial-on-a-copy scoring, byte-identical to no branch.
        //
        // Pinned by a scoped guard (ScriptedSagaCh1), NOT a GameState field like its sibling
        // saga_target_choice, because chapter I resolves INSIDE this plan's apply -- it fires on
        // the Saga's own enter -- so the guard is still standing. That difference between the two
        // chapters is the whole reason they are two pins.
        //
        // What the axis buys over an already-decent heuristic: the scoring does a REAL put on a
        // copy (so a Craterhoof team-pump or a Hornet Queen token wave is measured, not guessed),
        // but it is blind to the REST of the plan -- and the Saga is an enchantment, cast at
        // CastOrderRank 20, so a Natural Order in the same plan resolves AFTER it and its victim
        // and fetch are invisible to that trial. DECLINING is included because the card grants
        // permission, not an obligation (CR 601.2b) -- the Turntimber TURNTIMBER_NONE precedent.
        int saga_ch1_choice = -1;

        // SEARCHED CYCLE/SAC-DRAW DIG (Horizon Canopy class; USER 2026-08-28: "we want that
        // decision to be searched to some degree... searched with heuristics is the way to go").
        // -1 (default) == the provider's dig heuristic decides, exactly as before -- and the
        // rollout HORIZON (future turns, depth-0, non-opted decks) always stays heuristic.
        // 0 == this plan's end-of-casts dig loop is SUPPRESSED; 1 == it runs gated only on
        // affordability (the provider's land-count judgement overridden). Emitted as post-dedup
        // plan variants for providers opting in via DigDecisionSearched() (Auras), so the rollout
        // scores the dig and no-dig lines and the SEARCH decides; the heuristic is the branch's
        // default, not a substitute for search. The executor needs no handling -- a committed dig
        // line rides breakpoint_actions verbatim, and a committed no-dig line records none.
        // 2 (MTG_DIG_SEARCHED_CHOICE, default ON; USER 2026-10-13 "It shouldn't be automatic") == a
        // BASE plan whose no-dig sibling (0) is in the same candidate list: the provider's gate decides
        // exactly as at -1 (the sibling IS the no-dig world).
        // Every provider holding a dig source gets the sibling under the lever -- the opt-in ones their
        // 0/1 axis, the rest (the USER's 2026-09-29 ruling: no dig-while-affordable axis for them) a
        // no-dig twin only -- so -1 remains only where no sibling exists: the greedy horizon / d0 plan,
        // an axis clone, a source drawn mid-apply. The UNCOMMITTED executor path (no recorded script)
        // honours 0 / 1 / 2 in AIEngine::UseSurplusLandAbilities.
        int dig_choice = -1;   // (its fan's sibling identity is Plan::dig_group, at the end)

        // Commit-the-line (MTG_FULL_DEPTH): the casts the search's draw-breakpoint
        // re-solve(s) made this phase, after a main `actions` draw engine revealed new
        // cards. Top-level (triggered by the main plan); each entry nests its own
        // breakpoint_casts. Populated by ApplyPlanDirect's out_breakpoint only when
        // building the committed line; AIEngine replays it verbatim (no re-solve) so
        // the realised turn matches the search. Empty for static turns. See
        // Action::breakpoint_casts and project-full-depth-search.
        std::vector<Action> breakpoint_actions;

        // SEARCHED MID-TURN BREAKPOINT (see docs/design/post-breakpoint-search.md). When a spell
        // that reveals NEW castables resolves mid-main (Treasure Hunt, Light Up the Stage /
        // Expressive Iteration, Apex of Power, Ponder/Preordain, a cycle/sac dig), ApplyPlanDirect
        // re-decides the rest of the turn. That continuation used to be picked GREEDILY
        // (TurnSolver::Solve + a static land ranker) with no search node at all, so no depth and no
        // budget could reach an alternative post-breakpoint line.
        //
        // -1 (default) == the greedy continuation, byte-identical to the old behaviour. k >= 0 ==
        // "at the FIRST breakpoint of this apply, play candidate k of EnumeratePlansWithLand
        // (land drop included) instead of the greedy pick". The land enumeration emits one Plan
        // variant per k, so the OUTER rollout scores each continuation and the search -- not a
        // heuristic -- decides. Parallels fetch_target / land_face: a plan-level sub-decision
        // resolved at apply time, searched rather than narrowed.
        int bp_choice = -1;

        // WHICH breakpoint of the apply bp_choice applies to (0 = the first, the original
        // behaviour). Nested breakpoints -- a second Treasure Hunt, an Apex cast off another
        // Apex's exile, a cantrip chain -- used to be unreachable by search entirely: only the
        // first was searched and every later one fell back to greedy. Measured on Dragonstorm,
        // nested breakpoints OUTNUMBER searched ones (183 vs 145 per 40 games), which is why the
        // Apex chain reference (claude_s1_gi0) stayed a turn behind the human.
        //
        // This is a second AXIS, not a cross product: the enumeration emits one variant per
        // (breakpoint index, candidate) pair, so cost is L*W, not W^L. Every individual
        // breakpoint's alternative continuation is therefore reachable by search; a line needing
        // TWO simultaneous non-greedy choices is not, which is the deliberate cost/coverage trade
        // (see MTG_BP_DEPTH). Ignored when bp_choice < 0.
        int bp_at = 0;

        // ...and bp_all is the THIRD axis that buys back the most important slice of that trade.
        // "Take candidate bp_choice at EVERY breakpoint of this apply", instead of only at bp_at.
        //
        // WHY A UNIFORM POLICY RATHER THAN THE FULL CROSS PRODUCT. The lines the (L*W, not W^L)
        // trade was losing are overwhelmingly not arbitrary combinations -- they are ONE DECISION
        // REPEATED. A Fluctuator kill turn is "at every mid-chain breakpoint, keep cycling and cast
        // nothing"; the engine instead casts a free Hollow One at three separate breakpoints, and
        // each cast is 1-for-0 where a cycle is 1-for-1, so each one permanently shortens the chain.
        // Expressing that needs three simultaneous deviations, which no single (bp_at, bp_choice)
        // pair can carry -- MEASURED unreachable at d0-d8, budget b20..b8000 AND unlimited, and at
        // MTG_BP_DEPTH 1/8/24 crossed with MTG_BP_SEARCH 2/4/8 (reference s6/gi5).
        //
        // Cost is L*W + W, not W^L: one extra variant per candidate per base plan. So it restores a
        // whole class of lines for an additive cost, which is why it comes before any attempt at
        // iterative deepening over genuine combinations.
        //
        // Ignored when bp_choice < 0. The EXECUTOR honours it too (AIEngine's breakpoint replay):
        // the search scored a turn in which candidate k was taken at every breakpoint, so the
        // executor must realise that same turn or the committed line diverges from the scored one.
        bool bp_all = false;

        // ...and Plan::bp_pre (MTG_BP_DEV_SEQ, declared beside look_top_pins to keep the layout packed)
        // is the FOURTH: a deviation SEQUENCE's earlier entries. See there.

        // Did WAVE 0 (AppendBreakpointVariants) fan this BASE plan out? Set on the base plan, never
        // on a variant. MTG_BP_MAXBASE caps how many breakpoint-opening plans get variants at all,
        // and that cap -- like the width W -- is a RANK gate, so on its own it makes a whole plan's
        // continuations unreachable at any budget. The deferred wave phase reads this to start an
        // uncovered plan at rank 0 instead of rank W, which demotes MAXBASE to a cost prune: it
        // decides who waits, not who is reachable. Meaningless once the plan is applied.
        bool bp_wave0 = false;
        // MTG_SAC_FODDER_MENU, two scheduling/identity tags (both false with the lever off; neither prunes):
        //  * sacfod_admit -- the board provably cannot pay this plan without eating bodies (a scalar UPPER bound
        //    of the non-fodder supply -- the pool, every other credit, the subset's land-Aura bonuses, ritual
        //    floats and rock mana -- is short of its cost), so its apply EATS bodies its value still counts
        //    (Skirk Prospector + Goblin Lackey off one Mountain scored two bodies for a turn that ends with the
        //    Lackey alone). The move order scans it after every board-payable plan of its wins tier: a
        //    re-pricing, the plan stays on the menu. An upper bound, so a board-payable plan is never demoted.
        //  * sacfod_credit -- the plan-made fodder credit was applied to this subset. Its land-Aura hosts are kept
        //    distinct in the dedup signature: the name-only host fold assumes host variants are interchangeable,
        //    and a body-eating host (Wild Growth on a tapped-to-pay depletion land) is not interchangeable with a
        //    board-payable one (Fungus gi 630182 / 630865: the fold kept the eating host and dropped the T4 line).
        bool sacfod_admit  = false;
        bool sacfod_credit = false;
        // Blood Sun step 6 (Diabolic Revelation package waves, TurnSolver.cpp revwave): > 0 on a CONTINUATION-WAVE
        // variant -- its breakpoint occurrence rv_cont_at (the wave slot's own occurrence: bp_at, or the first
        // deviation of a compound variant's bp_pre) resolves its choice in the wave-k continuation list (waves 0..k
        // admitted, wave k's tranche kept) instead of the ordinary wave-0 list; every other occurrence reads the
        // ordinary list. The executor honours it too (AIEngine's breakpoint replay indexes the same list). 0 elsewhere.
        std::int8_t rv_cont_wave = 0;
        std::int8_t rv_cont_at   = 0;
        // MTG_BP_VARIANT_FIRST: scheduling-only tag (1 on a wave-0 variant). MoveOrderPlans breaks an
        // EXACT value tie in its favour, so a base plan's searched continuations are scored before the
        // base's own EMPTY-continued line. Never read by anything that decides; ordering only.
        int8_t bp_sched = 0;

        // Index of the BASE plan this wave-0 variant was fanned out from (-1 on a base plan and on
        // anything not produced by AppendBreakpointVariants). Purely an back-pointer for
        // MTG_BP_WAVE_NSKIP: it lets the variant's apply report the continuation list's real length
        // back to the base plan's wave slot, which is otherwise discoverable only by applying into
        // the slot and being told the rank is past the end. Never read by play or by any dedup key.
        //
        // IT IS A POST-SORT INDEX, and keeping it that way is a correctness requirement, not
        // bookkeeping. AppendBreakpointVariants stamps it while the vector is still in enumeration
        // order, but FSLineWin calls MoveOrderPlans afterwards and PERMUTES that vector, while the
        // wave walker addresses base plans by their post-sort position. The stamp is therefore
        // remapped through the permutation right after the sort (see FSLineWin); without that the
        // skip could decline a slot belonging to a DIFFERENT base plan -- lossy, not merely a
        // missed saving. bp_self below is what makes the remap possible.
        int bp_base = -1;

        // This plan's own index immediately BEFORE MoveOrderPlans, stamped only when
        // MTG_BP_WAVE_NSKIP is on (-1 otherwise, so every other configuration is untouched). It is
        // the permutation witness: after the sort, bp_self says where each plan came FROM, which is
        // exactly what turns a pre-sort bp_base into a post-sort one. Never read by play.
        int bp_self = -1;

        // Which dig FAN a plan belongs to (0 = none): a base marked dig_choice 2 and its 0 / 1 siblings
        // share it (MTG_DIG_SEARCHED_CHOICE). METADATA for the dig fold (DigFoldMemo in TurnSolver.cpp),
        // exactly like bounce_group: never read by an apply, in no dedup key -- it lets a candidate loop
        // recognise the no-dig twin of a base whose apply did NOT dig (then an exact duplicate of it) and
        // decline it before the apply. Here, at the tail, because it fits the struct's tail padding.
        int dig_group = 0;

        // MTG_PREP_PLY (docs/design/triple-preparation-branching-20261218-claude.md, "(A)"): > 0 marks a
        // PREPARATION ENDPOINT STUB -- main_preparation is a completed priority script and the rest of the
        // main is not listed; applying the stub searches it (a SolveWithLookahead at the endpoint board, at
        // most this depth, preparation closed for that window) and applies script + the chosen plan. The
        // value is the enumerating host's remaining depth. 0 on every ordinary plan. In the tail padding.
        std::int8_t prep_ply_depth = 0;

        // The open payer question the cast-dominance fold asks of this plan only if it needs the answer (TurnSolver.cpp
        // castdom::PayStore; MTG_CASTDOM_LAZY_PAY). -1: none. Written by the enumerator, cleared by the fold; no plan leaves
        // its host with one. Not part of what a plan IS, so two plans never differ by it.
        struct PayAskId { int v = -1; bool operator==(const PayAskId&) const { return true; } };
        PayAskId pay_ask;

        bool empty() const { return actions.empty(); }
        // Memberwise equality (C++20 defaulted: every member, a new field included automatically).
        // See Action::operator== for the one consumer.
        bool operator==(const Plan&) const = default;
    };

    struct MainSetupPrefix
    {
        Plan head;
        Plan tail; // semantic post-head indices; never owns another setup
        std::vector<int> entry_hand_numbers;
        std::vector<int> post_head_hand_numbers;
        std::string content_key;
        bool operator==(const MainSetupPrefix&) const = default;
    };

    // ============================================================================================
    // THE GREEDY PERMIT -- USER HARD RULE 2026-09-30 (docs/design/no-greedy-in-search-window.md):
    // "We need to make sure all of them are purged ... the code that calls that way should be
    // deleted ... I don't want to risk this coming back ever again." NO greedy pick anywhere inside
    // the search window, main 1 or main 2; heuristics live ONLY in the providers and may ONLY prune.
    //
    // Solve() -- the greedy one-phase picker -- cannot be called without a GreedyPermit, and a permit
    // names one of a CLOSED list of sites, each of which is OUTSIDE every search window:
    //   HorizonLeaf -- a playout turn BEYOND the search horizon (remaining depth <= 0);
    //   D0Runner    -- the depth-0 executor (an engine with no search at all: lookahead depth 0).
    // The constructor ABORTS the process if the claim is false (depth left), so a regression dies in
    // the first smoke run instead of silently shaping play. The static_assert below locks the list:
    // adding a site means editing it, next to this note. DO NOT add a "diagnostic" or "cheap" site --
    // a cost problem is answered by provider pruning or budget, never by a greedy substitute.
    // ============================================================================================
    enum class GreedySite : int { HorizonLeaf = 0, D0Runner = 1, kCount = 2 };
    class GreedyPermit
    {
    public:
        // `remaining_depth`: the search depth still available where the greedy pick is made
        // (HorizonLeaf: the playout's remaining depth; D0Runner: the engine's lookahead depth).
        GreedyPermit(GreedySite site, int remaining_depth);
        // A D0Runner permit also marks its extent (TurnSolver::InD0Runner) so a provider's
        // sub-search can tell the depth-0 executor -- a permitted greedy site -- from a search frame.
        ~GreedyPermit();
        GreedyPermit(const GreedyPermit&)            = delete;
        GreedyPermit& operator=(const GreedyPermit&) = delete;
    private:
        const bool m_d0;
    };
    static_assert(static_cast<int>(GreedySite::kCount) == 2,
                  "USER HARD RULE 2026-09-30: no new greedy site inside the search window -- "
                  "see docs/design/no-greedy-in-search-window.md before touching this list");

    // Returns the highest-value feasible plan for one main phase by a static evaluation (no
    // lookahead) -- GREEDY: only with a permit (above).
    static Plan Solve(const GameState& state, bool is_pre_combat, const GreedyPermit& permit);

    // The uncached greedy solve behind Solve() (which memoizes it per decision under MTG_SOLVE_MEMO
    // -- see namespace solvememo in TurnSolver.cpp). Same permit.
    static Plan SolveUncached(const GameState& state, bool is_pre_combat, const GreedyPermit& permit);
    // ...whose greedy walk is SolveUncachedBody; SolveUncached adds the crack-first comparison (a battlefield
    // fetch whose untapped land pays this main's casts -- see "CRACK-FIRST ROOTS" in TurnSolver.cpp).
    // `floor_num`: only sources numbered above it (one canonical order per set of cracks).
    static Plan SolveUncachedBody(const GameState& state, bool is_pre_combat, const GreedyPermit& permit,
                                   bool include_orchard_banks = true,
                                   const GameState* prefix_value_entry = nullptr);
    static Plan SolveCrackFirst(const GameState& state, bool is_pre_combat, const GreedyPermit& permit,
                                int floor_num);
    // The rollout / d0 Arcanum Wings combat-swap pin (MTG_ROLLOUT_AURA_SWAP, Bruna sweep E): applied
    // ONLY to a whole main-phase greedy plan (the horizon leaf, the d0 runner's plan).
    static void PinRolloutAuraSwap(const GameState& state, bool is_pre_combat, Plan& plan);
    // MTG_ROLLOUT_AURA_SWAP's reader (the pin above is a no-op when it is off).
    static bool RolloutAuraSwapOn();
    // Greedy Aura-swap timing (MTG_SOLVE_COMBAT_SWAP): drop a pre-combat swap that would tap a
    // would-be attacker when the combat swap stays payable. Call ONLY right before the combat pin.
    static void DeferAuraSwapToCombat(const GameState& state, bool is_pre_combat, Plan& plan);
    // HUMAN-PLAY Aura-swap timing (HumanCombatSwapOn, USER 2026-10-06) -- REPLAY ONLY since 2026-10-22
    // (USER: "it shouldn't lose any options for the user"; only --legacy-combat-swap-defer, for the
    // references stamped `combat_swap_timing`, turns it on): the same rule for a plan the HUMAN
    // committed in a pre-combat main -- a swap naming a host-tapping Aura (Colossification) onto a
    // creature that could attack moves to the combat window when it stays payable there.
    // HumanSwapDefersToCombat is the pure test (index of the swap action, or -1; out: the Wings and
    // the hand Aura's card numbers) -- the viewer's menu labels read it; DeferHumanAuraSwapToCombat
    // applies it (erases the swap, pins scripted_combat_aura_swap/_in). Caller guarantees pre-combat.
    static int  HumanSwapDefersToCombat(const GameState& state, const Plan& plan,
                                        int* wings_out = nullptr, int* aura_out = nullptr);
    static bool DeferHumanAuraSwapToCombat(GameState& state, Plan& plan, std::string* label_out = nullptr);
    // End of the human's pre-combat main: keep a pending deferred swap only if the combat window can
    // still pay it; otherwise swap now (main phase) or drop it, with a history line either way.
    static void SettleHumanDeferredSwap(GameState& state);

    // THE SEARCH'S QUERY INTO THE COMBO OFF RULE TABLE (MTG_EDF_CO_ROOT / MTG_EDF_CO_LOOK).
    // Index of a candidate `DecisionProvider::ComboOffPossible` says wins this turn, or -1.
    // `verify` re-checks it with a trial ApplyPlanDirect (the root's "execution exact" arm);
    // without it the rule alone answers, which is the ~1.5us-vs-0.3-0.8ms lookahead trade.
    // Full rationale -- what it keys on and why -- at the definition in TurnSolver.cpp.
    static int EdfComboOffShortcut(const GameState& state, const std::vector<Plan>& candidates,
                                   bool is_pre_combat, bool verify, bool at_root);

    // MTG_CANTRIP_ORDER (canonical cantrip ordering, default off) plumbing: binds the cantrip
    // whose breakpoint continuation is being enumerated on this thread, so CollectActions can
    // suppress canonically-earlier cantrips (permutation dedup). Used by BOTH worlds -- the
    // rollout's deferred re-solve (ApplyPlanDirect) and the executor's live fallback
    // (AIEngine::resolve_draw_breakpoint) -- which is the lockstep. No-op when the lever is off
    // or `site` is not in the ordered class (clears instead). See TurnSolver.cpp for the design.
    //
    // `hand_before` is the PRE-DRAW hand (card numbers), captured where the site is armed. It is
    // what makes a NEW card first-class (USER 2026-08-17, docs/design/breakpoint-phase-
    // classification.md): a card the breakpoint DREW was never considered before it, so it is a
    // duplicate of nothing. Two consumers, one snapshot:
    //   * the ordering ban only fires for a cantrip that was already in hand -- "if the order was
    //     Ponder -> Preordain and you had no Ponder in hand you wouldn't be able to ignore the
    //     Ponder that Preordain drew" (the twin chain was never enumerable, so banning it deletes
    //     a real line rather than a permutation duplicate);
    //   * MTG_BP_CLASSIFY drops an already-in-hand cast that the pre-land pool already paid for.
    // Passing nullptr (or an unarmed site) leaves both inert -- byte-identical.
    class CantripOrderScope
    {
    public:
    // `land_drop_reserved` carries the apply's karoo_deferred: a Karoo is played AFTER the main
    // casts (so its mandatory bounce returns an already-tapped land), which leaves the land in hand
    // and lands_played_this_turn at 0 for the whole cast section. A breakpoint therefore sees a
    // state indistinguishable from "the plan passed on its drop" when the plan in fact CHOSE that
    // land -- and MTG_BP_CONDEMN_LAND would condemn every other held land on that false premise.
    // Bound on the SCOPE rather than around the whole apply so the executor's live fallback binds
    // the same fact at the same place: the lockstep-pair discipline this class already exists for.
    // `site_activated` says HOW the breakpoint was reached: false = the site was CAST from hand,
    // true = it was an ability ACTIVATED off the battlefield (site 8's {T} tap-draw). The order-aware
    // condemnation rule has to place the site in the turn's cast order, and a CardDefinition alone
    // cannot tell the two apart -- an activation runs in ApplyPlanDirect's TRAILING PASS, after every
    // cast, so its CAST rank is not where it happened. Do NOT re-derive this from the card's params:
    // a permanent can be cast AND activated in the same turn, so the discriminator is the route, not
    // the card. `site_turn` is the turn the snapshot was taken on -- the snapshot is a statement
    // about ONE turn's decisions and must not survive into the lookahead's later turns.
        explicit CantripOrderScope(const CardDefinition* site,
                                   const std::vector<int>* hand_before = nullptr,
                                   const std::vector<std::uint64_t>* plan_casts = nullptr,
                                   bool classify_active = false,
                                   bool land_drop_reserved = false,
                                   int mana_sources_before = -1,
                                   bool site_activated = false,
                                   int site_turn = -1,
                                   bool new_only = false,
                                   const std::vector<std::uint64_t>* acts_before = nullptr);
        ~CantripOrderScope();
        CantripOrderScope(const CantripOrderScope&) = delete;
        CantripOrderScope& operator=(const CantripOrderScope&) = delete;
    private:
        const CardDefinition*   m_saved;
        const std::vector<int>* m_saved_hand;
        const std::vector<std::uint64_t>* m_saved_casts;
        const std::vector<std::uint64_t>* m_saved_acts;   // MTG_BP_NEW_ONLY: pre-plan activations
        const CardDefinition*   m_saved_site;   // order-aware condemnation: the breakpoint's site
        bool                    m_saved_reserved;   // ...and whether the drop was RESERVED, not passed
        int                     m_saved_mana_before;   // ...and the mana-source count at the cast
        bool                    m_saved_activated;    // ...and whether the site was ACTIVATED, not cast
        int                     m_saved_turn;         // ...and the turn the snapshot describes
    };

    // Card numbers in the active player's hand, for the breakpoint snapshot above. Cheap (one
    // small vector per armed breakpoint) and taken BEFORE the draw resolves.
    static std::vector<int> HandCardNumbers(const GameState& state);
    static bool IsCollectedOrchardPrefixAction(const Plan& plan, const Action& action);
    static int CollectedOrchardPreludeMask(const Plan& plan);
    static void RebindCollectedOrchardHand(const GameState& state, Plan& plan);


    // ...and the AUTOMATIC "this cast put a card in hand" test built on it (MTG_BP_PUT_IN_HAND; see
    // EngineFlags.h for why the whitelists it replaces are the defect). Shared by both worlds --
    // ApplyPlanDirect's arming and AIEngine's draw-engine classification -- because a class one
    // world counts and the other does not shifts every later bp_at index.
    static bool HandGainedACard(const std::vector<int>& before, const GameState& state);
    // THE SECTION WINDOW's form of that question (MTG_BP_HAND_ENTRY; ApplyPlanDirect's section check
    // and AIEngine::TakeTurn's twin -- one definition, lockstep). HandGainedACard reads an EMPTY
    // snapshot as "no snapshot was taken" and answers false -- but the section snapshot is ALWAYS
    // taken whenever its check runs (both are gated on BpHandEntryEnabled), so an empty one there is
    // a real EMPTY HAND, and then every card in hand now is new. Without this an activation that draws
    // into an empty hand never arms the breakpoint: Niv-Mizzet, the Firemind tapped to draw with no
    // cards left (the combo deck's ordinary hellbent turn) could not cast what it drew -- or what the
    // pings' Curiosity draws brought -- in that phase at any budget
    // (test/scenarios/niv_firemind_tap_draw_cast_same_turn.json).
    // GENERAL, not deck-gated (USER rule: scope a change by where it is VALID, never by what keeps the
    // GT still): any activation / trigger that draws into an empty hand (Psychotrope Thallid's sac
    // draw, Troyan's loot, Frost Augur's look) had the same hole. Measured as a play change.
    static bool SectionHandGainedACard(const std::vector<int>& before, const GameState& state)
    {
        if (HandGainedACard(before, state)) { return true; }
        return before.empty() && !state.players[state.active_player_index].hand.empty();
    }
    // THE SECTION WINDOW FORGETS A CARD THAT LEFT THE HAND (Morph INT-2c, 2026-11-12). The window diffs card
    // NUMBERS, and a card keeps its number across zones, so a card CAST this section and then returned to
    // hand by the trailing pass read as "already there": Den Protector turned face up after the casts
    // (TurnFaceUpLate) regrowing the Might of Old Krosa main 1 just cast opened no breakpoint, and the
    // regrown pump could not be cast again that phase at any budget
    // (test/scenarios/morph_den_protector_regrow_pump.json). Both worlds call this at the same point --
    // after the section's casts and the Krenko taps, before the trailing pass (ApplyPlanDirect;
    // AIEngine::TakeTurn) -- so a snapshot number not in hand THERE has left it, and its return in the
    // trailing pass is new material. An emptied snapshot is a real empty hand (SectionHandGainedACard's
    // reading). A card that leaves and returns inside ONE cast (Remand's X, a buyback) is still in hand at
    // this point, so it stays old exactly as before; the per-cast window already covers every return a
    // later cast makes. Generic, not deck-gated: one pass over the snapshot when the hand-entry rule is on.
    // THE BOUNCE-LAND CYCLE (USER 2026-12-26, MTG_BP_KAROO_CYCLE; `keep_played_lands`): a LAND that left the hand by
    // entering the battlefield under the active player (played as this section's land drop, or put from hand) stays
    // in the snapshot, so a Karoo returning it -- or returning ITSELF -- is not a hand entry: the card was in hand at
    // the root of the plan and ends in hand, and the plan's own land drops (the Karoo loop pin, its replay of the
    // bounced land) are what use it. A land that STARTED the section on the battlefield is not in the snapshot, so
    // its return still opens the breakpoint (the narrow default). docs/design/breakpoints-should-key-on-hand-entry.md.
    // THE SOUNDNESS GUARD (Grozoth G8): the rule's premise is that a land back in hand matters only as a land drop
    // (which the extra-drop half, LandDropNewlyOpen, already arms on). A card that discards (Seismic Assault, a
    // looter, Brainstorm's put-back), counts the hand (Neheb), puts or reveals from it, or a land with an ability
    // usable from hand (cycling, transmute) makes the returned land NEW material: fresh fodder, a larger count, an
    // option the plan root did not have. So the keep applies only when every card that could act this turn is
    // CardDefinition::land_return_inert (an audited WHITELIST, CardDatabase.cpp): the controller's battlefield, hand
    // (staged included), graveyard and staged cards. A token has no definition and fails closed, like any unaudited
    // card. A library card that arrives later comes through a hand-entry (or draw) breakpoint of its own, whose
    // re-solve sees the returned land. Fails toward the pre-rule reading (the return is a hand entry).
    // `wide` = MTG_LAND_RET_WIDE (G16; the caller reads LandRetWideOn()): the audit widened for Blood Sun / Maze's End.
    static bool KarooCycleReadersAbsent(const GameState& state, bool wide = false)
    {
        const int me = state.active_player_index;
        const Player& pl = state.players[me];
        auto ok = [wide](const Card& c)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            return d != nullptr && (wide ? d->land_return_inert_wide : d->land_return_inert);
        };
        for (const Permanent& q : state.battlefield)
        {
            if (q.controller_index != me) { continue; }
            if (q.def_absent || !ok(q.card)) { return false; }
        }
        for (const Card& c : pl.hand)      { if (!ok(c)) { return false; } }
        for (const Card& c : pl.graveyard) { if (!ok(c)) { return false; } }
        for (const StagedCard& sc : pl.staged_cards) { if (!ok(sc.card)) { return false; } }
        return true;
    }
    static void SectionForgetHandExits(std::vector<int>& snapshot, const GameState& state, bool keep_played_lands = false,
                                       bool wide = false)
    {
        const int me = state.active_player_index;
        const auto& hand = state.players[me].hand;
        int readers_absent = -1;   // KarooCycleReadersAbsent, computed at the first land the keep would apply to
        snapshot.erase(std::remove_if(snapshot.begin(), snapshot.end(), [&](int n)
        {
            for (const auto& c : hand) { if (c.m_number == n) { return false; } }
            if (keep_played_lands && n != 0)
            {
                for (const auto& q : state.battlefield)
                {
                    if (q.controller_index != me || q.card.m_number != n || !q.card.IsLand()) { continue; }
                    // A land that is also a creature (Dryad Arbor) is a creature card back in hand: a put-creature
                    // reader (Myojin of Life's Web) can use it, so it is never kept.
                    const CardDefinition* qd = q.def_absent ? nullptr : CardDatabase::Instance().LookupCached(q.card);
                    if (qd == nullptr || qd->card.IsCreature()) { break; }
                    if (readers_absent < 0) { readers_absent = KarooCycleReadersAbsent(state, wide) ? 1 : 0; }
                    if (readers_absent == 1) { return false; }
                    break;
                }
            }
            return true;
        }), snapshot.end());
    }
    // THE BOUNCED-LAND EXEMPTION (Grozoth G16, MTG_BP_BOUNCED_LAND; the USER's follow-up to the cycle rule above:
    // "allowing replay of any bounced land without a breakpoint ... particularly helpful for decks that don't have
    // multiple land drops as they wouldn't even need to consider replaying"). `BattlefieldLandMask` = our non-creature
    // LAND cards on the battlefield as the section opens (card numbers 1..127; a higher number is never exempted).
    // `BouncedLandsOnlyGain` answers true when EVERY card the section window reads as gained (not in `before`; an empty
    // snapshot or kEmptyHandSnapshot reads everything as gained, SectionHandGainedACard's reading) is such a land, back
    // in hand, AND no land drop is open, AND the readers guard holds (KarooCycleReadersAbsent). Then the return is no
    // option for the rest of the phase: it cannot be played (no drop), and nothing in our zones can use a land in hand
    // (the audited whitelist). A drop open NOW keeps the breakpoint (the returned land is a land the root could not
    // play); a drop a later cast opens arms that later section's extra-drop half (LandDropNewlyOpen), whose re-solve
    // sees the returned land. A land that is also a creature is never exempted (KarooCycleReadersAbsent's reading). A
    // staged card is never exempted. Both worlds read it through ApplyPlanDirect's section window (one site).
    struct BfLandMask { std::uint64_t lo = 0, hi = 0; bool Has(int n) const
    { return n > 0 && n < 128 && (((n < 64 ? lo : hi) >> (n & 63)) & 1u) != 0; } };
    static BfLandMask BattlefieldLandMask(const GameState& state)
    {
        BfLandMask m;
        const int me = state.active_player_index;
        for (const Permanent& q : state.battlefield)
        {
            if (q.controller_index != me || !q.card.IsLand() || q.card.IsCreature()) { continue; }
            const int n = q.card.m_number;
            if (n <= 0 || n >= 128) { continue; }
            (n < 64 ? m.lo : m.hi) |= std::uint64_t{1} << (n & 63);
        }
        return m;
    }
    static bool BouncedLandsOnlyGain(const std::vector<int>& before, const BfLandMask& bf, const GameState& state,
                                     bool wide)
    {
        if (bf.lo == 0 && bf.hi == 0) { return false; }
        const Player& ap = state.players[state.active_player_index];
        if (ap.lands_played_this_turn < ap.LandDropsAvailable()) { return false; }
        bool any = false;
        for (const Card& c : ap.hand)
        {
            if (std::find(before.begin(), before.end(), c.m_number) != before.end()) { continue; }
            if (c.m_is_staged || !bf.Has(c.m_number)) { return false; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || !d->card.IsLand() || d->card.IsCreature()) { return false; }
            any = true;
        }
        return any && KarooCycleReadersAbsent(state, wide);
    }
    // A CARD THAT RETURNS TO HAND AS ITS OWN CAST RESOLVES (a paid buyback, Remand's X) leaves the
    // per-cast window so its return reads as new hand material (both worlds: ApplyPlanDirect's
    // apply_one and AIEngine's cast_by_name -- lockstep). HandGainedACard reads an EMPTY snapshot as
    // "no snapshot was taken", but this snapshot WAS taken (every caller erases under
    // BpPutInHandEnabled, which BreakpointHandSnapshotWanted includes), so emptying it must still read
    // as a real empty hand. THE HOLE (Buyback 2026-12-13): Sprout Swarm as the ONLY card in hand,
    // bought back -- the erase emptied the snapshot, the hand-entry breakpoint never armed, and the
    // returned Sprout could not be recast in the same main phase at any budget, so the deck's
    // Anvil + Crystal + convoke token loop was unfindable (test/scenarios/buyback_sprout_recast_*).
    // The marker matches no real card number, so every membership consumer reads "nothing was in hand".
    static constexpr int kEmptyHandSnapshot = -2147483647 - 1;
    static void ForgetReturningCard(std::vector<int>& snapshot, int number)
    {
        snapshot.erase(std::remove(snapshot.begin(), snapshot.end(), number), snapshot.end());
        if (snapshot.empty()) { snapshot.push_back(kEmptyHandSnapshot); }
    }
    // THE LIBRARY-TOP TWIN of HandGainedACard (Courser of Kruphix, 2026-10-15): a playable top land
    // exists NOW that was not the playable top at the snapshot (`top_snapshot` = PlayableTopLandNumber
    // taken at the same points as the hand snapshot; 0 = none was playable), and the drop is open and
    // not RESERVED for a deferred land (`drop_reserved` = the caller's karoo_deferred: a Karoo or a
    // land-after-casts plan has already spent it). A shuffle, a Genesis Wave, a draw or Courser itself
    // entering can all do this, and it is a NEW OPTION -- "which land now?" -- exactly as a card
    // arriving in hand is, so it arms the SAME site 10 (no BpSiteMask renumbering). ONE function for
    // both worlds (ApplyPlanDirect's per-cast and section windows, AIEngine's put_in_hand_armed and
    // section twin), so they count the same breakpoints. Deck-constant gated: false at the first test
    // for every deck without a play-from-top card.
    static bool TopLandNewlyPlayable(int top_snapshot, const GameState& state, bool drop_reserved);
    // THE EXTRA-DROP TWIN (Exploration, Maze's End I3). A Plan carries ONE land drop, so with a static extra drop
    // (CardParams::static_extra_land_drops) a second / third land in one main phase is reachable only through a
    // re-solve after the first: when a section PLAYED a land (or opened a drop -- an Exploration cast) and a drop
    // is still open with a land in hand, the remaining drop is a NEW OPTION and arms site 10 at the section window
    // in both worlds (ApplyPlanDirect, AIEngine's section twin), exactly like TopLandNewlyPlayable. The continuation
    // re-enumerates the land drop (EnumeratePlansWithLand offers it while lands_played < LandDropsAvailable), each
    // land with its own searched choices (fetch target, the land-entry pin on the continuation's own Action).
    // `snapshot` = LandDropSnapshot as the section opened. Deck-constant gated (deck_has_static_land_drops): false
    // at the first test for every deck without such a card.
    static int  LandDropSnapshot(const GameState& state);
    static bool LandDropNewlyOpen(int snapshot, const GameState& state, bool drop_reserved);
    // MULTI-LAND PLANS (Grozoth G9; MTG_MULTI_LAND_PLANS). MultiLandLive: the lever, autonomous play, a deck with a static
    // extra drop and no landfall. MultiLandPrefixEligible: the land may be a PreLand -- a land (not a creature) whose
    // definition is a NON-READER of the bpput whitelist (CardDefinition::bpput_land_reader: no land count, no bounce, no
    // fetch, no ETB choice the axes fan), so its entry reads nothing and commutes with every other eligible land's.
    // MultiLandCoversDrop: the extra-drop half of site 10 is REDUNDANT after `plan` -- every land still in hand is
    // eligible and was in hand at the section root, no drop opened in-line, the plan played its own eligible land
    // land-first, and every action of the plan is a hand cast of a non-reader (so no cast reads where a land enters).
    // The root list then holds the multi-land plan that plays the next land before the casts (the same board).
    static bool MultiLandLive(const GameState& state);
    static bool MultiLandPrefixEligible(const CardDefinition* def);
    // G10 (MTG_MULTI_LAND_V2): an eligible land, or one whose entry commutes with a non-reader cast
    // (CardDefinition::ml_commute_land). May be a prefix or a continuation land; never folded with another land.
    static bool MultiLandComposable(const CardDefinition* def);
    static bool MultiLandCoversDrop(int snapshot, const std::vector<int>& hand_at_section, const GameState& state,
                                    const Plan& plan);
    // The mark's mirror (PlanOpensBreakpoint's extra-drop clause): the same test on the plan's ROOT state.
    static bool MultiLandCoversDropAtRoot(const GameState& state, const Plan& plan);
    // G10 test hook: re-run the cover's verification (Plan::ml_cover) over `plans` as if it were the finished root list.
    static void MultiLandVerifyCoverForTest(const GameState& state, std::vector<Plan>& plans, bool complete = true);
    // FASTBOND (Blood Sun step 4): true while the active player has UNLIMITED land drops (a Fastbond's
    // kUnlimitedDrops are in LandDropsAvailable). The extra-drop re-arm passes -- ApplyPlanDirect's deferred loop
    // (`top_reset_passes <= 4`) and the executor's no-commit twin (`pass < 4`) -- are then bounded by the lands
    // themselves instead (each drop re-arm needs a land PLAYED by the previous pass and another in hand, and every
    // play spends one of finitely many drops), so a Fastbond turn's Nth land stays findable at every N. False for
    // every deck without a Fastbond (no Exploration count reaches 64): their caps are unchanged.
    static bool DropRearmUnbounded(const GameState& state);
    // THE GRAVEYARD-EQUIPMENT TWIN (Forge Anew, 2026-10-17): an Equipment CARD that sat in the active
    // player's graveyard at the snapshot is on their battlefield NOW. The plan's equip candidates were
    // built from the battlefield and hand only, so a piece returned mid-plan has no Equip action in
    // the same plan -- "Forge Anew -> equip the returned Hammer this phase" was unreachable at any
    // budget. It is a NEW OPTION exactly as a card arriving in hand is, so it arms the SAME site 10
    // (no BpSiteMask renumbering), at the same windows as TopLandNewlyPlayable in both worlds.
    // `GraveyardEquipmentNumbers` takes the snapshot: the m_numbers of the graveyard's Equipment
    // cards, EMPTY (no allocation, one bool test) for every deck the stamp proves cannot return one
    // (GameState::deck_has_gy_equipment_return), which makes the predicate false at its first test.
    static std::vector<int> GraveyardEquipmentNumbers(const GameState& state);
    static bool EquipmentReturnedFromGraveyard(const std::vector<int>& gy_snapshot, const GameState& state);
    // THE BATTLEFIELD-PUT TWIN (Genesis Wave, Elves 2026-11-26).
    // A cast whose resolution PUT a card permanent onto the active player's battlefield from a zone
    // other than the hand -- the Wave's reveal-and-put, a look-top put (Turntimber), a tutor or
    // reanimation to the battlefield, an ETB mass put (Muxus), a land search to the battlefield --
    // has made objects the plan was enumerated without: a hasted or untapped mana source, a haste
    // grant (Concordant Crossroads) to bodies already out, a target, a convoke body. Every plan was
    // enumerated and priced against the battlefield it STARTED from, so "Wave, then spend the
    // Archdruid it put" was unreachable at any depth or budget. It is a NEW OPTION exactly as a card
    // arriving in hand is, so it arms the SAME site 10 (no BpSiteMask renumbering), in the same cast
    // window as the other halves, in both worlds (apply_one's end; AIEngine's put_in_hand_armed).
    // `PutWindowNumbers` takes the snapshot at the top of the cast: the m_numbers of the active
    // player's CARD permanents and HAND cards. `CastPutACardPermanent` is true iff an own card
    // permanent (token numbers excluded) is on the battlefield now whose number was in neither --
    // i.e. it came from the library, graveyard or exile -- other than ONE copy named `cast_name`
    // (the cast card itself, when it was cast from the graveyard or the library top). The full
    // no-op argument is at the definition.
    static std::vector<int> PutWindowNumbers(const GameState& state);
    // `land_put_credited`: the cast carried the land-put mana credit (Action::rock_mana, the CastRiders::land_put
    // rider) -- read by THE INERT-LAND FOLD below, which skips an own put LAND that no option this turn can read.
    static bool CastPutACardPermanent(const std::vector<int>& snapshot, const GameState& state,
                                      const std::string& cast_name, bool land_put_credited);
    // THE INERT-LAND FOLD (docs/design/bpput-inert-land-fold.md; proof at the definition). A put permanent `p` is a
    // fold CANDIDATE iff it is a basic, non-snow, non-creature land whose definition reads nothing
    // (CardDefinition::bpput_land_reader false) and which is either TAPPED or was put by a CREDITED cast (its mana
    // was priced into the plan at enumeration). It is INERT iff it is a candidate and no reader is live
    // (LandPutReaderLive). `untapped_put` widens the readers to the mana sinks (bpput_mana_reader).
    static bool PutLandFoldCandidate(const Permanent& p, bool land_put_credited);
    static bool LandPutReaderLive(const GameState& state, bool untapped_put);

    // ---- THE LAND-DROP POSITION (Plan::land_slot, 2026-10-15) -----------------------------------
    static constexpr int8_t kLandSlotFirst      = 0;    // before every cast (the default)
    static constexpr int8_t kLandSlotAfterCasts = -1;   // after ALL the main casts (`landafter=`)
    // ---- THE KAROO DROP'S POSITION (Plan::land_slot <= -2, MTG_KAROO_POSITION, 2026-10-22) ----------
    // A Karoo (etb_bounce_land) is played after the casts by default (karoo_deferred) and its plans keep
    // land_slot 0 for that. land_slot = KarooSlotBefore(r, every), r >= 1, plays it right BEFORE the
    // r-th dispatched action of the plan's own cast section that KarooSlotCounts(.., every) -- EVERY hand
    // cast / graveyard cast / Vial put (`every`: human play, MTG_UNPRUNE=landpick), or only the
    // OBSERVERS of a land entering (DecisionProvider::KarooEntryObserver: autonomous search). The
    // counting rule is CARRIED IN THE VALUE (observer r -> -1-r in [-2, -63], every r -> -64-r in
    // [-65, -126]) rather than re-derived from the mode at apply time, so a plan means one point in every
    // world whatever mode applies it (a menu enumerated under ExecutorMenuScope, a human plan scored by
    // a suppressed rollout). A position whose r-th action never comes falls back to after the casts
    // (never lost). Meaningful on a Karoo plan only; no other land ever carries <= -2.
    static constexpr int    kKarooSlotMax = 62;
    static constexpr int8_t KarooSlotBefore(int r, bool every = false)
    { return static_cast<int8_t>(every ? -64 - r : -1 - r); }
    static constexpr int    KarooSlotOrdinal(int8_t land_slot)
    { return land_slot <= -65 ? -64 - land_slot : (land_slot <= -2 && land_slot >= -63 ? -1 - land_slot : 0); }
    static constexpr bool   KarooSlotEvery(int8_t land_slot) { return land_slot <= -65; }
    // Does dispatching `a` count toward a Karoo position under the given rule? ONE predicate for the
    // enumeration (how many positions a plan has) and both applies' pre-dispatch hooks (ApplyPlanDirect's
    // karoo_pre_hook, AIEngine::TakeTurn's twin), so position r is one point in every world. Reads only
    // the action's definition and per-game deck stamps (see KarooEntryObserver).
    static bool KarooSlotCounts(const GameState& state, const Action& a, bool every);
    // The rule the ENUMERATION offers positions under on this node: every action in human play and the
    // landpick unprune, the observers otherwise.
    static bool KarooSlotEveryMode();
    // Does this action put a LANDFALL WATCHER onto the battlefield -- a cast / graveyard cast / Vial
    // put of a card with a landfall trigger (CardDefinition::landfall_watcher), or a mass put that
    // can put one (Genesis Wave, reveal_x_put_permanents)? THE ONE predicate the position axis is
    // built on: the enumeration emits a position after each such action, and both worlds' cast
    // loops count exactly these actions to find position k (lockstep by construction).
    static bool PutsLandfallWatcher(const Action& a);
    // ---- THE REVEAL OUTLET'S POSITION (Martyr of Sands, 2026-10-27) --------------------------------
    // "{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain three times X life."
    // X is the hand at ACTIVATION, so WHERE the activation sits among the plan's casts changes what it
    // gains (every white card cast first is one card fewer) and who sees the gain (a "whenever you gain
    // life" permanent cast first gets the event). The trailing pass alone made "sacrifice first, THEN
    // cast" unfindable at any budget. Encoded on the activation's own `chosen_x` (always 0 on a
    // SacCreatureOutlet before this, and folded into every plan signature / PlansEqual already):
    //   0      -- the trailing pass (the base plan, unchanged);
    //   k + 1  -- right after the k-th "whenever you gain life" cast this plan dispatches (k = 0: in the
    //             pre-cast pass, before every cast).
    // Emitted by AppendSubdecisionAxes; dispatched at that point by both worlds (ApplyPlanDirect's
    // pre-cast pass + slot_hook, AIEngine::TakeTurn's twins) through each world's own trailing-pass
    // body, so payment and resolution are the trailing pass's exactly.
    static bool IsRevealOutletDef(const CardDefinition* d);
    // The position k of a positioned reveal outlet, -1 for every other action (and an unpositioned one).
    static int  RevealOutletSlot(const Action& a);
    // Does any action of this plan carry a reveal position? False (no lookups) for every other deck.
    static bool PlanHasPositionedRevealOutlet(const std::vector<Action>& acts);
    // THE position counter: a cast / graveyard cast / Vial put of a "whenever you gain life" permanent
    // (the FireLifegainWatchers prefilter, plus a walker that makes the Ajani's Pridemate token). The
    // enumeration's position bound and both worlds' counters read only this.
    static bool RevealSlotCounts(const Action& a);
    // A positioned reveal outlet whose source is no longer ours on the battlefield: it already ran at
    // its position (or cannot run), so the trailing pass must not pay for it again.
    static bool PositionedRevealOutletSpent(const GameState& state, const Action& a);
    // MARTYR SAC FIRST's payability half (DecisionProvider::RevealOutletFirstWhenOut, MTG_MARTYR_SAC_FIRST): true when
    // `ra` is a position-0 reveal outlet the provider placed first (its source out since the turn began) and the
    // plan's casts (`acts`, realised order) would NOT pay after its mana cost is paid first on a scratch copy -- then
    // the pre-cast pass skips it and the trailing pass runs it. Read at every pre-cast pass (ApplyPlanDirect's and
    // its continuation pre-run, AIEngine::TakeTurn's twins) -> lockstep. False for every other action and deck.
    static bool RevealOutletPrecastSkip(const GameState& state, const std::vector<Action>& acts, const Action& ra);
    // Vampires A2: does this ACTIVATION put a GRAVEYARD-landfall card (Bloodghast) into our graveyard --
    // a pinned discard of one, or a sacrifice of one? Read ONLY by the land-after-ALL-casts (-1) clone
    // emission (EnumeratePlansWithLandUncached), so a plan that discards / sacrifices Bloodghast is
    // offered "then play the land" (it returns). Deliberately NOT part of PutsLandfallWatcher, which
    // also counts the k-slot positions over CAST dispatch order -- activations never enter that order.
    // Human play (no pins): any discard-cost activation with one in hand / an unbaked victim with one on
    // the battlefield counts. Cluster A1: a madness pin that CASTS the card must not count.
    static bool PutsGyLandfallFeeder(const GameState& state, const Action& a);
    // A position-k plan's cast ORDER: stable-partition `order` (indices into `acts`) so the
    // landfall-watcher actions come first. Applied BEFORE the stable CastOrderLess sort, so it moves
    // only the otherwise-arbitrary plan-order tie-break inside a rank -- never a provider rank. Both
    // worlds call it at the same point for the same plans (the rollout's apply_plan_actions, the
    // executor's main and continuation loops).
    static void LandSlotWatchersFirst(const std::vector<Action>& acts, std::vector<int>& order);
    // ...the same partition by LandSlotCounts' rule for the POSITIONED land `land` (the plan's or a
    // continuation's; empty = none -> exactly the overload above).
    static void LandSlotWatchersFirst(const GameState& state, const std::vector<Action>& acts, std::vector<int>& order,
                                      const std::string& land);
    // THE LAND-POSITION COUNT (Plan::land_slot k >= 1 = "right after the k-th counted cast"): a landfall-watcher
    // put (PutsLandfallWatcher) -- and, when the positioned `land` carries a targeted enter pump (Teetering Peaks,
    // CardParams::etb_target_creature_pump_power; Creature Burn batch 3), a HASTE CREATURE cast too: "Ball Lightning,
    // then Peaks" is the line that pumps the Ball Lightning, and with no landfall watcher it was unfindable (every plan
    // played the land first). ONE predicate for the enumeration (how many positions), both worlds' slot hooks and
    // cast partitions, the human `landat=<k>` mapping (CheckLine) and the plan label -- lockstep by construction.
    // Identical to PutsLandfallWatcher for every land without the param, so every other deck is byte-identical.
    // Gated on the deck stamp (GameState::deck_has_land_etb_target), so no other deck ever pays the land lookup.
    static bool LandSlotCounts(const GameState& state, const Action& a, const std::string& land);
    static bool LandCarriesEtbPump(const std::string& land);
    // Were this plan's casts enumerated on the board WITH its land already played -- so its
    // hand_index values index the POST-drop hand? True for a hand land played first or at a
    // position (a position-k plan is a clone of a land-first plan) and for a hand Karoo (removed from
    // the enumeration copy); false for no land, a library-top land (never in hand) and an
    // after-all-casts plan (enumerated without the land). The hand-index maps (the sac axis's
    // build_hmap, the new-only filter) key on it.
    static bool PlanCastsEnumeratedPostDrop(const Plan& p);
    static std::vector<int> PutBackKeepNumbers(const GameState& state, const Plan& p);

    // ...and the test that decides WHICH SITE NUMBER the resulting breakpoint gets: does an EXISTING
    // param-keyed class already claim this cast? Site 10 is the FALLBACK for what the whitelists
    // miss, so an incomplete answer here costs a site NUMBER, never a breakpoint. Both worlds gate
    // site 10 on this one function, because a cast one world numbers 5 and the other numbers 10
    // shifts every later bp_at index -- which is how the first cut of this rule cost Mirrorwing
    // +0.1266 at every budget.
    static bool ParamKeyedDrawClass(const GameState& state, const CardDefinition& def);
    // A PLAIN CANTRIP by definition: the DrawSpell template, neither staging nor Expressive Iteration -- the
    // casts whose resolution opens the plain cantrip breakpoint (apply_one's DrawSpell branch, plain_cantrip
    // = true). The Remand-on-Remand rider admits exactly these among the draw classes (see BpNameOf).
    static bool IsPlainCantripDef(const CardDefinition& d)
    {
        return d.tmpl == CardTemplate::DrawSpell && !d.params.stages_cards && !d.params.expressive_iteration;
    }

    // Lands + mana rocks + mana dorks the active player controls. Snapshotted at a breakpoint so a
    // decline can be re-admitted once the mana base grows (BpTurnManaSettled).
    static int ManaSourceCount(const GameState& state);

    // Stamp the ORDER-CONDEMNATION snapshot (GameState::m1_hand) from the active player's
    // current hand. Called at the pre-combat main decision in BOTH worlds -- AIEngine::TakeTurn
    // (after the plan is chosen, before its land/casts execute) and ApplyPlanDirect's pre-combat
    // entry -- the lockstep pair; see the field's note. `m1_casts` is the chosen plan's action
    // list: a passed card only stamps when the m1 pool could have paid it IN ADDITION to those
    // casts (the split-turn test; held-out dig 2026-08-20). Both callers must pass the same
    // plan the m1 decision committed, at the same pre-land point, or the worlds stamp
    // different sets.
    // trace_stamp: MTG_CONDEMN_TRACE diagnostic (executor-side only -- the rollout worlds
    // would flood stderr); prints each stamped card with the pool/planned totals.
    static void StampM1Hand(GameState& state, const std::vector<Action>* m1_casts,
                            bool trace_stamp = false);

    // ---- THE POST-COMBAT TAIL (DecisionProvider::DefersToPostCombat; KeepManaProvider's main-2 deferral) ---------
    // SplitPostCombatTail: on `s` (the plan's pre-apply main-1 state), split `plan` into the part main 1 executes
    // (`head`: every action the provider does not defer, the land, every pin) and the part that executes after
    // combat (`tail`: the deferred actions in plan order, no land, no recorded continuation casts). BOTH halves carry
    // the plan's breakpoint pins (bp_choice / bp_at / bp_all / bp_pre): the plan's breakpoints are numbered ACROSS
    // the two halves -- the tail's apply starts counting where the head's stopped (M2DeferredTail::bp_seen0) -- so a
    // variant targeting a breakpoint the tail opens (Kozilek's draw, Eye of Ugin's tutor) resolves it there, in both
    // worlds. False (head/tail untouched) when nothing is deferred: the deck gate, human play, or no deferred action
    // in the plan. ONE function for both worlds.
    static bool SplitPostCombatTail(const GameState& s, const Plan& plan, Plan& head, Plan& tail);
    // VENSER +2 TIMING (Flicker item 17; DecisionProvider::VenserPlus2PostCombat). Called by BOTH worlds' trailing pass
    // right before a Venser +2 (ActivateLoyalty) applies in the PRECOMBAT main: when the timing says post-combat, the
    // action is attached to this turn's post-combat tail (GameState::m2_tail, the SplitPostCombatTail route -- applied at
    // SimulateCombat's end / the executor's main 2) and true is returned (the caller skips it). Action::chosen_x pins the
    // timing (1 = precombat, 2 = post-combat; the MTG_UNPRUNE=vensertiming enumeration emits both); 0 = the provider's
    // rule on the CURRENT board. Never in human play, never on a deck that plays a full second main.
    static bool DeferVenserPlus2ToPostCombat(GameState& s, const Action& a, bool is_pre_combat);
    // Append `tail` to THIS turn's pending tail (a stale tail from another turn is dropped first). replace_last: a
    // RESUMED apply (bp_resume) re-splits on a snapshot that already carries the capturing plan's tail -- swap that
    // segment for this plan's (same actions, this plan's pins) instead of appending a second copy.
    static void AttachPostCombatTail(GameState& s, Plan&& tail, bool replace_last = false);
    // The breakpoint count the head walked past (see SplitPostCombatTail); written at the head's end, both worlds.
    static void SetPostCombatTailSeen0(GameState& s, int bp_seen0);
    // THIS turn's pending tail as ONE plan (segments concatenated in order; the first segment's pins), taken off the
    // state (cleared), and its starting breakpoint count. False when none is pending for this turn (a stale one is
    // cleared too).
    static bool TakePostCombatTail(GameState& s, Plan& out, int* bp_seen0 = nullptr);

    // Do either of the snapshot's consumers (MTG_CANTRIP_ORDER / MTG_BP_CLASSIFY) need it? False
    // in every ship config, so the capture is skipped entirely on the cast hot path.
    static bool BreakpointHandSnapshotWanted();
    // State-aware twin: the per-deck provider route (CondemnsConsideredAtBreakpoint) needs
    // the board to answer. Callers on the cast hot path all have it.
    static bool BreakpointHandSnapshotWanted(const GameState& state);

    // BREAKPOINT SITE 8's playability gate (full rationale at the definition). ONE body shared by
    // the rollout's trailing-activation branch and the executor's resolve_draw_breakpoint arm, so
    // the two worlds cannot disagree about whether the occurrence is counted -- a disagreement
    // shifts every later bp_at index. `fd` is the card the tap-draw just found (hand.back()).
    static bool SnowLookFoundPlayable(const GameState& state, const CardDefinition& fd);
    // Site 8's UNSEARCHED continuation inside the search window plays nothing (not even a found
    // land) when this is true -- see ApplyPlanDirect's narrow branch. SHARED with the executor,
    // which mirrors that branch on a committed line instead of re-solving (lockstep).
    static bool Site8NarrowIsWindowBase();
    // The apply's canon default at an untargeted breakpoint (see the .cpp); false = EMPTY. SHARED by
    // ApplyPlanDirect and the executor's committed-line mirror. seen_before = the class-on breakpoint
    // ordinal for a plan carrying a choice, else -1 (bp_searched_plan's numbering).
    static bool BpUnbranchedCanon(const GameState& state, bool is_pre_combat, const Plan& plan,
                                  int seen_before, bool class_on, Plan& out);
    // The plan's POST-APPLY STATE PINS -- the searched choices read after its main-phase apply returns
    // (this turn's declare-attackers and combat damage, the next draw step and upkeep) -- written
    // WRITE-WHEN-SET onto `s`, so a plan that did not branch on an axis leaves any value already there.
    // ONE body for both worlds: ApplyPlanDirect's preamble, and the executor (AIEngine::TakeTurn) for its
    // committed plan and for a breakpoint re-solve's plan. The cleanup discard and the Vial charge are
    // NOT here: the rollout keeps them on the state, the executor in AIEngine members.
    static void WritePostApplyStatePins(GameState& s, const Plan& p);
    // THE EXECUTOR'S READING OF A BREAKPOINT OCCURRENCE (lockstep with ApplyPlanDirect's bp_searched_plan).
    // `idx` is the occurrence's class-on ordinal, counted only while the plan carries a choice (-1 otherwise):
    //  * Target     -- the occurrence the plan's searched continuation is for (bp_at, or every one: bp_all);
    //  * PreTarget  -- an earlier occurrence: the rollout played its canon there ON THE LINE that chose the
    //                  target's continuation;
    //  * Untargeted -- a later one; None -- the plan targets nothing.
    enum class BpOccurrence : std::int8_t { None, Target, PreTarget, Untargeted };
    static BpOccurrence ClassifyBpOccurrence(const Plan& p, int idx);
    // THE ONE READER of a plan's searched continuation at class-on occurrence `idx` (the ordinal above):
    // the choice the plan carries there -- bp_choice at bp_at (or at every occurrence under bp_all),
    // a bp_pre entry before it (MTG_BP_DEV_SEQ) -- or -1 when the plan does not target `idx`. A rank or
    // a sentinel (kBpEmptyChoice, kBpChainChoice + j, kBpDemotedChoice + j); every one is >= 0, so
    // ">= 0" is "targeted". The rollout's bp_searched_plan and the executor's three twins (the main
    // site, the pod chain, site 9) all resolve through it, so they cannot disagree about a sequence.
    static int BpChoiceAt(const Plan& p, int idx);
    // At an occurrence the executor does not replay, does it MIRROR the rollout's canon (true) or re-solve
    // (false)? A verified committed line mirrors every one; an unverified (estimate) commit mirrors only up
    // to the plan's own target -- after it, the estimate re-solve is the designed behaviour (the search
    // never saw past the find).
    static bool ExecMirrorsUnreplayedBp(BpOccurrence o, bool committed, bool verified);

    // THE OPEN LAND DROP, read the way the dig loop needs it (DecisionProvider::DigUsesDrawnLandDrop):
    // is this turn's land drop still open, and would playing a land in hand (`only_land` = that one
    // land name, nullptr = any distinct land in hand) make a held NONLAND castable that is not
    // castable now? Played on a copy through the rollout's own land play, so enters-tapped and
    // Capital City's filter are exact; a land that enters tapped never qualifies. Same per-card
    // legality as the dig loop's AnyHandCastableNow (targets, goldfish_inert, saturated reducers).
    // Read-only. Also the MTG_FLUCT_LANDDRAW_CENSUS instrument's "would it have paid" test.
    static bool DropOpenLandEnablesCast(const GameState& state, const std::string* only_land = nullptr);
    // The same question for ONE cost that need not be in hand (the card the next draw may be): is
    // `cost` unpayable now and payable once `land` (in hand) is played as the open drop? Colour-exact
    // on copies, the same payer and land play as DropOpenLandEnablesCast. Read-only.
    static bool DropLandEnablesCost(const GameState& state, const std::string& land,
                                    const ManaCost& cost, bool for_creature);
    // Its two halves, for a caller that memoises them: `cost` payable now (colour-exact, on a copy), and
    // payable once `land` (in hand) is played as the open drop (false when the drop is spent).
    static bool CostPayableExact(const GameState& state, const ManaCost& cost, bool for_creature);
    static bool CostPayableWithLand(const GameState& state, const std::string& land,
                                    const ManaCost& cost, bool for_creature);

    // MTG_BP_NEW_ONLY (default ON since 2026-09-22): a breakpoint emits only continuations that
    // use a card that arrived there. Public because the executor's resolve_draw_breakpoint binds
    // the same snapshot under the same condition -- the lockstep pair -- and the reader lives with
    // the filter in TurnSolver.cpp.
    static bool NewOnlyBreakpointContinuationsActive(const GameState& state);
    // ...and the activations that were AVAILABLE when the phase's plan started (USER 2026-09-21:
    // a continuation's activation is new iff it "activates an ability that was not previously
    // available"). One sorted key per (permanent, ability) the enumerator would have emitted at the
    // pre-plan state; empty when the lever is off. Captured at ApplyPlanDirect entry and TakeTurn
    // entry -- the same two points that capture site 9's pre_plan_numbers -- and bound on the scope
    // above, so both worlds filter against the same set. Keys are BpActivationKey values, private
    // to TurnSolver.cpp: callers only carry the vector.
    static std::vector<std::uint64_t> PrePlanAvailabilityKeys(const GameState& state);

    // BREAKPOINT SITE 6 -- the equipment-ETB draw (Puresteel Paladin). True when resolving `def`
    // puts an Equipment onto the battlefield while the active player controls a
    // draw_on_equipment_etb watcher, i.e. the enter cascade is about to DRAW and the rest of the
    // phase must therefore re-solve with the drawn card in hand.
    //
    // Unlike every other breakpoint class this one is STATE-keyed, not name-keyed: the draw belongs
    // to the WATCHER, not to the equipment, so no card param on the cast can classify it and
    // is_draw_engine/OrderingOpaque (both name-only) structurally cannot express it. That is why
    // the class was missing -- see docs/design/analysis-KittyEquipment.md. Both worlds call this
    // one predicate (rollout: ApplyPlanDirect's enter cascade; executor: AIEngine's
    // note_draw_engine) so the two cannot disagree about whether a breakpoint exists.
    //
    // No library-emptiness test on purpose: the executor evaluates it after the draw already
    // happened and the rollout before, so a size-1 library would make the two sides disagree. An
    // empty library just yields a continuation that re-solves with no new card -- identically on
    // both sides, and unreachable in a goldfish that ends far short of decking.
    static bool EquipmentDrawBreakpoint(const GameState& state, const CardDefinition& def);
    // The lever, one shared reader for both worlds (MTG_EQUIP_DRAW_BP, default OFF -> the whole
    // class is absent and every deck is byte-identical). Both sides MUST read this, not the env,
    // or a batch job's per-arm override would arm one world and not the other.
    static bool EquipmentDrawBreakpointEnabled();
    // MTG_EQUIP_DRAW_BP_INLINE -- the PARTITION shape (USER 2026-08-20/21): resolve the continuation
    // INLINE at the draw and TRUNCATE the base plan there, instead of deferring it to after every
    // main cast. "We should only be considering spells that have not been considered already at
    // every point, making the breakpoints fully distinct from each other." A sub-mode of the class
    // rather than a replacement so one pooled batch can measure it against the deferred shape.
    static bool EquipmentDrawBreakpointInline();
    // THE PARTITION SHAPE for the plain-cantrip class (MTG_BP_PARTITION_CANTRIP). Exposed because
    // the executor MUST take the same shape as the rollout -- one reader, no second flag, or the
    // committed line diverges from the searched one.
    static bool PartitionCantrip();
    // THE PLAIN-CANTRIP BREAKPOINT AS A REAL SEARCH NODE (MTG_BP_NODE; see BpNodeEnabled in the
    // .cpp). Exposed for the executor's truncation twin: a COMMITTED plan's casts past its first
    // plain cantrip were truncated by the search's partition, so the executor must drop them too
    // (the recorded continuation owns that section). Same one-reader rule as PartitionCantrip.
    static bool BpNodeSearch();
    // WHICH breakpoint classes the node hosts, as a site bitmask (MTG_BP_NODE_D56; see
    // BpNodeSites in the .cpp). Exposed for the same reason as BpNodeSearch: the executor's
    // truncation twin has to ask about the SAME sites the search partitioned at, or a committed
    // site-5/6 line executes a tail its scored continuation already owned.
    static int BpNodeHostedSites();
    // The same question WITHOUT the lever: does resolving `def` draw off an equipment-ETB watcher?
    // The draw happens whether or not the search is allowed to plan around it, so anything
    // REPORTING the draw (the game log's draw reporter) must ask this one, not the gated one --
    // otherwise an A/B arm would silently also change what the log says happened.
    static bool EquipmentEtbDrawFires(const GameState& state, const CardDefinition& def);

    // Enable per-pass per-candidate trace output for top-level T1 decisions.
    static void SetTraceSolve(bool enable);
    static bool GetTraceSolve();

    // Is the main-phase classification filter active for this state (the collapsed main)?
    // Exported for the shared attack predicate (DecisionProvider::AttackWith): with the filter
    // on, the turn's casts run AFTER combat, so the attack policy must know it is competing
    // with the deferred main for creature mana. False whenever the lever/provider is off,
    // in human play, and under MTG_UNPRUNE=mainphase -- same carve-outs as the filter itself.
    static bool CollapsedMainActive(const GameState& state);

    // Baseline main-phase classification for a hand cast, for the per-deck review report
    // (--cast-order-report). Uses the SAME ClassifyMainPhase the filter uses, so the reviewed
    // table cannot drift from play. Evaluated against the given (report) state, i.e. an empty
    // board: no haste access and no scaling attacker, which is the deck's baseline answer.
    // Returns 0 = Main1, 1 = Main2, 2 = Both (DecisionProvider::MainPhase, as an int so this
    // header needs only the forward declaration).
    static int ClassifyCastMainPhase(const GameState& state, const CardDefinition& def);

    // Is this run SEARCHED play (lookahead depth > 0)? Set once from the AIEngine constructor.
    // Gates cantrip-first ordering (docs/design/cantrip-first-collapse.md), whose justification --
    // an earlier draw improves the decisions that FOLLOW it -- presupposes a searcher able to act
    // on that information. At depth 0 there is none: the greedy post-draw re-solve just strands a
    // different set of spells, and it measures WORSE (+0.0830 across the three seed sets) while
    // searched play measures -0.2040. Applied via a run-level flag rather than per-call site so the
    // rollout leaf policy (Solve) and the searched plans (EnumeratePlans) order IDENTICALLY -- a
    // per-site gate would make the leaf estimate mis-order relative to the line it is scoring.
    static void SetSearchedPlay(bool enable);

    // Drop every per-THREAD plan memo at the start of a game. Called from AIEngine::HandleMulligan
    // beside the m_leaf_cache clear, and for the same stated reason: "so a reused batch worker's
    // AIEngine does not accumulate/cross-hit across games".
    //
    // These memos are scoped to ONE decision by g_decision_epoch, which is thread_local and only
    // ever increments -- so a previous game's entries can never be HIT. They are pure dead weight,
    // and that is exactly the problem: they occupy the shared Cap(), so how much residue a worker
    // carries decides WHEN cache.clear() fires, which decides which of the CURRENT game's entries
    // survive. That made a game's work-unit count depend on which games happened to share its
    // worker thread -- measured on KittyEquipment game 54: 2,127,508 run alone, 2,127,270 with 53
    // games ahead of it on the same thread, and varying run-to-run at --threads 24.
    //
    // CORRECTED 2026-10-14: "PLAY was never affected" was wrong. The work meter and the search budget
    // are ONE currency (SearchBudget::Consume feeds gamework::Add), so carried units reach play
    // through the iterative-deepening start gate wherever a game sits on its edge. The casualty is
    // both ai/GameWorkMeter.h's invariant that units are "a deterministic function of (deck, seed,
    // depth, arm, limit) and identical everywhere" AND the play digest of the edge games.
    //
    // The rule this function enforces is therefore the general one: EVERY thread_local cache or
    // learned value that outlives a game is emptied here, whether or not its hits are decision-scoped
    // -- the epoch-scoped memos above for their fill level, and the caches that are NOT epoch-scoped
    // (the breakpoint-enum plan cache, the EDF combo-route trial memo, the hybrid's learned R/G) for
    // their content as well. After it, a game's play AND units are a pure function of the game, the
    // same as it gets alone in a fresh process. See docs/design/batch-run-to-run-nondeterminism.md.
    static void ClearPerGameCaches(bool reset_work_stats = true);
    // Diagnostic: the breakpoint-continuation caches only (MTG_AA_ROUTE_APPLY_CLEARBP).
    static void ClearBreakpointCachesForDiagnostic();

    // OBSERVER ISOLATION. A checker that drives the engine's own enumeration and applies on COPIES of a real
    // decision's board (the mana oracle: manaoracle::AuditDecision, manaoracle::AuditLine) still runs on the
    // game's thread, so everything ClearPerGameCaches lists -- the plan memos, the breakpoint-continuation
    // cache, the game-line cache, the payable-mana cache, the route memos, the hybrid's learned R/G -- plus
    // the decision epoch and the game's work counters would carry what it did into the play that follows.
    // Bruna seed 30003487 gi3487 (mana-clean gate, 2026-11-04): the T4 main was a committed line's phase
    // with a positional bp_choice, the bp-enum cache served the executor a list a fresh derivation would not
    // (MTG_BP_ENUM_VERIFY CONTENT-DIFF), and the oracle's 51st menu apply changed what that cache held -- T5
    // win off, T4 win on. While this scope is open the observer runs on EMPTY caches under a decision epoch
    // no real decision can hold; on close every one of those is swapped back exactly as it was and whatever
    // the observer stored is dropped. Only the outermost scope acts (nesting is a no-op).
    class ObserverIsolationScope
    {
    public:
        ObserverIsolationScope();
        ~ObserverIsolationScope();
        ObserverIsolationScope(const ObserverIsolationScope&) = delete;
        ObserverIsolationScope& operator=(const ObserverIsolationScope&) = delete;
    private:
        bool m_outer;
    };
    // Test seam: a digest of the per-game cache state the scope above protects (sizes, byte counts,
    // epochs) -- equal before and after anything that must leave play untouched.
    static std::uint64_t PerGameCacheDigestForTest();
    // Test seam for MTG_FIRST_PASS_STAGE (TurnSolver.cpp FirstPassStageOn): the process-wide staging counters.
    struct FirstPassStageCounts { long long staged = 0, w0_units = 0, w0_overrun = 0, cut = 0, commit_up = 0, commit_w0 = 0; };
    static FirstPassStageCounts FirstPassStageCountsForTest();
    // The this-turn lethal projection's threshold for a cast selection (`sel` indexes `cands`): the board's
    // dmgscale::LethalThreshold, lowered by every Curse of Bloodletting the selection casts at an opposing head.
    static int SelectionLethalThresholdForTest(const GameState& state, const std::vector<Action>& cands,
                                               const std::vector<int>& sel);
    // Test seam for MTG_LEAFLESS_READS_LEAFED: a rollout pass at `depth` fills the game line cache, then a leafless
    // pass runs from that cache with the read pinned OFF (cold) and ON. Per-game caches are cleared before and after.
    struct LeaflessReadProbe
    {
        int leafed_win = 0, cold_win = 0, read_win = 0;
        long long cold_leaves = 0, read_leaves = 0, cold_reads = 0, read_reads = 0;
    };
    static LeaflessReadProbe LeaflessReadProbeForTest(const GameState& state, int depth, int max_turns, bool second_main);
    // Test seam for FSLineWin's already-won return: one LEAFLESS (constant-leaf) FSLineWin of `state` at `depth`, uncut;
    // returns its win turn. Per-game caches are cleared before and after.
    static int LeaflessFrameWinForTest(const GameState& state, int depth, int max_turns);
    // Test seam for the LAST-PLY NO-WIN FOLD (Maze's End P7d; TurnSolver.cpp lastply): one leafless (constant-leaf)
    // FSLineWin pass at `depth` with the deck's certificate lever (MTG_MAZE_WINLESS_CERT) pinned OFF, then ON (fresh caches each). The fold is an
    // identity fold: both wins must agree; `folded` counts the nodes the ON pass answered by proof.
    struct LastPlyFoldProbe { int win_off = 0, win_on = 0; long long leaves_off = 0, leaves_on = 0, folded = 0; };
    static LastPlyFoldProbe LastPlyFoldProbeForTest(const GameState& state, int depth, int max_turns, bool second_main);
    // Test seam for the plan caches' READ GUARD (cachecharge, MTG_CACHE_READ_GUARD_KIND): a computation counts 5
    // odometer visits after reading the priced ceiling (and, with `searchbudget_read`, also a finite SearchBudget) and
    // is stored; then it is looked up -- by CacheHitCharge (the real caches) and by pledger::WouldServe / WouldReplay
    // (the shadow) -- with the decision budget EXHAUSTED and the priced ceiling standing, then with too little priced
    // headroom left for the replay, then with the ceiling TRIPPED. Every thread-local it touches is restored. `kind`
    // is the per-job arm (-1 env, 0 off, 1 on).
    struct ReadGuardProbe
    {
        bool stored = false, budget_read = false, budget_read_sb = false;
        long long work_odo = 0;                                   // the stored Cost::work odometer count
        bool real_exhausted = false, shadow_exhausted = false, shadow_replay_exhausted = false;
        long long replayed_odo = 0, replayed_priced = 0;          // what the exhausted-budget hit counted
        bool real_headroom = false;                               // served when the replay would trip the ceiling?
        bool shadow_replay_headroom = false;                      // ...and the ledger's verdict there
        bool real_priced = false, shadow_priced = false, shadow_replay_priced = false;   // ceiling tripped
        // The ledger's replay is RESIDENCY-INDEPENDENT: counted from the shadow whether the real entry (which counted
        // a different 3 visits) is present and stands in, or absent and recomputed muted.
        bool standin_served = false;
        long long led_present_odo = -1, led_absent_odo = -1;
        bool led_hit_exhausted = false;                           // kHitLed with the decision budget exhausted
        long long nest_odo = -1;                                  // an enclosing computation's work after a free hit
    };
    static ReadGuardProbe ReadGuardProbeForTest(bool searchbudget_read, int kind);
    // The priced ledger's MUTED recompute leaves the caller's scripted pins where it found them (pledger::PinScripts):
    // a dredge script with 4 pins at cursor 2, a Keranos target script, and the sac cursor are advanced inside a
    // mute; returned are the three values after the mute ends (expected 2, 1, 3), and the dredge cursor after the
    // same advance OUTSIDE a mute (expected 6 -- a counted computation still consumes them).
    struct MutePinProbe { std::size_t dredge = 0, keranos = 0; int sac = 0; std::size_t dredge_counted = 0; };
    static MutePinProbe MutePinRestoreProbeForTest();

    // Committed-depth telemetry (MTG_ROLLOUT_STATS; counters only, no behaviour). Called once per
    // top-level main-phase decision with the depth iterative deepening actually COMMITTED. See the
    // g_cdepth_hist comment in TurnSolver.cpp for why a units total cannot show this.
    static void RecordCommittedDepth(int committed_sub_depth);

    // --- External-controller hooks (Claude-play / human-play prototype) ---------
    // Expose the same candidate enumeration and plan application the solver uses, so
    // an external decision provider can be offered the legal main-phase plans and have
    // its chosen plan executed identically to a searched one. EnumerateMainPlans folds
    // the land choice for a pre-combat main (each Plan carries its land_to_play), just
    // like the search; ApplyPlan runs the canonical execution order (land, casts, Land's
    // Edge) via the same path the rollouts use. Not used by the normal AI path.
    static std::vector<Plan> EnumerateMainPlans(const GameState& state, bool is_pre_combat);
    // Payer questions this thread has asked for the cast-dominance fold (castdom::PayStore). For tests.
    static long long CastDomPayAsks();
    // The land-Aura line bound's verdict on cands[sel] (AuraLineProvablyShort): true = no payment can make the line. For tests.
    static bool AuraLineShort(const GameState& state, const std::vector<Action>& cands, const std::vector<int>& sel);
    // A TAP PINGER'S MANUAL PING (human play only; USER 2026-11-21: "leave the auto-tap, but add the option
    // to manually tap"). EnumerateMainPlans APPENDS one standalone plan per own ready pinger (Goblin
    // Fireslinger / Cinder Pyromancer / Vulshok Sorcerer -- SpellEffects.h TapPingerReady), after every other
    // plan, so no index a saved reference names moves: a single ActivatePermAbility action, mode TapPing, no
    // land. The search never emits the mode (its pings are sound folds), so this is a human-menu-only shape.
    static bool IsHumanManualPingPlan(const Plan& p);
    // When the human menu's base enumeration is EMPTY and manual pings are appended, the menu first gets the
    // pass entry the AIEngine segment loop would have synthesised (so index 0 stays "cast nothing"), tagged
    // so that loop still reads the frame as an empty one (its frame-ordinal rule). Untagged everywhere else.
    static bool IsHumanSynthPassPlan(const Plan& p);
    // Was the human menu's BASE enumeration empty (`plans` holds nothing but the tagged pass entry and manual
    // pings, or nothing at all)? The AIEngine segment loop's frame rules read this, so a frame numbers
    // exactly as it did before the manual pings existed.
    static bool HumanMenuBaseEmpty(const std::vector<Plan>& plans);
    // THE SAME MENU, HELD LAZILY (MTG_PB_LAZY_CANDS). Position i holds exactly the plan EnumerateMainPlans'
    // vector holds at i, but a fanned sub-decision axis (put-back, Ponder order, look-top pins, the Prophets
    // champion / sacrifice pins) stays ONE prototype per fan instead of one Plan per entry. The mana oracle's
    // ENUM-GAP pass reads its observe-mode menu this way: with every mana gate open, a Merfolk Turns board's
    // Wanderwine Prophets champion fan multiplied the materialised list past 10 GB (seed 30000013 gi13,
    // docs/design/merfolk-oracle-observe-enum-rss-2026-11-19.md). Human play keeps the whole list (its menu
    // edits read every plan).
    class MainPlanSeq
    {
    public:
        MainPlanSeq();
        ~MainPlanSeq();
        MainPlanSeq(MainPlanSeq&&) noexcept;
        MainPlanSeq& operator=(MainPlanSeq&&) noexcept;
        MainPlanSeq(const MainPlanSeq&) = delete;
        MainPlanSeq& operator=(const MainPlanSeq&) = delete;
        std::size_t size() const;
        bool empty() const { return size() == 0; }
        // Entry i: a reference into the sequence, or (a synthesised entry) into `storage`.
        const Plan& At(std::size_t i, Plan& storage) const;
        // Entry i, or its fan's prototype when it is synthesised: for a reader of fields a fan entry shares
        // with its prototype (actions, land_to_play, land_decided -- every field but the one the fan varies).
        const Plan& Shared(std::size_t i) const;
        // One past the last position of entry i's fan (a synthesised entry), else i + 1. Positions
        // [i, FanEnd(i)) differ from entry i only in the field their fan varies (putback_choice, ponder_choice,
        // look_top_pins, champion_pins, prophets_sac_choice), so a consumer keyed on the shared fields may
        // read entry i alone.
        std::size_t FanEnd(std::size_t i) const;
        // The plans held as real entries (diagnostic: the list without the synthesised fan entries).
        std::size_t RealSize() const;
        struct Impl;
    private:
        std::unique_ptr<Impl> m_impl;
        friend class TurnSolver;
    };
    static MainPlanSeq EnumerateMainPlansSeq(const GameState& state, bool is_pre_combat);
    // The untap loop's KILL plans when the float already pays the cheapest this-turn kill (the chunk-C2b
    // kill fold's list, shared with BpDeriveContinuationList); empty otherwise. The AccomplishedAlchemist
    // COMBO OFF route plays its finisher off this list (DecisionProviders.cpp, aaroute).
    static std::vector<Plan> UntapLoopKillPlans(const GameState& state, bool is_pre_combat);
    // The viewer's one-line summary of a plan on `state` (LineSummaryOfPlan) -- the AccomplishedAlchemist
    // COMBO OFF route narrates each link it plays with it, so the history lists the actions, not a macro.
    static std::string PlanLineSummary(const Plan& plan, const GameState& state, bool swap_in_combat = false);
    // DISPLAY ONLY (menus, summaries; never a key or a digest). Immaculate Magistrate's counter count for the
    // activation `a` of `plan` (tap_target_counters_per_subtype): the subtype's permanents the active player
    // controls on `state`, plus the plan's own casts of that subtype (each body and each squad copy) -- the
    // activation runs in the trailing pass, after them. 0 for any other action.
    static int TapTargetCountersProjected(const GameState& state, const Plan& plan, const Action& a);
    // DISPLAY ONLY. " (kicked xK)" / " (squad xK)" for a multikicker / squad cast paid K times (Joraga Warcaller,
    // Galadhrim Brigade), so the kick-count variants of one cast never share a summary; "" for every other action
    // (a single-kicker card such as Saproling Migration keeps its summary exactly).
    static std::string RepeatKickSummaryTag(const Action& a);
    // THE ORDER A PLAN'S TURN-FACE-UP FLIPS REALLY RUN IN, for DISPLAY (Morph; USER 2026-11-13: "It worked, but
    // the history still shows the other order for some reason."). Plan-vector indices: every LEAD flip
    // (TurnFaceUp -- ApplyFaceUpLeadActs, before every cast) first; a TRAIL flip (TurnFaceUpLate) right after the
    // cast of its regrowth target where that inline position applies (FaceUpInlineTrailDue's conditions), else
    // after everything (the trailing pass); every other action in vector order. Identity for a plan with no flip,
    // a deck without morph, and a human "**" sequence (human_sequence + human_action_order + searched_order: the
    // flips run at their queued steps). Read by both plan summaries (LineSummaryOfPlan, main.cpp SummarizePlan).
    static std::vector<std::size_t> FaceUpDisplayOrder(const GameState* state, const Plan& plan);
    static void              ApplyPlan(GameState& state, const Plan& plan, bool is_pre_combat);
    // ONE-APPLIER STEP 3, item 2 (the real game's apply, AIEngine::TakeTurn):
    // ApplyPlan, except that a plan carrying RECORDED continuations (breakpoint_actions, the committed line) is applied
    // in the RECORDING world the records were made in -- a scratch out_breakpoint, so the sink stack is live and every
    // apply decision that reads it (a plain cantrip's nested re-solve inline, its records' nesting) is the one the
    // committing apply made. `replayed` (optional) receives the scratch records, for TakeTurn's record-playback check.
    // `playback` (report 7): each MAIN-LEVEL occurrence takes the records stamped with its
    // ordinal (Action::rec_bp_ord) as its continuation, as the executor's replay_segment does, instead of re-deriving it.
    // `tail_seen0`: a post-combat tail's apply continues its head's breakpoint numbering (M2DeferredTail::bp_seen0).
    // `close_recorded_tail`: a committed line's unrecorded canon cannot cast the next
    // committed phase's first spell early. `next_committed_actions` supplies that phase.
    // `out_closed_recorded_tail` reports that this boundary was reached by the probe.
    static void              ApplyPlanLive(GameState& state, const Plan& plan, bool is_pre_combat,
                                           std::vector<Action>* replayed = nullptr, bool playback = false,
                                           int tail_seen0 = 0, bool close_recorded_tail = false,
                                           bool* out_closed_recorded_tail = nullptr,
                                           const std::vector<Action>* next_committed_actions = nullptr);
    // ONE-APPLIER STEP 3, item 3: the (former executor's) BREAKPOINT RE-SOLVE as a hook of the live apply.
    // AIEngine::TakeTurn installs it (LiveResolveScope) around ApplyPlanLive on the real state and around the
    // record-playback check's copy. bp_searched_plan calls it at an occurrence of THAT apply (never a nested search's apply) which the plan
    // did not resolve -- untargeted, or a target whose rank overran its list -- where the executor's
    // resolve_draw_breakpoint would re-solve. True = `out` is the re-solve's continuation (the apply then adopts its
    // payment pins, sweep, Land's Edge count, dig choice and state pins for the rest of the apply, as the executor's
    // adopt_resolve_post_apply / rs_last do); false = the applier's own canon / EMPTY (the executor's committed-line
    // mirror, TurnSolver::ExecMirrorsUnreplayedBp, plays the same default).
    using LiveResolveFn = std::function<bool(GameState& state, bool is_pre_combat, int site, int seen_before, Plan& out)>;
    struct LiveResolveScope
    {
        explicit LiveResolveScope(const LiveResolveFn* fn);
        ~LiveResolveScope();
        LiveResolveScope(const LiveResolveScope&) = delete;
        LiveResolveScope& operator=(const LiveResolveScope&) = delete;
        const LiveResolveFn* saved_fn;
        int saved_depth;
    };
    // A saved native breakpoint decision is selected at the same site as the
    // search applier's ordinary choice. The close callback checks the board at
    // the deferred node's actual end, before the rest of the main continues.
    using LiveObservedChoiceFn = std::function<bool(GameState&, bool, int, int, bool, bool, Plan&)>;
    using LiveObservedCloseFn = std::function<void(const GameState&)>;
    struct LiveObservedNodeScope
    {
        LiveObservedNodeScope(const LiveObservedChoiceFn* choice, const LiveObservedCloseFn* close);
        ~LiveObservedNodeScope();
        LiveObservedNodeScope(const LiveObservedNodeScope&) = delete;
        LiveObservedNodeScope& operator=(const LiveObservedNodeScope&) = delete;
        const LiveObservedChoiceFn* saved_choice;
        const LiveObservedCloseFn* saved_close;
        int saved_depth;
    };
    // ONE-APPLIER STEP 3, report 6: around the live apply of a d0 runner plan
    // that opens a breakpoint, give it the d0 executor's INLINE breakpoint: a cast-armed occurrence in the top-level
    // apply truncates the rest of its section, so the live hook's re-solve runs next with the later casts in hand.
    // LiveD0InlineFired() = how many such occurrences the last scope's apply truncated at.
    struct LiveD0InlineScope
    {
        LiveD0InlineScope();
        ~LiveD0InlineScope();
        LiveD0InlineScope(const LiveD0InlineScope&) = delete;
        LiveD0InlineScope& operator=(const LiveD0InlineScope&) = delete;
        const bool saved;
    };
    static int LiveD0InlineFired();
    // ONE-APPLIER (report 7): around the live apply of a d0 runner plan, the d0
    // executor's dig shape (no per-draw re-solve; LiveD0Dug() = digs made, so the caller asks for the second pass).
    struct LiveD0DigScope
    {
        LiveD0DigScope();
        ~LiveD0DigScope();
        LiveD0DigScope(const LiveD0DigScope&) = delete;
        LiveD0DigScope& operator=(const LiveD0DigScope&) = delete;
        const bool saved;
    };
    static int LiveD0Dug();
    // THE RECORD-PLAYBACK PROBE'S PACKAGE CAP (Recursion I8, the gi 41 memory hazard; MTG_PROBE_CD_CAP, DEFAULT ON).
    // AIEngine's record-playback probe applies a committed line on an isolated copy whose per-game caches start EMPTY
    // (oneapply::CopyApplyIsolation), so every breakpoint continuation list the line reaches is re-derived there with
    // NO decision budget -- and the cast-discard package axis then admits EVERY combination, including every
    // observable graveyard order of a whole-hand discard (Fateful Showdown over a 16-card hand under Reliquary Tower:
    // millions of variants; seed 41041 passed 4 GB alone). Inside this scope an unbudgeted package axis stops after
    // ProbeCdCapN() admitted variants in one invocation and Hit() reports it; the probe then answers "the records
    // differ", so the real apply PLAYS BACK the search's recorded segments (the line the search scored) instead of
    // re-deriving. Nothing else reads the cap: the search, the rollouts and the real apply are untouched, and a probe
    // that stays under the cap is byte-identical to the old one. Not a quality lever (no heurarm slot): it changes
    // play only where the old probe built more than the cap's variants in one list.
    struct ProbeCdCapScope
    {
        ProbeCdCapScope();
        explicit ProbeCdCapScope(int cap_for_test);   // unit tests: an explicit cap (0 = none)
        ~ProbeCdCapScope();
        ProbeCdCapScope(const ProbeCdCapScope&) = delete;
        ProbeCdCapScope& operator=(const ProbeCdCapScope&) = delete;
        bool Hit() const;
        const int saved_cap;
        const bool saved_hit;
    };
    // Mechanical transport only; callers must certify the no-reveal setup before
    // recollection. A tail with a new phase-entry action is not a flat cast tail.
    static std::optional<Plan> ComposeMainSetupPlan(const GameState& entry, const Plan& head,
                                                   const GameState& post_head, const Plan& tail);
    // Observe an ordinary scoring apply without changing its choices, timing or work.
    // complete covers this apply's BREAKPOINT records only, not implicit root land,
    // combat, turn boundaries or a complete future winning certificate. Unsupported
    // scoring/recorded ordering is explicitly incomplete; callers must reject it.
    enum class PassiveBreakpointOrigin
    {
        Unknown, InlineCantrip, TreasureHunt, StagedDraw, CastDraw, InlineEquipment,
        SearchedCycle, PodChain, SnowLook, MainPostEntry, MainPostEntryReopen,
        Deferred, DeferredPostEntry, DigDraw, DigChainEnd
    };
    struct PassiveBreakpointEvent
    {
        PassiveBreakpointOrigin origin = PassiveBreakpointOrigin::Unknown;
        int site = -1;
        std::size_t occurrence = 0;       // ALL actual resolver calls, never the conditional bp_seen
        std::size_t site_occurrence = 0;  // zero-based among this site's actual calls
        int seen_before = -1;             // original bp_seen, unchanged for masked/base plans
        int main_ordinal = -1;            // original open main segment; -1 when no segment is open
        bool class_on = false;
        bool eligible = false;
        bool resolved_by_plan = false;
        std::vector<std::size_t> path;        // enclosing event occurrences, then this event
        std::vector<std::size_t> record_path; // action indexes leading to this event's sink
        bool has_record_sink = false;        // distinguishes a root sink from NO sink
        std::size_t action_begin = 0;
        std::size_t action_end = 0;           // [begin,end), including an explicitly empty interval
        bool decision_returned = false;
        bool closed = false;                 // ordinary continuation extent reached its explicit end
        // Actual decision, independent of the legacy action-only playback script.
        std::shared_ptr<const Plan> selected_plan;
        std::shared_ptr<const GameState> entry;
        std::shared_ptr<const GameState> exit;
        std::shared_ptr<const ObservedBreakpointFrame> frame;
        std::optional<std::vector<std::int64_t>> native_context;
        bool operator==(const PassiveBreakpointEvent&) const = default;
    };
    struct PassiveBreakpointRecords
    {
        enum ClosureLimit : unsigned
        {
            ExecutorTimingNotVerified = 1u << 0,
            DeferredOrNestedOrdering = 1u << 1,
            NoReplaySink = 1u << 2,
            DeferredPostCombatTail = 1u << 3,
            UnscopedDecision = 1u << 4,
            IncompleteActionRecords = 1u << 5,
            UnclosedObservedEvent = 1u << 6
        };
        std::vector<Action> actions;
        bool complete = true;   // legacy ACTION recording completeness; no replay authorization
        std::vector<PassiveBreakpointEvent> events;
        // Deliberately false: explicit observed closures do not establish executor
        // timing/mandatory-effect coverage, particularly deferred/nested/tail paths.
        bool all_bp_events_closed = false;
        unsigned closure_limits = ExecutorTimingNotVerified;
    };
    static PassiveBreakpointRecords ApplyPlanInSearchWithPassiveRecordsForTest(
        GameState& state, const Plan& plan, bool pre, int depth);
    static PassiveBreakpointRecords ApplyPlanWithPassiveRecords(
        GameState& state, const Plan& plan, bool is_pre_combat);
    // Build the real dynamic replay script while applying a fixed plan, for executor parity tests.
    static void ApplyPlanWithRecordsForTest(GameState& state, Plan& plan, bool is_pre_combat);
    // How many candidates the SUMMIT-TWIN FOLD has declined in this process (TurnSolver.cpp SummitTwinFold).
    static long long SummitTwinFoldsForTest();
    // The rollout's staged-card re-lay at an executor pass head (TurnSolver.cpp MergeStagedToHandEnd,
    // lockstep #5): staged hand cards move to the END, order kept. Public only so a unit test can hold
    // it to the executor's layout (AIEngine.h MergeStagedIntoHand); the engine calls the static.
    static void              LayStagedCardsLast(GameState& state);
    // HUMAN-MENU twin test for a POSITIONED land plan (plans[i].land_slot >= 1): the index of a plan
    // in the same list that plays the same land after ALL its casts (land_slot -1) over the same
    // actions and reaches the identical post-apply state (BuildDedupKey), or -1. `hidden` (optional,
    // parallel to `plans`) skips twins the menu already hides. The search folds the same pair at the
    // post-apply dedup (PlanDupSkippable); this is the menu's half (Landfall sweep flag 2).
    static int PositionedLandTwinIndex(const GameState& state, const std::vector<Plan>& plans,
                                       std::size_t i, bool is_pre_combat,
                                       const std::vector<char>* hidden = nullptr);
    // The post-apply state identity every candidate dedup keys on (BuildDedupKey), folded to 64 bits.
    // Tests only: it is how a unit case checks that two states collide (or do not) in that key.
    static std::uint64_t     DedupKeyOf(const GameState& state);
    // Tests: simulation TT identity before the extra plan-dedup/breakpoint pin folds.
    static std::uint64_t     SimulationKeyForTest(const GameState& state);
    // The land-order-canonical form of that key the search's post-apply dedup sets use (MTG_FOLD_LAND_ORDER_SEEN,
    // P5b-2): equal to DedupKeyOf unless the fold applies. Tests only.
    static std::uint64_t     LandOrderSeenKeyOf(const GameState& state);
    // P5b-3: drive one search loop's post-apply dedup (exact set + LandTwinSet) over `seq` in order. Candidate i is
    // checked; if not skipped, its "evaluation" is simulated per how[i] -- 0 finishes uncut; 1 meets a budget bind;
    // 2 books a truncation; 3 returns a truncated line; 4 is never closed (pruned/skipped by another fold); 5 reads a
    // cut search's memo win; 6 defers a line to a sibling (EOT closure) -- and then closed. Returns the bitmask of the
    // candidates the dedup SKIPPED. Tests only.
    static unsigned          LandTwinSkipsForTest(const std::vector<GameState>& seq, const std::vector<int>& how);
    // The full mid-turn state identity the breakpoint plan memo keys on (BuildBreakpointKey, pre-combat),
    // folded to 64 bits. The AccomplishedAlchemist COMBO OFF route memoises its proven path on it: a
    // hand-rolled partial key let two boards that differ in a field it skipped (a land Aura's locked
    // colour, a pump until end of turn) share one verdict.
    static std::uint64_t     MidTurnStateKeyOf(const GameState& state);
    // The same key for a PAYMENT-side memo / dedupe (the mana oracle): not counted by the tutor-pin read
    // witness (MTG_BP_TUTOR_PIN_ALIAS), because a payment never resolves a spell and so no entry it keys
    // can carry a dependence on the searched tutor pin. Same value as MidTurnStateKeyOf.
    static std::uint64_t     MidTurnStateKeyOfPayment(const GameState& state);
    // MTG_SITE9_CYCLE_STOP: has this site-9 re-open CHAIN already been at `state` (the full mid-turn
    // identity)? True on a repeat; otherwise records it and returns false. Side-effect free for play (no
    // work unit, no pin-witness read). Shared by ApplyPlanDirect's re-open loop and the executor's twin.
    static bool              Site9ChainRepeats(std::vector<std::uint64_t>& chain, const GameState& state);
    // The PASS a PRE-combat search host appends when a main enumerates nothing (FSLineWin's idle node:
    // land decided), routed through the post-dedup sub-decision fan-out like an enumerated plan
    // (AppendIdlePassAxes: the no-dig twin AND every pin it carries into this turn's combat and beyond).
    // Element 0 is the pass. Tests only.
    static std::vector<Plan> IdlePassWithAxes(const GameState& state);
    // The FINITE budget of the OUTERMOST solve of this thread's current decision, or nullptr when
    // that budget is unlimited (`--budget-ms 0`) or no solve is on the stack (the viewer's menu
    // enumeration, the executor's committed apply). A provider-side sub-search run INSIDE a
    // decision (the equip-route DFS) charges its work here and stops when it is exhausted -- and
    // on nullptr runs unbounded. The USER's bar (2026-10-04): the search must be ABLE to find any
    // line at an unlimited budget, and "not enough budget" is the only excuse at a finite one; a
    // fixed cap of its own inside such a sub-search is exactly the excuse that bar forbids.
    static SearchBudget*     DecisionBudget();
    // UNIT TESTS ONLY: install `b` as the decision budget (DecisionBudgetScope's field) and return the previous one.
    static SearchBudget*     SwapDecisionBudgetForTest(SearchBudget* b);
    // Charge `n` units of such sub-search work to `budget` (no-op on nullptr), attributed to the
    // census's `equip_route` bucket.
    static void              ChargeDecisionUnits(SearchBudget* budget, int n);
    // MTG_CACHE_HIT_CHARGE: a provider sub-search that charges the decision budget and memoises per DECISION
    // (the equip-route DFS's SeenForThisDecision, the AA route walk) ran inside the cacheable computation in
    // flight -- its cost depends on that memo's warmth, so the computation is not stored (mode 1).
    static void              NoteChargingSubsearch();
    // The same for the AccomplishedAlchemist untap-loop route walk (MTG_AA_ROUTE_NODE_UNITS), attributed
    // to the census's own `aa_route` bucket. No-op on nullptr or n <= 0.
    static void              ChargeAaRouteUnits(SearchBudget* budget, int n);
    // The turn number of the decision frame DecisionBudget() belongs to (-1 when no frame is open).
    static int               DecisionRootTurn();
    // The credited round of the root; extra turns advance DecisionRootTurn() but not this value.
    static int               DecisionRootNominalTurn();
    static bool              DecisionRootBloodSun();
    // True when the outer decision began with Grim Tutor, Dimir Machinations, or Diabolic Revelation in hand.
    static bool              DecisionRootHasBloodSunTutor();
    // THE COMBO OFF ROUTE'S RESOLUTION TAPE (core/RouteTape.h; MTG_AA_ROUTE_TAPE): one route link's breakpoint
    // resolutions, in the order its apply reached them.
    struct RouteBpTape
    {
        std::vector<Plan>        outs;      // each breakpoint's resolved continuation (EMPTY included)
        std::vector<signed char> by_plan;   // ...whether the plan itself carried it (bp_searched_plan's return)
        std::vector<signed char> site;      // ...its site: a replay reaching a different site is a miss
    };
    // RAII around ONE route link's ApplyPlan. mode 1 RECORDS the link's tutor names and breakpoint
    // continuations into the given tapes, mode 2 PLAYS them back at the same resolution points, mode 0 runs the
    // apply with no tape at all. Restores the enclosing tape state on exit. Clean() (call before the scope
    // ends): a play consumed every recorded event and never missed one.
    class RouteTapeScope
    {
    public:
        RouteTapeScope(int mode, RouteBpTape* bp, std::vector<std::string>* tutors);
        ~RouteTapeScope();
        RouteTapeScope(const RouteTapeScope&) = delete;
        RouteTapeScope& operator=(const RouteTapeScope&) = delete;
        bool Clean() const;
    private:
        int                             mode_;
        RouteBpTape*                    bp_;
        std::vector<std::string>*       tut_;
        int                             prev_mode_, prev_suspend_;
        bool                            prev_miss_;
        RouteBpTape*                    prev_bp_rec_;
        const RouteBpTape*              prev_bp_play_;
        std::size_t                     prev_bp_pos_;
        std::vector<std::string>*       prev_tut_rec_;
        const std::vector<std::string>* prev_tut_play_;
        std::size_t                     prev_tut_pos_;
    };
    // Work units the Brainstorm put-back price (MTG_PUTBACK_PRICE) has charged on THIS thread so far --
    // a running total, so a caller diffs it around a game to report that game's units net of the price.
    static long long         PutBackPriceCharged();
    // The sound cantrip folds' process-wide counters (docs/design/cantrip-search-optimization.md §2), for tests and
    // reports: [0] F2 exactly sized fans, [1] F3 mirror ranks declined, [2] F4 stranding ranks declined, [3] F5
    // cross-base ranks declined, [4] Q36 seed variants not emitted. Monotonic; a caller diffs around its work.
    static void              SoundFoldCounters(long long out[5]);
    // Test hook: every crossing BoundaryFan makes from `state` -> (Profane-fetch pin recorded or -1, hand.front()).
    static std::vector<std::pair<int, std::string>> SuspendTutorBoundaryForTest(const GameState& state);
    static std::vector<std::pair<int, std::string>> UpkeepLandBoundaryForTest(const GameState& state);
    // The EXECUTOR's crossing node: an unpinned Profane Tutor fetch due at the next upkeep is
    // searched at the end of the real turn, one crossing per resolution-state rank, iteratively deepened under
    // `budget`; the winner is written to state.scripted_suspend_tutor and returned (-2 = nothing to decide).
    static int ChooseRealCrossingFetch(GameState& state, int depth, int max_turns, SearchBudget* budget,
                                       bool second_main);
    static std::pair<int, int> ChooseRealCrossingReanimate(GameState& state, int depth, int max_turns,
                                                           SearchBudget* budget, bool second_main,
                                                           std::int64_t* blink_out = nullptr);
    static int ChooseRealCrossingLand(GameState& state, int depth, int max_turns,
                                      SearchBudget* budget, bool second_main);
    // ...and Herald's Horn's upkeep "may" (Boars I1): a residual take/leave the committed line left unpinned is
    // searched at the end of the real turn; the winner goes to state.scripted_upkeep_horn (-2 = nothing to decide).
    static std::int64_t ChooseRealCrossingHorn(GameState& state, int depth, int max_turns,
                                      SearchBudget* budget, bool second_main);
    // Test hook: every crossing the horn axis makes from `state`, as (recorded pin or -2, hand size after it).
    static std::vector<std::pair<std::int64_t, int>> HornBoundaryForTest(const GameState& state);
    // Test hook: whether the main-phase hosts (FSLineWin's idle node, SolveWithLookahead) append the HOLD pass
    // to `plans` (the face-up flip hold, or the Stuffy Doll self-ping hold) -- the enumeration itself never
    // offers an empty main-1 plan once the land drop is spent.
    static bool HoldPassAppendedForTest(const GameState& state, const std::vector<Plan>& plans);
    // The main-2 HOST's plan list inside search (EnumerateM2PlansBody, unmemoized) -- Maze's End F5 pins that it
    // applies the provider's plan-list restriction like every other enumeration.
    static std::vector<Plan> EnumerateM2HostPlansForTest(const GameState& state);
    static std::vector<Plan> EnumerateMainPreparationForTest(const GameState& state, bool pre, SearchBudget* budget);
    // MTG_PREP_PLY test seams: force the flag (-1 = env, 0 off, 1 on); enumerate / apply inside a searched
    // host frame of `depth` with a live native continuation context (the only place stubs are listed).
    static void SetPrepPlyForTest(int value);
    // MTG_ETBC_TWIN_INERT test seam (the ETB-counter twin's inertness test): -1 = env, 0 off, 1 on.
    static void SetEtbcTwinInertForTest(int value);
    static void SetEtbcTwinInplaceForTest(int value);   // MTG_ETBC_TWIN_INPLACE override (-1 = env)
    static std::vector<Plan> EnumerateMainPreparationPlyForTest(const GameState& state, bool pre, int depth, int passes = 1);
    static void ApplyPlanInSearchForTest(GameState& state, const Plan& plan, bool pre, int depth);
    // ...and the NEXT upkeep's legend-rule keep (Boars LK3): an upkeep legend rule whose copies differ that the
    // committed line left unpinned is searched at the end of the real turn; the winner goes to bits 2-3 of
    // state.scripted_legend_keep (-2 = nothing to decide).
    static int ChooseRealCrossingUpkeepLegend(GameState& state, int depth, int max_turns,
                                              SearchBudget* budget, bool second_main);
    // Test hook: every crossing the upkeep-legend digit makes from `state`, as (recorded pin or -2, the kept copy's
    // summoning-sick flag for the first legendary name with a duplicate in the crossed upkeep... -1 when none).
    static std::vector<std::pair<int, int>> UpkeepLegendBoundaryForTest(const GameState& state);
    // ...and morph's opponent-end-step flip: an unpinned flip menu (a face-down permanent of ours) is searched at
    // the end of the real turn, one crossing per menu rank; the winner goes to state.scripted_eot_face_up (-2 =
    // nothing to decide: no face-down permanent, or a one-entry menu).
    static int ChooseRealCrossingFaceUp(GameState& state, int depth, int max_turns,
                                        SearchBudget* budget, bool second_main);
    // ...and the crossing land puts (Manabond / Burgeoning, Maze's End I3), same shape: the executor's crossing node
    // when the committed line's crossing recorded no Plan::crossing_land_choice. -2 = nothing to decide.
    static std::int64_t ChooseRealCrossingShrines(GameState& state, int depth, int max_turns,
                                                  SearchBudget* budget, bool second_main);
    static std::int64_t ChooseRealCrossingLands(GameState& state, int depth, int max_turns,
                                                SearchBudget* budget, bool second_main);
    // Test hooks: the MTG_FACEUP_AXIS_STATS searched-frame count (must read 0), and every crossing the face-up
    // axis makes from `state` as (recorded pin or -2, flipped-permanent count after the crossing).
    static long long FaceUpSearchedFrameUnpinnedForTest();
    static long long ChampionSearchedFrameUnpinnedForTest();
    // The end-step blink census (MTG_ENDSTEP_BLINK_STATS): its searched-frame bucket, and an arm for a fixture whose
    // env is applied after static init (the scenario key "expect_endstep_blink_searched_frame").
    static long long EndStepBlinkSearchedFrameForTest();
    static void ArmEndStepBlinkCensusForTest();
    static void ArmChampionCensusForTest();
    // The Wild Pair deck's no-greedy census (B3; MTG_WILDPAIR_AXIS_STATS): searched-frame EXHAUSTED pin lists, which = 0
    // for the Wild Pair fetch, 1 for Phyrexian Dreadnought's sacrifice set, 2 for Ashen Rider's exile target, 3 for
    // Serra's Emissary's card type (B4). Must read 0.
    static long long WildPairSearchedFrameExhaustedForTest(int which);
    static void ArmWildPairCensusForTest();
    // B6b: census kind 11 -- post-combat tails that carried a Wild Pair-deck event (must be 0; see SplitPostCombatTail).
    static long long WildPairDeferredTailEventsForTest();
    // B6c (2d round-2 RISK 3b): the champion probe's identity skip (may any Wild Pair-deck event of `plan` offer a choice
    // at this node?), and the probe-and-fan's running probe / skipped-probe counts (process-wide, monotone).
    static bool WildPairPlanMayChooseForTest(const GameState& state, const Plan& plan);
    static long long WildPairProbesForTest();
    static long long WildPairProbesSkippedForTest();
    static std::vector<std::pair<int, int>> FaceUpBoundaryForTest(const GameState& state);
    // ...and its RESOLUTION node: a suspended tutor's search the real upkeep meets uncovered (a ripple free copy no
    // crossing could foresee) is searched at resolution, one copy per rank; returns the rank (-1 = one candidate).
    static std::pair<bool, bool> UpkeepBoundaryForTest(GameState& state, SearchBudget* budget);
    // Test-only all-kind census array isolation/name coverage (including native resolution kinds).
    static bool MainPreparationCensusKindsForTest(std::vector<std::string>& names);
    static std::pair<std::uint64_t, std::uint64_t> MainPreparationStateKey(const GameState& state, bool pre);
    // Exact owned pre-cast priority replay; stale/incomplete scripts are rejected.
    static bool ApplyMainPreparation(GameState& state, const Plan& plan, bool is_pre_combat,
                                     bool current_choice_only = false);
    // Current declaration node, shared by actual combat and forecast combat.
    // `staged_held` is the forecast host's immutable out-of-hand receipt.
    static AttackDefenderDeclarations ChooseAttackDefenders(const GameState& state,
        const std::vector<int>& attackers, CombatContinuationPosition position,
        const std::vector<Card>& staged_held, int depth, int max_turns,
        SearchBudget* budget, bool second_main, TranspositionTable* tt = nullptr,
        int* selected_subdepth = nullptr, bool* truncated = nullptr);
    // Current declaration-trigger segment; the returned script completes this
    // segment before the exact current-combat suffix, never a future crossing script.
    static UpkeepResponseScriptRef ChooseDeclaredAttackResponses(const GameState& state,
        CombatContinuationPosition position, const std::vector<Card>& staged_held,
        int depth, int max_turns, SearchBudget* budget, bool second_main,
        TranspositionTable* tt = nullptr, int* selected_subdepth = nullptr, bool* truncated = nullptr);
    // Current native cleanup-priority node; the remainder repeats cleanup before crossing.
    static UpkeepResponseScriptRef ChooseRealCleanupResponses(const GameState& state, int depth, int max_turns,
        SearchBudget* budget, bool second_main, int* selected_subdepth = nullptr, bool* truncated = nullptr);
    static UpkeepResponseScriptRef ChooseRealUpkeepResponses(const GameState& state, int depth, int max_turns,
                                                              SearchBudget* budget, bool second_main,
                                                              int* selected_subdepth = nullptr, bool* truncated = nullptr);
    static int ChooseRealResolutionFetch(const GameState& state, int controller, const CardParams& pp,
                                         const Card& card, const SuspendArrivalCtx& ctx, int depth, int max_turns,
                                         SearchBudget* budget, bool second_main);
    static int ChooseRealResolutionLand(const GameState& state, int controller, const CardParams& pp,
                                        const Card& card, const SuspendArrivalCtx& ctx, int depth, int max_turns,
                                        SearchBudget* budget, bool second_main);
    static int ChooseRealAttackLand(const GameState& state, const std::vector<int>& attackers,
                                    bool additional, int depth, int max_turns, SearchBudget* budget,
                                    bool second_main, std::optional<CombatContinuationPosition> position = std::nullopt,
                                    const DeclaredAttackTriggers* captured = nullptr);
    // True inside a horizon playout -- beyond the search window, where a greedy policy is permitted.
    static bool              InRolloutPlayout();
    // Unit-test seam: enter (+1) / leave (-1) a horizon playout's nest, so InRolloutPlayout() reads true for code
    // unit-tested outside a real playout (test_line_keep_rock.cpp, MTG_LKR_PLAYOUT_OFF). Never called by the engine.
    static void              RolloutNestAdjustForTest(int delta);
    // True inside the depth-0 executor's greedy pick (a GreedyPermit(D0Runner) is live) -- the
    // doctrine's other permitted greedy site, so likewise not owed completeness.
    static bool              InD0Runner();
    // True while a decision root's DecisionBudgetScope is open on this thread -- i.e. inside the
    // search window of a real decision, whatever its budget. DecisionBudget() alone cannot tell an
    // unlimited root (nullptr) from no root at all (also nullptr).
    static bool              DecisionRootOpen();
    // EnumerateMainPlans plus every group-wave TRANCHE the breadth cap dropped (see groupwave in
    // TurnSolver.cpp), requested one at a time while `budget` (nullptr = unlimited) allows, so the
    // result equals the UNCAPPED enumeration at an unlimited budget and is cut only by the budget
    // at a finite one. `*truncated` (optional) reports a budget cut. For sub-searches that re-walk
    // the plan space themselves and so cannot rely on a host's wave phase to re-open dropped ranks.
    // `tranches=false` returns wave 0 only and reports dropped groups through `*truncated` -- for a
    // CAPPED heuristic regime (a horizon playout, the depth-0 runner) that is not owed completeness
    // and must not pay a tranche's full plan space per link (it took one smoke batch to 17.6 GB).
    static std::vector<Plan> EnumerateMainPlansExhaustive(const GameState& state, bool is_pre_combat,
                                                          SearchBudget* budget, bool* truncated,
                                                          bool tranches = true);
    // The thread's current decision epoch (see g_decision_epoch): bumped by every budgeted root
    // solve, so a memo keyed on it is scoped to one decision of one game, exactly as the
    // enumeration memo is.
    static std::uint64_t     DecisionEpoch();

    // The candidate list a SEARCHED breakpoint continuation indexes with Plan::bp_choice (see the
    // field). Identical to EnumerateMainPlans except it suppresses the bp_choice fan-out, so the
    // list ApplyPlanDirect scored and the list the executor replays are the same list -- the
    // executor's fallback breakpoint re-solve (AIEngine::resolve_draw_breakpoint) MUST use this,
    // never EnumerateMainPlans, or the realised play would drift from the searched one.
    static std::vector<Plan> EnumerateBreakpointPlans(const GameState& state, bool is_pre_combat);
    // DECISION DUMP (MTG_PLAN_DUMP=<turn>; see the definition at the bottom of TurnSolver.cpp).
    // Prints the board / hand / library, the enumerated main-plan list with the casts AND
    // activations each plan loses when applied, and the breakpoint continuation list. Diagnostic
    // only -- it enumerates and applies plans that play does not, so never read a timing or a
    // census off a run with it on.
    static void              PlanDumpAt(const GameState& state, bool is_pre_combat, int depth,
                                        long long budget_units);

    // THE SAME LIST, WITHOUT COPYING IT OUT OF THE ENUM MEMO. EnumerateBreakpointPlans returns by
    // value, so every call deep-copies the memoised result -- each Plan copying its whole
    // vector<Action>, and an Action is 352 bytes with a std::string in it. That copy was measured at
    // 25.6% of a pathological Fungus label game (perf, 2026-09-18), i.e. the memo was paying on
    // every hit most of what it exists to save.
    //
    // LIFETIME CONTRACT -- read this before using it. The reference points into a thread_local cache
    // (BpEnumEntryFor), and it is invalidated by THE NEXT ENUMERATION ON THIS THREAD, through any of
    // three paths: the cache clears on reaching its count cap, it clears on exceeding the plancache
    // byte budget, and when the cache is disabled (or one entry exceeds the whole budget) the entry
    // handed back is a single thread_local scratch that the next call overwrites.
    //
    // So: READ IT IMMEDIATELY, and do not hold it across anything that can re-enter the enumerator
    // (EnumerateBreakpointPlans / EnumerateMainPlans / ApplyPlanDirect / any FSLine* / Solve). If you
    // need it to survive such a call, take the by-value overload instead -- that is what it is for.
    // Pure per-Plan predicates are fine (PlanOpensBreakpoint, IsApplyEmptyPlan, BpCandFingerprint are
    // all verified free of re-entry).
    static const std::vector<Plan>& EnumerateBreakpointPlansRef(const GameState& state,
                                                                bool is_pre_combat);

    // CHAIN SLOT. A Plan::bp_choice of kBpChainChoice + j is not a rank: it resolves at apply time
    // to the j-th continuation that itself OPENS another breakpoint, which is the continuation the
    // static value ranker buries (it buys options, not board) and the one a chain deck's kill turn
    // needs. Public because the EXECUTOR must resolve the sentinel exactly as the rollout did, or
    // the realised line is not the line that was scored. Full rationale at kBpChainChoice's
    // definition in TurnSolver.cpp; MTG_BP_CHAIN_SLOT=0 restores the pre-fix engine.
    static constexpr int kBpChainChoice = 1 << 21;
    static int BpChainCandIndex(const GameState& state, const std::vector<Plan>& cands, int j);

    // EMPTY ARM. bp_choice == kBpEmptyChoice is not a rank either: it resolves to "cast nothing
    // more, play no land, let the trailing passes run" -- i.e. I AM DONE ACTING IN THIS PHASE.
    //
    // Public for the same reason kBpChainChoice is, and the reason is not theoretical: until this
    // was exposed, AIEngine had NO handling for the sentinel at all. Its resolver does
    // `bp_idx_resolved = plan.bp_choice` and then tests `< cands.size()`, which 1<<20 fails, so the
    // executor fell through to its re-solve and ACTED where the search had scored "done". That made
    // the existing MTG_BP_NODE empty arm a latent lockstep break; it never surfaced only because
    // MTG_BP_NODE ships off.
    //
    // WHY IT HAS TO EXIST AT ALL (USER 2026-09-16: *"Empty needs to be a valid option"*, *"for every
    // segment"*). EnumeratePlans drops the empty combination by contract -- correct at the ROOT,
    // where "cast nothing" IS the base plan, and wrong at a BREAKPOINT, where the base plan means
    // "the subset I already cast" and its honest continuation may be nothing more. Nobody re-derived
    // that contract for the breakpoint case; it was inherited. The consequence is that every
    // continuation route is lossy in the same place: a greedy Solve picks one line and the rest are
    // unreachable at any budget, and NGC's cands[0] can never BE the empty one. An arm in the
    // wave-0 fan-out makes "done" a scored candidate like any other, at every segment, rather than
    // a special choice only node-hosted sites can reach.
    static constexpr int kBpEmptyChoice = 1 << 20;

    // DEMOTED CONTINUATION (MTG_BP_NEW_ONLY_DEMOTE). bp_choice == kBpDemotedChoice + j is not a rank
    // either: it resolves at the targeted breakpoint to entry j of the breakpoint's DEMOTED list --
    // the old-cards-only continuations MTG_BP_NEW_ONLY used to delete -- which the same memo entry
    // derives beside the main list (EnumerateBreakpointDemoted). Placed between the EMPTY and the
    // CHAIN sentinels so every `< kBpEmptyChoice` plain-rank test and every `>= kBpChainChoice` chain
    // test leaves it alone. Public because the executor must resolve it exactly as the rollout did.
    static constexpr int kBpDemotedChoice = (1 << 20) + (1 << 12);
    static constexpr int kBpDemotedMax    = (1 << 20) - (1 << 12);   // j range (far beyond any list)
    static bool IsBpDemotedChoice(int c)
    { return c >= kBpDemotedChoice && c < kBpDemotedChoice + kBpDemotedMax; }
    static std::vector<Plan> EnumerateBreakpointDemoted(const GameState& state, bool is_pre_combat);
    // Blood Sun step 6: the WAVE-k continuation list (Plan::rv_cont_wave; waves 0..k admitted, wave k's tranche kept)
    // -- the executor's twin of the rollout's rv_cont_wave resolution, so both index the one memoised derivation.
    static std::vector<Plan> EnumerateBreakpointPlansAtWave(const GameState& state, bool is_pre_combat, int wave);
    // THE EXECUTOR'S CONTINUATION PICK, without building the list (memory only; Elves 2026-11-27). The executor's
    // four replay sites read the continuation list for three things only: its size, the chain sentinel's walk and
    // ONE entry. Taking EnumerateBreakpointPlans[AtWave] by value for that built the WHOLE list -- every lazy
    // pay-draw / put-back clone of a lazy memo entry materialised as a full Plan -- and on an Elves keep-rollout
    // that was ~10 GB of a 14 GB peak for one call (the 236,031-plan T7 continuation, lazy fans included).
    // This reads the SAME memo entry (BpEnumEntryForWave when wave > 0, else BpEnumEntryFor) through its view, as
    // the rollout's own site does: returns the list's size; idx := ch resolved (kBpChainChoice + j -> the j-th
    // continuation that opens a breakpoint, -1 when there is none; any other value is itself); and when out !=
    // nullptr and 0 <= idx < size, *out := entry idx. CandSeq::Materialised IS position-by-position At(), the walk
    // is BpChainCandIndex's on the same entries, and Plan holds only vectors and strings, so `*out = entry` leaves
    // exactly what `*out = list[idx]` left: byte-identical play. Nothing here re-enters the enumerator between the
    // lookup and the copy (the lifetime contract above).
    static int PickBreakpointPlan(const GameState& state, bool is_pre_combat, int wave, int ch, int& idx, Plan* out);

    // TEST SEAM (unit tests only; not read by play). Drives the deferred wave walker (BpWaveWalker in
    // TurnSolver.cpp) over `plans` exactly as a host does -- Next(), apply, Report() -- with every
    // apply of a rank reporting a continuation list of `list_len` + bp_at entries (0 stays 0) and
    // `seen` class-on breakpoints (an EMPTY hand-out reports `seen` too and, as in a real apply, no
    // list length).
    // `host_pends` is the host's node capability; hosted >= 0 registers plan `hosted` as node-hosted
    // at index `hosted_at` with child 0 reaching `hosted_want` breakpoints (AddHostedNested). Every
    // rank apply also reports a DEMOTED list of `demoted_len` entries (MTG_BP_NEW_ONLY_DEMOTE), and
    // `hosted_demoted` > 0 registers that many for the hosted plan's pend index (AddHostedDemoted).
    // Returns one step per hand-out: which plan, the variant's bp_choice / bp_at, and whether the
    // host would SCORE it (Report returned false) or retire it as a probe.
    // The attack-damage PROJECTION the search prices a pre-combat state with (PendingAttackDamage:
    // Ardenn's begin-combat attach applied first, then every attack-trigger addend -- Raubahn's
    // CountAttackAttachPump included). Test hook only: lets a unit test assert projection == realised.
    static int ProjectedAttackDamageForTest(const GameState& state);
    // Test hook: PlanOpensBreakpoint's site mask for one plan (bit k = breakpoint site k), the predicate wave 0
    // and the wave walker select base plans with. Lets a unit test pin that a class's plans are fanned at all.
    static int PlanOpensBreakpointForTest(const GameState& state, const Plan& p);
    // Test hook (Boars I5a): AppendSubdecisionAxes over `plans` (the base plans of one enumeration node), exactly
    // as the search fans them; returns the list with every axis variant appended.
    static std::vector<Plan> SubdecisionAxesForTest(const GameState& state, bool is_pre_combat, std::vector<Plan> plans);
    // A provider's plan-list view (DecisionProvider::PlanView: plan, lazy, lazy_fan, lazy_k) as the Plan it stands
    // for: the plan itself, or the lazy layout's entry built from its fan prototype (PbLazyLayout::Edit).
    static void CopyPlanView(const void* plan, const void* lazy, std::size_t lazy_fan, int lazy_k, Plan& out);
    // Test hook (Blood Sun perf part 3): the same axes with the LAZY clone layout requested (MTG_PB_LAZY_CANDS), as
    // SolveWithLookahead asks for it. Returns the list as the scorer indexes it (the lazy view, position by position)
    // and sets `lazy_entries` to how many of its entries were held lazily (never built as Plans by the axes).
    static std::vector<Plan> LazySubdecisionAxesViewForTest(const GameState& state, bool is_pre_combat,
                                                            std::vector<Plan> plans, std::size_t& lazy_entries,
                                                            bool prepare_tutor_rows = true);
    // Exact representation oracle: full order, fold base/deviation positions, per-entry heap price,
    // and concatenation of two independent lazy preparation lists against their eager forms.
    static std::size_t LazyLandScryActionCountsForTest(const GameState& state, const std::vector<Plan>& plans,
                                                        std::size_t& pooled, std::size_t& logical);
    static bool LazyTutorRunStorageMatchesForTest(int variant);
    static bool LegendKeepStorageMatchesForTest(int variant);
    static bool LazyPreparedActionStorageMatchesForTest(int variant);
    static bool LazyLandSearchActionStorageMatchesForTest(int variant);
    // Synthetic mixed scalar dig/put-back view; streams slots and checks fold identity without a full Plan list.
    static bool LazyDigRowsStorageMatchesForTest(int count);
    static bool LazySubdecisionStorageMatchesForTest(const GameState& state, bool is_pre_combat,
                                                      const std::vector<Plan>& plans,
                                                      bool* soulbond_decline_seen = nullptr,
                                                      bool* legacy_scalar_copy_growth_seen = nullptr,
                                                      bool* new_scry_control_copy_seen = nullptr);

    // Test hook (searched echo, MTG_ECHO_AXIS): the rollout's turn boundary itself (end step, cleanup,
    // untap, upkeep -- echo included -- and the draw), exactly as every search host runs it. False = the
    // game ended on the boundary (an empty-library draw).
    static bool SimulateEndAndStartNextTurnForTest(GameState& state);
    // ...and the boundary fan's pins for a state about to cross it (EchoBoundaryPins): one per inverted
    // subset of the obligations its echo pin does not cover, "follow" first; empty when all are covered.
    static std::vector<int> EchoBoundaryPinsForTest(const GameState& state);
    // Test hook (searched Defense of the Heart, MTG_DOTH_AXIS): every crossing the boundary fan makes from `state`
    // (a state at the end of its turn), in order, as the pin it would record (-1 = that crossing decided nothing).
    static std::vector<int> DothBoundaryPinsForTest(const GameState& state);
    // The Emeria / Curse of Misfortunes upkeep-pin crossings of the boundary fan from `state` (-1 = decided nothing).
    static std::vector<int> UpkeepPickBoundaryPinsForTest(const GameState& state);
    // Every crossing the fan makes from `state`, as the crossing-land pin it records (-1 = decided nothing). I3.
    static std::vector<long long> CrossingLandBoundaryPinsForTest(const GameState& state);
    // Every crossing the boundary fan makes from `state`: the states it leaves and the Shrine pins it would record (-2 = none).
    static std::vector<GameState> ShrineBoundaryForTest(const GameState& state, std::vector<long long>* pins = nullptr);
    static std::vector<int> DredgeBoundaryPinsForTest(const GameState& state);
    static std::vector<std::vector<int>> DredgeBoundaryPinSequencesForTest(const GameState& state);
    static std::vector<std::pair<int, int>> GodBoundaryPinsForTest(const GameState& state);
    // MTG_LEAF_KILL_ONLY test hook: one horizon rollout exactly as FSLineWin's leaf runs it (SimulateToEnd
    // at `depth` under `cutoff`, a fresh leaf table, no budget), and how many kill-only turns it armed /
    // candidate rollouts it skipped on this thread (counted in every build, thread-local).
    // `budget_units` > 0 runs it under a finite budget that large (never spent), so `units` is reported.
    // verified / mismatches / bound: MTG_LEAF_KILL_ONLY_VERIFY's forked references on this thread (POSIX only).
    struct KillOnlyTally { long long armed = 0; long long skipped = 0; long long units = 0;
                           long long verified = 0; long long mismatches = 0; long long bound = 0;
                           long long floor_skips = 0; };   // certified-floor wave skips (CertFloorWaveFold)
    // Force MTG_LEAF_KILL_ONLY_VERIFY on/off for this thread (test hook; the env value still turns it on).
    static void SetKillOnlyVerifyForTest(bool on);
    static int SimulateToEndForTest(const GameState& state, int depth, int max_turns, int cutoff,
                                    bool second_main, KillOnlyTally* tally = nullptr,
                                    long long budget_units = 0);
    // MTG_EXH_LEAF_MEMO test hook: the same rollout twice, in ONE pass scope, under a budget of `limit`
    // units that is already spent (but not overrun). Reports each call's result and the units it consumed.
    struct SpentTwice { int first = 0; int second = 0; long long units_first = 0; long long units_second = 0; };
    // MTG_FSL_EDGE_NO_REACH test hook: how many edge second mains this thread has skipped so far.
    static long long FslEdgeNoReachCountForTest();
    static SpentTwice SimulateToEndSpentTwiceForTest(const GameState& state, int depth, int max_turns,
                                                      int cutoff, bool second_main, long long limit);
    // RC-1 test hooks: a budget-CUT computation must not be stored as the budget-free answer.
    // CutSolveMemo: the greedy Solve of `state` with the charged walk's budget already spent (the walk stops at
    // its best-so-far), then the same Solve with no budget host, in one decision scope; `full` is a memo-free,
    // uncharged SolveUncached. served == full is the fix (MTG_SOLVE_MEMO_BIND_GUARD); served == cut was the hole.
    struct CutMemoProbe { bool cut_differs = false; bool served_is_full = false; bool served_is_cut = false; };
    static CutMemoProbe SolveMemoCutProbeForTest(const GameState& state, bool is_pre_combat);
    // CutLeafWin: a depth-0 rollout of `state` under a spent budget with the greedy-walk charge on (`cut`), then
    // the same rollout unbudgeted on the SAME leaf table in a fresh decision scope (`served`); `fresh` is the
    // unbudgeted rollout with no table. served == fresh is the fix (MTG_LEAF_WIN_BIND_GUARD).
    struct CutLeafProbe { int fresh = 0; int cut = 0; int served = 0; };
    static CutLeafProbe LeafWinCutProbeForTest(const GameState& state, int max_turns);
    // ...the same projection for a PROVIDER pick that must agree with how the search prices the turn
    // (ColossusHammerProvider's Sigarda's Aid host: "lethal this turn" first). Read-only.
    static int ProjectedAttackDamage(const GameState& state);
    // Does the board AS IT STANDS kill this turn -- no further main-phase action, just the attack --
    // VERIFIED by applying the idle plan on a copy and simulating the combat, exactly as the
    // board-lethal short-circuit does (LethalCutKillIsReal). Read-only. Post-combat: only an
    // opponent already at <= 0.
    static bool BoardLethalAsIs(const GameState& state, bool is_pre_combat);
    // MTG_BP_RESUME_LINE_HOLD test hook: apply `plan` with a breakpoint-node capture; if it pends, resume its
    // EMPTY child from the snapshot. Returns false when the apply did not pend. `at_capture` is the line's
    // unpaid-cost hold where the full apply stopped; `at_resume` the hold the resumed apply ran under.
    // `child_choice` picks a non-EMPTY child (continuation rank k) instead; `complete_state` is that same
    // child applied from scratch, which a resumed child must reproduce exactly.
    static bool BpResumeLineHoldForTest(const GameState& state, const Plan& plan, bool is_pre_combat,
                                        ManaCost& at_capture, ManaCost& at_resume,
                                        GameState* complete_state = nullptr, GameState* resumed_state = nullptr,
                                        int child_choice = kBpEmptyChoice);
    // Prefix-resume RECORDING test hook (Maze's End F7-3): apply the breakpoint variant `plan` (bp_choice >= 0)
    // recording the committed line with a wave-loop prefix capture into `full`; when the apply captured, resume the
    // same plan from that snapshot into `resumed`. Returns false when nothing was captured. A resumed apply must
    // record exactly what the full apply recorded -- each top-level record's main-level ordinal (rec_bp_ord)
    // included, since the executor replays the committed line segment by segment in that order.
    static bool BpResumeRecordsForTest(const GameState& state, const Plan& plan, bool is_pre_combat,
                                       std::vector<Action>& full, std::vector<Action>& resumed);
    // MTG_BP_PO_W0_FOLD test hook (the playout wave-0 identity; see the pofold namespace in
    // TurnSolver.cpp). Applies `base` and then each of `variants` (all carrying bp_base = 0) INSIDE A
    // PLAYOUT, exactly as SolveWithLookahead's candidate loop does: the base apply is measured (its
    // asymmetries, its class-on occurrence count), a rank-0 variant's apply measures the targeted list,
    // and before each variant's apply the fold's decision is taken from what was learned so far. Per
    // variant: `reason` (the fold's verdict, 0 = would apply) and `same` (whether its post-apply dedup
    // key equals its twin's -- the base's, or rank ci's for a chain twin). `clean` / `classon` / `n0`
    // describe the measurements; `base_n` is the base's own read of the first list (an EMPTY one is
    // adopted as n0 = 0 before rank 0 runs, exactly as the host does).
    struct PoW0Probe
    {
        bool clean = false;
        int  classon = -1;
        int  n0 = -1;
        int  ci0 = -1;
        int  base_n = -1;   // the base-side list read (MTG_BP_PO_W0_BASE_LEN): -1 = not read
        std::vector<int>  reason;
        std::vector<bool> same;
    };
    static PoW0Probe PoW0ProbeForTest(const GameState& state, const Plan& base,
                                      const std::vector<Plan>& variants, bool is_pre_combat);
    // The fold's decision table alone, on a hand-built family memo (rank_nbp: class-on count of the
    // rank `ci` twin, or -1 = not on file).
    static int PoW0SkipReasonForTest(const Plan& p, bool clean, int classon, int n0, int ci0,
                                     int n_ci, int rank_ci_classon, int w);
    struct WalkerStep { int base; int bp_choice; int bp_at; bool scored; };
    static std::vector<WalkerStep> WaveWalkerTraceForTest(const GameState& state,
                                                          const std::vector<Plan>& plans,
                                                          int list_len, int seen, bool host_pends,
                                                          int hosted = -1, int hosted_at = -1,
                                                          int hosted_want = -1, int demoted_len = 0,
                                                          int hosted_demoted = 0);
    // MTG_BP_DEV_SEQ's walk, for the unit test: one hand-out per step with its whole deviation
    // sequence. `reach_of(v)` plays the apply: how many class-on occurrences that variant's apply
    // reached, counting one it could reach only by targeting it (the site-9 re-open's latent count).
    // Every list is `list_len` long. `seed_*` seeds one host-applied (wave-0) variant, as the hosts do (a
    // negative reach, there as from reach_of, is a LATENT reach of -reach).
    // MTG_DEV_SEQ_TAIL_SKIP's second-pass skip predicate, for the unit test: a first-pass tail recorded under
    // cutoff `rec_cut` with answer `rec_win` and earliest latent turn `rec_mlt`; may the second pass skip the same
    // tail under `cut`? (Builds a reading carry with that one record and asks the gate the hosts use.)
    static bool DevSeqTailSkipForTest(const GameState& tail_state, int rec_cut, int rec_win, int rec_mlt, int cut);
    struct DevSeqStep { std::vector<int> pre; int bp_choice; int bp_at; };
    static std::vector<DevSeqStep> WaveWalkerDevSeqForTest(const GameState& state,
                                                           const std::vector<Plan>& plans, int list_len,
                                                           const std::function<int(const Plan&)>& reach_of,
                                                           int seed_pos = -1, int seed_reach = 0);

    // BREAKPOINT SITE 7 -- the Birthing Pod CHAIN (bit 7 of MTG_BP_SITES, default ON). A Pod
    // activation's fetch is a mid-phase event that creates a NEW actionable object: the fetched
    // creature is a legal sac victim for a SECOND untapped Pod (and outlet fodder) in the SAME
    // phase, but every ActivatePod variant was enumerated against the pre-fetch battlefield, so
    // "Pod #2 sacs Pod #1's fetch" was unreachable at any depth or budget (USER 2026-09-05:
    // "still a relevant line. Maybe we should have a breakpoint in this case?"). The site opens
    // in the trailing activation pass right after a successful PerformPodActivate with a REAL
    // fetch, gated on PodChainAnotherActivatablePod -- with no second Pod there is no new
    // decision, so the common one-Pod board pays nothing. Class accessor for the executor twin
    // (AIEngine's ActivatePod branch), which cannot see the file-static BpSiteMask.
    static bool PodBreakpointClassOn();
    // The structural gate both worlds share: does the active player control an UNTAPPED second
    // Pod-style source (pod_mv_delta != 0) that could act on the just-fetched creature?
    static bool PodChainAnotherActivatablePod(const GameState& state);
    // BREAKPOINT SITE 9 -- POST-ENTRY ACTIVATION (bit 9; unconditionally counted, hatch
    // MTG_POST_ENTRY_BP=0 read through PostEntryBreakpointClassOn in BOTH worlds). USER 2026-09-08:
    // "Walkers and other sources with activated abilities should also breakpoint in some fashion.
    // We could probably skip doing so for sources for which we don't have the ability to activate
    // them (can't pay the mana or tap costs). But for everything else, we need to allow for the
    // ability activation." Every activation is enumerated against the battlefield the plan started
    // from, so a permanent the plan itself casts -- a planeswalker, a mana-sink permanent (Heliod's
    // lifelink grant), a no-{T} outlet -- could never be activated in the phase it landed. The site
    // opens in the trailing pass after the plan's own activations and re-decides the rest of the
    // phase exactly like site 7 (searched candidate via bp_choice, else the greedy Solve). The gate
    // is the user's affordability test, evaluated identically in both worlds at the same point.
    // `pre_plan_keys` = the set of abilities of the active player's permanents that were ACTIVATABLE
    // when the phase's plan STARTED (ApplyPlanDirect entry / TakeTurn entry), one key per ability.
    // The site opens on a key that is activatable now and absent from that set -- the USER's
    // 2026-09-19 rule, *"a new ability we can activate that we could not before"*. This subsumes the
    // old `entered_this_turn` proxy (a permanent the plan cast has all-new keys) while also catching
    // what the proxy missed -- a counter or a haste grant making a LONG-RESIDENT permanent's ability
    // live -- and dropping what it wrongly caught (a sac outlet with no legal victim is not an
    // activatable ability). A plan that DECLINED an activation still cannot be overridden: that
    // ability was activatable at plan start, so its key is in the snapshot and it is not new.
    // Both halves MUST come from CollectActivationKeys, or the delta is measured against a
    // different question than it is tested with. See TurnSolver.cpp for the full rationale.
    static bool PostEntryActivationPending(const GameState& state,
                                           const std::vector<uint64_t>& pre_plan_keys);
    static std::vector<uint64_t> SnapshotActivatableAbilities(const GameState& state);
    static bool PostEntryBreakpointClassOn();
    // MTG_SITE9_TRACE=<turn> (diagnostic, print-only): the board and continuation list at an
    // ELIGIBLE site-9 occurrence, in either world (rollout "ro" / executor "ex").
    static void Site9Trace(const char* world, const GameState& state, const Plan& plan,
                           bool is_pre_combat);
    // MTG_BP_ABILITY_DELTA=0 reverts site 9 to the entered-this-turn proxy.
    static bool BpAbilityDeltaOn();
    // #10 cast-order: canonical (executor clean-set) order of a plan's non-sac hand casts, for the
    // viewer to diff the human's queued order against (equal => don't emit --cast-order).
    static std::vector<std::string> CanonicalNonSacCastOrder(const GameState& state, const Plan& plan);

    // ...and the order this plan will ACTUALLY be cast in: the vector order for a searched_order
    // plan, the canonical sort otherwise. Same rule apply_plan_actions applies (and BpPrepayPrefix
    // already mirrors) -- see the note on the definition for why reporting the canonical sort for
    // an ordering-searched plan is a lie the viewer cannot see through.
    static std::vector<std::string> RealisedNonSacCastOrder(const GameState& state, const Plan& plan);
    // The realised order of EVERY hand cast of a canonical (not searched-order) plan, sac-land casts
    // included at the position the apply worlds cast them (PlanCastOrder). Tests and diagnostics.
    static std::vector<std::string> PlanCastOrderNames(const GameState& state, const Plan& plan);
    // HUMAN cast-ORDER menu legality for Magnetic Theft (TurnSolver.cpp, AttachOrderStrandsPlan): does
    // `acts`, cast in its realised order (vector order when `explicit_order` -- a searched_order variant;
    // else the canonical sort + the attach-spell dependency order, RealisedNonSacCastOrder's split), cast
    // a target-less Path BEFORE a Theft whose piece an Equip in the same plan needs freed again? Only the
    // order-aware difference from the subset walk's own test. `human` = HumanPlayActive() at the menu (a
    // parameter so a unit test can drive it).
    static bool AttachOrderStrandsPlan(const GameState& state, const std::vector<Action>& acts,
                                       bool explicit_order, bool human);
    // Cheap "is the realised order already the canonical one?" test -- std::is_sorted under the
    // shared comparator, so no allocation and at most k-1 comparisons. Used by the viewer's
    // display cap to pick which ordering of a cast set represents it in the menu.
    static bool CastOrderIsCanonical(const GameState& state, const Plan& plan);

    // --- Whole-turn (batch) mana pre-payment ------------------------------------
    // Pays the COMBINED mana cost of this turn's main hand casts in a SINGLE complete-solver call,
    // then pre-loads state.floating_mana with that combined cost (coloured pips pinned to their
    // colours, the generic portion as `wild`). Each main cast then drains the pool instead of
    // tapping just-in-time, so scarce colours are allocated jointly and ramp-filters get fed --
    // fixing the per-cast greedy that strands a later same-turn cast. Sources not needed stay
    // untapped (mana-source reservation falls out for free). Returns true iff it prepaid; the
    // caller then simply runs its cast loop (the casts pay from floating). Returns false with
    // state UNTOUCHED when prepay does not apply (declined or the full batch is unaffordable), so
    // the caller falls back to per-cast greedy -- byte-identical to the pre-batch behaviour.
    // Called identically by the rollout (ApplyPlanDirect) and the executor (AIEngine::TakeTurn)
    // so the two stay in lockstep. Off-switch: MTG_NO_BATCH_PAY.
    // `mint_prefix`: the bill is a hoisted-minter line's BASE-POOL PREFIX (BatchPrepayMintPrefix
    // below), which no later Treasure can meet -- the mint-line hold decline does not apply to it.
    // `hand_demand`: HUMAN PLAY's committed line only (ApplyPlanDirect passes HumanPlayActive()) --
    // hold, if the line can pay without them, the sources the REST of the hand needs for its
    // coloured pips (MTG_HUMAN_PREPAY_DEMAND; see HumanPrepayDemandHolds). Every other caller
    // (the executor, rollouts, the payability probes) passes false: byte-identical.
    // `allow_partial`: the caller is an APPLY (the executor and ApplyPlanDirect, which ignore the
    // result and cast from whatever floats). Only then may a land-Aura batch be prepaid for its held
    // Auras alone and return false with that share pre-loaded (MTG_PREPAY_AURA_STAGE); every probe
    // keeps "false = state untouched".
    // HUMAN LINE JOINT PAY (Plan::human_joint_pay): pay the mana of EVERY step of `plan` (each hand cast's
    // stamped cost, each activation's own cost) in ONE solve on the board as it stands -- the steps' {T}
    // sources set aside, so no step's mana taps another step's {T} -- and pre-load the float with exactly
    // that bill (pips pinned to their colours, generic as wild), so each step drains its own share whatever
    // order the steps come in. false with `state` untouched when the bill cannot be summed exactly (X, snow,
    // twobrid, a dynamic activation cost, a mana-making step) or the board cannot pay it jointly.
    static bool HumanLineJointPrepay(GameState& state, const Plan& plan);
    // OWED-ACTIVATIONS JOINT PAY (MTG_OWED_ACTS_JOINT_PAY, Maze's End F5; see the definition): when the usual payment of
    // `acts`' casts would leave its trailing activations' mana unpayable and one joint solve pays the whole line,
    // pay it jointly (LineJointPrepayCore). Both apply worlds call it just before BatchPrepayMainCasts; true = paid
    // (skip the casts-only prepay), false = `state` untouched.
    static bool OwedActsJointPrepay(GameState& state, const std::vector<Action>& acts);
    // PROVABLY-UNPAYABLE PLANS (Maze's End F5, USER 2026-11-18; see the definition): clears admit[i] for each plan
    // (acts[i], lands[i]) that NO payment order can pay, judged on an OPTIMISTIC board (the plan's land drop on the
    // battlefield untapped, every land / Treasure the line itself makes credited as any-colour mana). Sound ONLY for a
    // deck with no net-mana-positive card and no cost reducer -- the caller (a provider's plan-list filter) gates it
    // on that deck property. Only ever REMOVES plans.
    static void DropProvablyUnpayablePlans(const GameState& state, const std::vector<const std::vector<Action>*>& acts,
                                           const std::vector<const std::string*>& lands, std::vector<char>& admit);
    // The single-plan verdict behind it (unit tests): true = no payment order pays the plan's binding steps.
    static bool PlanProvablyUnpayableForTest(const GameState& state, const std::vector<Action>& acts,
                                             const std::string& land);
    static bool BatchPrepayMainCasts(GameState& state, const std::vector<Action>& acts,
                                     bool mint_prefix = false, bool hand_demand = false,
                                     bool allow_partial = false);
    static bool IsPreTrickPut(const std::vector<Action>& acts, const Action& put);
    // FORBIDDEN ORCHARD PRE-CAST TAP (MTG_ORCHARD_PRECAST_TAP, DEFAULT ON; a rules fix). A plan's Orchard
    // BankManaTap ("tap for mana; create the opponent's Spirit") runs BEFORE the plan's casts, in both plan
    // appliers (ApplyPlanDirect and AIEngine::TakeTurn, at the IsPreTrickPut point), and the trailing pass skips
    // it. The Spirit has to exist when a spell's total cost is locked (CR 601.2f: Blasphemous Act's "{1} less for
    // each creature on the battlefield") or its targets are chosen (601.2c: Fiery Gambit, Hinata's per-target
    // discount); a tap made while paying (601.2g) or after the cast is too late. The floating mana then pays the
    // casts. True only for a BankManaTap whose source is a taps_spawn_opp_token land (Kruphix banking keeps the
    // trailing pass). The single reader of the flag for both worlds.
    static bool IsOrchardPreCastTap(const Action& a);
    // Scratch-board projection of the automatic pre-cast pass. Uses each selected tap's actual
    // face and the real tap/Spirit pipeline; false means a selected tap cannot execute. Does not
    // copy a board. Explicit human orders keep their existing ordered execution path.
    // Mana allocation is payment work, never a game-search colour axis. Empty
    // automatic Orchard faces are bound together from this plan's actual bill.
    // Explicit/manual/recorded faces remain literal.
    static void AssignOrchardFloatColors(const GameState& state, std::vector<Action>& acts);
    static std::string OrchardFloatColorFor(const GameState& state, const std::vector<Action>& acts,
                                             const Action& self);
    static bool ApplyOrchardPreCastTaps(GameState& scratch, const std::vector<Action>& acts,
                                        const std::vector<int>* selected = nullptr);
    // DOUBLER AFTER EXALTED (MTG_DOUBLER_AFTER_EXALTED, USER 2026-11-13; GameState::dbl_defer_* note):
    // the CR 500.4 half. Called by BOTH plan appliers (ApplyPlanDirect, the executor's TakeTurn) at the
    // same point, just before the whole-turn prepay: when the plan casts a power doubler and exalted is
    // on our side, prove on a COPY that the plan's doubler casts are payable in the declare-attackers step
    // -- every other cast paid first (the prepay, else per-cast), main's floating mana then emptied, the
    // doublers paid from the sources still untapped -- and stamp the verdict (dbl_pay_*). The USER's ruling
    // on the emptying: "take the best possible option of the two" -- when the combat cast is payable it is
    // the better one (same spells, more damage); when it is not, the doublers stay in main. No-op (one
    // flag test, then one action scan) for every other plan.
    // EXACT (MTG_DOUBLER_COMBAT_PAY, default ON, Morph INT-16): the decision is taken on copies, and the doublers
    // are then really paid as the combat step pays them (SpellEffects.h DoublerCastPay) -- see the definition.
    // `no_new_deferral`: arm nothing new (a human line paid by HumanLineJointPrepay); `in_plan_order`: the
    // plan's steps run in vector order (a human "**" sequence) rather than lead flips, casts, trailing acts.
    // `explicit_order`: the casts run in vector order (Plan::searched_order); else the appliers' canonical route
    // orders them by CastOrderRank, and the trailing doublers are read off THAT order.
    static void NoteDoublerDeferPayable(GameState& state, const std::vector<Action>& acts,
                                        bool no_new_deferral = false, bool in_plan_order = false,
                                        bool explicit_order = true);
    // The casts the whole-turn prepay should pay: `acts` minus the doublers armed for a combat-step payment.
    static const std::vector<Action>& DoublerPrepayActs(const GameState& state, const std::vector<Action>& acts,
                                                        std::vector<Action>& scratch);
    // A face-targeted Lavamancer activation can be the sole source of a
    // same-plan spectacle discount. Return its action index so both apply
    // worlds can run it before the spectacle cast, rather than in the trailing
    // activation pass. -1 when the special order is unnecessary.
    static int SpectacleGraveyardDamageFirst(const GameState& state, const std::vector<Action>& acts);
    // The hold masks behind `hand_demand`, exposed for tests: one untapped source per coloured pip
    // the hand minus `acts`' casts still owes (scarcest colour first, narrowest source, tie lower
    // card number), written to `out` as PREFIX masks over battlefield indices, largest first --
    // out[0] holds every pick, out[k-1] only the first. Returns k (0: nothing to hold, or the board
    // exceeds the 64-bit mask). `out` must hold 64 entries.
    static int HumanPrepayDemandHolds(const GameState& state, const std::vector<Action>& acts,
                                      std::uint64_t* out);
    // HUMAN PLAY's SHOCK-LAND DEFAULT (USER 2026-11-19): may anything still spend the mana of the land
    // `plan` plays (plan.land_to_play, or the land its fetch brings in) THIS turn? Plays the drop on a
    // copy with the life paid, then asks whether any USE -- a nonland hand card, a hand activation
    // (cycling ...), a graveyard cast (flashback / retrace / a Lurrus permission / unearth / eternalize), or a
    // mana-costed ability of a permanent we control, including one whose timing is not met YET (boast
    // before combat) -- can be paid there by the shared payer. True = pay the life (enter untapped);
    // false only when nothing could use the mana (or the life would not cover the payment). Pure: reads
    // no human-play gate, so callers gate it (ApplyPlanDirect / WithPlanLandDrop, human play only).
    static bool HumanLandManaMayBeUsed(const GameState& state, const Plan& plan);
    // The whole human-play rule at one place, for the three sites that play a human plan's land drop (the
    // land-first drop, a land positioned later in a "**" sequence, and WithPlanLandDrop's preview):
    // pay when a later step of the line spends mana (`spends_after` -- the caller's historical
    // test), when the human manually taps this land, or when HumanLandManaMayBeUsed says it may be used.
    static bool HumanLandShockPay(const GameState& state, const Plan& plan, bool spends_after,
                                  bool tapped_by_human);
    // A CAST ORDER'S PAYABILITY, AS THE APPLY WORLDS REALISE IT -- the projection a provider's
    // ArrangeCastOrder uses when an order may only move "when the line is otherwise unpayable" (the
    // EDF land-Aura range, MTG_EDF_AURA_RANGE). Both work on a scratch copy; `state` is untouched.
    //   OrderPrepaysWholeTurn  -- the whole-turn prepay (BatchPrepayMainCasts) pays the casts in `order`
    //                             jointly, which is what both apply worlds try first; then the order
    //                             cannot decide payability.
    //   OrderPaysSequentially  -- each cast in `order`, as given, paid one at a time on the board the
    //                             casts before it leave: the enumeration's own sequential walk
    //                             (SubsetPayableSequential's body -- live costs, the ETB-untap tap-ahead
    //                             and untap, a land Aura's bonus on its declared host), so the arranged
    //                             order and the walk that admits a subset agree. False for any action
    //                             kind the walk does not model.
    static bool OrderPrepaysWholeTurn(const GameState& state, const std::vector<Action>& acts,
                                      const std::vector<int>& order);
    //                             `fail_pos` (optional): on a false verdict, the position in `order`
    //                             of the cast the walk could not pay, when the PREFIX RULE holds for
    //                             this question (see OrderPaysSequentially's definition); else -1.
    static bool OrderPaysSequentially(const GameState& state, const std::vector<Action>& acts,
                                      const std::vector<int>& order, int* fail_pos = nullptr);
    // MTG_PO_UNLOCK_ORDER -- the payable-order fallback for a line whose mana creature a same-line HASTE unlocks
    // (a haste-Equipment unlock equip, or an enters-haste watcher such as Surrak and Goreclaw beside a mana-dork
    // cast). The given cast order `order` of plan `acts` is kept when OrderPaysSequentially's walk (with the plan's
    // unlock equips fired as the apply fires them) pays it; else the nearest permutation that walk pays replaces
    // it. True iff `order` moved. Called by PayableCastOrderCore (ManaPayment.cpp) at the apply site only.
    static bool UnlockPayableOrder(const GameState& state, const std::vector<Action>& acts, std::vector<int>& order);
    static bool AuraPayableOrder(const GameState& state, const std::vector<Action>& acts, std::vector<int>& order);
    // TEST HOOK (MTG_UO_DFS_MEMO): the unlock-order tree in any-mode (the enumeration site's question: does some
    // order of `order` pay; `include_given` makes the given order a leaf too), with the transposition memo forced on
    // or off. `probes` / `hits`: the memo's node lookups and the subtrees it skipped. `by_order`: the old
    // order-by-order search instead (with the given order walked first when `include_given`), the reference answer.
    // `nearest` (MTG_UO_DFS_MEMO_NEAREST): the apply site's nearest-mode tree instead (include_given ignored);
    // `order` is the paying order found (the by_order reference's is its nearest).
    struct UoAnyTreeProbe { bool paid = false; long long probes = 0, hits = 0; std::vector<int> order; };
    static UoAnyTreeProbe UnlockOrderAnyTreeForTest(const GameState& state, const std::vector<Action>& acts,
                                                    const std::vector<int>& order, bool memo, bool include_given,
                                                    bool by_order = false, bool nearest = false);
    // MTG_PO_DAMAGE_ORDER -- the payable-order fallback for a line holding a cast that needs same-turn DAMAGE (Needle
    // Drop's "target that was dealt damage this turn", a spectacle cost not yet live, Chandra's Incinerator's discount)
    // beside a face-burn cast that would supply it. The given order is kept when the sequential walk -- with that
    // damage modelled -- pays it; else the nearest permutation the walk pays replaces it. True iff `order` moved.
    // Called by PayableCastOrderCore (ManaPayment.cpp) at the apply site only, after UnlockPayableOrder.
    static bool DamagePayableOrder(const GameState& state, const std::vector<Action>& acts, std::vector<int>& order);
    // MTG_MINT_CREDIT_EXACT -- the base pool's share of a HOISTED-MINTER line, paid jointly. The
    // whole-turn prepay above cannot pay a line the mint funds (its bill exceeds the board by
    // construction), so every such line fell to the per-cast greedy, whose "leave out if you can"
    // holds are judged one cast at a time: Mirrorwing 2HG seed 1012 T4, {Heroism, Gold Rush@Dragon,
    // Hierarch, Fists} on Needle + Needle + Forest -- Heroism paid with one Needle and the FOREST
    // (holding the other Needle's counter), so the Rush's {G} was stranded, nothing minted, and the
    // T4 kill the credit had priced was unreachable at any budget. The credit's own model (the base
    // pool pays the hoist up to and including the first minter, the Treasures pay the rest --
    // PlaceHoistedMinters / MintHoistPrefixHeroism) names the joint bill: `ena` (the hoist, already
    // placed) up to and including its first minter. Paid through BatchPrepayMainCasts in
    // mint_prefix mode with that sub-list: same decline rules, same hold ladder, and the plain
    // unrestricted solve where every hold fails (the prefix has no Treasure to meet). Shared by
    // ApplyPlanDirect and AIEngine::TakeTurn (lockstep). Only reached when the minter is hoisted
    // (MintHoistAfterMagnets) -> nothing changes with the lever off. `hand_demand`: as for
    // BatchPrepayMainCasts (ApplyPlanDirect passes HumanPlayActive(); the executor passes false).
    static bool BatchPrepayMintPrefix(GameState& state, const std::vector<Action>& acts,
                                      const std::vector<int>& ena, bool hand_demand = false);

    // PlanTraits builder (docs/design/mana-order-and-reserve-overhaul.md layer 3): distil what the
    // plan DOES (own-creature pump + its projected target, copy magnet, scaler food, phase, attack
    // relevance) for the payment layer's reserve/rank overrides. ONE function called by BOTH apply
    // paths (rollout ApplyPlanDirect, executor AIEngine::TakeTurn) and installed over the whole
    // payment via PlanTraitsScope -- the same lockstep-by-construction as BatchPrepayMainCasts.
    // Only run when PlanTraitsWanted() (some consumer lever on); otherwise the scope holds nullptr
    // and every consumer behaves exactly as before.
    static PlanTraits ComputePlanTraits(const GameState& state, const std::vector<Action>& acts);

    // A BREAKPOINT CONTINUATION'S traits (LOCKSTEP #19, MTG_CANON_CONT_TRAITS; docs/design/
    // rollout-executor-lockstep.md). ComputePlanTraits over the actions the continuation will really
    // APPLY: for an unbranched-canon continuation (Plan::cont_canon, MTG_CANON_CONT_NOACTS) that is its
    // casts, not its board activations (and not a ComboRoute, which no canon dispatches) -- so its
    // payment is not shaped by an activation-line hold (PlanTraits::act_pips / act_src_nums / ...) for an
    // activation nothing will ever make. Every other continuation is ComputePlanTraits(cont.actions)
    // exactly. ONE function for the rollout's deferred install (ApplyPlanDirect) and the executor's
    // resolve_draw_breakpoint, so the two cannot drift; the committed-line record replay already derives
    // its traits from what was recorded (the canon's casts), which this now agrees with.
    static PlanTraits ComputeContinuationTraits(const GameState& state, const Plan& cont);
    // Diagnostic (MTG_CANON_HOLD_TRACE, print-only): how many committed-line recordings met a canon
    // continuation whose unapplied activations would have shaped its payment (an act-line hold input
    // differs between the full action list and the applied one). Counted with the lever on or off.
    static std::uint64_t CanonPhantomHoldCount();

    // MTG_ACT_HOLD_OUTER -- carry the OUTER plan's still-pending trailing-activation {T} SOURCES into
    // a breakpoint continuation's traits. Called at all three continuation installs (the rollout's
    // ApplyPlanDirect, the executor's resolve_draw_breakpoint and its record replay) so the fix cannot
    // be applied in one world and not the other. Full rationale at the definition; the one-line
    // version is that those sites deliberately REPLACE the main plan's traits, which is right for
    // every other field and wrong for this one -- the base plan's unfired activations are still owed
    // their {T} while the continuation pays its casts, and a continuation cast that taps one drops the
    // activation silently. `outer` may be null (levers off / no plan in scope) -> no-op.
    static void CarryPendingActivations(PlanTraits& into, const PlanTraits* outer);

    // SAC-COLOUR FOLD (MTG_SAC_COLOR_FOLD, default OFF -- see docs/design/
    // lump-mana-sources-as-payment-sources.md). With the fold ON, a SacForMana source emits ONE
    // colour-AGNOSTIC action (empty `chosen_float_color`) instead of one action per candidate colour,
    // and the colour is resolved HERE, at apply, from the plan's own remaining coloured demand.
    //
    // Why this is sound: the subset math credits a sac source's output as `ritual_float` WILD
    // regardless of which colour variant was selected, so the per-colour variants are indistinguishable
    // to the very test that decides them (for a Treasure, amount 1, `wild` is exactly correct). The
    // colour only ever became real at apply -- which is precisely where this resolves it, now informed
    // by what the plan actually needs rather than guessed by the enumerator across N branches.
    //
    // `self.chosen_float_color` non-empty -> returned unchanged, so every legacy (unfolded) action and
    // every recorded/replayed plan is BYTE-IDENTICAL. Called by BOTH the executor (AIEngine) and the
    // rollout (ApplyPlanDirect / continuation pre-casts) so the two stay in lockstep by construction --
    // the same discipline ApplySacForMana's own shared-helper note describes.
    static std::string SacFloatColorFor(const GameState& state, const std::vector<Action>& acts,
                                        const Action& self);

    // The sequenced same-subset rock credit (MTG_ROCK_SEQ_CREDIT; TurnSolver.cpp SequencedRockProduction):
    // the production of the selected rocks castable in SOME order off `pool` plus the rocks before them.
    static ManaPool SequencedRockProductionForTest(const ManaPool& pool, const std::vector<Action>& cands,
                                                   const std::vector<int>& sel);

    // GARTH CONJURE-AND-CRACK: a GarthActivate naming Black Lotus that cracks the copy as it lands
    // (ritual_float = the Lotus's amount; chosen_float_color = its SEARCHED colour, one variant per
    // colour). A sac source of the plan like an on-board Lotus's SacForMana, so SacFloatColorFor charges
    // it in the same sequential walk (and returns its pinned colour). GarthLotusCrackColor is the colour
    // every apply site hands ApplyGarthActivate: "" for every other Garth action (keep the copy).
    static bool IsGarthLotusCrack(const Action& a)
    { return a.kind == Action::Kind::GarthActivate && a.ritual_float > 0; }
    static std::string GarthLotusCrackColor(const GameState& state, const std::vector<Action>& acts,
                                            const Action& self)
    { return IsGarthLotusCrack(self) ? SacFloatColorFor(state, acts, self) : std::string(); }
    // GARTH ACQUISITION: a GarthActivate whose copy puts cards in OUR hand -- Regrowth, and Braingeyser
    // aimed at us. Braingeyser aimed at the OPPONENT (draw_target != 0) adds nothing to our hand, so it
    // arms no post-cast re-solve and earns no breakpoint site. The one predicate for every place that
    // special-cases those two names (the rollout's arming, the executor's second pass, the site masks).
    static bool IsGarthAcquisition(const Action& a)
    {
        return a.kind == Action::Kind::GarthActivate
            && (a.tutor_target == "Regrowth" || (a.tutor_target == "Braingeyser" && a.draw_target == 0));
    }

    // "We are resolving a BREAKPOINT CONTINUATION" marker, for MTG_CONDEMN_M1_BP.
    // g_bp_enum_depth is NOT the right signal: it only covers EnumerateBreakpointPlans, i.e. the
    // SEARCHED continuation (Plan::bp_choice >= 0). A deck whose breakpoints all resolve greedily
    // -- FiveColour is 1457/1457 greedy at the deferred_cantrip site -- falls back to a plain
    // TurnSolver::Solve and never increments it, so a gate on it never opens (measured: entries=0).
    // This scope wraps the WHOLE deferred re-solve (searched list, greedy fallback, and the
    // continuation's own application) in the rollout, and the twin region in the executor's
    // resolve_draw_breakpoint -- the same lockstep-pair discipline as CantripOrderScope.
    struct BpContinuationScope
    {
        BpContinuationScope();
        ~BpContinuationScope();
        BpContinuationScope(const BpContinuationScope&) = delete;
        BpContinuationScope& operator=(const BpContinuationScope&) = delete;
    };
    static bool InBpContinuation();

    // Fire every planned Equip that UNLOCKS MANA -- a haste-granting Equipment onto a mana dork
    // that cannot tap yet (CR 302.6: haste lifts the {T} restriction too) -- as soon as both of its
    // pieces are on the battlefield, rather than in the trailing equip pass that runs after the
    // main casts. That ordering is what makes EnumeratePlans' same-turn hasted-dork mana credit
    // realisable: the plan is offered BECAUSE the hasted dork pays for a later cast in it. Called
    // before the casts and again after each one, by the rollout (ApplyPlanDirect) and the executor
    // (AIEngine::TakeTurn), through this one function so the two stay in lockstep. Self-gating on
    // "the host is a still-locked mana source", so an equip onto a beater is untouched and still
    // fires in the trailing pass. Returns how many fired. Off-switch: MTG_NO_HASTE_DORK_CREDIT.
    // `fired` (optional) receives a copy of each Equip action it applied, in firing order. Callers
    // reach it through CastSectionUnlock (ManaPayment.h), the one object every cast section uses.
    static int ApplyManaUnlockEquips(GameState& state, const std::vector<Action>& acts,
                                     std::vector<Action>* fired = nullptr);
    // PROOF INSTRUMENT for the AURA CAST HOST RANKING (MTG_TRACE=hostproof; the executor calls it on
    // every committed autonomous main-phase plan). For a plan casting creature Auras it scores every
    // legal combination of hosts with the shared key (AuraPlanHostKey) and traces whether the
    // committed hosts are the key's best ("heur"), tie it with another combination ("tie"), or are
    // strictly beaten ("worse" -- under the MTG_AURA_HOST_BRANCH control arm, a counterexample
    // candidate). Read-only: the board is copied, nothing is cached. No-op unless the stream is on.
    static void TraceAuraHostProof(const GameState& state, bool is_pre_combat, const Plan& plan);
    // Kili the Resourceful: the card number of the Equipment whose equip this plan's storied waiver
    // pays for, or 0 when no waiver applies. The plan's MOST EXPENSIVE equip -- a sound dominance
    // fold, not a greedy pick (every equip cost is pure generic and the attaches happen either way,
    // so the board is identical under any assignment and waiving the max minimises mana spent).
    // Resolved ONCE per trailing pass, from the same list in the same position in both worlds, so
    // the executor and the rollout cannot disagree about which equip is free.
    // `credit_plan_casts` (DISPLAY ONLY -- the claude-play / viewer plan JSON's `equip_cost`): also
    // count a first-equip waiver the plan itself CASTS (Forge Anew), i.e. answer as the trailing pass
    // will once the plan's casts have resolved. Every payment site passes false (the default): it is
    // called AT the trailing pass, where those casts are already on the battlefield.
    static int StoriedWaivedEquipId(const GameState& state, const std::vector<Action>& acts,
                                    bool credit_plan_casts = false);

    // Card numbers of battlefield sources a plan with a mana-unlock equip must hold untapped until
    // that equip fires -- the "reserve red" half of the same line. Empty for every other plan.
    // Fed to PlanSourceReserveScope by the rollout and the executor. See the definition for the
    // scarcity rule and why the batch pre-pay cannot cover this case.
    static std::vector<int> ManaUnlockColorReserve(const GameState& state,
                                                   const std::vector<Action>& acts);

    // Is this action kind applied by ApplyPlanDirect's TRAILING activation pass -- i.e. is it a
    // BOARD activation (a permanent already in play, or a from-hand ability that is not a cast)
    // rather than a hand cast, a land, a Vial deploy or a payment detail?
    //
    // ONE list, consumed by two places that must not drift: the trailing dispatcher itself (whose
    // else-if chain this mirrors, and which is where the definition lives) and AIEngine's
    // ReorderPlanCasts, which needs to know which of a plan's actions the human can put in an
    // order at all. A kind missing here is simply not reorderable by the human -- it keeps its
    // canonical pass -- so the failure mode is "the viewer can't sequence it", never a double
    // apply or a dropped action.
    static bool IsTrailingActivation(Action::Kind k);
    // A trailing activation that must run LAST in its pass, whatever the provider's order: Kessig Wolf
    // Run's "every mana left" pump (TapTargetPump at kTapTargetPumpXAll -- the provider's max-X fold; its
    // books reserve X = 1 only). Read by every trailing-order consumer (TrailingRankOf and both passes'
    // no-opinion early-outs), so a deck without the card is byte-identical.
    static bool TrailingForcedLast(const Action& a);
    // Wirewood Lodge's RETOKEN untap (UntapCreature with sac_victim_id != 0: untap that tap-token Elf, which then
    // makes its token again -- Imperious Perfect). It runs after every other trailing activation of its band (rank
    // just below TrailingForcedLast's), so the target's own first activation, which taps it, has already run: the
    // untap of a tap-token source can only matter once that source is tapped, so this is a sound identity order
    // (the line "token, untap, token" is findable; nothing an earlier position could do is lost -- every other
    // activation is independent of an untapped vs tapped Perfect). Read by every trailing-order consumer.
    static bool TrailingRetokenUntap(const Action& a)
    { return a.kind == Action::Kind::UntapCreature && a.sac_victim_id != 0; }
    // THE HUMAN'S WHOLE SEQUENCE (Plan::human_sequence; the viewer's "**" --cast-order list). `tokens`
    // is the list WITHOUT its marker, one entry per queued step in queue order, each `<verb>=<name>`
    // with the LineSpec verb the viewer writes for that entry (cast / act / sacout / vial / retrace /
    // suspend / channel / eternalize / equip / blink / ... ; `land=` / `landtop=` for the land drop,
    // `le=` for one Land's Edge discard) plus the position-carrying `tap=` and position-free `need=`
    // tokens the "*" list already carries. Matches each step to one of the plan's actions (the verb
    // picks the KIND -- a `cast=` is a hand cast, an `act=` a board activation of the same name --
    // and the name the card), lays the matched actions out in queue order, records the land's step
    // and every pre-tap's position in steps, and sets human_sequence / human_action_order /
    // searched_order. A step carries what the viewer knows about WHICH play it is
    // (`[#src][@target][*count][+kicked][+adventure]`) and is matched on all of it; a step that names
    // nothing in the plan, or that could mean two different plays (`state` tells indistinguishable
    // permanents apart from distinct ones; null = every distinct permanent is distinct), is NOT
    // guessed: it is skipped and described in `errors`, which the commit reports and the validation
    // (main.cpp) turns into an Illegal verdict. Each `le=<land>` unit names the land it discards.
    // Pure (no HumanPlayActive read): the caller gates it, and the unit tests drive it directly.
    static void ApplyHumanSequencePin(Plan& plan, const std::vector<std::string>& tokens,
                                      const GameState* state = nullptr,
                                      std::vector<std::string>* errors = nullptr);
    // A human-sequence plan losing one action (DeferHumanAuraSwapToCombat moves an Aura swap to
    // combat): erase actions[q] and keep human_seq_len, human_land_step and the pre-tap positions
    // naming the same steps. Plain erase for every other plan.
    static void EraseHumanSequenceAction(Plan& plan, std::size_t q);
    // A HUMAN PRE-TAP OF A SACRIFICE SOURCE IS THE PLAN'S CRACK OF IT (docs/design/viewer-manual-tap-pay.md,
    // "Artifact and creature sources"). A plan pays with a one-shot lump (Generator Servant, Lotus Bloom)
    // through an IMPLICIT SacForMana action the human never queues -- CheckLine matches it as a payment
    // detail and the apply cracks it before the first step. A hand tap of such a source
    // (`tap=Generator Servant#13:C`) IS the payment that action stood for, so the plan's own crack of a
    // source of that name must not ALSO run. Removes ONE implicit SacForMana (at index >= `first`) per
    // such pre-tap in plan.human_pre_taps -- the same copy (sac_source_id == the tap's #num) first, else
    // any copy of the name. No pre-tap of a sacrifice source (every line but those) -> untouched.
    static void AbsorbPreTappedSacrifices(Plan& plan, std::size_t first = 0);
    // The verb the viewer's "**" token writes for an action of kind `k` ("" = never a step of a "**"
    // line: a dig, the COMBO OFF route, a breakpoint-only PlayLand). One entry per kind, guarded by a
    // static_assert, so a new kind cannot silently fall into the orphan rule.
    static const char* HumanStepVerbFor(Action::Kind k);
    // Plan::land_search_act_slot support (shared by ApplyPlanDirect and AIEngine::TakeTurn, so the
    // two worlds apply the positioned land-search activations through ONE body): is `a` a land-search
    // activation; apply every such action of `acts` now (live source, {T} first, shared payer,
    // stranded -> the tap restored and nothing happens); and `acts` minus them (the trailing list).
    // `log` (the executor's logger; null in the rollout) records each activation that fired as an
    // ABILITY entry, OUTSIDE the play digest: these cracks used to run unlogged, so a game log showed a
    // land vanishing into the graveyard with no action naming it (ref_promote had to infer them).
    static bool IsLandSearchActivation(const Action& a);
    // A permanent with a {T}-cost activation that a plan (or a breakpoint continuation) names by its NUMBER, with
    // a same-name twin of the same controller on the battlefield -- the copies FsOrderSig binds (twin tap
    // binding) and the mana oracle keys apart. `idx` indexes state.battlefield.
    static bool IsTwinnedNumberedTapSource(const GameState& state, std::size_t idx);
    static void ApplyLandSearchActs(GameState& state, const std::vector<Action>& acts,
                                    GameLogger* log = nullptr);
    static std::vector<Action> WithoutLandSearchActs(const std::vector<Action>& acts);
    // MORPH: the plan's LEAD turn-face-up actions (PermAbilityMode::TurnFaceUp, a battlefield face-down
    // source), applied before every cast through ONE body shared by ApplyPlanDirect and AIEngine::TakeTurn
    // (liveness, then the plain payer -- a special action, no creature-ability scope -- then the shared
    // TurnFaceDownPermanentUp). No-op for a plan without one.
    static void ApplyFaceUpLeadActs(GameState& state, const std::vector<Action>& acts, GameLogger* log = nullptr);
    // ONE-APPLIER LOG (step 1): the ABILITY text of an ActivatePump action that applied `n` times -- ONE text for
    // the executor's trailing activations and the search's applier (logged only when g_apply_logger is bound).
    static std::string ActivatePumpLogText(const Action& a, int n);
    // Kessig Wolf Run / Immaculate Magistrate: the RESOLVED tap-target pump label (paid X + target, read off the
    // live pin). Shared by the executor and the applier's log mirror; `for_digest` = the digest-folded text.
    static std::string TapTargetPumpPaidLabel(const GameState& s, const CardDefinition& d, bool for_digest = false);
    // STERLING GROVE's LEAD activation (PermAbilityMode::SacTutorTop with chosen_x == 1 -- IsSacTutorTopLead):
    // "{1}, sacrifice: tutor an enchantment to the top" BEFORE every cast, so a later enchantment cast's
    // Enchantress's Presence draw takes the tutored card the same turn (the COMPLETENESS rule: that line is
    // unreachable from the trailing pass). ONE body shared by ApplyPlanDirect and AIEngine::TakeTurn's
    // pre-cast passes (liveness, the plain payer, the searched target pin, ApplyPermAbility). A lead that ran
    // leaves no source, so the trailing pass's liveness check skips it; one it could not pay there runs in
    // the trailing pass (never lost). No-op for a plan without one.
    static bool IsSacTutorTopLead(const Action& a);
    static void ApplySacTutorTopLeadActs(GameState& state, const std::vector<Action>& acts, GameLogger* log = nullptr);
    // ...and the plan's TRAIL turn-face-up sources (TurnFaceUpLate), for the cast-time largest-attacker pick's
    // look-ahead (PlanTrailFlips, SpellEffects.h). ONE builder for both worlds' PlanTrailFlipsScope; empty
    // (n == 0) for a plan without one and for every deck without a morph card.
    static PlanTrailFlips PlanTrailFlipsFor(const GameState& state, const std::vector<Action>& acts);
    // ...and Morph INT-8 (C, USER R8/R9): under DecisionProvider::FaceUpTrailFlipAfterTargetCast, the plan's NAMED
    // trail flips (TurnFaceUpLate + tutor_target) that are DUE now -- source still face down and live, the named
    // card in our graveyard -- for each world's top-level cast-section hook (ApplyPlanDirect's slot_hook,
    // AIEngine::TakeTurn's exec_slot_hook) to dispatch through its own trailing-pass body right after the cast.
    // The trailing pass then skips them (the source is face up). Empty for every deck without a morph card.
    static void FaceUpInlineTrailDue(const GameState& state, const std::vector<Action>& acts, std::vector<Action>& due);
    // ...and the section window forgets a card such a flip just returned (in hand now, not in `hand_before`), so the
    // regrown card opens the section's hand-entry breakpoint exactly as it does from the trailing pass
    // (SectionForgetHandExits' reading: a cast card back in hand is new material).
    static void SectionForgetRegrown(std::vector<int>& snapshot, const std::vector<int>& hand_before,
                                     const GameState& state);
    // ...and the PRE-CAST SUBSET form of the position (Plan::land_search_act_slot <= -2, 2026-10-19):
    // bit i of the mask = the plan's i-th land-search activation (in `actions` order) runs in the
    // pre-cast pass, every other one in the trailing pass -- "crack Myriad Landscape BEFORE the Vial-put
    // Risen Reef looks, crack Terramorphic Expanse after it". Encoded as slot = -1 - mask (mask >= 1),
    // so the existing field, its folds and its identity keys carry it; -1 (mask 0) stays "all
    // trailing" and 0 "all pre-cast". LandSearchActFirstMask(slot) is 0 for every other slot.
    static int LandSearchActFirstMask(int slot) { return slot <= -2 ? -1 - slot : 0; }
    static int8_t LandSearchActSlotForMask(int mask) { return static_cast<int8_t>(-1 - mask); }
    // `acts`' land-search activations IN the mask (in_mask), or `acts` minus them (!in_mask).
    static std::vector<Action> LandSearchActsMasked(const std::vector<Action>& acts, int mask, bool in_mask);
    // MTG_SAC_FODDER_ACT_MAKER: a trailing sac whose victim this same line makes
    // (Kind::SacCreatureOutlet with sac_victim_id == kSameLineSacVictim) has to run AFTER the
    // activation that makes it -- Slimefoot's {4} Saproling -- so BOTH trailing dispatchers stable-
    // move every such sac to the END of the pass. Returns false (and touches nothing) when the list
    // holds none, which is every list unless that lever (or MTG_SAC_FODDER_VALUE_OUTLET) emitted one.
    // ONE definition for the two worlds, like OrderTrailingActivations.
    static bool DeferSameLineSacs(std::vector<Action>& acts);
    static bool HasSameLineTrailingSac(const std::vector<Action>& acts);
    // The ability's KIND for DecisionProvider::ActivationOrderRankFor: 1 = equip / attach (Equip,
    // AttachAllEquipment, AttachAllFreeEquipment), 2 = a counter-spending mode (Umezawa's Jitte's
    // JitteModeAbility, which acts on whatever the equips attached it to), 0 = anything else.
    static int ActivationClass(Action::Kind k)
    {
        if (k == Action::Kind::Equip || k == Action::Kind::AttachAllEquipment
            || k == Action::Kind::AttachAllFreeEquipment) { return 1; }
        if (k == Action::Kind::JitteModeAbility) { return 2; }
        return 0;
    }

    // ORDER THE TRAILING ACTIVATIONS by the provider's declared rank, in place and stably.
    //
    // Board activations have always run "in whatever order the ENUMERATOR emitted them -- which is
    // battlefield-index order, i.e. the order those permanents happened to enter play, a fact about
    // the past with no bearing on the turn" (AIEngine.cpp's note). That is a real ordering hole:
    // on Snow, Scrying Sheets and Frost Augur are two tap-draws whose relative order changes what
    // each one sees on top, and nothing decided it.
    //
    // MUST BE CALLED FROM BOTH TRAILING PASSES -- ApplyPlanDirect's (what the SEARCH scores) and
    // AIEngine's executor twin (what actually gets PLAYED). Ordering one and not the other makes
    // the realised line differ from the scored one, which is the divergence class this file's
    // rollout-vs-executor map exists to prevent.
    //
    // DecisionProvider::ActivationOrderRank returns 0 for every card unless a deck says otherwise,
    // and this returns immediately when every rank is 0 -- so no list is copied, no sort runs, and
    // every deck that declares no order is byte-identical.
    static void OrderTrailingActivations(const GameState& state, std::vector<Action>& acts);
    // ...the SAME order read pairwise, for a rule that must know what has already run when an activation
    // fires without building and sorting the pass: does trailing activation `x`, at position `px` of the
    // plan's action vector, run BEFORE trailing activation `y` at `py`? `bands` = the plan's trailing
    // list holds a count-band activation (TrailingHasCountBands). Exactly the composition both passes
    // apply -- OrderTrailingActivations' stable (band, rank) sort, then DeferSameLineSacs' stable move of
    // a same-line sacrifice to the end -- so the answer is the executed order by construction (the two
    // share TrailingRankOf / TrailingBandOf). Read by SubsetVampOutletInvalid rule 3 (Voldaren Estate's
    // Blood cost).
    static bool TrailingRunsBefore(const GameState& state, const Action& x, std::size_t px,
                                   const Action& y, std::size_t py, bool bands);
    // The Vampires sweep subset rules, exposed for the unit tests (a human-play selection cannot be
    // built there -- HumanPlayActive() is a process static): rule 3 = SubsetVampOutletInvalid's Blood
    // cost-variant books (defect M: the arrivals counted in the executed order), rule 7 =
    // SubsetConvokeBodiesInvalid (the convoke body books, items A / B), rule 8 =
    // SubsetDiscardOutletsUnpayable (every discard outlet can discard in the executed order, items E /
    // J), rule 9 = the post-combat discard-pump fold, rule 10 = SubsetMadnessCoverInvalid (a madness
    // convoke cover the trigger's bodies cannot pay, or that a free arrival dominates -- Stage 6a D1 / D2).
    // True = the selection is rejected.
    static bool VampSweepSubsetRuleRejects(const GameState& state, const std::vector<Action>& cands,
                                           const std::vector<int>& sel, int rule);
    // MTG_VAMP_RULE_PRE test hook: SubsetVampOutletInvalid on `sel` both ways -- `slow` the per-subset
    // rules, `fast` the per-enumeration VampRulePre path (built over `cands` on `state`). Equal by design.
    // The raw candidate list CollectActions emits for `state` (test hook; what both subset walkers index).
    static Action ChandraNestedCastOption(const std::string& option);
    static std::vector<Action> CollectActionsForTest(const GameState& state, bool is_pre_combat);
    // BuildSimKey (d3, 8 turns, no second main) folded to one word -- the state-key sensitivity tests (delve).
    static std::uint64_t SimKeyDigestForTest(const GameState& state);
    // The same raw candidate list, for a provider-side go-off route that drives the engine's own actions link by
    // link (CoinRouteTrial): each link is one of these actions, applied alone with ApplyPlan.
    static std::vector<Action> CollectActionsForRoute(const GameState& state, bool is_pre_combat);
    static std::vector<Action> CollectPrioritySpellActions(const GameState& state);
    static std::pair<std::uint64_t, std::uint64_t> PriorityStateKeyForTest(
        const GameState& state, bool breakpoint);
    // The cast-cap rules (TurnSolver.cpp): does executing `acts` in order cast past the cap; does a subset of
    // `cands` hold more casts than a cap LIVE at `state` leaves.
    static bool OrderBreachesCastCapForTest(const GameState& state, const std::vector<Action>& acts);
    static bool SubsetExceedsLiveCastCapForTest(const GameState& state, const std::vector<Action>& cands,
                                                const std::vector<int>& sel);
    // Blood Sun step 6: the Diabolic Revelation wave phase's instrumentation (revwave, TurnSolver.cpp) -- packages
    // emitted by wave phases, and wave phases the generator-stop ended. Reset zeroes both.
    static long long RevelationWavePackagesForTest();
    static long long RevelationRoundWinStopsForTest();
    static void      ResetRevelationWaveCountersForTest();
    static void FinalizeFoldTagsForTest(const GameState& state, std::vector<Action>& actions);
    // ...inside an open decision ROOT with `budget` (nullptr = unlimited): the budget-staged admissions
    // (the ripple late / deep waves) read the root's budget.
    static std::vector<Action> CollectActionsUnderRootForTest(const GameState& state, bool is_pre_combat,
                                                              SearchBudget* budget);
    static void VampRulePreAgreeForTest(const GameState& state, const std::vector<Action>& cands,
                                        const std::vector<int>& sel, bool fold_from_odometer,
                                        bool& slow, bool& fast);
    // MTG_WALK_DFS test hook: the selections the plain scalar subset walk emits, in order -- `dfs` = the
    // pruned depth-first walk (PlainOdometerDfs), else a reference carry walk (the odometer with the
    // per-position mana test). Equal by design.
    static std::vector<std::vector<int>> PlainWalkSequenceForTest(const std::vector<std::vector<int>>& groups,
                                                                  const std::vector<int>& independent,
                                                                  const std::vector<int>& auto_sel,
                                                                  const std::vector<int>& cand_mv,
                                                                  int mana_bound, bool dfs);
    // VAMPIRES B: does the pass hold a count-READING activation (Captivating Vampire's steal, Bloodline
    // Keeper's transform)? Then OrderTrailingActivations applies the engine's COUNT BANDS (raisers ->
    // the steal -> the transform -> creature sacrifices) ahead of the provider rank, and both trailing
    // passes must call it even when no provider rank is set. False for every other deck's lists.
    static bool TrailingHasCountBands(const std::vector<Action>& acts);

    // COLOUR-CRITICAL reserve (MTG_COLOR_RESERVE, default off). The batch pre-pay solves the turn's
    // mana JOINTLY, but it declines on most interesting turns -- producers, {X} spells, per-target
    // discounts, flood engines -- and every decline routes the turn to a per-cast greedy that can
    // spend a flexible source an ordered-later cast needed, stranding it (the cast is then silently
    // dropped). Measured: hinata declines ~81% of its multi-cast turns.
    //
    // This holds back the sources the plan cannot afford to lose: a source is CRITICAL when removing
    // it makes the plan's combined coloured demand infeasible by the same Hall test the enumeration
    // gate uses. It rides the existing reserve-then-fallback retry, so an early cast pays around a
    // critical source while the cast that genuinely needs it still takes it on the fallback attempt
    // -- slack-only, and it can never make a payable cost unpayable. Empty when the lever is off,
    // when the plan has fewer than two mana casts, or when nothing is critical.
    static std::vector<int> ColorCriticalReserve(const GameState& state,
                                                 const std::vector<Action>& acts);

    // ACTIVATION TAP reserve (MTG_ACT_TAP_RESERVE, default off). The card numbers of every permanent
    // this plan intends to TAP as part of a `{cost}, {T}` activation cost. Such a source is not supply
    // for the plan at all -- it is a resource the plan has already committed -- so letting an earlier
    // cost tap it for mana strands the activation. See the flag's note in EngineFlags.h for the
    // replayed case (two Scrying Sheets, 4 mana available for 4 mana of looks, one look delivered).
    //
    // Empty when the lever is off or the plan taps nothing. Like every reserve it rides the payment
    // path's reserve-then-fallback, so it can only change WHICH source pays.
    static std::vector<int> ActivationTapReserve(const GameState& state,
                                                 const std::vector<Action>& acts);

    // ...UNIONED with whatever reservation is already in scope, which is what the trailing passes
    // install. It must be a union and not a replacement: the trailing dispatcher is also re-entered
    // from INSIDE the cast section (the human-order interleave applies a single activation inline),
    // and there the cast section's own reserve is live -- a plain scope would drop it. Returns empty
    // when this lever adds nothing, and both call sites skip installing a scope at all in that case,
    // so with the lever off `g_plan_reserved_sources` is never even written.
    static std::vector<int> ActivationTapReserveUnion(const GameState& state,
                                                      const std::vector<Action>& acts);

    // MTG_REPEAT_EXTRAS_RESERVE (EngineFlags.h): how many of a K-repeat sink's `want` EXTRA activations the
    // trailing pass may pay without leaving the activations still owed after `a` in `trailing` (the pass's
    // ordered list; `a` must be an element of it) unpayable. Probes the real SpendRepeatActivations on a scratch
    // board, so a grant the extras themselves make (the Owl's ice counter turning a land snow) is seen. Returns
    // `want` when the lever is off, nothing priced is owed, or the owed set is unpayable even with no extras.
    // Shared by the executor and the rollout trailing passes (lockstep).
    static int RepeatExtrasBesideOwed(const GameState& state, int src_id, const Action& a, int want,
                                      const std::vector<Action>& trailing);

    // OWED-AWARE TRAILING PAYMENT (Maze's End F2, sweep 61002 gi1): when paying trailing step `a` (an element
    // of `trailing`) the usual way -- `step` pays and applies it on a board -- leaves the LATER owed activations
    // unpayable, the smallest set of the sources that payment tapped whose HOLD lets the step pay and the owed
    // bill still pay. Empty when the usual payment strands nothing (no hold, byte-identical), when nothing is
    // owed, or when no hold helps. Callers install the result (with g_plan_reserved_sources) as a
    // PlanSourceReserveScope around the step's real payment. Shared by both trailing passes (lockstep).
    static std::vector<int> TrailingStepOwedHold(const GameState& state, const Action& a,
                                                 const std::vector<Action>& trailing,
                                                 const std::function<bool(GameState&)>& step);
    // The Channel-kind trailing step (Talon's hand put / Transmute / Channel), paid by TapForCostDirect and
    // applied; returns whether it was paid. The rollout's step and both worlds' TrailingStepOwedHold probe.
    static bool ApplyChannelStepDirect(GameState& state, const Action& a);
    // g_plan_reserved_sources plus `extra` (outer list first): the hold both the probe and the payment install.
    static std::vector<int> WithPlanReserve(const std::vector<int>& extra);

    // The union both apply paths install (unlock pieces + colour-critical + activation taps). One
    // function so the executor and the rollout cannot drift on which sources are held.
    // `canon` = the list is an UNBRANCHED-CANON continuation (Plan::cont_canon): its board activations are
    // never applied, so they hold no {T} source (LOCKSTEP #19's reserve half; see the definition).
    static std::vector<int> PlanReserveSources(const GameState& state,
                                               const std::vector<Action>& acts, bool canon = false);

    // --- Human-play line reconciliation (tools/play GUI) ------------------------
    // A human assembles a free-form main-phase line by hand (play a land, cast some
    // spells) and commits it at the phase breakpoint. CheckLine reconciles that line
    // against what the model would actually do:
    //   - Accept             : the line matches one of the enumerated plans -> the
    //                          game can proceed with that plan index (recorded for the
    //                          stateless --choices replay).
    //   - LegalNotEnumerated : the line is rules-legal (an affordability simulation
    //                          that DOES model same-turn ramp from a freshly-cast mana
    //                          rock can execute it) but the search never enumerated it
    //                          -- an enumeration gap worth flagging, not a misplay.
    //   - Illegal            : the line cannot be executed (a cast is unaffordable, a
    //                          land can't be played); `failed_action`/`reason` say why.
    //   - Unsupported        : the line uses an action kind this v1 check can't yet
    //                          validate (X spells, tutors, alt-costs); reported, not
    //                          guessed at.
    // The affordability simulation is deliberately INDEPENDENT of the enumerator's
    // mana model: BuildPool (used by enumeration) does not credit mana produced by a
    // rock cast THIS turn toward a later same-turn cast, which is exactly why lines
    // like Mountain -> Sol Ring -> Ornithopter of Paradise are legal-but-not-enumerated.
    struct LineSpec
    {
        bool        pass = false;            // explicit pass / cast nothing, no land
        bool        has_land = false;        // play a land this phase
        std::string land;                    // the land card name (has_land)
        // The land's POSITION (Plan::land_slot): 0 == `land=`, land-first, as always; -1 ==
        // "landafter=<name>" or the "landat=all" modifier, after ALL the line's casts.
        int         land_slot = 0;
        // "landat=<k>" (k >= 1): the land is played right after the line's k-th cast (`casts` order,
        // i.e. the human's click order). CheckLine maps it onto Plan::land_slot (the count of landfall-
        // watcher casts up to and including cast k, which must itself put a watcher). 0 = unset.
        int         land_at_cast = 0;
        // ...the same `landat=<k>` value with 0 KEPT (-1 = no `landat=<number>`): a KAROO's position
        // (Plan::land_slot <= -2) is "before the line's (k+1)-th cast", and k = 0 -- the Karoo played
        // before every cast -- is a real position for it, unlike for a land-first ordinary land.
        int         land_at_raw = -1;
        // "landtop=<name>": the land is the library TOP (Plan::land_from_top, Courser of Kruphix).
        // false == a hand copy, as `land=` / `landafter=` always meant, so saved references replay
        // unchanged.
        bool        land_from_top = false;
    int         land_exile_number = 0; // exact native-exile land; mutually exclusive with top
        std::vector<std::string> casts;      // hand spells to cast, in clicked order
        std::vector<std::string> cast_tops;  // casttop= spells; included in casts order, but exact source matched
        std::vector<std::string> cast_exiles; // native exile casts, exact physical pins in sequence
        // "seq=<step>|...": the "**" whole-sequence pin the commit will use (the viewer's
        // validationLine). Never a matching key; the validation previews the commit in this order.
        std::vector<std::string> sequence;
        int         lands_edge = 0;          // discard this many lands to Land's Edge (0 = none)
        // "delve=<name>:<k>" (or "delve=<name>:max"): the delve count a line's cast of <name> exiles
        // (Action::delve_exile; -1 = max). Unset names match every count (a reference saved before delve
        // existed, or one that does not care, still matches; the viewer's `delve` sub then asks).
        std::vector<std::pair<std::string, int>> delve_counts;
        std::vector<std::string> vial_deploys;  // creatures put onto the battlefield via Aether
                                                // Vial (MV == the Vial's charge counters), free
        std::vector<std::string> retrace_casts; // spells cast from the graveyard via Retrace
                                                // (pay cost + discard a land each)
        // Sac-outlet ACTIVATIONS of a permanent already on the battlefield: one entry per
        // activation, naming the outlet (Skirk Prospector / Siege-Gang Commander / Pashalik Mons).
        // Needed as its own verb because these are neither hand casts nor a pass: Skirk's
        // "Sacrifice a Goblin: Add {R}" was previously only ever an IMPLICIT mana source the
        // enumerator added when a cast needed it (LineCheck's `planSacs`), so a human could not ask
        // for one -- and a line consisting ONLY of sacs read as "cast nothing" at stage 0 (viewer
        // issue #4). WHICH creature dies is not encoded here: it is answered at resolution by the
        // `sacrifice` board-click decision, so the human sees the real board when choosing.
        // EMPTY => legacy matching (SacForMana stays implicit, SacCreatureOutlet stays matched via
        // `cast=<name>`), which is what keeps every saved reference validating unchanged.
        std::vector<std::string> sac_outlets;
        // KittyEquipment battlefield activations (each its own verb so the GUI/line can ask for
        // them explicitly; EMPTY => a plan containing that kind matches by its card name in the
        // ordinary cast multiset, the legacy Equip behaviour):
        std::vector<std::string> attach_all;    // "attachall=<Balan name>": AttachAllEquipment
        std::vector<std::string> sf_puts;       // "sfput=<equipment name>": PutFromHandAbility
        std::vector<int>         jitte_modes;   // "jittemode=<1|2>": JitteModeAbility activations
        struct FigureSpec { int form = 0, source = 0; };
        std::vector<FigureSpec>  figure_modes;  // "figure=<2|4|8>[#source m_number]"
        // "equip=<equipment name>[#<source m_number>][@<host m_number>]": Equip, one entry per
        // activation. Needed as its own verb because an Equipment on the battlefield and a copy of it
        // in hand share a NAME: matched inside the ordinary `cast=` multiset, "equip the Bonesplitter
        // in play" and "cast the Bonesplitter in hand" encode identically, so the viewer could not
        // express the first without maybe getting the second.
        //
        // The HOST rides here too (2026-09-01). It used to be left to the `equip` sub-decision, whose
        // choice string is the host's NAME -- so with two Kor Duelists in play every host variant
        // carried the SAME sub, shared a signature, and CheckLine's dedup silently dropped all but the
        // first: the human could not equip the second Duelist at all (user-reported, KittyEquipment
        // seed 6). The viewer's drag already knows exactly which permanent was dropped on, so it says
        // so; `host` == 0 means "any host" (an unstamped legacy line), which still fans out as the
        // sub-decision. `source` is the same disambiguation for the EQUIPMENT itself -- two
        // Bonesplitters in play are not interchangeable when one is already attached elsewhere,
        // because equipping that one MOVES it. 0 == any.
        struct EquipSpec { std::string name; int source = 0; int host = 0; };
        std::vector<EquipSpec> equips;
        // "act=<source name>": a BOARD activation the viewer queued by clicking a permanent (Frost
        // Augur's look, Krenko's tap, Call of the Wild's reveal...). The name is ALSO pushed into
        // `casts`, so ordering and every multiset rule are untouched; this list adds one constraint:
        // a matched plan must ACTIVATE that many same-named sources (any non-CastFromHand action in
        // the cast multiset), not cast a same-named copy from HAND. Without it, Snow seed 9 T3's
        // "activate the Augur in play" also matched "cast the Augur in hand", and the viewer asked the
        // human to pick between them under a meaningless "Frost Augur X?" (USER 2026-10-06). EMPTY
        // (every line written before the verb) => no constraint, the legacy match.
        std::vector<std::string> board_acts;
        // "equipallfree=<host m_number>": AttachAllFreeEquipment, one entry per activation (in
        // practice at most one -- the variants are one mutual-exclusion family). Matched ALWAYS
        // against its own verb, never folded into the ordinary cast multiset, for exactly the
        // reason `equips` is: the action's card_name is the HOST's name, so a legacy fallback
        // would let `cast=Kor Duelist` match a plan that bundles ten attaches onto a Duelist
        // already in play. An EMPTY list therefore means "this line attaches nothing in bulk".
        // The host is an m_number and not a name because two Kor Duelists are genuinely
        // different hosts (the same lesson EquipSpec::host records).
        std::vector<int>       equip_all_free;
        // "gyexile=<mode>": Deathrite Shaman's graveyard-exile activations, one entry per activation,
        // carrying the MODE (1 = exile an instant/sorcery, each opponent loses 2; 2 = exile a creature,
        // gain 2). Its own verb for the same reason `equip=` has one: the action names the SOURCE
        // permanent, so `cast=Deathrite Shaman` is ambiguous with hard-casting another copy from hand
        // -- and FiveColour runs four. WHICH graveyard card is exiled is fungible (disclosed 6a).
        std::vector<int>         gy_exiles;
        // "gyreturn=<returned card name>": Haven of the Spirit Dragon's "{2}, {T}, Sacrifice: return
        // target Dragon creature card from your graveyard to your hand", one entry per activation.
        // Its own verb for the same reason `equip=` has one -- the action names the LAND, which is
        // never cast -- and it carries the RETURNED CARD rather than the source, because that is the
        // real choice: one Haven with three distinct Dragons in the graveyard offers three plans, and
        // encoding only the source could not tell them apart.
        std::vector<std::string> gy_returns;
        // "gyplay=<played card name>": Kaldring, the Rimestaff's "{T}: play target snow permanent
        // card from your graveyard (enters tapped)", one entry per activation. Same rationale as
        // gyreturn: the action names the SOURCE (Kaldring, never cast this way) and the real
        // choice is the PLAYED card -- one Kaldring with three distinct snow cards in the yard is
        // three distinguishable lines only through this token.
        std::vector<std::string> gy_plays;
        std::vector<std::string> companion_hands;
        std::vector<std::string> companion_casts;
        // "channel=<card name>": Twinshot Sniper's from-HAND channel ability. Not a board activation
        // (its source is a card in hand) and not a cast either -- "{1}{R}, Discard this card" plays the
        // same card a different way, so `cast=<name>` cannot distinguish the two. EMPTY => legacy
        // matching (a Channel action matches by card name inside the ordinary cast multiset).
        std::vector<std::string> channels;
        // "cycle=<card name>": cycle a card from hand (a DigDraw action, dig_sacrifice false) and
        // "sacdraw=<land name>": sacrifice a land in play to draw (dig_sacrifice true). A DigDraw is
        // ALWAYS matched against these (never by name inside the cast multiset): `cast=Curator of
        // Mysteries` and "cycle Curator of Mysteries" play the same card two different ways, and a plan
        // that cycles (a cycle seed, USER 2026-10-28: "Cycling should be a plan item like any other") must
        // never match a line that does not.
        std::vector<std::string> cycles;
        std::vector<std::string> sac_draws;
        // "suspend=<card name>": Lotus Bloom's own Suspend (CR 702.61) -- exile it from hand with
        // time counters instead of casting it. Its own verb for the SAME reason `channel=` has one:
        // suspend is a from-hand ALTERNATIVE to casting the same card, so `cast=<name>` cannot say
        // which of the two the human meant. Today that is unambiguous only by accident -- Lotus
        // Bloom has no mana cost and can never be hard-cast -- and the ambiguity becomes real the
        // moment a suspend card with a payable cost is added. EMPTY => legacy matching (a Suspend
        // action matches by card name inside the ordinary cast multiset), so no saved reference moves.
        std::vector<std::string> suspends;
        // "adventure=<card name>": cast the ADVENTURE half instead of the creature (CR 715 --
        // Brightcap Badger // Fungus Frolic). USER-REPORTED 2026-09-25: "The viewer seems to have no
        // way to cast the adventure Fungus Frolic."
        //
        // UNLIKE channel= and suspend= THIS IS NOT A DECLARED-VS-LEGACY SPLIT, and the difference is
        // the whole reason those two could not just be copied. A Channel or a Suspend is its own
        // Action::Kind, so an undeclared line matching by card name still names an unambiguous
        // action. The adventure half is a CastFromHand of the SAME card with a different cost and
        // different text -- the two modes are indistinguishable in the cast multiset -- so the
        // adventure set is compared ALWAYS, not only when non-empty: declaring nothing means "cast
        // the creature", which is the only reading under which a line says what the human meant.
        //
        // That is safe to make unconditional because Brightcap Badger is the engine's FIRST and
        // ONLY adventure card (verified: it is the sole card in cards.json carrying
        // adventure_face_name) and NO saved reference plays it, so there is no line in the repo
        // whose meaning this can move.
        std::vector<std::string> adventures;
        // "kicked=<card name>": PAY THE KICKER on this cast (CR 702.33 -- Saproling Migration).
        //
        // SAME SHAPE AS adventure= ABOVE, FOR THE SAME REASON, so read that note first: kicked and
        // unkicked are two CastFromHand actions of the SAME card differing only in cost and in how
        // many tokens resolve, so they are indistinguishable inside the cast multiset and a declared
        // set is the only way a line can say which the human meant. Hence this set is compared
        // ALWAYS, not only when non-empty -- declaring nothing means "do not kick", which is the
        // cheap mode and therefore the reading a silent line most plausibly intended.
        //
        // Unconditional is safe here on the same evidence as adventure=: Saproling Migration is the
        // engine's first and only kicker card (verified -- it is the sole cards.json entry carrying
        // kicker_cost), and NO saved reference plays it (verified by grep over references/), so
        // there is no recorded line in the repo whose meaning this can move.
        std::vector<std::string> kickeds;
        // "buyback=<card name>": PAY THE BUYBACK on this cast (CR 702.27 -- Sprout Swarm, Capsize, Whispers of
        // the Muse; Spell Burst's buyback when it rides a cast as the counter rider). The kicked= shape for the
        // kicked= reason: the bought-back and plain casts are the same hand card under one name, so the set is
        // compared ALWAYS -- declaring nothing means "do not pay buyback". (USER 2026-12-15: "We should have
        // the buyback option on the card like for kicker and such": the viewer's badge writes the token, so
        // no "pay buyback?" dialog follows a line that already said.) Mana buyback only (Action::tutor_target
        // "buyback:mana" / "buyback:counter"); Walk the Aeons' sacrifice-three-Islands buyback keeps its own
        // sub-decision. Human-line matching only -- no search or AI path reads a LineSpec, and no saved
        // reference plays a mana-buyback card (verified 2026-12-15: none under references/).
        std::vector<std::string> buybacks;
        // "animate=<land name>" / "taptoken=<land name>": the two greedy mana sinks, now real
        // human-play activations (Mutavault's "{1}: becomes a 2/2", Sliver Hive's "{5},{T}: create a
        // Sliver"). One entry per activation; EMPTY keeps the legacy card-name-in-casts matching, so
        // a line that does not mention them is unchanged.
        std::vector<std::string> animates;
        std::vector<std::string> tap_tokens;
        // "taplife=<source name>": Wellwisher's "{T}: You gain 1 life for each Elf on the
        // battlefield", one entry per activation.
        //
        // Its own verb because `cast=Wellwisher` is genuinely AMBIGUOUS -- the Deathrite Shaman
        // `gyexile=` case verbatim. The action names the SOURCE, and the deck runs TWO copies, so
        // with one in hand and one on the battlefield the plain cast multiset cannot distinguish
        // "hard-cast the second copy" from "tap the one already out": both plans produce
        // orderNames == {"Wellwisher"} and CheckLine matches whichever sorts first. (The board_acts
        // affordability probe does not disambiguate them either -- it only picks up activations
        // whose cost has a positive mana value, and this one's cost is {T} alone.)
        //
        // EMPTY keeps the legacy card-name-in-casts matching, so no saved reference moves.
        std::vector<std::string> tap_lifes;
        // "landsearch=<source name>": an ACTIVATED land search (PermAbilityMode::SacLandSearch /
        // QuestSacLandSearch -- Evolving Wilds, Terramorphic Expanse, Myriad Landscape, Khalni Heart
        // Expedition; core/LandSearch.h), naming the SOURCE. Its own verb for the taplife reason: a
        // land is never cast, so `cast=Evolving Wilds` reads as nonsense, and Khalni Heart Expedition
        // may have a second copy in HAND, so `cast=Khalni Heart Expedition` cannot say whether the
        // human meant the crack or a hard cast. WHICH lands it finds is asked at resolution (the
        // `tutor_etb` prompts), never on the line. EMPTY keeps the legacy name-in-casts matching.
        std::vector<std::string> land_searches;
        // "steal=<source name>" / "transform=<source name>" (Vampires B): Captivating Vampire's "Tap five
        // untapped Vampires you control: Gain control of target creature" (PermAbilityMode::
        // TapSubtypeSteal) and Bloodline Keeper's "{B}: Transform this creature" (TransformSelf), naming
        // the SOURCE. Their own verbs for the taplife reason: the list runs two copies of each card, so
        // `cast=Captivating Vampire` cannot say whether the human meant the board activation or a hard
        // cast of the copy in hand. The steal's target and its five bodies are asked at resolution
        // (board-click `target`), never on the line. EMPTY keeps the legacy name-in-casts matching.
        std::vector<std::string> steals;
        std::vector<std::string> transforms;
        // "tapgain=<source name>" (Clerics C): Ancestor's Prophet's "Tap five untapped Clerics you control:
        // You gain 10 life" (PermAbilityMode::TapSubtypeLifegain), naming the SOURCE -- the steal= reason (no
        // mana cost, and a copy may sit in hand). The five bodies are asked at resolution (board-click
        // `target`), never on the line. EMPTY keeps the legacy name-in-casts matching.
        std::vector<std::string> tap_gains;
        // "faceup=<real name>" (also `face_up=`, the plan verb the viewer writes; Morph INT-2b): a main-phase
        // turn-face-up of a face-down permanent (PermAbilityMode::TurnFaceUp / TurnFaceUpLate), naming the REAL
        // card. Its own verb because the action's card is the face ("X (Face-down)") and a copy of X in hand is a
        // different play. EMPTY keeps the legacy name-in-casts matching.
        std::vector<std::string> face_ups;
        // "facedown=<card name>" / "facedownup=<card name>" (morph / megamorph, CR 702.37a): this cast of the
        // card is the FACE-DOWN cast ({3}, a nameless 2/2 -- Action::face_down 1), or the face-down cast turned
        // face up at once (face_down 2: {3} plus the morph cost). Rides ALONGSIDE the card's own `cast=`, the
        // kicked= shape: all three are a CastFromHand of the same hand card under one name, so the cast multiset
        // cannot tell them apart and a declared set is the only way a line can say which the human meant.
        // Hence BOTH sets are compared ALWAYS, exactly like kicked= -- declaring nothing means the HARD cast.
        //
        // Unconditional is inert outside morph: Action::face_down is set ONLY by the morph / megamorph cast
        // emitter (TurnSolver.cpp, the "(Face-down)" variant), so for every card without morph_cost /
        // megamorph_cost both sides are empty and the comparison is identically true. The three morph cards
        // (Blistering Firecat, Den Protector, Hystrodon) are in decks/Morph only, and no saved reference plays
        // that deck (verified 2026-11-13: references/ holds no Morph directory). Human-line matching only --
        // no search or AI path reads a LineSpec.
        std::vector<std::string> face_downs;
        std::vector<std::string> face_down_ups;
        // "sacnamed=<Demon name | (no fetch)>" (Shadowborn INT-2): Shadowborn Apostle's "{B}, Sacrifice six
        // creatures named ~: put a Demon onto the battlefield" (PermAbilityMode::SacNamedTutorPut), naming
        // the FETCH (the pod= / ooze= reason: the source is any copy, the Demon is the choice; and
        // `cast=Shadowborn Apostle` is a hand cast). The six bodies are asked at resolution (`sacrifice`).
        // EMPTY keeps the legacy name-in-casts matching.
        std::vector<std::string> sac_nameds;
        // "auraswap=<Aura brought in>": Arcanum Wings' main-phase Aura swap (Action::Kind::AuraSwap),
        // naming the hand Aura it puts onto the Wings' host. ALWAYS its own verb (no legacy split --
        // the kind is new): `cast=Colossification` and swapping Colossification in are different
        // plays, so a plan that swaps never matches a line that does not say so.
        std::vector<std::string> aura_swaps;
        // "pod=<fetch name>[#<victim m_number>]": a Birthing Pod activation, one entry per
        // activation. Its own verb for the same reason `equip=` has one -- the action names the
        // SOURCE artifact, so `cast=Birthing Pod` is ambiguous with hard-casting a copy from
        // hand. Carries the FETCH (the real choice; "(no fetch)" = sac only) plus optionally the
        // victim's m_number (0 = any victim -- an unstamped legacy line fans out as the existing
        // sub-decision variants). EMPTY => legacy matching (the action's card name in the
        // ordinary cast multiset), so no saved reference moves.
        struct PodSpec { std::string fetch; int victim = 0; };
        std::vector<PodSpec> pods;
        // "ooze=<exiled card name>": a Scavenging Ooze activation, one entry per activation
        // (repeatable -- no {T}). Names the EXILED graveyard card, the real choice (exiling own
        // creatures strips Reveillark targets). EMPTY => legacy matching by source card name.
        std::vector<std::string> ooze_exiles;
        // "eternalize=<graveyard card name>": Timeless Witness's Eternalize, activated from the
        // GRAVEYARD (no battlefield source, not a cast) -- its own verb, the GUI's graveyard click.
        std::vector<std::string> eternalizes;
        // "unearth=<graveyard card name>": an Unearth activation (Hellspark Elemental), one entry per
        // activation -- from the GRAVEYARD, not a cast; its own verb, the GUI's graveyard click.
        std::vector<std::string> unearths;
        // "blink=<outlet name>[@<target m_number>]": Emiel the Blessed's "{3}:" / Eldrazi
        // Displacer's "{2}{C}:" exile-and-return, one entry per activation.
        //
        // Its own verb because the TARGET is the whole decision and `cast=<outlet>` cannot carry it.
        // The blink action already fans out one plan variant per legal target, but every one of them
        // reduces to the same `cast=Emiel the Blessed` token -- so the viewer's option list collapsed
        // them to a single unlabelled entry, and CheckLine then matched whichever variant happened to
        // sort first. USER-REPORTED 2026-09-04: "I should be able to choose just to pay 3 with it and
        // what to target, but no options are given."
        //
        // `target` == 0 means "any target", which is what a legacy line (or one written before this
        // verb existed) degenerates to -- so EMPTY `blinks` keeps the old cast-multiset matching and
        // no saved reference moves.
        // `count` is the ACTIVATION count (Action::chosen_x): 1 for an ordinary blink, N for the
        // human-play FINISH plan that runs the loop N times and cashes the sinks. 0 = wildcard, and
        // it must stay the default -- every saved reference predates the field and declares
        // `blink=<outlet>@<target>` with no count, which has to keep matching whatever it matched
        // before. Without this field the two plans are indistinguishable to CheckLine and it would
        // hand back the index of whichever came first, which is the exact bug class d1698c5d fixed.
        struct BlinkSpec { std::string name; int target = 0; int count = 0; };
        std::vector<BlinkSpec> blinks;
        // "untapact=<source name>[#<source m_number>][@<target m_number>]": an activated untapper
        // (Action::Kind::ActivateUntap -- Crab Umbra, Galvanic Alchemist's soulbond grant, Staff of
        // Domination, Seedcradle Witch), one entry per activation. The blink shape: the TARGET is the
        // decision and `cast=<source>` cannot carry it (and `cast=Staff of Domination` collides with
        // a hand copy). `source` pins WHICH same-named source (two Staffs / two Umbras); 0 = any, as
        // is `target` 0. ALWAYS its own verb (the kind is new, like auraswap=): a plan with an
        // untapper activation never matches a line that does not declare it. No count: human play
        // folds the activation count to 1 and re-prompts after each segment.
        // `loop` (chunk C2b): "untaploop=<source>[#n][@target]" -- the closed-form untap loop
        // (ActivateUntap, chosen_x = kUntapLoopToNeed): activate until the float funds the kill.
        // A single activation and the loop never match each other.
        struct UntapActSpec { std::string name; int source = 0; int target = 0; bool loop = false; };
        std::vector<UntapActSpec> untap_acts;
        // "tapdraw=<source name>": PermAbilityMode::TapDraw on a source that ALSO carries another
        // {T} ability family (Staff of Domination: self_untap_cost / tap_lifegain_cost). The taplife=
        // reason -- verbless, `act=Staff of Domination` matches its TapDraw and its (undeclared)
        // TapLifegain plan alike. EMPTY keeps the legacy name-in-casts matching, so every other
        // TapDraw source (Scrying Sheets, Frost Augur, ...) and every saved line is unchanged.
        std::vector<std::string> tap_draws;
        // "selfping=<source name>": Stuffy Doll's "{T}: This creature deals 1 damage to itself"
        // (PermAbilityMode::SelfPing). The taplife= reason: the list runs two Dolls, so `cast=Stuffy Doll`
        // cannot say whether the human meant the board activation or a hard cast of the copy in hand.
        // EMPTY keeps the legacy name-in-casts matching.
        std::vector<std::string> self_pings;
        // "tapping=<source name>": a tap pinger's MANUAL {T} ping (PermAbilityMode::TapPing; Goblin
        // Fireslinger / Cinder Pyromancer / Vulshok Sorcerer, human play only). ALWAYS its own verb -- the
        // mode is new, so there is no legacy cast= matching: a plan holding a TapPing action matches only a
        // line that declares exactly its tapping= names, and `cast=Cinder Pyromancer` stays the hand cast.
        std::vector<std::string> tap_pings;
        // "teampump=<source name>": the HUMAN-PLAY main-phase team pump (ActivatePump mode 9,
        // kHumanTeamPumpMode; Assault Formation's "{2}{G}: Creatures you control get +0/+1"), one entry per
        // activation. ALWAYS its own verb, the tapping= shape: the mode is new and human-only, so a plan
        // holding a mode-9 pump matches only a line that declares exactly its teampump= names, and
        // `act=Assault Formation` stays the {G} defender grant.
        std::vector<std::string> team_pumps;
        // "tap=<card name>#<m_number>:<W|U|B|R|G|C>": the MANUAL TAP/PAY fallback -- tap this
        // source for this face into the float before the line's payments run (see
        // TurnSolver::PreTap). NOT part of the plan multiset: a pre-tap changes how the line is
        // PAID, never which line it is, so it is deliberately excluded from every match test
        // below. What it does change is AFFORDABILITY, so CheckLine performs the taps for real on
        // its state copy before the walk (see the pre-tap block at the top of CheckLine) --
        // monotone-accepting doctrine: a line with explicit taps is graded on the board those taps
        // actually produce, never on an optimistic model of it. EMPTY => byte-identical.
        std::vector<PreTap> pre_taps;
        // Per pre_taps entry: how many `act=` tokens (board_acts) the line queued BEFORE that tap -- its
        // position relative to the board activations, for CheckPreTapsPositional. Empty = all 0 (every
        // LineSpec built in code, every line written before 2026-11-13) -> the up-front grading only.
        std::vector<int> pre_tap_acts_before;
    };
    // One concrete plan variant the human's line matched -- when several enumerated plans
    // share the same land + cast names but differ in a per-spell sub-decision (tutor target,
    // X value, Ponder keep/shuffle, Soulfire own-target count), each distinct combination is a
    // variant the human picks among (Verdict::Choose). `label` describes what's distinct.
    // One sub-decision dimension within a variant (the fetch target, a tutor target, an X value,
    // a Soulfire own-target count). `key` is the dimension the GUI groups by (e.g. "Marsh Flats
    // fetches"); `choice` is this variant's value in that dimension (e.g. "Godless Shrine"); `card`
    // is the art to show. Structured so the GUI can ask one dimension at a time and FILTER the
    // remaining variants after each pick -- this respects couplings (a fetch target gates which
    // tutor targets are affordable this turn), so no illegal combination is ever offered.
    // `num` is the m_number of the permanent/card the choice NAMES, when it names one (an enchant or
    // equip host, a sacrifice victim). 0 = the choice is not a board object (an X value, a mode, a
    // count) . It exists because `choice` is a display string: with two Kor Duelists in play the two
    // hosts read alike, so the GUI could not tell "the creature the human dragged onto" from "the
    // other one with the same name" and auto-resolved the drag to whichever came first.
    // `suggested` (enchant subs only): this host is the one the AURA HOST RANKING (AuraPlanHostKey) would
    // pick for this variant's plan class -- the viewer MARKS it, never reorders (USER 2026-10-06).
    struct SubChoice { std::string key, choice, card, kind; int num = 0; bool suggested = false; };
    struct LineVariant { int plan_index = -1; std::string label;
                         std::vector<std::string> cards;      // card names to show as art
                         std::vector<SubChoice> subs; };      // structured sub-decision dimensions
    struct LineCheck
    {
        enum class Verdict { Accept, Choose, LegalNotEnumerated, Illegal, Unsupported };
        Verdict     verdict       = Verdict::Illegal;
        int         plan_index    = -1;      // Accept: matched enumerated plan (-1 == pass)
        std::string matched_summary;         // Accept: the matched plan's summary
        std::string reason;                  // Illegal/Unsupported: human-readable detail
        std::string failed_action;           // Illegal: the action that could not be made
        std::vector<LineVariant> variants;   // Choose: the distinct sub-decision variants
    };
    // `menu` = the plan list the CALLER already enumerated and will COMMIT against, or nullptr to
    // enumerate one internally.
    //
    // Passing it is not an optimisation, it is a correctness requirement for the play viewer, and
    // the bug it fixes was reported as "it put the Trace of Abundance on the Conservatory when I
    // specifically put it on the Aether Hub". The viewer picks a variant by `plan_index` in one
    // process and commits that integer with --choices in ANOTHER, so the index has to mean the same
    // thing in both. It did not: EnumerateMainPlans called a SECOND time on the SAME state returns a
    // DIFFERENT list (measured on EldraziDisplacerFlicker seed 1 turn 3 -- the engine's own menu
    // holds 203 plans, CheckLine's re-enumeration 201, missing a cast-ORDER variant at index 50), so
    // every variant from that point on named a plan one place to its left. The human picked
    // "Trace -> Aether Hub" at index 56 and the engine applied index 56 of its own list, which is
    // "Trace -> Conservatory". The mana went with it, which is the same report's other half ("the
    // mana was used incorrectly ... I should still have some floating and I don't").
    //
    // So the caller's list is the authority whenever there is one. nullptr keeps the old behaviour
    // for callers with no menu to be consistent with (the --scenario harness), which never commit
    // by index.
    static LineCheck CheckLine(const GameState& state, bool is_pre_combat,
                               const LineSpec& spec,
                               const std::vector<Plan>* menu = nullptr);
    // CheckLine's matcher, with the land position read EXACTLY (Plan::land_slot): what CheckLine was
    // before the human's land position became a queue position. CheckLine calls it, and in human play
    // retries a positioned land the menu has no plan for against the land-first plan (see CheckLine).
    static LineCheck CheckLineExact(const GameState& state, bool is_pre_combat,
                                    const LineSpec& spec,
                                    const std::vector<Plan>* menu);
    // POSITIONAL PRE-TAP LEGALITY (mana-clean item B (c)). CheckLineExact performs every `tap=` up front, which
    // grades a tap the human placed AFTER an `act=Saproling Burst` that kills the tapped token on a body that is
    // no longer there. This replays the line's taps in order on a copy, applying before each tap the board
    // activations the line queued ahead of it that can remove a tap source (a Saproling Burst fade activation:
    // its counter removal shrinks/kills this Burst's tokens), and returns the first tap that fails there as
    // "tap=<name>: <reason>" -- empty when every tap is legal where it stands. Taps with no act ahead of them,
    // and lines without such acts, are not replayed (the up-front pass already graded them).
    static std::string CheckPreTapsPositional(const GameState& state, const LineSpec& spec);

    // Returns the plan that leads to the earliest win, evaluated by simulating
    // the rest of the game for each candidate play at this turn.
    // depth=0 falls back to Solve.  depth=1 simulates one turn ahead using Solve
    // for all subsequent decisions; depth=2 uses depth=1 for subsequent decisions;
    // and so on.
    //
    // budget: deterministic work budget (see SearchBudget). All rollout work is
    // counted against it; nullptr means unlimited. enforce_budget governs whether
    // THIS invocation may stop iterative deepening when the budget runs out:
    //   - true  (top-level decision): applies the start-gate / overrun-guard and
    //            commits the deepest fully-completed pass.
    //   - false (rollout sub-search):  runs every pass to completion regardless,
    //            only consuming from the shared budget (preserves rollout
    //            fidelity, mirroring the old time_point::max() deadline).
    //
    // second_main: when true, the simulation plays a post-combat (second) main
    // phase each turn (greedy in the rollout), and a top-level is_pre_combat=false
    // call is treated as a real second-main decision (no combat is re-simulated).
    // Off for most decks; on only for ones whose combat enables second-main plays
    // (spectacle unlocked by combat damage, lands untapped in combat). See
    // AIEngine::SetSearchPostCombat.
    //
    // tt: per-decision transposition table memoizing SimulateToEnd. The enforcing
    // top-level call creates one when none is supplied and threads it through the
    // whole recursion; rollout sub-searches forward the table they were given.
    //
    // When is_pre_combat is true and the active player still has a land drop, the
    // land choice is folded into the candidate enumeration (each candidate carries
    // its land_to_play) and searched alongside the spells. The same fold runs in
    // the rollout, so the land decision is consistent between real game and rollout.
    // out_committed_win / out_committed_sub_depth (optional): report the committed
    // pass's exact win turn and the rollout sub_depth that proved it, so the caller
    // can detect non-convergence (a later turn's verified win exceeding an earlier
    // one). A win-this-turn reports (turn, depth-1); an empty / depth<=0 decision
    // reports (max_turns+1, 0) i.e. "no verified win".
    // The graded no-win leaf quantity of the line the last enforcing SolveWithLookahead on this thread committed
    // (LOWER = better; LLONG_MAX = none). Read by the blind resolution chooser only.
    static long long LastCommittedTieBreak();
    // Root state of the current outer lookahead decision, retained across its
    // recursive future turns. Null outside a lookahead solve.
    static const GameState* CurrentSearchRootState();
    static const GameState* CurrentFullSearchRootState();
    struct ObservedContinuation;
    // An internal same-main priority continuation inherits the caller's actual
    // horizon and table; it never invents a new turn limit or decision budget.
    // The mana oracle's applies (ManaOracle.cpp) run a plan outside any search: a native priority window mid-plan is a
    // new decision there, so the apply ends at it instead of searching its continuation. Diagnostic only.
    struct AuditApplyScope { bool saved; AuditApplyScope(); ~AuditApplyScope(); };
    class MainContinuationScope
    {
        bool saved_live;
        int saved_max_turns;
        bool saved_second_main;
        TranspositionTable* saved_tt;
    public:
        MainContinuationScope(int max_turns, bool second_main, TranspositionTable* tt);
        ~MainContinuationScope();
        MainContinuationScope(const MainContinuationScope&) = delete;
        MainContinuationScope& operator=(const MainContinuationScope&) = delete;
    };
    static Plan SolveWithLookahead(const GameState& state, bool is_pre_combat,
                                   int depth, int max_turns = 20,
                                   SearchBudget* budget = nullptr,
                                   bool enforce_budget = true,
                                   bool second_main = false,
                                   TranspositionTable* tt = nullptr,
                                   int* out_committed_win = nullptr,
                                   int* out_committed_sub_depth = nullptr,
                                   ObservedContinuation* out_observed = nullptr);

    // One committed phase of a full-depth line: the plan to execute and whether it
    // is the pre-combat (true) or post-combat second main (false) of its turn.
    struct PhasePlan
    {
        bool is_pre_combat = true;
        Plan plan;
        // Set by AIEngine when it commits the phase: true only when the WHOLE line reaches a win
        // verified inside the searched horizon (the search FINISHED). A one-turn ESTIMATE commit
        // leaves it false. The executor's committed-line mirrors key on it.
        bool verified = false;
        bool operator==(const PhasePlan&) const = default;
    };

    // A conditional suffix observed during ACTUAL simulation, never a scalar leaf
    // estimate or a searched-horizon certificate. Entry includes raw TurnSeq and
    // ordered physical zones through complete GameState equality. No verified bit is set.
    struct ObservedPhase
    {
        PhasePlan phase;
        std::shared_ptr<const GameState> entry;
        std::vector<std::int64_t> resolution_context;
        const DecisionProvider* provider = nullptr;   // program-lifetime provider, never a search-root pointer
        std::size_t index = 0;   // order WITHIN this conditional suffix, including repeated same-round mains
        std::vector<PassiveBreakpointEvent> breakpoint_events;
        bool all_bp_events_closed = false;   // never inferred from PhasePlan::verified or action counts
        unsigned breakpoint_closure_limits = PassiveBreakpointRecords::ExecutorTimingNotVerified;
        std::shared_ptr<const Plan> original_plan;   // root context before legacy BP actions were attached
        std::shared_ptr<const GameState> exit;   // actual ApplyPlanDirect completion, after its scope drains
        std::vector<std::int64_t> exit_resolution_context;
        bool operator==(const ObservedPhase&) const = default;
    };
    struct ObservedContinuation
    {
        enum class Provenance { None, SimulatedSuffix };
        Provenance provenance = Provenance::None;
        int win_turn = 0;
        std::vector<ObservedPhase> phases;
        std::shared_ptr<const GameState> terminal;
        bool Complete() const
        { return provenance == Provenance::SimulatedSuffix && terminal && !phases.empty(); }
        bool operator==(const ObservedContinuation&) const = default;
    };
    // The future replay owner must pass its NEXT saved-phase cursor. This guards
    // trail order, not executor checkpoint/reentry parity (not wired in this slice).
    // Semantic context at an ordinary DEFERRED native node. Local apply depth is
    // structural; payer frames are owned/rebound separately. All external choices
    // and arming watermarks retain exact values; unsupported effect frames reject.
    static std::optional<std::vector<std::int64_t>> ObservedNativeBreakpointContext(const GameState& state);
    static bool ObservedCoinNativePhaseSupported(const ObservedPhase& phase);
    static bool PlainCantripBreakpointClassOn();
    static bool ObservedPhaseMatches(const ObservedPhase& phase, const GameState& state, bool pre,
                                     std::size_t next_phase_index);
    // Read-only diagnostics; no plan derivation, state normalization or replay authority.
    static std::string DescribeObservedPhaseMismatch(const ObservedPhase& phase, const GameState& state);
    static std::optional<ObservedPhase> ObserveNativePhaseForTest(GameState& state, const Plan& plan, bool pre);
    static void ObserveAppliedPlanForTest(GameState& state, const Plan& plan, bool pre,
                                         ObservedContinuation* out);
    static void ObserveAppliedPhasesForTest(GameState& state, const std::vector<PhasePlan>& phases,
                                           ObservedContinuation* out);
    // Test hook: the real memoizing rollout wrapper. A scalar cache hit returns no payload.
    static int SimulateObservedForTest(const GameState& state, int depth, int max_turns,
                                      bool second_main, TranspositionTable* tt,
                                      ObservedContinuation* out);

    // The optimal line found by a full-depth search: the win turn it achieves and
    // the exact sequence of per-turn phase plans (pre-combat, then second main when
    // the deck uses one) over the fully-searched turns. Empty `phases` means no
    // play was searched (depth 0 or no candidates).
    struct SearchLine
    {
        int win_turn = 0;
        std::vector<PhasePlan> phases;
        // The line ENDS at an order-free memo reuse (win turn taken from a permuted state's entry, no
        // replayable continuation). Propagated up through every adoption; a committed line carrying it
        // is re-searched with the shortcut off so play always replays a complete line.
        bool truncated = false;
        // THE GRADED NO-WIN (MTG_NOWIN_LINE, Grozoth G13): for a line that wins nowhere in the window (win_turn >
        // max_turns), the best graded horizon leaf of the subtree it heads -- leafeval::t_tb, LOWER = better; the
        // maximum (leafeval::kInvalid) = ungraded. Set only from leaves rolled out under the FULL cutoff (a leaf under a
        // smaller cutoff publishes nothing), so a no-win line is ranked by its own subtree, and the full-line search
        // returns its best no-win line instead of an empty one (the executor then needs no fallback re-search). Memo
        // entries carry it only where the hit is the identical computation (FSLineWin, "graded memo hits").
        long long nowin_tb = (std::numeric_limits<long long>::max)();
        // THE BOUNDARY FAN's answer at a SINGLE-MAIN boundary (searched Defense of the Heart, MTG_DOTH_AXIS): the
        // put-list pin FSLineTail's single-main tail chose where it crossed into the next turn, which belongs on
        // the plan of the turn that crossed -- the CALLER's main-1 plan, which this line does not contain. The
        // caller stamps it there (StampBoundaryPins); -2 = nothing chosen. Never set by FSLineWin itself.
        int boundary_doth = -2;
        int boundary_tutor = -2;
        UpkeepResponseScriptRef boundary_upkeep_responses;
        std::int64_t boundary_horn = -2;    // upkeep reveal pin (Horn and kinship)
        int boundary_ulk = -2;     // ...and the next upkeep's legend keep (Plan::upkeep_legend_keep_choice, LK3)
        int boundary_miracle = -2;
        int boundary_stut = -2;   // ...and Profane Tutor's off-suspend fetch (Plan::suspend_tutor_choice)
        int boundary_grace = -2;
        int boundary_emeria = -2;
        int boundary_land = -2;
        int boundary_klothys = -2;
        int boundary_keranos = -2;
        int boundary_face_up = -2;   // morph's opponent-end-step flip (Plan::eot_face_up_choice)
        std::int64_t boundary_endstep_blink = -2;     // the end-step blinkers (Plan::endstep_blink_choice)
        std::int64_t boundary_shrines = -2;          // the Shrine crossing pin (Plan::shrine_crossing_choice)
        std::int64_t boundary_crossing_lands = -2;   // Manabond / Burgeoning (Plan::crossing_land_choice, I3)
        int boundary_dredge = -2; // next draw step's physical dredger, 0 = normal draw
        std::vector<int> boundary_dredge_pins;
    };

    // fd-oracle diagnostic (MTG_FD_ORACLE only, inert otherwise): the smallest WIN-CLAIMING estimate
    // the VALUE leaf returned since the last ResetLeafEstimate(). Lets the oracle distinguish a win
    // the search SIMULATED from one the learned leaf merely PREDICTED -- indistinguishable in
    // SearchLine, which carries only a win_turn. LLONG_MAX => the leaf claimed no win this decision.
    static void      ResetLeafEstimate();
    static long long MinLeafEstimate();

    // Running count of search-truncation events on this thread (g_fs_trunc_events). A decision
    // whose before/after delta is ZERO ran to completion with nothing truncated anywhere beneath
    // it -- the precondition for treating its no-win as a full-coverage REFUTATION rather than
    // "I ran out" (see MTG_REFUTED_FOLLOW in AIEngine).
    static unsigned long long TruncEvents();
    // P18i _pllr (screen only): the last top-level search committed a leafless-lookahead in-window win that must not be
    // replayed past the current turn (the next turn re-searches, as the heuristic ladder does for a depth it would not
    // have reached). Cleared by the read.
    static bool TakeNoReplay();

    // Per-deck SEARCH-LEAF fidelity for the commit-the-line search's horizon rollout (see
    // MulliganProfile::search_leaf_depth). The engine opens one of these around each decision
    // with the deck's value; -1 = leave the default (1-ply) in place. An explicitly-set
    // MTG_FD_LEAF_DEPTH env always wins (A/B hatch). Thread-local, RAII-restored.
    // `first_turn_depth` (MulliganProfile::search_leaf_first_turn_depth): the outermost horizon
    // rollout's FIRST simulated turn plays at this depth, the rest at `depth`; -1 = none.
    class SearchLeafDepthScope
    {
    public:
        explicit SearchLeafDepthScope(int depth, int first_turn_depth = -1);
        ~SearchLeafDepthScope();
        SearchLeafDepthScope(const SearchLeafDepthScope&) = delete;
        SearchLeafDepthScope& operator=(const SearchLeafDepthScope&) = delete;
    private:
        int m_saved;
        int m_saved_first;
    };

    // FULL-DEPTH search (experimental, env-gated via MTG_FULL_DEPTH). Unlike
    // SolveWithLookahead — which iterative-deepens the PRE-COMBAT decision and
    // approximates every future turn with a reduced-depth rollout plus a GREEDY
    // second main — this fully searches `depth` COMPLETE turns: at every turn it
    // branches over both the pre-combat plans (EnumeratePlansWithLand) and, when
    // second_main is set, the post-combat plans (EnumeratePlans), advancing the
    // turn and recursing. Beyond `depth` turns a greedy rollout (SimulateToEnd at
    // depth 0) estimates the tail. The objective is the EARLIEST win turn, with
    // branch-and-bound pruning: a plan that wins the current turn is the hard
    // floor, and any branch that cannot beat the best win found so far is abandoned.
    // Deterministic (no RNG), so thread-invariant.
    //
    // Returns the WHOLE optimal line (commit-the-line), not just the next plan, so
    // the caller can REPLAY the exact searched sequence instead of re-deciding each
    // turn. Re-deciding makes the realised win drift below the searched win (the
    // search idles on an optimistic continuation its turn-by-turn policy never
    // reproduces); replaying the committed line makes realised == searched within
    // the horizon. `state` must be positioned at the start of a pre-combat main.
    //
    // `tt` memoizes the greedy tail rollouts (leaf SimulateToEnd) across the whole
    // branch-and-bound tree, exactly as SolveWithLookahead does — the deep search
    // revisits the same leaf states many times. When null, a per-call local table
    // is created; the result is byte-identical either way (SimulateToEnd is a pure
    // deterministic function of its key), the table only avoids recompute.
    //
    // `budget` drives iterative deepening: the search runs passes of 1..depth complete
    // turns and a deterministic start gate skips a pass that won't fit the remaining
    // budget, committing the deepest pass that did fit. It also stops early at the
    // first pass that finds a win VERIFIED within its horizon (a deeper pass can only
    // push the win later), which is lossless. nullptr (or a generous budget) still
    // commits a verified win at the shallowest pass that finds it; with no verified
    // win it runs every pass and commits depth -- byte-identical to a single search.
    //
    // out_committed_depth (optional) receives the depth actually searched for the
    // committed line (= the last pass run). The caller needs it to tell a VERIFIED
    // win (win_turn <= turn + committed_depth - 1) from a greedy-tail ESTIMATE: the
    // start gate can commit a pass shallower than `depth`, so the nominal depth would
    // misjudge a shallow estimate as verified.
    static SearchLine FullSearchLine(const GameState& state, int depth,
                                     int max_turns, bool second_main,
                                     TranspositionTable* tt = nullptr,
                                     SearchBudget* budget = nullptr,
                                     int* out_committed_depth = nullptr);

    // Hybrid value-leaf search: run FullSearchLine with the cheap learned value-leaf; if it committed an
    // UNVERIFIED pass shallower than value_min_depth (the per-model trust depth, where the WEAK leaf is
    // unreliable), escalate to ONE heuristic search on the REMAINING budget and take it only if the depth it
    // can afford clears the crossover (heuristic-Hd beats value-leaf-committed iff Hd > committed-3). A
    // VERIFIED win, or a line at/above the trust depth, is kept as-is. The escalation runs on a FRESH 0.5 x
    // budget_ms, as a floor over the probe's leftover (ChooseEscalationBudget below). value_min_depth <= 0, or no
    // value model attached/enabled, => identical to FullSearchLine (no escalation -- pure value leaf). See
    // learned-d0-policy.md.
    // value_fallback_take_at: the table-driven per-committed-depth take-crossover (MulliganProfile::
    // value_fallback_take_at, index = committed depth, hc*[c]). When non-empty it REPLACES the uniform
    // "committed-3" crossover: take the escalation iff hcommitted >= hc*[clamp(committed)]. Empty => legacy
    // uniform offset + value_no_fallback.
    // The escalation's budget -- a USER rule, pinned by test/unit/test_escalation_budget.cpp (see the .cpp).
    struct EscalationBudgetPolicy { double frac; bool floor; };            // fresh frac x budget_ms; floor => the
                                                                           // probe's larger leftover is kept
    struct EscalationBudgetChoice { bool fresh; int ms; long long units; };  // !fresh => the shared budget
    static EscalationBudgetPolicy DefaultEscalationBudgetPolicy();         // {0.5, true} unless an A/B env overrides
    static EscalationBudgetChoice ChooseEscalationBudget(long long shared_remaining /* -1 = unlimited */,
                                                         int budget_ms, EscalationBudgetPolicy p);
    static SearchLine FullSearchLineHybrid(const GameState& state, int depth,
                                           int max_turns, bool second_main,
                                           TranspositionTable* tt, SearchBudget* budget,
                                           int* out_committed_depth,
                                           int value_min_depth, int budget_ms,
                                           bool value_no_fallback = false,
                                           const std::vector<int>& value_fallback_take_at = {},
                                           // (The escalation's budget is a fresh 0.5 x budget_ms for every deck --
                                           // no per-deck parameter; see the escalation in TurnSolver.cpp.)
                                           // Per-deck escalation beam (value_play.beam_width / beam_leafdepth),
                                           // passed only for the deck's play depth. <= 0 => off; >0 => expand the
                                           // top-N value-ranked plans near the leaf first and re-price the rest
                                           // (the ordered re-price: complete at an unlimited budget).
                                           // beam_leafdepth: beam only nodes within that many plies of the leaf
                                           // (protects the top plies / committed play).
                                           int beam_width = -1, int beam_leafdepth = 2,
                                           // Per-deck single-depth escalation cap (value_play.escalation_cap).
                                           // 0 (default) => use the MTG_ESC_SINGLE* env statics (byte-identical).
                                           // >0 => the escalation runs ONE predicted-affordable pass capped at
                                           // this depth (predict-then-jump), instead of the 1..depth ladder.
                                           int escalation_cap = 0,
                                           // Per-deck FROZEN heuristic cost-per-probe-leaf (value_play.escalation_r),
                                           // used by the predicted-affordable walk. <=0 => 120 prior. Freezing it
                                           // keeps the adopted single-pass DETERMINISTIC (no adaptive thread_local).
                                           double escalation_r = -1.0,
                                           bool allow_chain_tape = false);

    // ---- Rule-miner: enumerate-all-earliest-wins (offline diagnostic) -------------------
    // For the CURRENT pre-combat main, score EVERY candidate top-level play (the same
    // EnumeratePlansWithLand candidates the search ranks -- run with MTG_SEARCH_ORDER=1 to
    // also expand cast ORDERINGS) by the EARLIEST full-game win turn it leads to: apply the
    // play, run its combat, then full B&B-search the rest of the game (no cross-plan pruning,
    // so each candidate gets its TRUE earliest win, not the first one the search commits).
    // Emitting all candidates -- and especially the set tied at the minimum win turn -- lets
    // the analyzer mine the COMMON structure of optimal lines (cast order, which land, which
    // target) to ground ordering/targeting heuristics. EXPENSIVE (a full rollout per
    // candidate); single-game offline use only, never in the hot search. See analyze-deck 5g.
    struct EarliestWinCandidate
    {
        std::vector<std::string> cast_order;   // non-sacrifice hand casts in execution order
        std::vector<std::string> sac_casts;    // sacrifice-land casts (Shard Volley) -- after
        std::string land;                      // land played this turn ("" = none)
        std::string fetch;                     // fetch target if land is a fetchland ("" = n/a)
        bool        searched_order = false;    // true => cast_order is a searched permutation
        int         win_turn       = 0;        // earliest full-game win if this play is committed
    };
    struct EarliestWinReport
    {
        int turn     = 0;                      // the decision turn
        int earliest = 0;                      // min win_turn over all candidates
        std::vector<EarliestWinCandidate> candidates;
        // earliest_only was used => each candidate's win_turn is an UPPER BOUND, not its true
        // earliest win (a candidate that could not beat the running incumbent was cut). `earliest`
        // itself is exact. Never feed bounded candidates to a per-candidate consumer (eval rows).
        bool bounded_candidates = false;
        // The search was CUT SHORT (budget overrun / exhaustion) somewhere under this report, so
        // every number in it is unreliable in the one direction that matters: a truncated search
        // returns max_turns+1, which is indistinguishable from a genuine loss. A consumer must
        // DISCARD the position rather than emit the label -- writing it would teach the model that
        // a position it could not afford to solve is a position you cannot win from.
        bool truncated = false;
        // WHICH of the two causes fired, because they want OPPOSITE responses and the report used to
        // name only the first. `budget_overrun` = the label search ran out of its own ceiling, which
        // MTG_VALUE_LABEL_BUDGET_MS does raise. `completeness_demoted` = something under this report
        // bumped the g_fs_trunc_events watermark, so a no-win is no longer a complete refutation --
        // raising the budget does NOTHING for it, and on Snow it was 100% of the drops (a breakpoint
        // condemnation, now confined to play; see BpCondemnLabelScoped). A drop report that named
        // only the budget sent one session chasing a 10x budget arm that came back byte-identical.
        bool budget_overrun = false;
        bool completeness_demoted = false;
    };
    // rollout_label: label each candidate by a NON-CLAIRVOYANT greedy d0 rollout (apply plan ->
    // SimulateToEnd under the baseline policy) instead of the clairvoyant earliest-win SEARCH. Used
    // for eval-row LABEL generation to stop the oracle over-crediting durdle lines a real d0 can't
    // realise (see the antilife d0 work in learned-d0-policy.md). Default false = searched label.
    // rollout_depth: the per-turn lookahead the rollout policy uses (0 = greedy d0 = imitate the
    // baseline; >0 = a stronger searched policy, distilled via K-reshuffle averaging -> can BEAT a
    // weak baseline). Only used when rollout_label. See learned-d0-policy.md (hinata d0).
    // honest: when rollout_depth>0, DECOUPLE the continuation lookahead from the real draw order
    // (reshuffle each turn's unseen library before the lookahead, resolve against the true order) ->
    // a full-strength NON-clairvoyant teacher, not a clairvoyant deep search. See g_honest_teacher.
    // earliest_only: the caller wants ONLY report.earliest, so carry the running incumbent as the
    // cross-candidate cutoff (branch-and-bound). LOSSLESS for `earliest` -- pruning only cuts lines
    // that cannot beat the incumbent, and a line that could would not be cut -- but it makes each
    // candidate's win_turn an upper bound, so report.bounded_candidates is set. This is the same
    // bound FSLineTail already carries between siblings (std::min(cutoff, best.win_turn)); the
    // candidate loop opted out of it deliberately to give every candidate its TRUE win turn, which
    // only the eval-row dump needs. Use ONLY when value-dumping with eval-dumping off.
    static EarliestWinReport EnumerateEarliestWins(const GameState& state, int max_turns,
                                                   bool second_main, bool rollout_label = false,
                                                   int rollout_depth = 0, bool honest = false,
                                                   bool earliest_only = false);

    // Reshuffle-averaged NON-CLAIRVOYANT search as a PLAY policy (ceiling measurement +
    // learned-lookahead training target). Ranks each candidate plan by its win turn AVERAGED over K
    // reshuffled futures (common random numbers across candidates), with an honest depth-D
    // continuation (each continuation turn re-plans against a fresh reshuffle -> non-clairvoyant at
    // every ply; depth 0 = greedy non-clairvoyant rollout). Returns the best plan for the caller to
    // EXECUTE against the true library. Approaches the strongest tractable non-clairvoyant policy as
    // K/depth grow; expensive by construction (K x #plans x unmemoised honest rollout). See
    // g_honest_teacher and learned-d0-policy.md.
    static Plan ReshuffleAvgChoosePlan(const GameState& state, int K, int depth,
                                       int max_turns, bool second_main, bool is_pre_combat = true);
    // TEST HOOK: ReshuffleAvgChoosePlan's candidate set, enumerated as it does (on the real state, under the
    // non-clairvoyant enumeration scope: no fan is sized off an undrawn card).
    static std::vector<Plan> NcRootPlansForTest(const GameState& state, bool is_pre_combat);

    // The hand-tuned baseline's plan value = Sum EvalCard(def, state) over the plan's cast cards.
    // Exposed so the learned-eval label dump (AIEngine) and the ranking seam compute the SAME
    // plan_baseline_eval feature (lockstep, non-clairvoyant). See docs/design/learned-d0-policy.md.
    static int PlanBaselineEval(const GameState& state, const std::vector<std::string>& cast_names);
};

// THE POST-COMBAT TAIL's payload (GameState::m2_tail; TurnSolver::SplitPostCombatTail). Immutable once attached:
// appending makes a new object, so a state copy shares it safely.
struct M2DeferredTail
{
    std::vector<TurnSolver::Plan> segments;   // in main-1 order (one per split main-1 plan this turn)
    int           turn_seq = -1;              // GameState::TurnSeq() of the turn it belongs to
    int           bp_seen0 = 0;               // the head's counted breakpoints: the tail's numbering starts here
    std::uint64_t key = 0;                    // folded into the sim key while pending (actions, pins, bp_seen0)
};

// ---- Unit-test seam (backlog C2) ----
// The rollout's mana-payment entry point (defined in TurnSolver.cpp; previously file-static).
// External linkage exists ONLY so test/unit can drive it against AIEngine::TapForCost on
// identical fixed boards -- the executor/rollout twin-equivalence tests that guard the Tier C
// unification. Not part of the solver's interface: src/ code outside TurnSolver.cpp must keep
// paying costs through AIEngine::TapForCost (executor) or plan application (rollout).
bool TapForCostDirect(GameState& state, const ManaCost& cost_in, bool for_creature);

// The plan label for Plan::soulbond_decline, which is the OTHER side of the pairing default: "no
// pairing" -- or, where NivMizzetCombo's Tandem Lookout default waits for a Niv still to come
// (MTG_NIV_LOOKOUT_NIV_ONLY), "pair anyway". `s` may be null (then the plain decline label).
const char* SoulbondTwinLabel(const GameState* s);
// Vampires A1: the rollout's madness payer (a creature-SPELL payment through TapForCostDirect) -- what
// the trailing pass and the rollout cleanup install with MadnessHostScope. Exposed for the unit tests.
const std::function<bool(GameState&, const ManaCost&)>& RolloutMadnessPayer();

// The rollout's combat simulation (defined in TurnSolver.cpp; the same shared combat core the
// executor mirrors). External linkage exists ONLY for MirrorwingProvider::LegendKeepIndex, which
// decides a legend-rule keep by simulating the attack on scratch copies of the state -- the
// pending-damage projection can over-count vs the simulated combat (commit-the-line note), and
// over-counting there would discard the original Zada for a phantom lethal. Mutates `state`
// (damage, taps, pumps): call on a throwaway copy only.
void RolloutSimulateCombat(GameState& state);
// Moraug: the additional combats a post-combat main queued (TurnSolver.cpp RunPostMain2ExtraCombats), for the
// unit tests and any provider that simulates a main 2. Returns true if they won.
bool RolloutRunPostMain2ExtraCombats(GameState& state);

// TEST HOOK (chunk P copy/host folds): this THREAD's running count of enumerations in which the fold
// armed -- 0 = hand-copy classes built (MTG_HAND_COPY_CLASS_FOLD), 1 = land-Aura host prefix armed
// (MTG_LAND_AURA_HOST_CLASS_FOLD), 2 = odometer positions the host prefix rejected, 3 = activation-source
// copy classes built (the battlefield half of MTG_HAND_COPY_CLASS_FOLD). Thread-local and
// never reset, so a test reads a delta around the call it makes.
long long CopyHostFoldTestCount(int which);
// TEST HOOK (2026-10-20 greedy branching folds): this THREAD's running count of greedy-walk options dropped --
// 0 = untap counts dominated (MTG_GREEDY_UNTAP_K_DOM), 1 = creature-Aura hosts collapsed
// (MTG_GREEDY_AURA_HOST_LATE). Never reset; read a delta.
long long GreedyFoldTestCount(int which);
// TEST HOOK: this THREAD's running count of creature-Aura host options the searched walk late-binds instead
// of walking (MTG_AURA_HOST_LATE_BIND). Never reset; read a delta.
long long AuraLateBindTestCount();
// THE REALISED HUMAN LINE ORDER, as data (diagnostic; the recorder behind MTG_LINE_ORDER_TRACE). When
// non-null, every step a COMMITTED human-play apply performs is appended as "<what> <card>" -- the
// same lines the trace prints, on the same condition (a real apply: g_play_event_sink bound and
// g_real_resolution), so a search rollout or a quiet trial apply never writes here. Bound only by the
// scenario harness's `expect_line_order` (src/main.cpp); null everywhere else, so play never reads it.
extern thread_local std::vector<std::string>* g_line_order_record;
// ...and the same lines for a TRIAL apply: bound only by AIEngine's human-commit preview around its
// quiet trial applies (no sink is bound there, so the recorder above stays silent), so the "your order
// cannot pay" fallback can report EXACTLY which order it played instead. Top-level apply only.
extern thread_local std::vector<std::string>* g_line_order_capture;
// A step of the human's "**" sequence that did not happen where it was queued (a land that could not
// be played, an activation / discard that found nothing to do or could not be paid, a queued step the
// committed plan cannot match). Bound by AIEngine's human-commit preview (the validation turns any
// entry into an Illegal verdict; the commit reports them); null everywhere else.
extern thread_local std::vector<std::string>* g_human_step_fail_sink;

// The kick-count cap CollectActions offers multikicker / squad casts up to (the opponent's starting life; TurnSolver.cpp).
int MultikickCountCap();

inline bool TurnSolver::MainSetupPrefixRef::operator==(const MainSetupPrefixRef& other) const
{
    return value == other.value || (value && other.value && *value == *other.value);
}
