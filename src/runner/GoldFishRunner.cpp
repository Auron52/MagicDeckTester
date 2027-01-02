#include "../core/EnvFlags.h"
#include "../core/GameSetup.h"
#include "GoldFishRunner.h"
#include "../core/OpponentDeck.h"
#include "../core/SpellEffects.h"   // g_pending_self_bounces (cleared per game in StampDeckTraits)
#include "../core/FreeTurns.h"     // MTG_FREE_TURNS: the opening-hand hurdles after the deal
#include "../core/Companion.h"
#include "../core/UntapCover.h"   // kUntapCoverAtWill (the payment refine's at-will untapper bit)
#include "../core/GameEngine.h"
#include "../core/GameLogger.h"
#include "../core/MemBudget.h"
#include "../core/HardwareConcurrency.h"
#include "../ai/AIEngine.h"
#include "../ai/DecisionProviders.h"
#include "../ai/HeuristicArm.h"   // EDF_M2 lever (flicker-combo second main)
#include "../ai/EngineFlags.h"    // MTG_ETB_WATCHER_GATES (the ETB-cascade presence stamps below)
#include "../ai/GameWorkMeter.h"  // per-game work meter: Begin/End pairing + the units this path reports
#include "../ai/Profiler.h"
#include "../deck/DeckLoader.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>

// ---- Second-main relevance -------------------------------------------------

// True if the deck contains any card whose value depends on the second
// (post-combat) main phase, so the engine should run a searched second main
// (see AIEngine::SetSearchPostCombat). For everything else the second main is
// skipped: combat creates no new resources in a goldfish, and a searched second
// main roughly doubles the per-turn search cost, so we only pay for it where it
// buys a better line. Two triggers:
//
//   * SPECTACLE: the alternate cost unlocks once the opponent has lost life this
//     turn, so the finisher is cast cheaply AFTER combat.
//
//   * ENABLER-GATED LIFEGAIN REACH (Anti-Lifegain: Tainted Remedy / Plague Drone
//     + alt-cost payloads like Reverent Silence): the deck's face damage flows
//     through "opponent gains life" effects flipped to loss by a lifegain_to_loss
//     enabler. The optimal line is "attack to drop the opponent into range, THEN
//     fire the payload post-combat" -- and some payloads (Reverent Silence wipes
//     the caster's own Remedy/Aria) are ONLY safe post-combat. Without a searched
//     second main the engine misses these post-combat lethals and slips the win a
//     full turn (measured: antilife d5 avg 4.92 -> 4.77, more T3/T4 kills). Plain
//     direct-damage reach (burn) does NOT need this: it is castable pre-combat and
//     the rollout already simulates the attack, so pre/post-combat are equivalent
//     and those decks stay byte-identical (verified: burn/slivers unchanged).
bool GoldFishRunner::DeckUsesSecondMain(const Decklist& deck)
{
    // MTG_FORCE_USES_M2=1 -- MEASUREMENT LEVER (default off, recoverability audit §6.7): force the
    // searched second main ON regardless of the whitelist, to A/B whether a non-whitelisted deck's
    // skipped m2 ever has value (the Utvara/Adeline attack-created-token question: the whitelist's
    // in-code comment names untap-on-attack as a trigger, but no such param is in this predicate).
    // Byte-identical when the arm measures no better: the whitelist is then confirmed per-deck.
    // heurarm slot (2026-09-18) for the same reason EDF_M2 below has one: read as a bare
    // `static const bool` a process can only BE one arm, which forces one `mtg --batch` per arm --
    // the per-item loop CLAUDE.md forbids. As a per-job override both arms ride ONE pooled batch.
    static const bool s_force_m2 = EnvOn("MTG_FORCE_USES_M2");
    if (heurarm::Flag(heurarm::FORCE_USES_M2, s_force_m2)) { return true; }
    // SEA CREATURES main-phase shape (MTG_SEA_MAIN1_KRAKEN_ONLY, USER 2026-11-17; SeaCreaturesProvider::
    // Main1PlanAdmitted): main 1 casts only for Spawning Kraken, so every other cast lives in a main 2 the deck must
    // play every turn. Provider-scoped (the MartyrLifegain shape below), so no other deck's main phases move.
    if (SeaMain1KrakenOnlyOn() && dynamic_cast<const SeaCreaturesProvider*>(&SelectDecisionProvider(deck)) != nullptr)
    { return true; }
    // THE REACHABLE CARDS (2026-12-24): the main deck, plus the sideboard when a main-deck wish can fetch from it
    // (DeckWishesFromSideboard -- the DeckMayLockOpponent shape). A wished card is cast in this deck's mains exactly
    // like a drawn one, so a sideboard card that needs a main 2 needs it just as much; an unreachable sideboard never
    // resolves and stays out. Every pairwise scan below walks the same set.
    std::vector<Card> reach_store;
    const std::vector<Card>* reach_ptr = &deck.mainboard;
    if (DeckWishesFromSideboard(deck))
    {
        reach_store = deck.mainboard;
        reach_store.insert(reach_store.end(), deck.sideboard.begin(), deck.sideboard.end());
        reach_ptr = &reach_store;
    }
    const std::vector<Card>& reach = *reach_ptr;
    for (const Card& c : reach)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (!def) { continue; }
        if (def->params.spectacle_cost.has_value()) { return true; }
        if (def->params.etb_ring_tempts > 0) { return true; }
        // KROVIKAN HORROR (Recursion, 2c-bis, 2026-12-25): "attack with Squee / Master / the Horror, THEN sacrifice the
        // attackers to the Horror's {1} ping post-combat" banks the combat damage AND the ping, and the sacrificed
        // recursive bodies come back (upkeep / end step). The engine has no activation window in combat, so the line
        // needs a main 2. Keyed on the order-reading return + the outlet, a pair carried by no other card, so no other
        // deck's main phases move. INFO (USER): Goblins / Siege-Gang Commander has the same latent attack-then-sacrifice
        // gap; it is deliberately left alone (it would move that deck's GT).
        // RECURSION I5 (USER 2026-12-25: "do everything first main and only the sacrifice in the second main"): under
        // MTG_RECURSION_M2_KROVIKAN the Recursion provider opens a RESTRICTED post-combat main instead (lethal Krovikan
        // sacrifices only: RecursionProvider::RestrictedSecondMainLive), so this clause stands down for that provider.
        if (def->params.endstep_return_self_gy_if_creature_above && def->params.sac_creature_outlet
            && !(RecursionM2KrovikanOn() && dynamic_cast<const RecursionProvider*>(&SelectDecisionProvider(deck)) != nullptr))
        { return true; }
        // QASALI PRIDEMAGE (2c-bis, 2026-12-24): "attack with it (exalted), then sacrifice it post-combat to destroy
        // the opponent's artifact / enchantment" beats the main-1 sacrifice whenever the sacrifice is worth making --
        // the attack is free value the main-1 line throws away. Only for a free-turn-armed deck (the destroy matters
        // only against a lock-relevant opponent permanent). Deliberately NOT extended to Fulminator Mage's nonbasic
        // land payload: that would add a main 2 to Landfall Elementals (a cost and play change) -- an open USER question.
        if (def->params.sac_outlet_self_only && def->params.sac_outlet_destroy_artifact_enchantment
            && DeckMayLockOpponent(deck))
        { return true; }
        // INDRIK STOMPHOWLER (Green Stompy, 2026-12-20): its MANDATORY "destroy target artifact or enchantment" hits
        // one of OUR permanents against the goldfish. A lone Lightning Greaves hasting this turn's fresh fatty makes a
        // pre-combat Indrik cost that attack (the Greaves is its only target), and holding Indrik costs a turn of the
        // 4/4; only "attack, then cast Indrik in main 2" gets both -- unfindable without the post-combat main at any
        // budget. Rancor is the milder form (main 2 banks this combat's +2 without the {G} recast).
        if (def->params.etb_destroy_artifact_enchantment) { return true; }
        // LAST STAND (2026-12-24): its REQUIRED "target creature" is, in a goldfish game with no opponent spawn yet,
        // one of OUR creatures -- the Indrik shape above: "attack with the Saproling / Dryad Arbor, then Last Stand it
        // in main 2" is unfindable without the post-combat main. (The deck's provider also plays ONLY main 2, USER
        // 2026-12-24, which needs this.)
        if (PerLandTypeNeedsCreatureTarget(def->params)) { return true; }
        // NEEDLE DROP (2026-11-17): "any target that was dealt damage this turn" -- the spectacle bucket
        // again, keyed on DAMAGE: combat damage is what makes the opponent a legal target, so its
        // post-combat cast is a real line.
        if (def->params.target_dealt_damage_this_turn) { return true; }
        // BROWBEAT (Creature Burn, 2026-11-20; PROVISIONAL -- surfaced to the USER): the opponent takes Browbeat's
        // 5 or lets us draw three according to its life less the visible damage still to come (USER 2026-11-22,
        // OpponentAnticipatedLife) and whether we hold a card. A pre-combat cast after the same plays anticipates
        // exactly the combat that follows, so most post-combat casts have a main-1 twin -- but a haste creature
        // (or Teetering Peaks) played AFTER combat empties the hand (threshold 8 -> 5) without adding visible
        // damage, and no main-1 order reproduces that choice (cast first it is anticipated, held the threshold
        // stays 8): a line otherwise unfindable at any budget, so the deck keeps its post-combat main.
        // CREATURE BURN (MTG_CB_BROWBEAT_M2_RESTRICT, DEFAULT OFF, 2026-11-21): =1 stops that deck paying for the main 2
        // on EVERY turn (1.6x units); CreatureBurnProvider::RestrictedSecondMainLive then opens it per turn, exactly while
        // a castable Browbeat is in hand post-combat. Measured NOT an identity, so OFF (STATUS at the definition).
        // Provider-scoped, so any other deck that adds a Browbeat keeps the full main 2. ONE reader for both halves
        // (CbBrowbeatM2RestrictOn): =0 here without =0 there would delete the main-2 Browbeat instead of folding it.
        if (def->params.opp_may_take_damage_instead_of_draw > 0
            && !(CbBrowbeatM2RestrictOn()
                 && dynamic_cast<const CreatureBurnProvider*>(&SelectDecisionProvider(deck)) != nullptr))
        { return true; }
        // FALKENRATH PIT FIGHTER (Vampires A2, 2026-10-18): "Activate only if an opponent lost life this
        // turn" -- the spectacle bucket: combat damage is what unlocks the activation, so its whole line
        // ("attack, then discard + sacrifice a Vampire: draw two") lives in the post-combat main.
        if (def->params.activate_only_if_opp_lost_life) { return true; }
        // VAMPIRES (2026-10-18). Vampire Socialite's ETB and its as-enters static both key on "an
        // opponent lost life this turn", which in a goldfish usually only COMBAT DAMAGE sets -- the
        // spectacle shape above: casting / Vialing / madness-casting Socialite, or any Vampire under
        // her, AFTER damage is a play combat enables. Mavren Fein's attack token is a body combat
        // creates (convoke fuel, Bloodline Keeper's five-Vampire count, a sacrifice). Each param alone
        // flips it -- detection must not be parasitic on another card in the same list (Markov Baron's
        // convoke), the Shroofus rule.
        if (def->params.etb_each_other_own_creature_counters_if_opp_lost_life > 0
            || def->params.opp_lost_life_other_enters_counters > 0
            || def->params.attack_one_or_more_tokens > 0)
        { return true; }
        // ARCANUM WINGS (2026-10-05, Bruna). An IN-COMBAT aura swap returns the Wings to HAND during
        // combat; recasting it ({1}{U}, a sorcery-speed Aura) is a play combat itself enables (the
        // 2c-bis "resources generated during combat" bucket), and a main-2 swap can use mana combat
        // did not need. Without the second main that recast line is inexpressible.
        if (def->params.aura_swap_cost.has_value()) { return true; }
        // CHAMPION (Nova Chaser, CR 702.72): a creature that ATTACKED this turn and dies at the end step
        // (Spark Elemental, Ball Lightning, a Soulstoke put, an unearthed Hellspark) is a resource
        // generated DURING COMBAT (2c-bis) that only a POST-COMBAT champion cast can spend -- exiling a
        // body that has already dealt its damage and is doomed anyway. Pre-combat the same cast would
        // cost that attack, so without a searched second main the line is structurally unreachable.
        if (!def->params.champion_subtype.empty()) { return true; }
        // GARRUK, PRIMAL HUNTER (Hydras, 2026-11-11; USER: *"Second main -3 makes sense."*). "-3: Draw cards
        // equal to the greatest power among creatures you control" reads the power at RESOLUTION, and
        // COMBAT raises it: Kalonian Hydra's attack trigger doubles every creature's +1/+1 counters before
        // damage. So the post-combat -3 draws more than any pre-combat one could -- the 2c-bis "resources
        // generated during combat" bucket. Loyalty activations are enumerated in every main the walker has
        // not yet activated in, so the search chooses main 1 or main 2 for it; nothing is moved out of
        // main 1 (the phase filter is a provider opt-in Hydras does not take). Keyed on the effect, which
        // no other card in cards.json carries, so no other deck's main phases move.
        // MTG_HYDRAS_SECOND_MAIN=0 is the MEASUREMENT arm only (prices the main 2 for the 3x-Hinata gate);
        // the USER ruling stands, so it is DEFAULT ON. heurarm slot so both arms share one pooled batch
        // (ParseJob evaluates this predicate under the job's arm).
        static const bool s_hydras_m2 = EnvOn("MTG_HYDRAS_SECOND_MAIN", true);
        if (heurarm::Flag(heurarm::HYDRAS_SECOND_MAIN, s_hydras_m2))
        {
            for (const auto& ab : def->params.loyalty_abilities)
            { if (ab.effect == "draw_greatest_power") { return true; } }
        }
        // MELIRA POD (2026-09-04). Birthing Pod (pod_mv_delta): the classic line is "attack with
        // Kitchen Finks / Murderous Redcap, THEN sac the attacker to Pod post-combat" -- banking
        // the combat damage AND the ladder climb off one body; a single main forces the trade.
        // Chord of Calling (convoke): pre-combat every untapped body is convoke fuel but tapping
        // one forfeits its attack; post-combat the attackers are tapped and convoke runs on the
        // leftovers -- materially different lines the search should weigh. (Instant speed
        // otherwise reduces to "castable in both mains" in this engine; the real end-of-opponent-
        // turn Chord is a disclosed Tier-4 gap -- no opponent-turn priority window exists.)
        if (def->params.pod_mv_delta != 0 || def->params.convoke) { return true; }
        // SHADOWBORN APOSTLE (2026-11-03, INT-2; USER-approved for this deck, to be measured at the
        // matrix). "{B}, Sacrifice six creatures named Shadowborn Apostle: put a Demon onto the
        // battlefield" -- the Birthing Pod shape: attack with the Apostles, THEN sacrifice the tapped
        // attackers post-combat, banking their damage AND the Demon; a single main forces the trade
        // (Jetmir is the case where activating BEFORE combat wins, so main 1 keeps the activation too).
        // Culling the Weak / Diabolic Intent sacrifice post-combat for the same reason.
        if (def->params.sac_named_count > 0) { return true; }
        // MYCOLOTH / DEVOUR (2026-09-23). Devour sacrifices bodies as an ADDITIONAL COST as the
        // creature enters (CR 702.81), so casting it pre-combat forfeits the attack of every body
        // eaten: the search's only choices are "devour and lose those attacks" or "do not devour
        // at all". That is precisely Birthing Pod's case immediately above -- a single main forces
        // the trade -- and it is sharper here, because each body eaten pre-combat is ALSO a
        // Beastmaster Ascension quest counter lost from that same combat (counters come from
        // DECLARED attackers, and the anthem pumps the combat that crosses the threshold).
        //
        // USER 2026-09-23: *"doing mycoloth in the second main is important, because you want to
        // attack with existing creatures and then sacrifice them."*
        //
        // Behind a lever: opening a second main makes every turn solve twice, and the blunt
        // MTG_FORCE_USES_M2 arm measured 4.25x at d1/b3 (the mulligan-generation regime) for
        // -0.060 avg win turn. The shippable form is this whitelist entry PLUS
        // FungusProvider's classifier, which defers ONLY the devour creature -- USER: *"Only
        // Mycoloth should go in the second main ... Everything else can be skipped."*
        // heurarm, not a bare env read, and it MUST be: the classifier half
        // (FungusProvider::MainPhaseOverride) reads the same slot, and a per-job manifest flag that
        // reached only ONE half would drop Mycoloth from the pre-combat set with no post-combat main
        // to catch it -- DELETING the cast rather than moving it. Safe because BatchRunner installs
        // heurarm::t_arm immediately before it precomputes second_main (BatchRunner.cpp ~789-790).
        static const bool s_m2_devour = EnvOn("MTG_FUNGUS_M2_DEVOUR", true);
        if (heurarm::Flag(heurarm::FUNGUS_M2_DEVOUR, s_m2_devour) && def->params.devour > 0)
        { return true; }
        // MARTYR LIFEGAIN'S MAIN SPLIT (MTG_MARTYR_MAIN_SPLIT, DEFAULT OFF -- an experiment, the USER decides;
        // USER 2026-11-10: "perhaps we should move almost everything to main 2 instead"). Keyed on Martyr of
        // Sands' reveal-lifegain param and the deck's provider, and read through MartyrMainSplitOn() -- the SAME
        // reader (env + heurarm slot) as MartyrLifegainProvider::CollectedActionAllowed, which refuses every
        // other cast in main 1: the Fungus rule above, one half alone deletes the casts instead of moving them.
        // Provider-scoped so LifegainHeliodCombo (Martyr too, no split hook) never gains an unrestricted main 2.
        if (!def->params.sac_outlet_lifegain_per_revealed_color.empty() && MartyrMainSplitOn()
            && dynamic_cast<const MartyrLifegainProvider*>(&SelectDecisionProvider(deck)) != nullptr)
        { return true; }
        // STUFFY DOLL'S MAIN SPLIT (MTG_STUFFY_MAIN_SPLIT, DEFAULT ON -- the USER's rule, 2026-11-17 ~21:48: "Actually
        // maybe it is easier to allow critters to be cast main 1 as well because we might cast the combo on them. So in
        // that case it would just be sweepers in main 2."). Keyed on a creature sweeper (damage_all_creatures family,
        // StuffyIsCreatureSweeper) and the deck's provider, read through StuffyMainSplitOn() -- the SAME reader (env +
        // heurarm slot) as StuffyDollProvider::CollectedActionAllowed, which refuses the sweeper casts in main 1: the
        // Fungus / Martyr rule above, one half alone deletes the casts instead of moving them. Provider-scoped so no
        // other deck holding a sweeper (Hinata, Prevent Damage, Minotaur) gains a main 2. =0 is the measurement arm.
        if (StuffyIsCreatureSweeper(*def) && StuffyMainSplitOn()
            && dynamic_cast<const StuffyDollProvider*>(&SelectDecisionProvider(deck)) != nullptr)
        { return true; }
        // MTG_AL_SINGLE_MAIN=1: measurement lever (2026-08-21, USER: "skipping main 2 is not
        // terrible as long as it doesn't cause anything to regress") -- drop the lifegain_to_loss
        // trigger so the deck plays a single main, the A/B arm against the enforced m1/m2 split
        // (MTG_AL_PHASE). The measured reason this trigger exists is the header comment above
        // (post-combat payload lethals; single-main measured d5 4.77 -> 4.92 when added), so this
        // arm's bar is per-game NO-REGRESSION on the re-measure, not aggregate.
        //   * PREVENT DAMAGE SWEEPERS (2026-09-27, 2c-bis). Pyrohemia (ping_all_cost) and Rolling
        //     Earthquake (x_damage_each_creature_and_player) hit EVERY creature, ours included, so
        //     casting them pre-combat throws away the attack of every body they kill (Vito and Dina
        //     are 1/3s: X = 3 or three pings kills both). "Attack, THEN sweep" is the real line --
        //     the Hinata/Crackle shape above -- and only a searched second main can express it.
        //     Behind a lever because the searched m2 is not free (MTG_FORCE_USES_M2 measured 4.25x
        //     at d1/b3 on Fungus): MTG_PD_SECOND_MAIN. heurarm slot so both arms pool into ONE batch.
        //     DEFAULT OFF since the Stage 5 paired A/B (2026-09-27, 600 games d5/b20): the searched
        //     m2 bought -0.003 turns/game (t -0.23, i.e. nothing) at 1/0.63 = 1.6x the CPU, on a
        //     deck already over the 3x suite-cost gate. PROVISIONAL, for user review.
        static const bool s_pd_m2 = EnvOn("MTG_PD_SECOND_MAIN", false);
        if ((def->params.ping_all_cost.has_value() || def->params.x_damage_each_creature_and_player)
            && heurarm::Flag(heurarm::PD_SECOND_MAIN, s_pd_m2))
        { return true; }
        // MTG_PD_ALL_M2 (USER 2026-09-29): the same phase opened for the ALL-CASTS-POST-COMBAT
        // doctrine; PreventDamageProvider::MainPhaseOverride sends every cast there (same heurarm
        // slot read by both halves, the Fungus M2_DEVOUR rule -- one half alone deletes casts).
        static const bool s_pd_all_m2 = EnvOn("MTG_PD_ALL_M2", false);
        if (def->params.x_damage_each_creature_and_player
            && heurarm::Flag(heurarm::PD_ALL_M2, s_pd_all_m2))
        { return true; }
        static const bool s_al_single_main = EnvOn("MTG_AL_SINGLE_MAIN");   // DEFAULT OFF
        if (def->params.lifegain_to_loss && !s_al_single_main) { return true; }

        //   * HINATA CRACKLE COMBO (Hinata, Dawn-Crowned): faithful Crackle with
        //     Power kills its declared discount targets (including Hinata herself),
        //     so casting it pre-combat throws away the attackers' finishing damage.
        //     The optimal line is "attack with Hinata, THEN Crackle post-combat"
        //     targeting her for the discount once she has already dealt combat
        //     damage. Unlike burn, this deck's combat matters (the attack closes the
        //     game), so we need a searched second main to sequence it. The deck does
        //     NOT need main 1 for combat pump (it plays no growing board), so main 1
        //     stays available but the win lands via the post-combat main.
        if (def->params.hinata_cost_reducer)        { return true; }

        //   * GOBLIN LACKEY (combat-damage cheat-into-play): dealing combat damage puts a Goblin
        //     permanent from hand onto the battlefield — a resource GENERATED DURING COMBAT (2c-bis).
        //     The cheated body (and any it draws in via a Muxus/Siege-Gang ETB) is only usable in a
        //     post-combat main, so the deck needs a searched second main to sequence its follow-ups.
        //     Mirrors spectacle_cost / hinata_cost_reducer detection above.
        if (!def->params.combat_damage_puts_subtype_from_hand.empty()) { return true; }

        //   * TWO-HEADED HELLKITE (attack-trigger draw): "Whenever this creature attacks, draw two
        //     cards" -- the drawn cards are a resource GENERATED DURING COMBAT (2c-bis); they are
        //     only spendable in a post-combat main, so the deck needs a searched second main or the
        //     engine silently wastes the trigger every turn.
        if (def->params.attack_draw_cards > 0) { return true; }

        //   * NOT SUMMON: LEVIATHAN (saga_eot_attack_draw_chapter_mask), deliberately -- the Jorn shape. Its
        //     attack draws ARE a combat-generated resource, but only on its chapter-II / III turns (two per
        //     copy). A deck-wide second main would solve a post-combat main on every turn for them. The deck's
        //     provider opens one per TURN instead, exactly while GameState::eot_attack_draw_n is live
        //     (SeaCreaturesProvider::RestrictedSecondMainLive; USER-owned shape, ledger Q12, agent default
        //     PROVISIONAL). MTG_FORCE_USES_M2=1 above is the every-turn arm for that measurement.

        //   * NOT JORN, GOD OF WINTER (attack-trigger untap), deliberately. Its untapped mana IS a
        //     combat-generated resource, but only on a turn Jorn attacks -- the minority. A deck-wide
        //     second main cost Snow 1.96x search units for every turn (USER 2026-10-03: "We should
        //     not do the second main if Jorn did not fire"). That deck plays main 2 per TURN instead,
        //     gated on UntapSecondMainLive at every post-combat site, executor and search alike.

        //   * TECTONIC GIANT (modal attack trigger, impulse mode): "exile the top two cards of
        //     your library ... until the end of your next turn you may play that card" -- the
        //     staged card is a resource GENERATED DURING COMBAT, exactly the attack_draw_cards
        //     shape above, and it is only spendable in a post-combat main THIS turn. Without the
        //     second main the card is not lost (it survives to the next turn's main 1), but a
        //     full turn of tempo is, and -- the sharper cost -- the searched MODE axis would be
        //     rigged: it would compare "3 damage now" against a card the deck structurally
        //     cannot use this turn, systematically collapsing the branch toward the damage mode.
        if (def->params.attack_trigger_impulse_exile > 0) { return true; }

        //   * ACCOMPLISHED ALCHEMIST (life-gained mana source): "{T}: Add X mana of any one color,
        //     where X is the amount of life you gained this turn". life_gained_this_turn is
        //     cumulative across the turn and reset only at the untap, so the Alchemist's yield in the
        //     POST-combat main is everything main 1 AND COMBAT gained -- and life gained during
        //     combat (Blossoming Bogbeast's "whenever this creature attacks, you gain 2 life") is a
        //     resource GENERATED DURING COMBAT (2c-bis) that no pre-combat main can spend. With no
        //     searched second main the engine converts none of it: it taps the Alchemist for its
        //     floor of 1 in main 1 and the card reads as a 4-mana 2/5, i.e. its scaled mode is
        //     structurally UNREACHABLE rather than merely mis-sequenced. Same shape as
        //     attack_draw_cards / combat_damage_free_cast above.
        //
        //     Behind a heurarm lever (not a bare static const bool) because the searched m2 is not
        //     free -- MTG_FORCE_USES_M2 measured 4.25x at d1/b3 -- and both arms must ride ONE pooled
        //     batch. DEFAULT ON because this is reachability rather than a sequencing preference;
        //     MTG_SL_SECOND_MAIN=0 is the arm that prices it.
        //
        //   * BLOSSOMING BOGBEAST (attack-trigger lifegain), added 2026-09-30: "Whenever this
        //     creature attacks, you gain 2 life" -- the life is gained DURING COMBAT, so it is the
        //     resource the Alchemist clause above was written in anticipation of, and the SECOND,
        //     INDEPENDENTLY SUFFICIENT reason this deck wants m2. Each param alone flips the arm:
        //     the Bogbeast term does not require the Alchemist (the Shroofus rule -- detection must
        //     not be parasitic on another card; mid-combat life is a resource for ANY
        //     life_gained_this_turn reader, and this deck has two more in Ageless Entity and Nykthos
        //     Paragon, which turn it into permanent +1/+1 counters), and the Alchemist term does not
        //     require the Bogbeast (main 1's own gains are still on the counter in main 2).
        //
        //     BOTH SHARE THE ONE LEVER, and that is the load-bearing part rather than tidiness: the
        //     lever exists to PRICE the searched m2 for this deck, and a term outside it would keep
        //     m2 on in the =0 arm and silently turn the A/B into a null -- which is exactly what an
        //     unconditional Bogbeast clause did on its first draft. When the first attempt at this
        //     measurement was run (2026-09-29) the deck's ONLY combat lifegain source -- Blossoming
        //     Bogbeast -- was not yet implemented, so m2 uniquely unlocked nothing and the arm
        //     measured 1.62x CPU for 0.000 turns: the right number for the wrong deck. Re-measure
        //     with the card in.
        //     RE-MEASURED 2026-09-30 WITH BOGBEAST IN, AND THE DEFAULT IS NOW **OFF**. One pooled
        //     batch, 2 arms x 120 paired games, seed 990001, d3, max_turns 12:
        //       m2 ON  -> avg win turn 5.3833, 645,936 core-ms, 48.7M search units
        //       m2 OFF -> avg win turn 5.3833, 300,834 core-ms, 31.0M search units
        //     Win turns were identical in 120 of 120 games -- a ZERO paired difference, not merely a
        //     non-significant one -- for 2.15x the CPU. Play genuinely changed (10/120 digests differ),
        //     it just never changed the turn the game was won.
        //
        //     THE REACHABILITY ARGUMENT ABOVE IS STILL SOUND; it is simply not worth 2.15x on THIS
        //     deck, and the honest reason is the clock: at a 5.4-turn average the deck races past its
        //     own five-drop, so Blossoming Bogbeast lands in only 3 of 20 sampled games (the Alchemist
        //     is cast in 8 of 20). The mana m2 unlocks mostly arrives after the game is already won.
        //     Flipped rather than argued because the metric is the bar: identical quality at less than
        //     half the cost is a clean win, and this deck must clear suite_gate's 3x cost rule where
        //     m2 was more than half its search cost.
        //
        //     =1 RE-ARMS IT, and the two cases worth re-running the A/B for are (a) a slower, more
        //     grindy list where the Bogbeast and the Alchemist both land before the race ends, and
        //     (b) a deeper search shape, since Genesis Wave's play is measurably depth-sensitive.
        static const bool s_sl_m2 = EnvOn("MTG_SL_SECOND_MAIN", false);  // DEFAULT OFF (measured); =1 arms
        // Dwynen's per-attacking-Elf gain (2026-12-06) is the same "life gained in combat" reason, so it rides
        // the SAME lever (a term outside it would keep m2 on in the =0 arm).
        if ((def->params.mana_per_life_gained || def->params.attack_trigger_lifegain > 0
             || !def->params.attack_lifegain_per_attacking_subtype.empty())
            && heurarm::Flag(heurarm::SL_SECOND_MAIN, s_sl_m2))
        { return true; }

        //   * CURIOSITY / TANDEM LOOKOUT (combat-damage draw; NivMizzetCombo 2026-10-17): "whenever
        //     <creature> deals damage to an opponent, (you may) draw a card" fires off COMBAT damage
        //     too, so a connecting host draws in the combat-damage step -- a resource GENERATED DURING
        //     COMBAT (2c-bis), castable only in a post-combat main (a drawn Curiosity onto a Niv plus a
        //     cantrip is a same-turn kill). Without the second main that line is unfindable at ANY
        //     budget, which is why this is DEFAULT ON (the completeness rule) rather than a measured
        //     adoption. Its cost is NOT measured yet: MTG_NIV_SECOND_MAIN=0 is the A/B hatch (the
        //     SelesnyaLifegain precedent above measured a deck-wide m2 at 2.15x for 0.000 turns), and
        //     the cheaper shape -- a provider-owned per-turn main 2 opened only when combat DREW
        //     (DecisionProvider::RestrictedSecondMainLive, the Giada shape) -- is the deck's call.
        static const bool s_niv_m2 = EnvOn("MTG_NIV_SECOND_MAIN", true);   // DEFAULT ON; =0 disables
        if (s_niv_m2 && (def->params.aura_damage_trigger_draw || def->params.soulbond_damage_trigger_draw))
        { return true; }
        //   * HYSTRODON (Morph INT-2, 2026-11-11): its own combat-damage "may draw" is the same resource
        //     GENERATED DURING COMBAT -- a pump or creature drawn in combat is castable only in main 2.
        //     Same completeness reasoning, so on by detection (no flag: the 2c-bis rule says a missing
        //     detection is a gap). Its search cost is reported to the USER (G4).
        if (def->params.combat_damage_self_may_draw > 0) { return true; }

        //   * MAELSTROM ARCHANGEL (combat-damage free cast): connecting banks a free cast
        //     (free_casts_available) that is only spendable in the post-combat main -- without the
        //     second main the resource silently evaporates each turn.
        if (def->params.combat_damage_free_cast) { return true; }

        //   * CIPHER: a PER-TURN main 2, not deck-wide (USER 2026-12-24: "we need both mains if Hidden Strings is active
        //     (otherwise you can just skip the second main)"). UntapSecondMainLive opens it on the turns an encoded
        //     Hidden Strings can attack, or an encoded Last Thoughts drew a card that is playable now. DEFAULT ON; MTG_CIPHER_M2_PER_TURN=0 restores main 2 on every turn.
        static const bool s_cipher_per_turn = EnvOn("MTG_CIPHER_M2_PER_TURN", true);
        if (!s_cipher_per_turn && def->params.cipher) { return true; }
        // Coin Flip uses its provider's restricted post-combat gate: Yusri
        // opens that phase only on a turn it attacks, rather than every turn.

        //   * SHROOFUS SPROUTSIRE (combat-damage tokens): connecting Saprolings create MORE
        //     Saprolings in the combat-damage step, and in this archetype a Saproling is a
        //     spendable resource three ways over -- Utopia Mycon turns each into mana, Psychotrope
        //     Thallid into a card, Mycoloth devours them. Those bodies provably did not exist in
        //     the pre-combat main, which is exactly 2c-bis's "resources generated during combat".
        //     Fungus already returns true here via `devour` below, but that clause is gated on
        //     MTG_FUNGUS_M2_DEVOUR and a list revision could cut Mycoloth -- detection must not be
        //     parasitic on another card.
        if (def->params.combat_damage_tokens_per_damage > 0) { return true; }

        //   * ARMORED SKYHUNTER + PURESTEEL PALADIN (attack-dig put + equipment-ETB draw): the
        //     attack trigger puts an Equipment onto the battlefield DURING combat; with a
        //     Puresteel-style watcher in the deck that put draws a card mid-combat -- a resource
        //     generated during combat (2c-bis), spendable only in a post-combat main. Either
        //     param alone does not need it (the put itself is consumed by this combat's damage;
        //     the draw needs the combat-time put to fire mid-combat), so require BOTH in the
        //     deck. Mirrors attack_draw_cards above.
        if (def->params.attack_dig_attach_count > 0)
        {
            for (const Card& c2 : reach)
            {
                const CardDefinition* d2 = CardDatabase::Instance().LookupCached(c2);
                if (d2 && d2->params.draw_on_equipment_etb) { return true; }
            }
        }

        //   * DRAGONS/DRAGONSTORM (Utvara + dragon_ping_on_enter pairwise predicate) -- an
        //     EMPIRICAL rule; the predicate is a deck SELECTOR, not the mechanism. MEASURED
        //     (recoverability audit §6.7 probe, MTG_FORCE_USES_M2, 1000 games/arm at value-play):
        //     dragons 51 faster / 1 slower (net -50 turns), dragonstorm 14 / 4 (net -10);
        //     knights 2 movers net 0 (stays off). The faster lines are m1-ONLY-unreachable even
        //     at d8 b0, so the win is structural -- but game traces (4 movers, 2026-09-04) show
        //     the m2 phase is a WORKAROUND SURFACE for two known m1-world constraints, NOT a
        //     combat-resource harvest (the original "attack tokens feed count-scaled pings"
        //     story appeared in NONE of the traced games):
        //       - WITHIN-MAIN CAST ORDER (gi19): the collapsed per-subset order casts the dragon
        //         before Dragon Tempest, losing the entry ping (exact-lethal games are 1 short);
        //         m1-only + MTG_SEARCH_ORDER=1 at d8 b0 recovers the fast turn -- the phase
        //         boundary merely re-expresses "Tempest first". Cast-order arc territory.
        //       - SEQUENTIAL MANA (gi94): m1's static affordability cannot price "cast Sol Ring,
        //         tap it, cast Mind Stone"; the m2 is a free re-pricing point (the recorded
        //         MAIN2-DETECTOR / enumeration-feasibility gap). Both rocks land T1, the curve
        //         shifts a whole turn.
        //       - gi130/gi320: not order-recoverable; gi320 = hold-everything, pump the attack,
        //         exact-lethal m2 Bolt (mana-allocation interplay, mechanism not fully pinned).
        //     So the DURABLE fixes live in the cast-order and enumeration-feasibility arcs; this
        //     rule buys the measured wins now at the cost of searching m2 on these two decks.
        //     Re-derive (probe MTG_FORCE_USES_M2 vs this rule) when either arc lands.
        //
        //     >>> RE-DERIVED 2026-09-04 (both arcs landed) -- DRAGONS IS OUT, and the original
        //     measurement is largely RETRACTED. Working the classes game-by-game found the bulk
        //     of the m2 "wins" were an ILLEGAL MANA DOUBLE-SPEND: firebreathing paid pumps from
        //     a read-only pool ("combat is the last mana use"), an invariant THIS RULE broke --
        //     a post-combat cast re-read the same untapped lands, so pump mana spent twice.
        //     MTG_FB_TAP (honest pay-as-you-go) removed 56/1000 dragons and 46/1000 dragonstorm
        //     "wins". The legal remainder on dragons was three m1-expressibility holes, all now
        //     closed (MTG_EXEC_FEAS producer chains; the MTG_SUBRED_BAIL missing-bail fix; the
        //     EF walk's reducer join), after which SINGLE-MAIN MEASURED STRICTLY BETTER: 5
        //     faster / 0 slower per 1000 at value-play. Dragonstorm retains REAL m2 value under
        //     honest accounting (17 slower / 5 faster without m2, net +15) -- its classes are
        //     not yet worked -- so the predicate now ALSO requires a MANA RITUAL in the deck,
        //     which selects dragonstorm (4x Seething Song + 3 more) and not dragons (none).
        //     An empirical selector, as before: the ritual test is a stand-in for "this deck's
        //     m2 classes have not been worked", not a mechanism claim.
        //
        //     >>> RETIRED 2026-09-04 (dragonstorm's classes worked; the whole rule is now
        //     OPT-IN via MTG_UTVARA_M2=1, attribution only). Working dragonstorm's residue
        //     found ANOTHER phantom behind its m2 "value": the rollout's SimulateCombat never
        //     ran state-based actions after firebreathing pumps, so a depletion land whose last
        //     counter paid a pump survived as PHANTOM mana in every projected future turn
        //     (gi673: a projected T4 Kolaghan off a Sandstone Needle the real game had sacked
        //     committed a win=4 develop line that realised T6 and shadowed the honest T4 storm
        //     line -- fixed, MTG_FB_SBA in TurnSolver::SimulateCombat). With that honest,
        //     single-main re-measured NET BETTER at value-play: 6 faster / 3 slower per 1000
        //     (avg 4.397 vs 4.400), 8 of 9 movers d8b0-churn. The one structural residual
        //     (gi223, T5 vs T6) is characterized and is NOT a second-main mechanism: the
        //     one-main 5-action plan (Pyretic + Scourge + Lathliss + double Lotus-sac) IS
        //     offered at the real T4 decision and is legal, but the T1 root's INTERIOR T4 node
        //     never surfaces it, while the m2 arm expresses the same turn as a cheap 2-cast
        //     main + 1-cast second main -- an interior plan-breadth hole (enumeration-arc
        //     follow-up, the same workaround-surface family as the retired dragons classes).
        //     MTG_UTVARA_M2=1 restores the ritual-gated selector (dragonstorm back in).
        //     MTG_NO_UTVARA_M2 (the old opt-out) is retired with the rule, and the ritual-less
        //     wide form (MTG_UTVARA_M2_WIDE, dragons too) was swept 2026-09-04 once dragons
        //     measured STRICTLY better single-main (5/0 per 1000) -- `git show cd8debac` has it.
        static const bool s_utvara_m2   = EnvOn("MTG_UTVARA_M2");       // DEFAULT OFF (retired)
        if (s_utvara_m2 && def->params.attack_per_matching_creates_tokens > 0)
        {
            bool ping = false, ritual = false;
            for (const Card& c2 : reach)
            {
                const CardDefinition* d2 = CardDatabase::Instance().LookupCached(c2);
                if (!d2) { continue; }
                if (d2->params.dragon_ping_on_enter) { ping = true; }
                if (IsManaRitual(*d2))               { ritual = true; }
            }
            if (ping && ritual) { return true; }
        }

        //   * FLICKER COMBO (blink OUTLET + ETB-untap PAYLOAD, pairwise like Utvara above). The
        //     go-off turn is "cast the outlet (+ payloads), THEN activate its blink loop" -- but
        //     abilities are enumerated from BATTLEFIELD state, so in a single searched main the
        //     ability of a creature cast this turn does not exist yet and the whole
        //     assemble-and-go-off turn is UNREPRESENTABLE; the second main is the engine's one
        //     re-enumeration point after the casts resolve. Found 2026-09-08 (EDF claude_s5_gi4:
        //     search T6 vs human T4; MTG_FORCE_USES_M2 alone moved it to T5 at the same 20ms
        //     budget). Lever MTG_EDF_M2 (heurarm EDF_M2) so the A/B pools per-job in one batch.
        //     DEFAULT OFF until the 2x50-game sweep + refs measure it (adoption doctrine).
        static const bool s_edf_m2 = EnvOn("MTG_EDF_M2", false);
        if (def->params.blink_cost.has_value()
            && heurarm::Flag(heurarm::EDF_M2, s_edf_m2))
        {
            for (const Card& c2 : reach)
            {
                const CardDefinition* d2 = CardDatabase::Instance().LookupCached(c2);
                if (d2 && d2->params.etb_untap_lands > 0) { return true; }
            }
        }
        //   * KILL YOUR OWN UNDYING CREATURE AFTER IT ATTACKS (Black Drain, 2026-12-04, pairwise like the
        //     flicker combo above). A targeted destroy that may hit our own creature (IsTargetedDestroy +
        //     allow_self_target: Go for the Throat, Bloodchief's Thirst) or an edict we may aim at ourselves
        //     (Consuming Vapors) turns an undying creature with no +1/+1 counter into a re-drain (Geralf's
        //     Messenger: it returns and its ETB fires again). Killed pre-combat it loses its attack -- it comes
        //     back as a NEW, tapped object -- so the line "attack with it, then kill it" exists only in a
        //     post-combat main (2c-bis: the creature's attack is the resource combat spends first). Each pair
        //     needs both halves in the list, so no other deck's main phases move.
        const bool own_kill = (IsTargetedDestroy(def->params) && def->params.allow_self_target)
            || def->params.cast_target_player_sacrifices_creature;
        if (own_kill)
        {
            for (const Card& c2 : reach)
            {
                const CardDefinition* d2 = CardDatabase::Instance().LookupCached(c2);
                if (d2 && d2->params.undying) { return true; }
            }
        }
        // ABYSSAL PERSECUTOR (Donate cluster, 2026-12-09): "you can't win / your opponents can't lose" plus a LOCK
        // BREAKER -- Donate, Innocent Blood, Toxic Deluge. The attack takes the opponent to <= 0 and only a removal
        // AFTER it wins, so the removal belongs in main 2 (removing the lock in main 1 throws the attack away).
        // Pairwise like the own_kill rule; no other deck holds the lock param, so no other deck's mains move.
        // MTG_DONATE_M2_ON_DAMAGE (DEFAULT OFF, USER-owned main-2 placement): =1 drops this pairing's FULL every-turn
        // main 2; DonateProvider::RestrictedSecondMainLive then opens one only on a turn whose combat damaged the opponent.
        static const bool s_donate_m2_dmg = EnvOn("MTG_DONATE_M2_ON_DAMAGE", false);
        if (def->params.cant_win_opponents_cant_lose && !heurarm::Flag(heurarm::DONATE_M2_ON_DAMAGE, s_donate_m2_dmg))
        {
            for (const Card& c2 : reach)
            {
                const CardDefinition* d2 = CardDatabase::Instance().LookupCached(c2);
                if (d2 && (d2->params.donate_own_permanent || d2->params.spell_each_player_sacrifice_creature
                           || d2->params.pay_x_life_all_creatures_minus_x)) { return true; }
            }
        }
    }
    return false;
}

// Does ANY card in the deck feed the ATTACK when cast pre-combat? The deck-level input to the
// main-phase classifier (docs/design/main-phase-classification.md): the BOTH classes
// (draws/rituals) and the Main1-by-doubt default only exist to feed a deck's main-1 effects --
// USER rule 2026-08-14: with none, they collapse to Main2 ("everything in Hinata is second main
// ... including all draw"), DERIVED here rather than special-cased per deck (USER: "I would
// rather not have to specify a special rule for decks like Hinata"). Signals are the same ones
// the per-card classifier treats as attack-feeding; deliberately WIDE (a false positive only
// keeps casts pre-combat = current behaviour). Doubt-class customs do NOT count as signals --
// else an unmodelled Gamble would flip the whole deck back to has-main-1.
bool GoldFishRunner::DeckFeedsCombat(const Decklist& deck)
{
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (!def) { continue; }
        if (def->tmpl == CardTemplate::Haste || def->tmpl == CardTemplate::PumpSpell
            || def->tmpl == CardTemplate::LordEffect)                        { return true; }
        if (def->card.HasKeyword(Keyword::Haste))                            { return true; }
        // Prowess: EVERY pre-combat noncreature cast pumps the attack, so any spell in the deck
        // is a potential combat feeder (the suite caught this: classifying burn's plain bolts
        // Main2 starved Monastery Swiftspear, +0.39 avg at every depth).
        if (def->card.HasKeyword(Keyword::Prowess))                          { return true; }
        const CardParams& p = def->params;
        if (p.grants_haste || p.grants_temp_haste || p.equip_grants_haste
            || p.grants_double_strike)                                       { return true; }
        // Generator Servant: its {C}{C} grant haste to the creature spell they pay for.
        if (p.sac_for_mana_grants_haste)                                     { return true; }
        if (p.is_equipment)                                                  { return true; }
        if (p.team_pump_cost.has_value() || p.firebreathing_cost.has_value()){ return true; }
        if (p.power_bonus > 0 || p.tough_bonus > 0)                          { return true; }
        if (p.scales_per_matching || p.affects_all_creatures
            || p.domain_self_pump || p.power_equals_creature_count)          { return true; }
        // Blossoming Bogbeast: "Then creatures you control get +X/+X until end of turn, where X is
        // the amount of life you gained this turn" -- so every PRE-COMBAT life-gain source in the
        // deck (Feed the Clan, Verdant Sun's Avatar's enter trigger, Wellwisher's tap, the
        // gain-lands) feeds the attack, and this function's param list covers no lifegain param at
        // all today. Disclosed: SelesnyaLifegain already reads true via Craterhoof Behemoth's Haste
        // above, so this clause is belt-and-braces -- but a signal that depends on one card can be
        // lost by a list revision, and this function's own comment says the WIDE direction is safe.
        if (p.attack_team_pump_per_life_gained)                              { return true; }
        if (p.attack_with_n_threshold > 0)                                   { return true; }   // Harbin's attack-threshold pump
        // Kalonian Hydra: a counter body cast PRE-combat is doubled by this combat's attack trigger (a
        // summoning-sick one too), so a pre-combat cast feeds the attack. Hydras also reads true via
        // Lightning Greaves (is_equipment); this keeps a Greaves-less list from collapsing every cast to
        // main 2 (the WIDE, safe direction).
        if (p.attack_double_team_counters)                                   { return true; }
        if (p.life_threshold_pump_life > 0)                                  { return true; }   // Serra Ascendant's +5/+5
        if (p.static_artifact_threshold > 0)                                 { return true; }   // Goblin Tomb Raider's +1/+0 + haste
        if (p.pt_equals_snow_permanents_you_control
            || p.pt_equals_snow_permanents_on_battlefield)                   { return true; }
        if (!p.pt_equals_devotion_color.empty())                             { return true; }   // Primalcrux's chroma
        // AURA pumps live on their own params (aura_power_bonus / aura_scale_*), which this scan
        // missed: the Auras/Bogles deck -- a deck that wins purely by pumped combat -- read
        // feeds_combat=no (found in the 2026-08-18 cast-order review; inert in play only because
        // that deck also reads uses_second_main=no, so the phase filter never runs). Same for the
        // per-cast trick pumps (pump_per_*: Fists of Flame / Gold Rush / Fortifying Draught /
        // Luxurious Libation) and a permanent +1/+1 counter -- all attack-feeding, all in the
        // stated WIDE direction (a false positive only keeps casts pre-combat).
        if (p.aura_power_bonus > 0 || p.aura_tough_bonus > 0
            || p.aura_scale_power > 0 || p.aura_scale_tough > 0
            || p.aura_set_base_power >= 0                                     // Almost Perfect's base 9/10
            || !p.aura_color_bonuses.empty())                                { return true; }   // Steel of the Godhead
        if (p.pump_per_cards_drawn_power > 0 || p.pump_per_treasure_power > 0
            || p.pump_per_life_gained_power > 0 || p.pump_per_x_power > 0
            || p.counters_on_target > 0)                                     { return true; }
        // Morph INT-1 pump family (Berserk / Legion Leadership / Temur Battle Rage / Might of Old
        // Krosa / Vines -- unkicked Vines has no power_bonus) and Wild Defiance's target watcher.
        if (p.trick_double_power || p.grants_temp_double_strike || p.mainphase_power_bonus > 0
            || p.kicked_power_bonus > 0 || p.spell_target_watch_pump_power > 0) { return true; }
    }
    return false;
}

// Does this deck have any way to touch the OPPONENT'S library or hand? If so they are dealt a real
// library and opening hand (core/OpponentDeck.h); if not they keep the historical model -- a life
// total and nothing else -- which is what makes every existing deck byte-identical.
//
// BOTH BOARDS ARE SCANNED, and that is load-bearing rather than incidental. This deck's only
// library-toucher (Dimensional Infiltrator) sits in the SIDEBOARD, reachable off Living Wish. A
// mainboard-only scan would leave the opponent with no library, so the Infiltrator would exile from
// an empty zone forever and the deck's second win condition would silently not exist -- the exact
// failure the coverage scan used to have (see scripts/analyze_deck.py, SideboardReachability).
// Scanning the sideboard unconditionally is safe: a card that cannot touch the opponent's zones
// does not set these params, so the five decks carrying vestigial sideboards are unaffected.
// Does this deck WISH -- i.e. can anything in it fetch a card from outside the game? If so the
// sideboard is dealt as a real per-game zone (Player::sideboard); if not it stays empty, which is
// what keeps every other deck byte-identical.
//
// Mainboard only, deliberately, and the asymmetry with DeckTouchesOpponentZones below is the point:
// the question here is "does the deck hold a wish", and a wish sitting in the sideboard could never
// be cast. (A wish that fetches a wish is a real Magic line, but it needs a mainboard wish first.)
// Aether Vial's charge ceiling: the most common creature mana value in the deck, ties broken
// toward the HIGHER value, and 0 for a deck holding no Vial.
//
// THIS LIVES HERE, BESIDE THE OTHER DECK TRAITS, BECAUSE IT IS ONE -- and routing it through the
// mulligan profile instead cost three separate measurements their meaning:
//   * slivers_vial, 2026-08: a screen run on a DEFAULT profile zeroed the target, so cutting two
//     Aether Vials measured -0.0953 instead of -0.0246. A 2.6x error, and the sign of the
//     conclusion survived only by luck (docs/design/deck-combination-screening.md).
//   * Pirates, 2026-09: "the Vial never charges, because there is no .profile.json yet"
//     (docs/design/analysis-Pirates.md).
//   * WhiteKnights, 2026-09-29: deck_compare.py hands every screen arm the BASE deck's profile.
//     The base holds no Vial, so the field was absent, so a Vial ADDED by an arm never gained a
//     counter and could deploy only mana-value-0 creatures -- of which the deck has none. Six
//     arms across rounds T/U/V priced a card that was a literal blank.
// Every one of those is the same shape: a field that is a pure FUNCTION OF THE DECKLIST, read
// from a file that may describe a DIFFERENT decklist or omit it entirely. The profile is now
// incapable of carrying it (MulliganProfile has no such field), so there is nothing to omit,
// nothing to copy from the wrong deck, and nothing to keep in sync.
int GoldFishRunner::DeckVialTargetMv(const Decklist& deck)
{
    bool has_vial = false;
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (def && def->params.upkeep_adds_charge) { has_vial = true; break; }
    }
    if (!has_vial) { return 0; }

    std::map<int, int> mv_count;
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (!def || !def->card.IsCreature()) { continue; }
        const int mv = def->card.m_mana_cost.ManaValue();
        if (mv > 0) { ++mv_count[mv]; }
    }
    int best_mv = 0, best_cnt = 0;
    for (const auto& kv : mv_count)
    {
        if (kv.second > best_cnt || (kv.second == best_cnt && kv.first > best_mv))
        { best_cnt = kv.second; best_mv = kv.first; }
    }
    return best_mv;
}

bool GoldFishRunner::DeckWishesFromSideboard(const Decklist& deck)
{
    if (deck.sideboard.empty()) { return false; }
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (def && def->params.wish_from_sideboard) { return true; }
    }
    return false;
}

// OUTSIDE THE GAME: the wish pool (Living Wish). Per-game state so each singleton is consumed on
// fetch. Numbered from its own base, far above the deck's dense-from-1 numbering, for the same
// reason the opponent's cards are: BuildCardNumbering keys an alphabetical set built from the
// MAINBOARD, so feeding sideboard names into it would shift `next` and renumber the whole deck --
// which moves ShuffleByKey's CRN keys and changes every existing game of this deck.
//
// Factored out of SetupGame (2026-09-04) because the --scenario harness hand-builds its GameState
// and never did this, so `players[0].sideboard` was empty in EVERY fixture: a staged Living Wish
// resolved and fetched nothing, and a fixture written to test a wish chain was testing a whiff.
// Exactly the StampDeckTraits hole one field over. Two callers, one definition, no drift.
void GoldFishRunner::DealWishPool(GameState& state, const Decklist& deck)
{
    const bool wish = DeckWishesFromSideboard(deck);
    const bool kaheera = !deck.sideboard.empty() && KaheeraCompanionEligible(deck.mainboard);
    if (!wish && !kaheera) { return; }
    constexpr int kWishNumberBase = 200000;   // deck 1..60, tokens 1000+, opponent 100000+
    int number = kWishNumberBase;
    bool selected_companion = false;
    for (const Card& c : deck.sideboard)
    {
        if (!wish && (!kaheera || c.m_name != "Kaheera, the Orphanguard")) { continue; }
        if (!wish && selected_companion) { continue; }
        Card w = c;
        // Only the first eligible Kaheera is chosen as companion. A Kaheera in
        // an ineligible wish deck stays wishable but has no companion action.
        if (kaheera && c.m_name == "Kaheera, the Orphanguard" && !selected_companion)
        { w.m_number = 300000; selected_companion = true; }
        else { w.m_number = number++; }
        state.players[0].sideboard.push_back(w);
    }
}

bool GoldFishRunner::DeckTouchesOpponentZones(const Decklist& deck, bool library_exile_attack)
{
    auto scan = [library_exile_attack](const std::vector<Card>& board) {
        for (const Card& c : board)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (!def) { continue; }
            if (def->params.exile_opponent_top_cost.has_value()) { return true; }
            if (def->params.upkeep_triad_exile_free_play) { return true; }
            // "Target player draws X" aimed at the opponent (Stroke of Genius): a forced-draw
            // deck-out needs a library to empty (opponentdeck::ForcedDraw).
            if (def->params.draw_target_player) { return true; }
            if (def->params.upkeep_shrine_discard > 0) { return true; }   // Honden of Night's Reach: the opponent's hand
            if (def->params.threshold_loot_cost.has_value()) { return true; }
            if (def->params.grants_tap_mill_toughness) { return true; }
            if (def->params.attack_defending_player_reveal_land_to_hand) { return true; }
            if (library_exile_attack && def->params.attack_exile_defender_top > 0) { return true; }
            // Dimir Machinations may target the opponent: its look reads and exiles the opponent library's top
            // cards card by card (Blood Sun step 5).
            if (def->params.look_top_target_player_exile_reorder > 0 || def->params.cast_reorder_target_player) { return true; }
            // Planeswalkers batch C1 (2026-12-24): Jace, the Mind Sculptor +2 (looks at / bottoms the opponent's top
            // card) and -12 (exiles the opponent's library, then it shuffles its hand in -- opponent_decked) read and
            // move the opponent's library card by card.
            for (const CardParams::LoyaltyAbilityParam& ab : def->params.loyalty_abilities)
            {
                if (ab.effect == "look_top_target_player_may_bottom" || ab.effect == "exile_library_shuffle_hand_in")
                { return true; }
            }
            if (def->params.spell_mill_opponent > 0
                || def->params.spell_exile_opponent_until_mv > 0
                || def->params.landfall_mill_opponent > 0
                || def->params.cycling_mill_opponent > 0
                || def->params.surgical_extraction) { return true; }
        }
        return false;
    };
    return scan(deck.mainboard) || scan(deck.sideboard);
}

// FREE TURNS (MTG_FREE_TURNS): can this deck LOCK the passive opponent (core/FreeTurns.h)? With the opening
// hurdles the opponent holds two lands and two nonlands in its opening hand, and it plays a land each turn, so from
// its third turn it has at least two lands on the battlefield (a Karoo that bounces the other land costs it one turn;
// a Lake of the Dead with no other Swamp is the one list that can sit on a single land). It never casts, so its hand
// only loses nonlands to one of OUR effects. Only a card that can strip ALL of the opponent's lands or ALL of its
// nonland hand cards can earn a free turn. Audit per param (2026-11-21; docs/design/opponent-lockdown-free-turns.md):
//   IN   exile_all_permanents_hands_graveyards (Worldfire): exiles every land and every hand card.
//   IN   endstep_each_player_discards_hand (Sire of Insanity), behind MTG_FREE_TURN_SIRE (default ON; =0 takes it
//        out): the opponent discards its whole hand at its end step. USER 2026-11-22: "a bit messy", but "some decks
//        literally lose to the card" "(and it protects your board)". A real opponent would deploy a creature first;
//        MTG_FREE_TURN_SIRE_FAIR (default ON) vetoes the lock when the discarded hand held a castable nonland permanent.
//   IN   upkeep_shrine_discard (Honden of Night's Reach): with enough Shrines the opponent discards its whole hand at our
//        upkeep. PROVISIONAL, a USER question (docs/design/analysis-Shrines.md).
//   IN   annihilator (Emrakul 6, Ulamog the Infinite Gyre 4): the opponent sacrifices N permanents per attack,
//        oldest first (ApplyAnnihilator), lands included; one or two attacks empty its board.
//   OUT  combat_damage_each_discards (Neheb): only OUR discard is modelled (Combat.cpp
//        FireNehebCombatDamageDiscards); the passive opponent never discards.
//   OUT  steal_tap_count (Captivating Vampire): steals a CREATURE; never a land or a hand card.
//   OUT  etb_destroy_nonbasic_land_optional (White Orchid Phantom): the opponent searches out a basic for the
//        land it loses (ResolveEtbDestroyNonbasicLandOptional), so its land count never falls.
//   IN   the single-target land removals (USER 2026-11-22: "Yes, it should. We don't have a deck like that yet in the
//        list, but I will be adding one later that turns things into artifacts and destroys them. I believe these
//        rules cover that case well enough as an underestimation of the effect on the opponent. Those decks need to
//        lock out all lands and the turns where the opponent can play a land would still not be free.") --
//        etb_destroy_artifact_enchantment_land (Acidic Slime), sac_outlet_destroy_nonbasic_land (Fulminator Mage),
//        saga_ch3_gain_control_opp_permanent (Kiora Bests the Sea God ch. III), cast_trigger_destroy_target_permanents
//        (Ulamog's cast trigger), etb_exile_target_permanent / dies_exile_target_permanent (Ashen Rider's enter / dies
//        exile -- Wild Pair B4: "exile target permanent" removes a land just as Ulamog's destroy does).
//        The lock test itself is unchanged: a turn the opponent ends with a land is never free.
//        (White Orchid Phantom stays OUT for its own reason above: the opponent's land count never falls.)
//   IN   opponents_cant_cast_chosen_color (Iona, Shield of Emeria; Wild Pair, USER 2026-12-25: "I think we need to
//        model her blocking the opponents cards of a particular colour. If that locks them fully, then it is a true
//        lock."): under her the opponent's nonland hand cards of the picked colour are not castable
//        (FreeTurns.h HeadLocked), so against a list whose nonlands are all that colour she empties its castable hand.
//        She touches neither the opponent's hand nor its library, so DeckLockNeedsLandStrip is unchanged; the
//        reachable-lock certificate discounts the picked colour instead (deck_has_opp_cast_color_block).
//   IN   the loyalty effect destroy_all_lands_target_player (Ajani Vengeant -7, Planeswalkers batch B1 2026-12-24):
//        destroys every land the targeted opponent head controls -- the mass form of the single-target removals above
//        (same lock test: a turn the opponent ends with a land is never free). It acts on the battlefield only, never
//        the hand, so DeckLockNeedsLandStrip's certificate (annihilator's argument) still covers it.
//   Planeswalkers batch C1 (2026-12-24), the loyalty effects that strip the opponent's lands or hand:
//   IN   exile_target_permanent (Karn Liberated -3): exiles any opponent permanent, a land included -- a single-target
//        land removal (USER 2026-11-22 ruling above).
//   IN   target_player_exiles_hand_card (Karn +4) and each_player_discards_one (Liliana of the Veil +1): the opponent
//        loses a hand card (its own pick, the cleanup rule); repeated, they empty its nonland hand.
//   IN   exile_library_shuffle_hand_in (Jace, the Mind Sculptor -12): the opponent's hand goes into its library
//        (and the library to exile) -- its hand is emptied at once.
//   IN   separate_piles_target_player_sacrifices (Liliana -6): the opponent sacrifices a pile, lands included.
//   OUT  exile_target_nonland_permanent_mv_le (Kaya -1), bounce_target_creature (Jace -1),
//        target_player_sacrifices_creature (Liliana -2): never a land or a hand card (Jace -1 even ADDS one) -- the
//        steal_tap_count reason. They are still ENUMERATED at opponent creatures: the lock needs "no creature" too.
//   OUT  exile_from_single_graveyard_gain_if_creature (Kaya +1), damage_target_player_owned_exile_gain (Kaya -5),
//        look_top_target_player_may_bottom (Jace +2): strip nothing.
//   Planeswalkers batch C2 (2026-12-24):
//   OUT  bounce_up_to_one_art_cre_ench_draw (Teferi, Time Raveler -3): an artifact / creature / enchantment only, never a
//        land or a hand card (a bounced opponent CARD would even ADD one -- unreachable: the opponent never casts, so its
//        only nonland permanents are spawn tokens, which cease to exist). Enumerated at opponent creatures anyway.
//   OUT  damage_x_target_creature (Chandra Nalaar -X), damage_x_creature_or_walker_gain_life (Sorin, Grim Nemesis -X),
//        destroy_target_nonland_permanent (Vraska the Unseen -3), destroy_creatures_power_ge (Elspeth, Sun's Champion
//        -3): creatures / nonland permanents only -- the steal_tap_count reason; enumerated at opponent targets since
//        C2 because the lock needs "no creature" too.
//   OUT  dig_noncreature_nonland_bottom_random (Narset, Parter of Veils -2): our own library only. (Narset's static,
//        "each opponent can't draw more than one card each turn", is inert: the opponent draws exactly one card a turn
//        and nothing in the list makes it draw more.)
//   Planeswalkers batch D (2026-12-24), Nicol Bolas, Dragon-God:
//   IN   draw_then_opponents_exile_hand_or_permanent (+1): each opponent exiles a card from its hand OR a permanent it
//        controls (its own pick, the cleanup rule extended -- a land in play included); repeated, it empties its hand.
//   OUT  destroy_target_creature_or_planeswalker (-3): creatures / planeswalkers only (the steal_tap_count reason);
//        enumerated at opponent creatures because the lock needs "no creature" too.
//   OUT  opponents_without_legend_creature_or_walker_lose (-8): a win, not a lock.
//   The STATIC (has_other_walkers_loyalty_abilities) lends Bolas the abilities of the walkers beside him: every such
//   lender is a card of the same list (the passive opponent controls no planeswalker), so its effect is audited on its
//   own row above -- the static adds no effect of its own.
//   (Planeswalkers batch E, 2026-12-26: the USER replaced Dragon-God with Nicol Bolas, Planeswalker in the list; Dragon-God
//   stays a card for a later screen, and the rows above stay because they audit EFFECTS, not the list.)
//   Nicol Bolas, Planeswalker (re-reviewed in batch E; Five Colour runs him too):
//   IN   destroy_target_noncreature_permanent (+3): destroys an opponent noncreature permanent, a land included -- a
//        single-target land removal (USER 2026-11-22 ruling above). It was a HOLE in this list from 2026-11-17 (when the
//        passive opponent got real lands and the old +3 began resolving onto them) until batch E: Five Colour carries the
//        trait from batch E on.
//   IN   damage_target_player_discard_sacrifice (-9): the opponent discards seven cards (its whole hand on our turn) and
//        sacrifices seven permanents, lands included.
//   OUT  gain_control_target_creature (-2): a creature only, never a land or a hand card (the steal_tap_count reason);
//        enumerated at opponent creatures because the lock needs "no creature" too.
//   IN   destroy_all_artifacts_creatures_lands (Jokulhaups; Curses 2026-12-24): destroys every opposing land and
//        creature (spawn bodies included). A turn the opponent then ends with a land (its drop refills the
//        battlefield) is still not free; only a turn it ends with no land and no creature is.
//   IN   each_player_sacrifices_lands (Wildfire, 4; Curses 2026-12-24): each head sacrifices its four oldest lands
//        (all of them at <= 4) and the card's 4 damage kills its spawns of toughness <= 4.
//   OUT  enchanted_upkeep_sac_creature_or_lose_life (Cruel Reality; Curses 2026-12-26): the opponent sacrifices a
//        CREATURE (or loses 5 life) at its upkeep -- never a land or a hand card. It helps a lock another card made (the
//        creature half of LockHolds) but cannot make one, and it touches neither the hand nor the library, so the
//        reachable-lock certificate (DeckLockNeedsLandStrip) needs no edit either.
//   OUT  enchanted_draw_life_drain (Curse of Fool's Wisdom; Curses 2026-12-26): life only, at the opponent's draw.
// MAIN, plus the SIDEBOARD only when a main-deck wish can fetch from it (DeckWishesFromSideboard): an unreachable
// sideboard card never resolves (Vampires holds Worldfire in a wishless sideboard). A deck this misses still
// receives the credit in play (the lock check is general, USER 2026-11-21); only the search's turn-edge prunes stay
// armed for it, and the batch reports any free turn such a deck receives with trait=0, as a hole in this list.
bool GoldFishRunner::DeckMayLockOpponent(const Decklist& deck)
{
    // MTG_FREE_TURN_SIRE (DEFAULT ON; =0 takes Sire of Insanity out of the trait). USER 2026-11-22: "Sire of
    // Insanity I suppose is a bit messy because that is the closest to locking them when it shouldn't. In the face
    // of that card you would drop all permanents you can on the field, but the opponent has no ability to do so."
    // and then: "That is why it is in the list, because some decks literally lose to the card." / "(and it
    // protects your board)". So it stays IN; MTG_FREE_TURN_SIRE_FAIR (core/FreeTurns.h) is the fairness check.
    static const bool sire_env = EnvOn("MTG_FREE_TURN_SIRE", true);
    const bool sire_in = heurarm::Flag(heurarm::FREE_TURN_SIRE, sire_env);   // per-job arm (one pooled A/B batch)
    auto locks = [sire_in](const std::vector<Card>& zone) {
        for (const Card& c : zone)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (def == nullptr) { continue; }
            const CardParams& p = def->params;
            if (p.exile_all_permanents_hands_graveyards || p.annihilator > 0
                || (sire_in && p.endstep_each_player_discards_hand)
                || p.upkeep_shrine_discard > 0
                || p.etb_destroy_artifact_enchantment_land || p.sac_outlet_destroy_nonbasic_land
                || p.saga_ch3_gain_control_opp_permanent || p.cast_trigger_destroy_target_permanents > 0
                || p.etb_exile_target_permanent > 0 || p.dies_exile_target_permanent > 0    // Ashen Rider (B4)
                || p.opponents_cant_cast_chosen_color                                         // Iona (Wild Pair)
                // Last Stand's wish sideboard (2026-12-24, the same USER 2b ruling): Qasali Pridemage's self-sac
                // destroy (an artifact land), Decimate's land slot, Merciless Eviction's artifacts mode (a mass
                // removal of artifact lands).
                || p.sac_outlet_destroy_artifact_enchantment || p.destroy_target_artifact_creature_enchantment_land
                || p.modal_exile_all_card_type
                // Last Stand's lock pieces (USER 2026-12-24: "Yes, that makes sense, though they will fall short a good
                // chunk of the time, particularly Global Ruin which only wipes when the opponent has lands that are
                // none of the basic land types."): Mind Sludge can strip every nonland card from the opponent's hand
                // (N = our Swamps), Global Ruin every land of a typeless-land board.
                || !p.discard_target_player_per_land_subtype.empty() || p.each_player_keeps_one_land_per_basic_type
                || p.destroy_all_artifacts_creatures_lands || p.each_player_sacrifices_lands > 0)
            { return true; }
            // Venser, the Sojourner's -8 emblem exiles a permanent per spell -- the opponent's lands included.
            for (const auto& ab : p.loyalty_abilities)
            { if (ab.effect == "emblem_spell_cast_exile_target") { return true; } }
            for (const CardParams::LoyaltyAbilityParam& ab : p.loyalty_abilities)
            {
                if (ab.effect == "destroy_all_lands_target_player" || ab.effect == "exile_target_permanent"
                    || ab.effect == "target_player_exiles_hand_card" || ab.effect == "each_player_discards_one"
                    || ab.effect == "exile_library_shuffle_hand_in" || ab.effect == "separate_piles_target_player_sacrifices"
                    || ab.effect == "draw_then_opponents_exile_hand_or_permanent"
                    || ab.effect == "destroy_target_noncreature_permanent"
                    || ab.effect == "damage_target_player_discard_sacrifice")
                { return true; }
            }
        }
        return false;
    };
    return locks(deck.mainboard) || (DeckWishesFromSideboard(deck) && locks(deck.sideboard));
}

// THE REACHABLE-LOCK CERTIFICATE'S PRECONDITION (freeturn::FreeTurnMayFollow, MTG_FREE_TURN_REACH; fourth pass). The
// certificate reads the opponent's HAND at a search node and trusts that the rest of our turn leaves it alone (only
// its own draws append to it). That holds unless the deck holds a card that reaches the opponent's hand or library:
//   Worldfire (exile_all_permanents_hands_graveyards: exiles the hand), Sire of Insanity (endstep_each_player_discards_hand,
//   in the trait or not -- it discards at every end step), and every DeckTouchesOpponentZones card (mill, forced draw,
//   the opponent-target loot that discards from its hand). Main deck, plus the sideboard a main-deck wish can fetch.
//   MTG_FREE_TURN_REACH_AUDIT checks both halves in play.
//
// TWO MASS-LOCK CARDS ARE CERTIFIED (Keep Mana cost work, 2026-12-03; they used to be excluded as "never certified").
// Neither reaches the opponent's HAND, which is all the certificate reads, and neither acts during the opponent's turn:
//   * annihilator (Emrakul 6, Kozilek 4, Ulamog the Infinite Gyre 4): the opponent sacrifices PERMANENTS when OUR
//     creature attacks (ApplyAnnihilator), i.e. on one of our turns -- extra turns included -- and never touches its
//     hand. The certificate's argument ("our removals act on the battlefield, which its land drop refills") covers a
//     mass removal exactly as it covers a single-target one: however many lands it strips on our turn, the sure land
//     in hand is dropped on the opponent's coming turn and is still there when that turn ends (no annihilator trigger
//     can happen inside the opponent's turn), so the head ends it controlling a land and holding a nonland.
//   * attack_exile_defender_top (Ulamog, the Ceaseless Hunger): exiles from the opponent's LIBRARY only. The
//     certificate does not read the library (the hand changes only by its own draws, appended at the right, its land
//     drop and its cleanup -- the library decides WHICH card is appended, never whether the sure land and the nonland
//     already held stay put). An emptied library is a same-turn deck-out win, and opponent_decked makes
//     FreeTurnMayFollow false for good -- both "no free turn".
// So these two widen the set of decks the certificate serves without changing what it claims. Sire of Insanity
// (discards the hand at an end step, possibly the opponent's) and Worldfire (exiles the hand) stay out.
// THE TWO LAND WIPES ARE CERTIFIED TOO (Curses 2026-12-24), by the same argument and with no code change:
//   * Jokulhaups (destroy_all_artifacts_creatures_lands) and Wildfire (each_player_sacrifices_lands) are SORCERIES:
//     they resolve on one of our turns, act on the BATTLEFIELD only (lands, creatures, artifacts; Wildfire's damage
//     on creatures), and never touch the opponent's hand or library. However many lands they strip, the sure land in
//     hand is dropped on the opponent's coming turn and is still there when that turn ends, so the head ends it
//     controlling a land and holding a nonland -- exactly the annihilator case above. Neither is a DeckTouchesOpponentZones
//     card, so DeckLockNeedsLandStrip needs no edit; MTG_FREE_TURN_REACH_AUDIT checks both halves in play.
bool GoldFishRunner::DeckLockNeedsLandStrip(const Decklist& deck)
{
    if (DeckTouchesOpponentZones(deck, /*library_exile_attack=*/false)) { return false; }
    auto touches = [](const std::vector<Card>& zone) {
        for (const Card& c : zone)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (def == nullptr) { return true; }   // unknown card: no claim
            const CardParams& p = def->params;
            if (p.exile_all_permanents_hands_graveyards || p.endstep_each_player_discards_hand)
            { return true; }
            // A "target player discards" spell (Hymn to Tourach, Thoughtseize, Mind Sludge; 2026-12-24) and a kicked
            // "target opponent discards" ETB reach the opponent's HAND during our turn, which the certificate trusts.
            if (p.discard_target_player_random > 0 || p.discard_target_player_chosen_nonland > 0
                || !p.discard_target_player_per_land_subtype.empty() || p.kicked_etb_opponent_discards_random > 0)
            { return true; }
            // Planeswalkers batch C1: the loyalty effects that take a card from the opponent's HAND (Karn +4,
            // Liliana +1; Jace -12 is already out through DeckTouchesOpponentZones). Batch D: Nicol Bolas, Dragon-God +1.
            // Batch E: Nicol Bolas, Planeswalker -9 (the opponent discards seven cards). His +3 acts on the battlefield
            // only (a single-target land removal: the certificate's own case), so it stays out of this list.
            for (const CardParams::LoyaltyAbilityParam& ab : p.loyalty_abilities)
            {
                if (ab.effect == "target_player_exiles_hand_card" || ab.effect == "each_player_discards_one"
                    || ab.effect == "exile_library_shuffle_hand_in"
                    || ab.effect == "draw_then_opponents_exile_hand_or_permanent"
                    || ab.effect == "damage_target_player_discard_sacrifice")
                { return true; }
            }
        }
        return false;
    };
    return !touches(deck.mainboard) && !(DeckWishesFromSideboard(deck) && touches(deck.sideboard));
}

// THE AFTER-TURN LAND-COUNT CERTIFICATE'S PRECONDITION (freeturn::FreeTurnMayFollowAfterTurn; Flicker perf 15). The
// certificate is read after our main phases and combat, and bounds what our END STEP can still strip. It is exact only
// when an enter trigger is the deck's ONLY land-stripping route there, so every lock-trait card (the predicate of
// DeckMayLockOpponent, kept in step with it below) must be one of:
//   etb_destroy_artifact_enchantment_land (Acidic Slime): destroys one target per instance as it enters -- in the end
//     step only through an entering object (an end-step blink, Venser's delayed return), which the bound counts;
//   Venser's -8 emblem (emblem_spell_cast_exile_target): triggers only on a CAST; the certificate refuses any state
//     whose emblem is out (Player::emblem_spell_cast_exile), and goldfish play never takes the -8 (USER item 28).
// Every other lock card (annihilator, a land-destroying sacrifice outlet, a saga chapter, a cast trigger, Worldfire,
// Sire) keeps the deck out. Same zones as DeckMayLockOpponent: the main deck, plus the sideboard a wish can fetch.
bool GoldFishRunner::DeckLockIsEtbLandStripOnly(const Decklist& deck)
{
    static const bool sire_env = EnvOn("MTG_FREE_TURN_SIRE", true);
    const bool sire_in = heurarm::Flag(heurarm::FREE_TURN_SIRE, sire_env);
    auto other_lock = [sire_in](const std::vector<Card>& zone) {
        for (const Card& c : zone)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (def == nullptr) { continue; }
            const CardParams& p = def->params;
            if (p.exile_all_permanents_hands_graveyards || p.annihilator > 0
                || (sire_in && p.endstep_each_player_discards_hand)
                || p.sac_outlet_destroy_nonbasic_land
                || p.saga_ch3_gain_control_opp_permanent || p.cast_trigger_destroy_target_permanents > 0)
            { return true; }
        }
        return false;
    };
    return !other_lock(deck.mainboard) && !(DeckWishesFromSideboard(deck) && other_lock(deck.sideboard));
}

// THE POST-COMBAT NO-KILL AUDIT (GameState::deck_postcombat_cannot_kill; Flicker perf 16). The deck-level twin of the
// provider vouch DecisionProvider::PostCombatCannotKillOptIn: true when every card of the deck is
// CardDefinition::postcombat_nokill_audited (a whitelist of params / loyalty effects / templates / keywords, audited
// card by card, that cannot make an opponent lose whenever they are cast, activated or triggered). An unknown card
// (no definition) keeps the deck out. Same zones as DeckMayLockOpponent: the main deck, plus the sideboard a wish can
// fetch. An empty deck is not audited.
bool GoldFishRunner::DeckPostCombatCannotKill(const Decklist& deck)
{
    auto all_audited = [](const std::vector<Card>& zone) {
        for (const Card& c : zone)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (def == nullptr || !def->postcombat_nokill_audited) { return false; }
        }
        return true;
    };
    return !deck.mainboard.empty() && all_audited(deck.mainboard)
        && !(DeckWishesFromSideboard(deck) && !all_audited(deck.sideboard));
}

bool GoldFishRunner::DeckUsesDiverseOpponentPool(const Decklist& deck)
{
    for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
    {
        for (const Card& c : *zone)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (def && def->params.spell_exile_opponent_until_mv > 0) { return true; }
        }
    }
    return false;
}

// Card-dependency-map closure (docs/design/card-dependency-map.md, USER design 2026-08-15): a
// card's main-phase class is a consequence of the deck's dependency graph, not an intrinsic
// property. Derived mechanically from CardParams -- no per-deck hand code:
//   ENABLES      A(lifegain_to_loss) -> B gives the opponent life. An enabler must be
//                considerable in the phase of its payloads, so if any payload classifies Main1
//                the enabler pulls to Main1 (antilife: Invigorate's alt cost is a Main1 pump ->
//                Tainted Remedy / Plague Drone pull forward).
//   CAST-PAYOFF  A(verse_damage) benefits from every instant/sorcery cast AFTER it resolves,
//                so if any of those casts classify Main1 the payoff pulls to Main1 (Aria of
//                Flame before Invigorate).
// Computed to FIXPOINT because a pulled card can itself be the Main1 payload that pulls the
// next edge (Aria is both a cast-payoff and a Remedy payload). The static Main1 test mirrors
// the classifier's attack-helping classes (ClassifyMainPhase) -- the only class that is Main1
// in every state; state-dependent classes (haste creatures etc.) are deliberately not counted,
// so a pull only fires off an edge that holds in EVERY game state (a false negative keeps the
// prior classification = the narrow, safe direction for a pull).
GoldFishRunner::DependencyPulls GoldFishRunner::DeriveDependencyPulls(const Decklist& deck)
{
    auto static_main1 = [](const CardDefinition& d)
    {
        if (d.tmpl == CardTemplate::Haste || d.tmpl == CardTemplate::PumpSpell
            || d.tmpl == CardTemplate::LordEffect)                           { return true; }
        const CardParams& p = d.params;
        return p.is_equipment || p.grants_haste || p.grants_temp_haste || p.equip_grants_haste
            || p.grants_double_strike || p.team_pump_cost.has_value()
            || p.firebreathing_cost.has_value() || p.power_bonus > 0 || p.tough_bonus > 0
            || p.scales_per_matching || p.affects_all_creatures || p.domain_self_pump
            || p.power_equals_creature_count
            || p.pt_equals_snow_permanents_you_control
            || p.pt_equals_snow_permanents_on_battlefield;
    };
    // Opponent-lifegain payload of an ENABLES edge. Grove's tap drip (tap_opponent_lifegain)
    // is a land -- never classified, never Main1 -- so it cannot pull; castable payloads only.
    auto op_lifegain_payload = [](const CardParams& p)
    {
        return p.alt_lifegain_cost > 0 || p.opponent_lifegain > 0
            || p.etb_opponent_lifegain > 0 || p.controller_lifegain_equals_power;
    };

    std::vector<const CardDefinition*> defs;
    {
        std::set<std::string> seen;
        for (const Card& c : deck.mainboard)
        {
            if (!seen.insert(c.m_name).second) { continue; }
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && !d->card.IsLand()) { defs.push_back(d); }
        }
    }

    DependencyPulls pulls;
    // Main1 under the CURRENT pull state -- re-evaluated each fixpoint round.
    auto is_main1 = [&](const CardDefinition& d)
    {
        if (static_main1(d))                                    { return true; }
        if (d.params.lifegain_to_loss && pulls.enabler_main1)   { return true; }
        if (d.params.verse_damage && pulls.castpayoff_main1)    { return true; }
        return false;
    };
    bool changed = true;
    while (changed)
    {
        changed = false;
        bool has_enabler = false, has_verse = false;
        bool main1_payload = false, main1_cast = false;
        for (const CardDefinition* d : defs)
        {
            if (d->params.lifegain_to_loss) { has_enabler = true; }
            if (d->params.verse_damage)     { has_verse = true; }
            if (is_main1(*d))
            {
                if (op_lifegain_payload(d->params))                 { main1_payload = true; }
                if (d->card.IsInstant() || d->card.IsSorcery())     { main1_cast = true; }
            }
        }
        if (!pulls.enabler_main1 && has_enabler && main1_payload)
        {
            pulls.enabler_main1 = true;
            changed = true;
        }
        if (!pulls.castpayoff_main1 && has_verse && main1_cast)
        {
            pulls.castpayoff_main1 = true;
            changed = true;
        }
    }
    return pulls;
}
// WHICH PROJECTION of a graveyard can this deck observe? The deck-level half of EOT dominance's
// graveyard axis (docs/design/eot-dominance-pruning.md); the other half is the learned model's
// feature check in ai/Dominance.h.
//
// This returns a MASK, not a bool, because what makes a graveyard matter is the TYPE of cards in it
// (USER, 2026-08-15: "is there Throes of Chaos (retrace) in TH, or fetchlands (for DRS) in
// fivecolour?"). Treasure Hunt can only ever read its RETRACE cards; Deathrite can only ever read
// COUNTS of lands / instants-or-sorceries / creatures. Everything else in those graveyards is
// unobservable, so dominance folds only the selected projection and two graveyards differing solely
// in unread cards still compare equal.
//
// SOUNDNESS-CRITICAL and must stay complete: a reader with no bit is one dominance cannot see, and
// that drops reachable lines. Rebuilt 2026-08-15 from an ENGINE-side audit of every site that reads
// graveyard contents, not from the gy_* param names -- the name-based version missed three of these
// (marked). `graveyard_replace_shuffle_library` (Progenitus) is deliberately absent: it replaces the
// trip TO the graveyard and never reads its contents.
std::uint32_t GoldFishRunner::DeckGraveyardReaders(const Decklist& deck)
{
    std::uint32_t m = GyR_None;
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
        if (!def) { return 0xFFFFFFFFu; }          // unknown card -> observe everything (fail closed)
        const CardParams& p = def->params;

        // Castable from the graveyard: retrace, and FLASHBACK (Lingering Souls, Faithless Looting,
        // Mystic Retrieval) -- missing until 2026-11-13 (Spirits integrator B), so a state holding a
        // flashback card in the graveyard shared its key with one where it was already exiled.
        if (p.retrace || p.flashback_cost)  { m |= GyR_RetraceNames; }
        if (p.gy_self_power_bonus > 0
            || p.ritual_float_gy_self_bonus) { m |= GyR_SelfCopyNames; } // per-copy-of-this-name counts
        // Deathrite Shaman: all three abilities are fungible WITHIN a type filter (deterministic
        // first-match pick), so only the per-type COUNTS are observable -- which lands went to the
        // graveyard never matters, only how many did.
        if (p.gy_land_exile_mana
            || p.gy_exile_instant_sorcery_drain > 0
            || p.gy_exile_creature_lifegain > 0) { m |= GyR_TypeCounts; }
        // Regrowth returns ANY card, so nothing about the zone is unobservable. Garth can conjure
        // Regrowth (and Black Lotus, a sac-for-mana source -> colour demand).
        if (p.return_target_from_graveyard)  { m |= GyR_AllNames; }
        // A graveyard-zone TUTOR (Auroral Procession, Reborn Hope, Mystic Retrieval, Treasured Find; 2026-12-24): the
        // searched Plan::tutor_choice ranks the live graveyard, so which cards sit there is observable. AllNames is
        // the safe superset for the typed / coloured filters too. The wish-reachable sideboard is scanned below.
        if (p.tutor_from_graveyard && p.tutor_to_hand) { m |= GyR_AllNames; }
        if (p.garth_copy_ability)            { m |= GyR_AllNames | GyR_ColorDemand; }
        // -- MISSED CLASS 1: nested in a loyalty ability rather than a gy_* param. Jared Carthalion
        // -6 returns the highest-MV MULTICOLORED card, and its all-colors rider makes Treasures
        // (a sac-for-mana source -> the colour-demand scan below).
        for (const CardParams::LoyaltyAbilityParam& la : p.loyalty_abilities)
        {
            if (la.effect == "regrow_multicolored") { m |= GyR_MulticolorNames | GyR_ColorDemand; }
            // Kaya, Orzhov Usurper (Planeswalkers batch C1, 2026-12-24). +1 reads EITHER graveyard's creature / noncreature
            // CARD counts (tokens excluded) and moves cards to exile, and -5 reads the cards a player OWNS in exile. All
            // names, both graveyards: GyR_TypeCounts counts a creature TOKEN in the graveyard as a creature card and has
            // no noncreature-total, and GyR_GraveyardSize counts only OUR number band (the opponent's cards are
            // 100000+). With every graveyard name folded, the opponent's owned-exile count is IMPLIED by the folded
            // zones (its dealt cards = hand (size + names) + battlefield + graveyard + library, the library folded
            // card by card whenever one of our effects moves it -- DeckTouchesOpponentZones), so the exile zone itself
            // needs no fold; our own owned-exile count matters only to a self-targeted -5 (pruned autonomously).
            if (la.effect == "exile_from_single_graveyard_gain_if_creature"
                || la.effect == "damage_target_player_owned_exile_gain") { m |= GyR_AllNames; }
        }
        // -- MISSED CLASS 2: the Land's Edge definition lookup falls through hand -> library ->
        // GRAVEYARD (DecisionProviders.cpp), so a graveyard copy can decide the extra-lethal model.
        if (p.discard_land_damage > 0)       { m |= GyR_LandsEdgeNames; }
        // -- MISSED CLASS 3: ChosenFloatColorCandidates sums coloured pips over NONLAND graveyard
        // cards for any deck with a sac-for-mana source or an Apex-style impulse cast.
        // `creates_treasures` counts because the Treasure Token IS such a source and is NOT in the
        // decklist to be scanned -- which is how mirrorwing reaches this path.
        if (p.sac_for_mana_amount > 0 || p.creates_treasures > 0 || p.etb_creates_treasures > 0
            || p.impulse_exile > 0)
        { m |= GyR_ColorDemand; }
        // DESCEND (The Mycotyrant). The first reader of the graveyard's SHAPE rather than its
        // contents -- "how many permanent cards arrived this turn" -- so it needs its own bit even
        // though no name, type count or pip is ever observed. This bit IS the gate for the whole
        // feature: it is what folds the shape into both state keys, and no separate
        // deck_has_descend_readers stamp exists.
        if (p.endstep_tokens_equal_descend)  { m |= GyR_DescendCount; }
        // Haven of the Spirit Dragon / Haunted Fengraf: a graveyard-return ability reads the
        // graveyard's CREATURE cards (see GyR_CreatureNames). MISSED CLASS 5, closed 2026-10-15.
        if (p.gy_return_cost.has_value())
        {
            // Lord of the Undead can return any Zombie card, including a tribal
            // noncreature card. Preserve exact names for subtype-filtered returns.
            m |= p.gy_return_requires_subtype.empty() ? GyR_CreatureNames : GyR_AllNames;
        }
        if (p.pharika_exile_cost.has_value()) { m |= GyR_BothCreatureNames; }
        if (p.gy_exile_creature_zombie_cost.has_value()) { m |= GyR_BothCreatureNames; }
        if (p.gy_self_return_battlefield_cost.has_value()) { m |= GyR_CreatureNames; }
        if (!p.gy_self_cast_requires_control_subtype.empty()) { m |= GyR_GyCastNames; }
        // Forge Anew: the ETB returns a graveyard EQUIPMENT card (see GyR_EquipmentNames).
        if (p.etb_return_equipment_from_gy)  { m |= GyR_EquipmentNames; }
        // Bloodghast: a GRAVEYARD landfall watcher -- whether a copy sits in our graveyard decides
        // whether the next land returns it (see GyR_GyLandfallNames).
        if (p.landfall_return_self_from_gy)  { m |= GyR_GyLandfallNames; }
        // UNEARTH (Hellspark Elemental): a graveyard copy is an activation the next main phase can take,
        // so WHICH creature cards sit in our graveyard is observable. Unearth exists only on creature
        // cards, so the creature-name projection (a superset) covers it -- coarser would be unsound.
        if (p.unearth_cost.has_value())      { m |= GyR_CreatureNames; }
        // THUNDERKIN AWAKENER: the attack trigger returns a graveyard <subtype> CREATURE card, so WHICH
        // creature cards sit in our graveyard decides what the next attack can return -- the creature-name
        // projection (a superset of its targets) covers it.
        if (p.attack_trigger_reanimate)      { m |= GyR_CreatureNames; }
        // Lurrus of the Dream-Den: a graveyard CAST permission reads which permanent cards sit in our
        // graveyard (see GyR_GyCastNames -- also the deck gate of every Lurrus site).
        if (p.gy_cast_permanent_max_mv > 0)  { m |= GyR_GyCastNames; }
        // Delve (Treasure Cruise / Dig Through Time): the cast's price reads the graveyard's nontoken COUNT.
        if (p.delve)                         { m |= GyR_GraveyardSize; }
        // Krovikan Horror: the graveyard-ORDER reader (see GyR_GraveyardOrder). It is also a creature card that returns
        // from the graveyard, so which creature cards sit there is observable too.
        if (p.endstep_return_self_gy_if_creature_above) { m |= GyR_GraveyardOrder | GyR_CreatureNames; }
        // Squee, Goblin Nabob / Master of Death: an upkeep self-return from the graveyard -- which creature cards sit in
        // our graveyard decides the next upkeep's returns (the creature-name projection is a superset).
        if (p.upkeep_return_self_gy_to_hand) { m |= GyR_CreatureNames; }
    }
    // Timeless Witness (Prevent Damage, 2026-09-27): its ETB returns ANY card from the graveyard and
    // Eternalize reads its own copy there. It is a SIDEBOARD card (reached by Living Wish), and the
    // mainboard loop above never sees the sideboard -- so these two params are scanned there too.
    // Only these two: widening the whole scan to every deck's sideboard would move other decks.
    for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
    {
        for (const Card& c : *zone)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (!def) { continue; }
            if (def->params.etb_return_gy_to_hand)        { m |= GyR_AllNames; }
            if (def->params.eternalize_cost.has_value())  { m |= GyR_SelfCopyNames; }
        }
    }
    // A WISH-reachable sideboard regrowth (Treasured Find via Glittering Wish; Bruna's Auroral Procession / Reborn
    // Hope via Glittering Wish; 2026-12-24): reachable only when a main-deck wish fetches from the sideboard
    // (the DeckMayLockOpponent shape), so a wishless sideboard keeps its deck's exact key.
    if (DeckWishesFromSideboard(deck))
    {
        for (const Card& c : deck.sideboard)
        {
            const CardDefinition* def = CardDatabase::Instance().LookupCached(c);
            if (def && def->params.tutor_from_graveyard && def->params.tutor_to_hand) { m |= GyR_AllNames; }
        }
    }
    // MISSED CLASS 4 (a learned model branching on graveyard_size) is NOT here: it is a per-GAME
    // property of the attached model rather than of the decklist, and it observes only the SIZE, so
    // dominance checks it directly (ai/Dominance.h).
    return m;
}

// ---- Card numbering --------------------------------------------------------

// Assigns stable integer IDs to each card copy in the deck.
// Cards are sorted alphabetically by name; copies of the same name get
// consecutive numbers (e.g. 4x Lightning Bolt → 1,2,3,4).
std::map<std::string, std::vector<int>> GoldFishRunner::BuildCardNumbering(const Decklist& deck)
{
    std::set<std::string> unique_names;
    for (const Card& c : deck.mainboard) { unique_names.insert(c.m_name); }

    std::map<std::string, std::vector<int>> numbering;
    int next = 1;
    for (const std::string& name : unique_names)
    {
        int count = 0;
        for (const Card& c : deck.mainboard) { if (c.m_name == name) { ++count; } }
        for (int i = 0; i < count; ++i) { numbering[name].push_back(next++); }
    }
    return numbering;
}

// Assigns m_number to each card in the shuffled library based on the numbering map.
// Copies are numbered in the order they appear after shuffling.
void GoldFishRunner::AssignCardNumbers(GameState& state,
                                       const std::map<std::string, std::vector<int>>& numbering)
{
    std::map<std::string, int> copy_index;
    // RawAt, not iteration: this is the walk that ASSIGNS the numbers the index-carry mask is keyed
    // on, and it runs on a still-unshuffled library before the game exists. Recording it would
    // MarkAll every single game and permanently saturate the mask -- the carry would report "every
    // card accessible" before turn 1. See Library::RawAt's setup-only note.
    Library& lib = state.players[0].library;
    for (std::size_t li = 0, ln = lib.size(); li < ln; ++li)
    {
        Card& c = lib.RawAt(li);
        int idx = copy_index[c.m_name]++;
        auto it = numbering.find(c.m_name);
        if (it != numbering.end() && idx < static_cast<int>(it->second.size()))
        {
            c.m_number = it->second[idx];
        }
    }
}

// ---- Opponent spawn pattern ------------------------------------------------

// 10-game repeating cycle of passive opponent board states.
// Creatures are added to the opponent's side at the scheduled turn; they never
// attack or block — their purpose is to provide targets for creature-targeting spells.
void GoldFishRunner::PopulateOpponentSpawns(GameState& state, int game_index)
{
    // Each row is one slot in the 10-game cycle.
    // Format: { turn, power, toughness }
    static const std::vector<std::vector<OpponentSpawn>> PATTERNS = {
        {},                                                           // 0: pure goldfish
        {},                                                           // 1: pure goldfish
        {{1,1,1},{1,1,1},{2,1,1},{2,1,1},{3,1,1},{3,1,1}},           // 2: weenie swarm
        {{1,2,2},{2,2,2},{3,2,2}},                                    // 3: midrange board
        {{1,1,1}},                                                    // 4: single 1/1
        {{1,2,2}},                                                    // 5: single 2/2
        {{1,3,3}},                                                    // 6: single 3/3
        {{3,4,4}},                                                    // 7: 4/4 on T3
        // 8: a 6/6 wall entering AHEAD of a 1/1 (both on T3). The 6/6 is first in board order and
        // un-killable by any single burn (Blood 2 / Bolt-Blaze 3), so it exercises Searing Blood's
        // targeting: the naive first-creature pick whiffs on the 6/6 (no death trigger), while
        // FindBurnKillTarget correctly hits the 1/1 for the 3-to-face rider. (Goldfish creatures
        // never block/attack, so P/T-per-turn realism is moot -- these are pure burn/removal targets.)
        {{3,6,6},{3,1,1}},
        {{1,1,1},{2,1,1},{3,2,2}},                                    // 9: small + small + mid
    };

    // PATTERNS is a program-lifetime static, so the GameState (and all its search deep copies)
    // can hold a non-owning pointer into it instead of copying the vector per node.
    state.opponent_spawns = &PATTERNS[game_index % 10];
}

// ---- Run ID ----------------------------------------------------------------

static std::string MakeRunId(uint64_t base_seed)
{
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tm_buf{};
#ifdef _WIN32
    localtime_s(&tm_buf, &t);
#else
    localtime_r(&t, &tm_buf);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_buf, "%Y%m%d_%H%M%S") << "_" << base_seed;
    return oss.str();
}

// ---- Disk cleanup ----------------------------------------------------------

// Deletes the oldest run-file groups from log_dir until total size <= max_bytes.
// Files are grouped by their "run_<runId>_" prefix; oldest prefix = deleted first.
static void CleanupLogs(const std::filesystem::path& log_dir,
                         uintmax_t max_bytes)
{
    if (!std::filesystem::exists(log_dir)) { return; }

    // Calculate total size and collect prefix → [paths] map
    std::map<std::string, std::vector<std::filesystem::path>> runs;
    uintmax_t total = 0;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator(log_dir))
    {
        if (!entry.is_regular_file()) { continue; }
        std::string fname = entry.path().filename().string();
        // Extract prefix: "run_<runId>_" up to the second underscore after "run_"
        std::string prefix;
        if (fname.rfind("run_", 0) == 0)
        {
            // Find the last underscore segment ("_game_N.json") and strip it
            std::string::size_type game_pos = fname.rfind("_game_");
            prefix = (game_pos != std::string::npos) ? fname.substr(0, game_pos) : fname;
        }
        runs[prefix].push_back(entry.path());
        total += entry.file_size();
    }

    if (total <= max_bytes) { return; }

    // Delete oldest groups (lexicographic = chronological since runId starts with timestamp)
    for (std::pair<const std::string, std::vector<std::filesystem::path>>& kv : runs)
    {
        if (total <= max_bytes) { break; }
        for (const std::filesystem::path& p : kv.second)
        {
            total -= std::filesystem::file_size(p);
            std::filesystem::remove(p);
        }
    }
}

// ============================================================
// Public API
// ============================================================

RunResult GoldFishRunner::Run(const Decklist& deck, int num_games, uint64_t base_seed,
                               int max_turns, const MulliganProfile& profile,
                               const std::filesystem::path& log_dir, int base_game_index,
                               int lookahead_depth, int timeout_ms, int num_threads,
                               int forced_mull_count, std::vector<int> forced_bottom)
{
    const bool forced = forced_mull_count >= 0;
    int requested = num_threads;
    num_threads = concurrency_util::ResolveWorkerThreads(num_threads);
    num_threads = std::min(num_threads, num_games);
    concurrency_util::LogWorkerThreads(std::cerr, "goldfish", requested, num_threads);

    // The search budget is now a deterministic work-unit count (virtual ms), not a
    // wall-clock deadline, so it is thread-invariant by construction: each decision
    // does the same amount of work regardless of how many threads contend for the
    // CPU. The old per-thread timeout scaling (a band-aid for wall-clock starvation
    // under parallel load, and itself a source of nondeterminism) is therefore gone.
    int per_thread_timeout = timeout_ms;

    RunResult result;
    result.seed         = base_seed;
    result.games_played = num_games;
    result.win_turns.resize(num_games, -1);
    result.inf_life_turn.resize(num_games, -1);
    std::vector<int> free_n(static_cast<std::size_t>(std::max(0, num_games)), 0);    // informational (RunResult)
    std::vector<int> extra_n(static_cast<std::size_t>(std::max(0, num_games)), 0);

    // Detect once whether this deck's second main is relevant (e.g. spectacle
    // finishers cast after combat). All worker AIs get the same setting.
    const bool needs_second_main = DeckUsesSecondMain(deck);

    const bool logging = !log_dir.empty();
    std::map<std::string, std::vector<int>> numbering;
    std::string run_id;

    if (logging)
    {
        std::filesystem::create_directories(log_dir);
        run_id    = MakeRunId(base_seed);
    }
    // Card numbering is needed for logging AND for forced bottoming (bottoms by card m_number).
    if (logging || forced)
    {
        numbering = BuildCardNumbering(deck);
    }

    // Dynamic self-scheduling: rather than statically partitioning games into
    // contiguous per-thread chunks (which leaves a single thread grinding the tail
    // alone whenever a slow game lands late in its chunk), every worker pulls the
    // next game index from a shared atomic counter as soon as it finishes one. All
    // cores stay busy until fewer games remain than there are threads, so the tail
    // is bounded by one slow game per core instead of a whole chunk. This is
    // lossless and deterministic: each game gi is fully independent and indexed by
    // gi (seed = base_seed + gi), so which thread runs it cannot change the result.
    std::vector<std::thread> threads;
    threads.reserve(num_threads);

    std::atomic<int> next_game{0};
    std::vector<std::atomic<int>> running(static_cast<std::size_t>(num_threads));
    for (auto& slot : running) { slot.store(-1, std::memory_order_relaxed); }
    membudget::SetCapContext([&]()
    {
        std::string out = "[rss-cap]   goldfish games dispatched="
                        + std::to_string(std::min(next_game.load(std::memory_order_relaxed), num_games))
                        + "/" + std::to_string(num_games) + "\n";
        for (int t = 0; t < num_threads; ++t)
        {
            const int gi = running[static_cast<std::size_t>(t)].load(std::memory_order_acquire);
            if (gi >= 0)
            { out += "[rss-cap]   in flight: gi=" + std::to_string(base_game_index + gi) + "\n"; }
        }
        return out;
    });

    for (int t = 0; t < num_threads; ++t)
    {
        threads.emplace_back([&, t]()
        {
            AIEngine   ai(profile, lookahead_depth, per_thread_timeout);
            ai.SetSearchPostCombat(needs_second_main);
            if (forced) { ai.SetForcedMulligan(forced_mull_count, forced_bottom); }
            GameEngine engine(ai);

            for (;;)
            {
                int gi = next_game.fetch_add(1, std::memory_order_relaxed);
                if (gi >= num_games) { break; }
                running[static_cast<std::size_t>(t)].store(gi, std::memory_order_release);

                GameState state = SetupGame(deck, base_seed + static_cast<uint64_t>(gi),
                                            base_game_index + gi);
                GoldFishRunner::PopulateOpponentSpawns(state, base_game_index + gi);

                if (logging || forced) { AssignCardNumbers(state, numbering); }

                GameLogger logger;
                if (logging)
                {
                    logger.StartGame(run_id, gi, "d1",
                                     base_seed + static_cast<uint64_t>(gi), numbering);
                    engine.SetLogger(&logger);
                }

                PROF_RESET_GAME();
                // Slow-game capture (diagnostic, ON by default at 30 s): time each game and stream any
                // that exceeds MTG_SLOW_GAME_MS, with the seed + index that fully reproduce it. Mirrors
                // the keep generator's MTG_KEEP_SLOW_MS. Without this a degenerate game is INVISIBLE --
                // the FiveColour Stage-4 atom presented as "the analyzer is hung" for 3.4 h because
                // nothing in a Release build reports per-game time (the PROF_RECORD_GAME below is
                // #ifdef MTG_PROFILE, i.e. a separate instrumented build). 30 s is far above any healthy
                // goldfish game, so a quiet stream means no degenerate games. MTG_SLOW_GAME_MS is a
                // LOWER-ONLY override, clamped into [1, 30000]: 0 and out-of-range values leave the baked
                // default rather than disabling the detector. A silent run that turns out to have been
                // crawling teaches nothing, which is the whole reason this exists -- so there is no off
                // switch (same rule as the keep generator's, docs/design/keepgen-no-off-switches.md).
                // One steady_clock read per game is the only overhead, and nothing here feeds a decision
                // -> byte-identical.
                static const long long s_slow_game_ms = []{
                    constexpr long long kDefault = 30000LL;
                    const char* s = std::getenv("MTG_SLOW_GAME_MS");
                    if (!s || !*s) { return kDefault; }
                    const long long raw = std::atoll(s);
                    return (raw <= 0) ? kDefault : std::min(raw, kDefault); }();
                std::chrono::steady_clock::time_point game_t0 = std::chrono::steady_clock::now();
#ifdef MTG_PROFILE
                std::chrono::steady_clock::time_point prof_t0 = std::chrono::steady_clock::now();
#endif
                // Arm the per-game work meter DISARMED (limit 0), exactly as the analyzer's scoring
                // rollout does. The meter's own contract is that "every entry point pairs
                // Begin/End", and this path never did -- so `t_used` accumulated across every game
                // on the thread. Nothing branches on it here (a ceiling is never armed on this
                // path, so `Abandoned()` cannot become true and play is byte-identical), but two
                // REPORTS read it and were wrong by the running total: MTG_DECISION_PROGRESS's
                // `game_work=`, and the per-game units printed below.
                gamework::Begin(0);
                int win_turn = engine.RunGame(state, max_turns);
                const long long g_units = gamework::Used();
                gamework::End();
#ifdef MTG_PROFILE
                double game_ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - prof_t0).count();
                PROF_RECORD_GAME(gi, game_ms);
#endif
                {
                    const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - game_t0).count();
                    if (ms >= s_slow_game_ms)
                    {
                        // The replay seed is base_seed + gi, NOT base_seed: SetupGame above shuffles
                        // on base_seed + gi while PopulateOpponentSpawns uses base_game_index + gi,
                        // so a single-game replay needs --seed (base_seed+gi) --game-index gi (which
                        // then runs loop index 0 against that same shuffle + spawn pattern). Same
                        // convention as the "Unwon games" repro list in main.cpp. Printing the bare
                        // base_seed silently replays game 0 instead. gi= / --game-index carry the
                        // GLOBAL index (base_game_index + gi), matching the batch path's twin: a
                        // `--seed S --game-index 13 --games 1` run used to print `--game-index 0`,
                        // whose replay draws a different opponent spawn pattern (PATTERNS[gi % 10]).
                        // The log FILE name keeps the local index on purpose -- tools key it with the
                        // run's base seed (<base_seed>_game_<local gi>, see mw_libation_setups.py).
                        // units= alongside ms=, for the reason spelled out at the batch path's twin
                        // of this line: ms is wall on a shared box and cannot carry an A/B, units is
                        // the deterministic work meter, and the RATIO of the two is the per-unit
                        // cost the virtual-ms budget assumes is constant.
                        std::fprintf(stderr,
                            "[goldfish] SLOW-GAME %lldms  gi=%d wt=%d units=%lld  repro: --seed %llu "
                            "--game-index %d --games 1\n",
                            ms, base_game_index + gi, win_turn, g_units,
                            static_cast<unsigned long long>(base_seed + static_cast<uint64_t>(gi)),
                            base_game_index + gi);
                        std::fflush(stderr);
                    }
                }
                result.win_turns[gi]     = win_turn;
                result.inf_life_turn[gi] = state.inf_life_turn;
                free_n[static_cast<std::size_t>(gi)]  = state.free_turns_taken;
                extra_n[static_cast<std::size_t>(gi)] = state.extra_turns_taken;
                running[static_cast<std::size_t>(t)].store(-1, std::memory_order_release);
                // Diagnostic (MTG_DUMP_WINS, inert by default): per-game win turn, for
                // per-game A/B diffs between builds (e.g. `join` two runs to find the
                // games a change moved). Single-thread for ordered output. ilt= is the turn
                // the infinite-life loop was proven (absent = never went infinite; a win is
                // always a kill/deck-out) so per-game diffs can attribute a moved game to
                // the loop.
                static const bool s_dump_wins = EnvOn("MTG_DUMP_WINS");
                if (s_dump_wins)
                {
                    if (state.inf_life_turn >= 0)
                    { std::fprintf(stderr, "[win] gi=%d wt=%d ilt=%d\n", gi, win_turn,
                                   state.inf_life_turn); }
                    else
                    { std::fprintf(stderr, "[win] gi=%d wt=%d\n", gi, win_turn); }
                }

                if (logging)
                {
                    engine.SetLogger(nullptr);
                    logger.EndGame(win_turn);
                    std::filesystem::path log_path =
                        log_dir / (run_id + "_game_" + std::to_string(gi) + ".json");
                    logger.WriteToFile(log_path);
                }
            }
            PROF_FLUSH_THREAD();
        });
    }

    for (std::thread& th : threads) { th.join(); }
    membudget::SetCapContext({});

    long long sum = 0;
    for (int t : result.win_turns)
    {
        if (t > 0) { ++result.games_won; sum += t; }
    }
    if (result.games_won > 0)
    {
        result.average_win_turn = static_cast<double>(sum) / result.games_won;
    }
    result.avg_turns = ComputeAvgTurns(result.win_turns, max_turns);
    for (int t : result.inf_life_turn) { if (t >= 0) { ++result.games_inf_life; } }
    for (int n : free_n)  { result.free_turns_total  += n; }
    for (int n : extra_n) { result.extra_turns_total += n; }

    if (logging)
    {
        constexpr uintmax_t MAX_LOG_BYTES = 500ULL * 1024 * 1024; // 500 MB
        CleanupLogs(log_dir, MAX_LOG_BYTES);
    }

    return result;
}

// ---- CRN across decklists: a supplied, inherited card numbering --------------
//
// MTG_DECK_NUMBERING=<numbering.json>  ->  {"Card Name": [n1, n2, ...], ...}
// Value-carrying, so it keeps the raw getenv+parse form (coding-conventions rule 3).
// Unset / "0" / empty -> OFF -> every path below is byte-identical.
//
// The problem. Comparing two COMBINATIONS of one card pool (4 Bolt/4 Skullcrack vs 5 Bolt/3
// Skullcrack) is normally an UNPAIRED measurement: the opening shuffle is a positional Fisher-Yates
// over deck.mainboard, so changing a count re-permutes the whole game and the two arms share nothing
// but the seed. Measured on burn (5000 games, d5): a naive count edit leaves only 76.2% of games on
// the same win turn, sd(diff)=0.592 -> ~3,500 games to resolve a 0.03t effect, vs 215 when aligned.
//
// The engine deliberately does NOT compute the numbering. Correspondence between two decklists is a
// property of the EDIT that produced one from the other, which only the caller knows; the rule is
// "a replacement INHERITS the number of the card it replaced, and nothing is ever renumbered". So
// the driver derives the map from base+edits and the engine simply applies it, pre-shuffle, and then
// orders the opening library by those stable identities (Library::ShuffleByKey) rather than by
// position. Every unchanged card then keeps its sort key -> the two decks share one key order, and
// the replaced slot swaps identity IN PLACE.
//
// Why inheritance and not a name-union (.claude/skills/mtg-ai.md's scheme, never implemented):
// a union numbers by NAME, so a swap deletes two numbers and inserts two others at their own keyed
// ranks, shifting everything in between. Measured on slivers: 80.3% of games identical vs 93.3% for
// in-place. remove+add is NOT the same operation as replace, and must not be "simplified" into it.
//
// Requirements on the map: numbers unique within a game (ShuffleByKey's total order is (key,
// m_number)) and NON-ZERO (0 is the unnumbered sentinel -- all-zero is what once made the batch's
// reshuffle a silent no-op). Contiguity is NOT required: m_number is never an array index anywhere,
// only an equality-compared per-copy identity, so holes and out-of-range values are fine.
//
// This is a COMPARISON mode, not a default: it moves every opening hand, so it would invalidate all
// ground truth. Off unless asked for.
namespace
{
const std::map<std::string, std::vector<int>>* DeckNumbering()
{
    static const std::map<std::string, std::vector<int>> s_map = []
    {
        std::map<std::string, std::vector<int>> m;
        const char* e = std::getenv("MTG_DECK_NUMBERING");
        if (e == nullptr || *e == '\0' || std::string(e) == "0") { return m; }
        // Throws on a bad path/parse -- a mis-specified numbering must fail loudly, never silently
        // fall back to per-deck numbering (that would read as "comparison mode on" while measuring
        // unpaired arms, which is exactly the failure this mode exists to remove).
        std::ifstream f(e);
        if (!f) { throw std::runtime_error(std::string("MTG_DECK_NUMBERING: cannot open ") + e); }
        nlohmann::json j; f >> j;
        for (auto it = j.begin(); it != j.end(); ++it)
        { m[it.key()] = it.value().get<std::vector<int>>(); }
        if (m.empty()) { throw std::runtime_error("MTG_DECK_NUMBERING: empty numbering map"); }
        return m;
    }();
    return s_map.empty() ? nullptr : &s_map;
}
}   // namespace

// BLOOD SUN's self-guard (see StampDeckTraits). Our mainboard and sideboard only: the passive opponent's lands
// enter through opponentdeck::PlayLeftmostLandFrom, which models only their enters-tapped rules and fetch -- both
// gated there (G4) -- so the opponent's list holds no ability that could keep playing under Blood Sun.
// THE LAYER-4 LAND-TYPE GRANT SELF-GUARD (Last Stand, 2026-12-24). EffectiveProduces models a granted land as its
// printed colours UNION the granted ones, one unit per tap with no cost: exact for a PLAIN mana land (basics, shocks,
// triomes, Krosan Verge's {C}, Dryad Arbor). Granted intrinsic abilities are SEPARATE free one-mana abilities (CR
// 305.6), so a land whose printed mana is a different shape (a painland's ping, a filter, a Karoo's two-for-one, a
// storage or energy or restricted or chosen-colour source) would need per-mode modelling this union does not do.
// And an Islandize (Spreading Seas / Tide Shaper) SETS a type, whose order against an additive grant needs
// timestamps (CR 613.7) the engine does not keep. Either case is refused here, named, rather than played
// approximately (USER 2026-12-20: a fix too big for now is a HARD STOP, never a warning). A fetchland is plain in
// this sense (no printed mana); see EffectiveProducesFor for its granted-mana gap.
std::string GoldFishRunner::LandTypeGrantSelfGuard(const Decklist& deck, bool islandize)
{
    // Leyline of the Guildpact's "If this card is in your opening hand, you may begin the game with it on the
    // battlefield" (CardParams::begin_game_on_battlefield_from_opening_hand) has no pregame action in the engine
    // yet. A SIDEBOARD copy (reached only by a wish) can never be in an opening hand; a MAINBOARD copy could, so it
    // is refused by name rather than played as an ordinary card.
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d != nullptr && d->params.begin_game_on_battlefield_from_opening_hand)
        {
            return "LEYLINE: " + d->card.m_name.str() + " is in the MAINBOARD; its opening-hand 'begin the game with "
                   "it on the battlefield' is not modelled (sideboard copies are fine). Refusing to play.";
        }
    }
    if (islandize)
    {
        return "LAND-TYPE GRANT: this list holds a layer-4 land-type grantor (Prismatic Omen / Urborg / ...) AND an "
               "Islandize effect; their timestamp order (CR 613.7) is not modelled. Refusing to play.";
    }
    auto problem = [](const CardDefinition& d) -> const char*
    {
        const CardParams& p = d.params;
        if (p.fetch_land_types.size() > 0) { return nullptr; }
        if (p.produces_amount != 1)                        { return "produces_amount != 1"; }
        if (p.is_filter || p.ramp_filter || p.any_color_filter) { return "a filter"; }
        if (p.storage_land)                                { return "a storage land"; }
        if (p.tap_self_damage > 0 || p.tap_is_life_payment) { return "a painful tap"; }
        if (p.energy_per_colored_tap > 0)                  { return "an energy-gated tap"; }
        if (p.colored_creature_only || !p.mana_only_subtype.empty()) { return "restricted mana"; }
        if (p.enters_with_mana_counters > 0)               { return "mana counters"; }
        if (p.reflecting || p.domain_mana || p.mana_colors_of_graveyard_legends
            || !p.mana_colors_of_controlled_subtype.empty()) { return "a dynamic colour set"; }
        if (p.etb_choose_color)                            { return "a chosen colour"; }
        if (p.etb_bounce_land)                             { return "a Karoo"; }
        if (p.tap_opponent_lifegain > 0)                   { return "a drip tap"; }
        if (p.gy_land_exile_mana)                          { return "a graveyard-fuelled tap"; }
        if (!p.mana_per_creature_subtype.empty() || p.mana_per_creature_feeder_generic > 0 || p.mana_per_devotion
            || !p.mana_per_other_controlled_subtype.empty()) { return "a scaled tap"; }
        return nullptr;
    };
    for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
    {
        for (const Card& c : *zone)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || !d->card.IsLand()) { continue; }
            if (const char* why = problem(*d))
            {
                return std::string("LAND-TYPE GRANT: ") + d->card.m_name.str() + " has a non-plain mana ability (" + why
                     + "); a granted basic type's mana ability would need its own mode. Refusing to play.";
            }
        }
    }
    return {};
}

std::string GoldFishRunner::LandAbilityLossSelfGuard(const Decklist& deck)
{
    for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
    {
        for (const Card& c : *zone)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr || !d->card.IsLand() || d->land_ungated_ability.empty()) { continue; }
            return "[bloodsun] " + d->card.m_name.str() + " has " + d->land_ungated_ability
                 + ", an ungated land ability under Blood Sun; gate it before playing this list";
        }
    }
    return std::string{};
}

// THE PARALLAX WAVE + OPALESCENCE SWEEP stamp (lock cluster step 4, USER ruling 7; GameState::deck_has_wave_opal_sweep):
// the list holds a fade_exile_target_creature card (Parallax Wave) AND an Opalescence-param card, and the attached
// provider adopts the sweep (DecisionProvider::WaveOpalSweepRule -- a DECK rule, so it lives in the provider). Read at
// both stamp points: StampDeckTraits (the scenario harness attaches the provider first) and SetupGame after it attaches
// the provider. False whenever no provider is attached.
static void StampWaveOpalSweep(GameState& state, const Decklist& deck)
{
    bool wave = false, opal = false;
    for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
    {
        for (const Card& c : *zone)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr) { continue; }
            if (d->params.fade_exile_target_creature) { wave = true; }
            if (d->params.static_animate_other_nonaura_enchantments_mv) { opal = true; }
        }
    }
    state.deck_has_wave_opal_sweep = wave && opal && state.m_provider != nullptr && state.m_provider->WaveOpalSweepRule();
}

// DAMAGE-TO-A-PLAYER REPLACEMENT TRAITS (Wild Pair B2; scoped by B6b, the 2d "rest" review's RISK 3). Mainboard + sideboard
// (a wish can fetch one). Read by the two deck bits and by the life-total reader stamps below, so the three agree.
//   doubler   -- Gisela's damage_to_opponents_doubled: applies to every combat hit on the opponent.
//   protector -- a halver (Gisela's damage_to_self_prevent_half) or a floor (Elderscale's damage_life_floor): applies only
//                to damage dealt to ITS CONTROLLER.
//   self_dmg  -- a ROUTED damage-to-us source: a non-payment tap_self_damage source (Ancient Tomb, painlands, City of
//                Brass, the Grove drip, the Karoo float -- every unarmed own-damage site keys on it) or a card that arms
//                the damage-event model (dmg_events_armed: DealDamageEvent's to_self share is routed on an armed board;
//                the arming list is StampDeckTraits' own, repeated here). These are the ONLY sites that reach the funnel
//                (dmgev::ReplacePlayerDamage) today; other damage to us (Fastbond, Price of Progress, ...) is not routed
//                through it, so a protector never applies there and the bits need not see it (2d round-2 NIT 12, B6c).
//                ANY FUTURE FUNNEL SITE MUST ADD ITS PARAM HERE, or a protector on a deck holding only that source keeps
//                its bits clear and the funnel is skipped.
//   gift      -- a control gift (Donate's donate_own_permanent, the upkeep exchange) that can put a protector under the
//                opponent, where it would replace OUR combat damage.
// A protector with neither self_dmg nor gift is provably never applied: the bits stay clear and the floor is not a
// life-total reader (a gain can never change what a later damage event does).
struct DamageReplacementTraits
{
    bool doubler = false, protector = false, floor = false, self_dmg = false, gift = false;
    bool ProtectorLive() const { return protector && (self_dmg || gift); }
    bool Any() const { return doubler || ProtectorLive(); }
    bool ToOpponent() const { return doubler || (protector && gift); }
    // Elderscale's ongoing floor reads our life total only where a damage event to us can reach it.
    bool FloorReadsLife() const { return floor && self_dmg; }
};
static DamageReplacementTraits DamageReplacementTraitsOf(const Decklist& deck)
{
    DamageReplacementTraits t;
    for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
    {
        for (const Card& c : *zone)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr) { continue; }
            const CardParams& p = d->params;
            if (p.damage_to_opponents_doubled) { t.doubler = true; }
            if (p.damage_to_self_prevent_half) { t.protector = true; }
            if (p.damage_life_floor > 0) { t.protector = true; t.floor = true; }
            if ((p.tap_self_damage > 0 && !p.tap_is_life_payment)
                || p.noncreature_damage_lifegain || p.land_tap_damage_each_player > 0
                || p.prevent_noncombat_to_self_gain || p.lifegain_multiplier > 1 || p.lifegain_plus > 0)
            { t.self_dmg = true; }
            if (p.donate_own_permanent || p.upkeep_exchange_control_nonland) { t.gift = true; }
        }
    }
    return t;
}

// THE DOUBLER HARD STOP, deck half (Flicker items 4-6; USER 2026-12-20 -- see EnterDoublerHardStop, SpellEffects.h).
// A deck whose game can hold an enter-trigger doubler (Panharmonicon) and a card whose enter triggers are NOT reviewed
// for doubling (CardDefinition::enter_doubler_reviewed) is refused before a game is played. The cards a game can hold:
// the main deck plus the sideboard DealWishPool deals (all of it for a wish deck, the Kaheera companion otherwise).
// Tokens carry no definition of their own and copies copy a card counted here. The runtime net
// (EnterDoublerReviewNet) covers what no decklist shows (a fixture-staged card). analyze_deck.py --coverage-only
// reports the same pairing as a coverage gap.
static void EnterDoublerDeckGate(const GameState& state, const Decklist& deck)
{
    std::vector<const Card*> cards;
    for (const Card& c : deck.mainboard) { cards.push_back(&c); }
    const bool wish = GoldFishRunner::DeckWishesFromSideboard(deck);
    const bool kaheera = !deck.sideboard.empty() && KaheeraCompanionEligible(deck.mainboard);
    for (const Card& c : deck.sideboard)
    { if (wish || (kaheera && c.m_name == "Kaheera, the Orphanguard")) { cards.push_back(&c); } }
    const Card* doubler = nullptr;
    for (const Card* c : cards)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(*c);
        if (d != nullptr && d->params.enter_trigger_doubler_mask != 0) { doubler = c; break; }
    }
    if (doubler == nullptr) { return; }
    for (const Card* c : cards)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(*c);
        if (d != nullptr && !d->enter_doubler_reviewed)
        {
            EnterDoublerHardStop(state, c->m_name.str(), "this deck also holds " + doubler->m_name.str()
                                 + ", an enter-trigger doubler, and this card's enter triggers are not reviewed for "
                                 "doubling (" + d->enter_doubler_unreviewed_why + ")");
        }
    }
}

void GoldFishRunner::StampDeckTraits(GameState& state, const Decklist& deck)
{
    // Shuffle-variance instrument (see GameState::shuffle_salt): an independent salt lets the SAME
    // game_seed be replayed with different shuffle realisations. Default 0 -> SaltSeed identity ->
    // byte-identical. shuffle_salt salts mid-game shuffles only (fixed opening); the _OPENING salt
    // also varies the initial deck shuffle + mulligan reshuffles.
    // Both salts resolve per-job -> env -> 0 (see core/GameSetup.h); a whole salt ENSEMBLE
    // therefore runs in one pooled batch instead of one process per salt.
    static const uint64_t s_shuffle_salt_opening = []{ const char* e = std::getenv("MTG_SHUFFLE_SALT_OPENING"); return e ? std::strtoull(e, nullptr, 10) : 0ull; }();
    // Clairvoyance-decoupling instrument (ANALYSIS ONLY): the salt the SEARCH evaluation uses for its
    // mid-game shuffles. Defaults EQUAL to shuffle_salt (unset -> same value) so normal play is
    // byte-identical/lockstep; set it DIFFERENT to make the search plan against a reshuffle the real
    // executor will not deal (strips shuffle-decision clairvoyance). See GameState::shuffle_salt_search.
    state.shuffle_salt         = gamesetup::ShuffleSalt();
    state.shuffle_salt_opening = s_shuffle_salt_opening;
    state.shuffle_salt_search  = gamesetup::SearchShuffleSalt();
    state.deck_feeds_combat    = DeckFeedsCombat(deck);   // main-phase classifier's deck-level input
    // Aether Vial's charge ceiling (see DeckVialTargetMv). Stamped from the DECKLIST like every
    // other trait here. It used to be copied onto the state from MulliganProfile by each of the
    // fourteen callers of SetupGame, immediately after this function had run -- which meant a
    // profile belonging to a different decklist, or simply missing the key, silently overwrote the
    // truth with 0 and turned every Aether Vial in the deck into a blank. The profile no longer
    // has the field, so those fourteen lines are gone and this is the only writer.
    state.vial_target_mv       = DeckVialTargetMv(deck);
    // Structural gate for the classifier: a deck that never plays a second main must never have
    // casts deferred INTO one (defer == delete there). Stamped from the same detector the runner
    // uses to decide whether to play post-combat mains, so the two can never disagree.
    state.uses_second_main     = DeckUsesSecondMain(deck);
    // The cipher shell (Sentinel Tower's instant/sorcery count, any cipher card): arms the count and the axis gates.
    state.is_casts_this_turn = GameState::kIsCastsUntracked;
    for (const Card& c : deck.mainboard)
    {
        const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
        if (d && (d->params.cipher || d->params.instant_sorcery_cast_count_damage))
        { state.is_casts_this_turn = 0; break; }
    }
    // Moraug, Fury of Akoum (2026-10-23): extra combats and the per-attack count are only ever live in a deck
    // that runs an additional-combat landfall card or an attack-count pump. MAINBOARD ONLY, for the Jorn
    // stamp's reason below (a sideboard card cannot fire, and over-arming would split a screen's arms).
    state.deck_has_extra_combat = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && (d->params.landfall_additional_combat || d->params.attack_count_team_power)) { return true; }
        }
        return false;
    }();
    // BOAST (Usher of the Fallen, 2026-11-13): arm the per-attacker count for an attacker whose ability reads it
    // (CardParams::activate_only_if_attacked_this_turn). MAINBOARD ONLY, the Moraug reasoning above.
    state.deck_has_attack_count = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.activate_only_if_attacked_this_turn) { return true; }
        }
        return false;
    }();
    // DAMAGE-TO-A-PLAYER REPLACEMENT (Wild Pair B2: Gisela's doubling / half prevention, Elderscale Wurm's ongoing life
    // floor): mainboard + sideboard (a wish can fetch one). Gates dmgev::ReplacePlayerDamage's board walk, so a clear bit
    // proves the walk finds nothing (dead-code elimination; every other deck byte-identical).
    // SCOPED (B6b, 2d "rest" RISK 3): the two bits are stamped from DamageReplacementTraitsOf (doubler / protector /
    // damage-to-us source / control gift). A halver or floor with nothing that can damage us and nothing that can hand it
    // to the opponent is provably inert, so Stompy Surprise (Elderscale only) stamps both FALSE -- its combat loops,
    // projections, payer and prepay are byte- and cost-identical to before Wild Pair.
    {
        const DamageReplacementTraits t = DamageReplacementTraitsOf(deck);
        state.deck_has_damage_replacement     = t.Any();
        state.deck_has_opp_damage_replacement = t.ToOpponent();
    }
    // WILD PAIR (B3): the cast-from-hand enter tutor and the Dreadnought "sacrifice it unless" set -- mainboard + sideboard
    // (a wish can fetch either). Each gates its own walk / fan (GameState.h), so a clear bit proves nothing triggers.
    state.deck_has_wild_pair = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.cast_creature_enter_tutor_same_total_pt) { return true; }
            }
        }
        return false;
    }();
    state.deck_has_sac_power_etb = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.etb_sacrifice_unless_sac_total_power > 0) { return true; }
            }
        }
        return false;
    }();
    // WILD PAIR B4: Ashen Rider's enter / dies exile and Serra's Emissary's card-type choice (the champion-stream events),
    // and the Emissary's protection (the type-protection walk) -- mainboard + sideboard (a wish can fetch either).
    state.deck_has_enter_dies_choice = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (d->params.etb_exile_target_permanent > 0 || d->params.dies_exile_target_permanent > 0
                          || d->params.etb_choose_card_type_protection)) { return true; }
            }
        }
        return false;
    }();
    state.deck_has_type_protection = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.etb_choose_card_type_protection) { return true; }
            }
        }
        return false;
    }();
    // EXTRA TURNS (Emrakul, the Aeons Torn): MAINBOARD ONLY, the Moraug reasoning above -- this stamp
    // switches OFF the turn-edge prunes, a behaviour, so over-arming would split a screen's arms.
    state.deck_has_extra_turn = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && (d->params.cast_trigger_extra_turns > 0
                      || d->params.extra_turns_on_resolve > 0
                      || d->params.combat_damage_sac_merfolk_extra_turn)) { return true; }
            // Ral Zarek -7 (Planeswalkers batch B1): a loyalty ability that takes extra turns.
            if (d)
            {
                for (const CardParams::LoyaltyAbilityParam& ab : d->params.loyalty_abilities)
                { if (ab.effect == "extra_turns_coin_flips") { return true; } }
            }
        }
        return false;
    }();
    // FREE TURNS (MTG_FREE_TURNS): a deck that can strip the opponent's lands or hand may earn a free turn, so
    // its next turn may share this round -- the turn-edge prunes stand down for it (freeturn::NextTurnMayShareRound),
    // exactly as for an extra-turn deck. FALSE for every deck while the flag is off (byte-identical).
    state.deck_has_free_turn = FreeTurnsOn() && DeckMayLockOpponent(deck);
    state.deck_free_turn_hand_intact = state.deck_has_free_turn && DeckLockNeedsLandStrip(deck);
    state.deck_has_opp_cast_color_block = [&deck]{   // Iona (Wild Pair): main deck + the sideboard a wish reaches
        auto has = [](const std::vector<Card>& zone) {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d != nullptr && d->params.opponents_cant_cast_chosen_color) { return true; }
            }
            return false;
        };
        return has(deck.mainboard) || (DeckWishesFromSideboard(deck) && has(deck.sideboard));
    }();
    state.deck_free_turn_etb_strip_only = state.deck_free_turn_hand_intact && DeckLockIsEtbLandStripOnly(deck);
    state.deck_postcombat_cannot_kill = DeckPostCombatCannotKill(deck);
    if (EnvOn("MTG_ROLLOUT_STATS", false))
    {
        std::fprintf(stderr, "[postcombat-audit] qualified=%d\n", state.deck_postcombat_cannot_kill ? 1 : 0);
    }
    {
        auto note = [&state](const std::vector<Card>& zone) {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d == nullptr || d->card.IsLand()) { continue; }
                const int mv = std::min(254, d->card.m_mana_cost.ManaValue());
                bool walker = false;
                for (const CardParams::LoyaltyAbilityParam& a : d->params.loyalty_abilities)
                { if (a.effect == "blink_own_permanent_until_end_step") { walker = true; } }
                const bool cls[4] = { d->params.etb_destroy_artifact_enchantment_land,
                                      d->params.enter_trigger_doubler_mask != 0,
                                      d->params.endstep_blink_target != 0, walker };
                for (int i = 0; i < 4; ++i)
                {
                    if (cls[i] && mv < state.deck_strip_mv[i]) { state.deck_strip_mv[i] = static_cast<std::uint8_t>(mv); }
                }
            }
        };
        note(deck.mainboard);
        if (DeckWishesFromSideboard(deck)) { note(deck.sideboard); }
    }
    state.deck_has_prophets = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.champion_merfolk) { return true; }
        }
        return false;
    }();
    state.deck_has_miracle = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.miracle_cost.has_value()) { return true; }
        }
        return false;
    }();
    state.deck_has_empty_hand_draw_replacement = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.empty_hand_draw_two_lose_one) { return true; }
        }
        return false;
    }();
    state.deck_has_self_gy_cast = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && !d->params.gy_self_cast_requires_control_subtype.empty()) { return true; }
        }
        return false;
    }();
    state.deck_has_deeproot_pilgrimage = [&deck]{
        for (const auto* zone : {&deck.mainboard, &deck.sideboard})
        {
            for (const Card& c : *zone)
            { if (c.m_name == "Deeproot Pilgrimage") { return true; } }
        }
        return false;
    }();
    // Spirit of the Labyrinth's per-turn draw cap (core/DrawCap.h). Mainboard AND sideboard: a wished-in
    // cap card caps draws just the same.
    state.deck_has_draw_cap = [&deck]{
        for (const auto* zone : {&deck.mainboard, &deck.sideboard})
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.each_player_draw_cap_per_turn > 0) { return true; }
            }
        return false;
    }();
    // The Ulamogs' targeted cast triggers: MAINBOARD ONLY (the stamp opens a searched axis -- a behaviour).
    state.deck_has_cast_target_trigger = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && (d->params.cast_trigger_exile_target_permanents > 0
                      || d->params.cast_trigger_destroy_target_permanents > 0
                      || d->params.cast_trigger_untap_pump_target_min_spent > 0     // + Raggadragga
                      || d->params.cast_trigger_bounce_nonland || d->params.etb_bounce_nonland
                      || d->params.etb_choose_one)) { return true; }   // + Aether Channeler (Flicker int#4)   // + Hullbreaker / Brinelin (Sea I4)
        }
        return false;
    }();
    // Morph INT-1: Wild Defiance's watcher scan and Berserk's attack count. MAINBOARD ONLY (the
    // deck_has_extra_combat reasoning: the attack count moves fold keys -- a behaviour).
    {
        bool watch = false, attacks = false;
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (!d) { continue; }
            watch   = watch   || d->params.spell_target_watch_pump_power != 0
                              || d->params.spell_target_watch_pump_tough != 0;
            attacks = attacks || d->params.trick_destroy_at_end_if_attacked;
        }
        state.deck_has_spell_target_watch = watch;
        state.deck_tracks_attacks         = attacks;
    }
    // Morph INT-2: a face-down permanent can exist (morph / megamorph) and an end-step self-sacrifice
    // (Blistering Firecat). MAINBOARD ONLY: a face-down permanent needs a morph card CAST from hand, and a
    // sideboard card never reaches the hand in a goldfish.
    {
        bool morph = false, selfsac = false, lifelock = false, atk_reanimate = false, eot_put = false;
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (!d) { continue; }
            atk_reanimate = atk_reanimate || d->params.attack_trigger_reanimate;
            eot_put = eot_put || (d->params.tap_put_from_hand_cost.has_value() && d->params.tap_put_from_hand_creature_only);
            morph   = morph   || d->params.morph_cost.has_value() || d->params.megamorph_cost.has_value();
            selfsac = selfsac || d->params.endstep_sacrifice_self;
            lifelock = lifelock || d->params.static_players_cant_gain_life
                                || d->params.static_damage_cant_be_prevented
                                || d->params.controller_life_cant_change;
        }
        state.deck_has_morph            = morph;
        state.deck_has_endstep_self_sac = selfsac;
        // Sunspine Lynx's statics: only OUR list can hold one (the passive opponent's fixed list never
        // does), and a wish-reached sideboard Lynx is not in this pool.
        state.deck_has_static_life_locks = lifelock;
        // Thunderkin Awakener's attack trigger (mainboard only: a sideboard card never reaches play here).
        state.deck_has_attack_reanimate  = atk_reanimate;
        // Incandescent Soulstoke's put at the opponent's end step (mainboard only, the same reason).
        state.deck_has_eot_tap_put       = eot_put;
    }
    // The graveyard-shuffle trigger and annihilator: BOTH ZONES -- each stamp only skips a scan that
    // would find nothing (the deck_has_attack_threshold reasoning), so over-arming is merely slower.
    {
        bool gy = false, ann = false, triad = false, stack = false;
        std::uint8_t lib_ids = 0;
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (!d) { continue; }
                gy  = gy  || d->params.put_into_graveyard_shuffles_graveyard;
                lib_ids |= d->library_id_bits;
                ann = ann || d->params.annihilator > 0;
                triad = triad || d->params.upkeep_triad_exile_free_play
                               || d->params.cumulative_upkeep_add_red > 0;
                stack = stack || d->params.draw_next_turn_upkeep > 0 || d->params.etb_ring_tempts > 0
                    || d->params.cast_trigger_instant_sorcery_damage_each_opponent > 0
                    || !d->params.cast_token_keywords.empty()
                    // An instant scry can improve the natural draw even without
                    // a payoff. Its priority choices still belong to this host.
                    || (d->tmpl == CardTemplate::DrawSpell && d->card.IsInstant()
                        && d->params.cast_scry > 0);
            }
        }
        state.triad_rules_observable = triad;
        state.stack_rules_observable = stack;
        state.deck_has_gy_shuffle  = gy;
        state.deck_library_ids     = (lib_ids & CardDefinition::kShuffles) != 0 ? lib_ids : std::uint8_t{0};
        state.deck_has_annihilator = ann;
    }
    // Unpredictable Cyclone's cycling-draw replacement: MAINBOARD ONLY (it changes what a cycle does, a
    // behaviour -- the Moraug reasoning). Curator of Mysteries' discard watcher: BOTH ZONES (the stamp only
    // gates a scan that would find nothing).
    state.deck_has_cycle_draw_replacement = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.cycle_draw_exile_shared_type_freecast) { return true; }
        }
        return false;
    }();
    // DONATE CONTROL-EXCHANGE CLUSTER (2026-12-09). The Persecutor lock: BOTH ZONES (it gates only the lock's
    // battlefield scan, which finds nothing without the card). Cumulative upkeep / upkeep exchange: MAINBOARD (they
    // switch on upkeep processing, a behaviour -- the Moraug reasoning).
    state.deck_has_cant_lose_lock = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.cant_win_opponents_cant_lose) { return true; }
            }
        }
        return false;
    }();
    state.deck_has_cumulative_upkeep_cost = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.cumulative_upkeep_cost.has_value()) { return true; }
        }
        return false;
    }();
    state.deck_has_upkeep_exchange = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.upkeep_exchange_control_nonland) { return true; }
        }
        return false;
    }();
    state.deck_has_discard_scry_watcher = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.cycle_or_discard_trigger_scry > 0) { return true; }
            }
        }
        return false;
    }();
    // A {C} PIP anywhere in the deck's costs (GameState::deck_spends_c_pip): BOTH ZONES, the conservative
    // direction (a set bit keeps the historical wild-first generic drain; a clear bit lets the payer spend
    // floating {C} on a generic before `wild`, sound only when no {C} pip can ever want that {C}).
    state.deck_spends_c_pip = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d == nullptr) { return true; }   // unknown card: keep the safe order
                if (d->card.m_mana_cost.colorless > 0) { return true; }
                const CardParams& q = d->params;
                for (const std::optional<ManaCost>* oc : { &q.blink_cost, &q.drain_cost,
                                                           &q.exile_opponent_top_cost, &q.tap_damage_cost })
                { if (oc->has_value() && oc->value().colorless > 0) { return true; } }
            }
        }
        return false;
    }();
    // Jorn's per-turn main 2 (UntapSecondMainLive) is only ever live in a deck that runs the card.
    state.deck_has_attack_untap = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.attack_untap_snow_permanents) { return true; }
            // End-Raze Forerunners' team vigilance grant: combat-kept mana (UntapSecondMainLive's
            // second clause, Boars I3a / D6). Raggadragga's attack untap: the third clause (Boars I3b).
            if (d && d->params.etb_other_creatures_grant_vigilance) { return true; }
            if (d && d->params.attack_untap_mana_ability_attackers) { return true; }
            if (d && d->params.cipher && (d->params.etb_untap_lands > 0 || d->params.draw > 0)) { return true; }   // Hidden Strings, Last Thoughts
            // Ilharg's put body as an emerge victim before its end-step return: the fourth clause (Boars I5a / D6).
            if (d && d->params.attack_put_return_at_end_step) { return true; }
        }
        return false;
    }();
    // The Omnitool's per-turn RESTRICTED main 2 (DigSecondMainLive) is only ever live in a deck
    // that runs an attack-triggered dig into HAND. MAINBOARD ONLY, matching the Jorn stamp above
    // and for the same reason: a sideboard card cannot fire a trigger, and widening to the
    // sideboard would arm the predicate for every arm of a screen whose sideboard holds the card
    // -- including the arms that do not play it, which is precisely the asymmetry a screen must
    // not have. (Contrast deck_has_attack_threshold below, which spans both zones because it gates
    // a COST scan rather than a behaviour, so over-arming it is merely slower, never unfair.)
    state.deck_has_attack_dig_hand = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.attack_dig_hand_count > 0) { return true; }
        }
        return false;
    }();
    // Land's Edge: only a deck that runs one pays AppendSubdecisionAxes' per-node LIBRARY walk.
    // BOTH ZONES deliberately, the `deck_has_attack_threshold` reasoning rather than the
    // mainboard-only one: the gate's sole effect is to skip a provably-empty walk, so over-arming
    // it is merely slower and can never change a result -- and that removes any question about
    // whether a sideboard card can reach the library. The sideboard is shared across every arm of a
    // screen, so scanning it is symmetric and introduces no arm asymmetry either.
    state.deck_has_discard_land_damage = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.discard_land_damage > 0) { return true; }
            }
        }
        return false;
    }();
    // Harbin's attack-threshold pump: only a deck that runs one pays its per-combat board scan.
    state.deck_has_attack_threshold = [&deck]{
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (d->params.attack_with_n_threshold > 0 || d->params.garth_copy_ability))
                { return true; }
            }
        }
        return false;
    }();
    // Card-dependency-map pull closure (DeriveDependencyPulls above): which dependency classes
    // the classifier pulls to Main1 for this deck.
    const DependencyPulls dep_pulls = DeriveDependencyPulls(deck);
    state.dep_enabler_main1    = dep_pulls.enabler_main1;
    state.dep_castpayoff_main1 = dep_pulls.castpayoff_main1;
    state.deck_gy_readers      = DeckGraveyardReaders(deck); // EOT dominance's graveyard projection
    g_pending_self_bounces.clear();
    g_pending_look_top.clear();       // ...the same for the look-top queue (Risen Reef)
    g_pending_zero_toughness.clear(); // ...and the doomed 0/0 entrant queue (Walking Ballista X = 0)
    g_own_etb_depth     = 0;
    g_look_top_draining = false;
    // Does anything in this deck READ the mv-cast accumulator (Call Forth the Tempest's damage
    // clause)? Gates the mv_cast_this_turn key folds only -- see GameState::deck_reads_mv_cast.
    state.deck_reads_mv_cast = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.damage_opp_creatures_mv_cast) { return true; }
        }
        return false;
    }();
    // Nullstone Gargoyle / Mana Reflection (Grozoth G2): deck constants gating the first-noncreature counter's walk
    // and key fold, and the tap-mana doubler's walk at every mana site (GameState::deck_has_first_noncreature_counter
    // / deck_has_tap_doubler). Mainboard + sideboard (a wish target counts).
    {
        bool ncc = false, dbl = false;
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d == nullptr) { continue; }
                ncc = ncc || d->params.counter_first_noncreature_spell_each_turn;
                dbl = dbl || d->params.tap_mana_doubler;
            }
        }
        state.deck_has_first_noncreature_counter = ncc;
        state.deck_has_tap_doubler = dbl;
    }
    // Does anything in this deck READ life_gained_this_turn at the END STEP (Ocelot Pride)? Gates
    // the life_gained_this_turn key fold only -- see GameState::deck_reads_endstep_lifegain.
    state.deck_endstep_lifegain_max_threshold = [&deck]{
        int mx = 0;
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (!d || d->params.endstep_lifegain_tokens <= 0) { continue; }
            // Threshold 1 is the historical "gained any life at all" reading (Ocelot Pride), which
            // is also this param's default -- so a card that never set it still stamps 1 here and
            // keeps the bare-marker fold.
            mx = std::max(mx, std::max(1, d->params.endstep_lifegain_threshold));
        }
        return mx;
    }();
    // Does anything in this deck read life_gained_this_turn FROM THE BATTLEFIELD, mid-turn
    // (Accomplished Alchemist's "{T}: Add X mana ... where X is the amount of life you gained this
    // turn")? Gates the life_gained_this_turn key fold only -- see
    // GameState::deck_reads_lifegain_in_play, which documents why this is a separate gate from the
    // hand scan and the end-step threshold. A LIST, meant to grow: each battlefield reader adds one
    // `||` term here and one in BuildSimKey's fold -- widen BOTH, or the stamp gates a fold that
    // then does not fire. Entry 2 (2026-09-30): Blossoming Bogbeast's attack pump, which reads the
    // counter at declare-attackers to size its team +X/+X.
    // The SIDEBOARD counts when a mainboard wish reaches it (Living Wish -> the AccomplishedAlchemist
    // sideboard's fourth Alchemist): a wished-in reader is on the battlefield like any other. Scanned
    // ONLY under DeckWishesFromSideboard, so a deck whose sideboard is unreachable keeps its exact key.
    state.deck_reads_lifegain_in_play = [&deck]{
        const bool wish = GoldFishRunner::DeckWishesFromSideboard(deck);
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            if (zone == &deck.sideboard && !wish) { break; }
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (d->params.mana_per_life_gained
                          || d->params.attack_team_pump_per_life_gained)) { return true; }
            }
        }
        return false;
    }();
    // Life-TOTAL readers (GameState::deck_reads_life_total). Same zone set as the stamp above.
    state.deck_reads_life_total = [&deck]{
        const bool wish = GoldFishRunner::DeckWishesFromSideboard(deck);
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            if (zone == &deck.sideboard && !wish) { break; }
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (!d) { continue; }
                const CardParams& p = d->params;
                // Arbiter of Knollridge (Wild Pair): its enter trigger reads both life totals (the highest wins).
                if (p.life_threshold_pump_life > 0 || p.life_above_start_anthem_life > 0
                    || p.tap_token_min_life_above_start > 0
                    || p.cost_less_per_life_below_start
                    || p.etb_each_player_life_becomes_highest
                    // Wild Pair B2: Griselbrand's activation is legal only at 7+ life. Elderscale's ongoing floor
                    // reads our total at every damage event TO US -- counted below only where one can reach it (B6b).
                    || p.pay_life_draw_life > 0) { return true; }
                for (const CardParams::LoyaltyAbilityParam& ab : p.loyalty_abilities)
                { if (ab.effect == "exile_all_opponent_artifacts_creatures") { return true; } }
            }
        }
        // Elderscale's ongoing floor (B6b scope, 2d "rest" RISK 3): a life-total reader only when the deck can damage
        // itself (DamageReplacementTraits::FloorReadsLife). Stompy Surprise holds Elderscale and nothing that damages
        // it, so its stamp is the pre-Wild-Pair one. Mainboard + sideboard -- the wider zone set, the safe direction.
        return DamageReplacementTraitsOf(deck).FloorReadsLife();
    }();
    // Elder Gargaroth (Beasts C): the modal attack trigger's presence gate (MAINBOARD: a sideboard card never
    // reaches play here), and GameState::deck_life_inert -- the provider's sound fold of a "gain N life" mode.
    // deck_life_inert is TRUE only when none of the life-total / life-gain readers above fire AND no card in the
    // same zone set carries a life-gain PAYOFF or a life-total condition (the list below). Err toward false.
    state.deck_has_attack_choose_one = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.attack_choose_one) { return true; }
        }
        return false;
    }();
    // Garruk's Harbinger (Beasts D): the combat-damage dig's presence gate (MAINBOARD, the same reasoning as above).
    state.deck_has_combat_damage_dig = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && d->params.combat_damage_dig_per_damage > 0) { return true; }
        }
        return false;
    }();
    // Bloated Contaminator (Beasts G): the proliferate walk / axis gate and the poison-projection gate (MAINBOARD).
    state.deck_has_combat_proliferate = false;
    {
        int bound = 0;
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d == nullptr) { continue; }
            if (d->params.combat_damage_self_proliferate) { state.deck_has_combat_proliferate = true; }
            bound += PoisonPerHitOf(d);
        }
        state.deck_poison_hit_bound = static_cast<std::uint8_t>(std::min(bound, GameState::kPoisonBoundUnstamped - 1));
    }
    state.deck_life_inert = [&deck, &state]{
        if (state.deck_reads_life_total || state.deck_reads_lifegain_in_play
            || state.deck_endstep_lifegain_max_threshold > 0) { return false; }
        const bool wish = GoldFishRunner::DeckWishesFromSideboard(deck);
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            if (zone == &deck.sideboard && !wish) { break; }
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (!d) { return false; }
                const CardParams& p = d->params;
                if (p.lifegain_self_counters > 0 || p.lifegain_each_own_creature_counters > 0
                    || p.lifegain_self_counters_that_many || p.lifegain_each_own_creature_counters_that_many
                    || p.lifegain_target_own_counter || p.lifegain_to_loss
                    || p.lifegain_multiplier != 1 || p.lifegain_plus != 0
                    || p.lifegain_target_opp_loses_that_much || p.lifegain_each_opp_loses > 0
                    || p.pump_per_life_gained_power > 0 || p.pump_per_life_gained_tough > 0
                    || p.mana_per_life_gained || p.attack_team_pump_per_life_gained
                    || p.endstep_lifegain_tokens > 0 || p.activate_min_life > 0
                    || p.life_threshold_pump_life > 0 || p.life_above_start_anthem_life > 0
                    || p.tap_token_min_life_above_start > 0
                    || p.cost_less_per_life_below_start
                    || p.etb_each_player_life_becomes_highest   // Arbiter of Knollridge: a life-total reader
                    || p.pay_life_draw_life > 0)   // Griselbrand (Wild Pair B2); Elderscale via deck_reads_life_total (B6b)
                { return false; }
            }
        }
        return true;
    }();
    // ON-DEMAND sac-for-mana sources (GameState::deck_has_ondemand_sac): MAINBOARD ONLY, the Moraug
    // reasoning -- the stamp moves the source from the plan enumerator to the payer, a behaviour. A
    // conjured Black Lotus (Garth) is not in the list, so FiveColour keeps its own conjure-and-crack route.
    state.deck_has_ondemand_sac = [&deck]{
        for (const Card& c : deck.mainboard)
        {
            const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
            if (d && IsOnDemandSacDef(*d)) { return true; }
        }
        return false;
    }();
    // ETB-cascade presence gates (see the block on GameState). FireEtbWatchers walks the whole
    // battlefield once for devotion, once per player for ascend and once to count Dragons, on
    // EVERY permanent that enters -- O(enters x battlefield), quadratic for a token deck, and 45%
    // of a Fungus slow game went into the Dragon count alone. These say whether the game can
    // contain the mechanic at all.
    //
    // THE SET SCANNED IS mainboard + sideboard: the sideboard is reachable through a wish, and a
    // token is either vanilla or a copy of something that came from one of those two (the passive
    // opponent's scheduled spawns are plain 1/1s). The ONE exception is Garth One-Eye, who
    // materialises specific cards that need not be in any decklist -- for a deck running him every
    // gate stays open, which is merely the old behaviour.
    {
        bool garth = false, ascend = false, devotion = false, dragon_ping = false;
        bool sac_mana_outlet = false;
        bool mana_grant      = false;
        bool equip_mana_grant = false;   // Paradise Mantle (equip_grants_tap_mana_any)
        // The two guard-inside-the-loop scans (see the GameState block): a Giada-style "each other
        // <subtype> you control" counter rider, and an Emiel-style optional-cost counter on another
        // creature entering. Both need BOTH halves of their param pair to do anything, and the
        // consumer tests both, so the stamp tests both too -- a card carrying only one half must
        // not hold the gate open.
        bool subtype_enter_counters = false, etb_counter_payer = false;
        // The self-bounce scan (Breaching Dragonstorm clause 2). One param, no second half to
        // pair with -- the consumer's only test is `self_bounce_on_etb_subtype.empty()`.
        bool self_bounce_etb = false;
        // Doubling Season's two halves, stamped per GAME because DoublerShift's existing
        // CardDatabase::HasTokenDoubler() guard is DB-wide and therefore always true.
        bool token_doubler = false, counter_doubler = false;
        // Panharmonicon (GameState::deck_has_enter_trigger_doubler). The cards whose enter triggers it does not
        // double correctly are a HARD STOP, not a warning (EnterDoublerDeckGate below; USER 2026-12-20).
        bool enter_trigger_doubler = false;
        // FireCreatureEnterWatchers' own top-level cascade loop. Stamped from the SAME disjunction
        // the loop's per-permanent `enter_watcher` byte is computed from, which is what makes the
        // skip byte-identical by construction rather than by measurement.
        bool creature_enter_watcher = false;
        // The soulbond presence scan in FireEtbWatchers (see GameState::deck_has_soulbond): its own
        // loop is the presence test, so with no soulbond card it never breaks early and pays a full
        // board walk per creature entering.
        bool soulbond = false, storied = false;
        // Brightcap Badger's unconditional end-step trigger -- gates the hoisted lifegain
        // early-out in PerformEndStepLifegainTokens (see GameState::deck_has_unconditional_endstep_tokens).
        bool uncond_endstep = false;
        // The land-Aura walkers (see GameState::deck_has_land_aura): the same `is_land_aura` test.
        bool land_aura = false;
        // ...and its global sub-gate (GameState::deck_has_land_tap_bonus): Vernal Bloom & co. ride the
        // land-Aura readers, so such a card stamps BOTH bits.
        bool land_tap_bonus = false;
        bool islandize = false;
        bool land_type_grant = false;   // GameState::deck_has_land_type_grant (Prismatic Omen / Urborg / ...)
        bool chosen_color_pump = false;   // GameState::deck_has_chosen_color_pump (Gauntlet of Power)
        // The landfall dispatch and land-drop position gate: landfall triggers
        // plus Horn's land-play draw, whose cast-before-land order matters.
        bool landfall = false;
        // The scry-watcher walk (see GameState::deck_has_scry_watcher): the param FireScryWatchers tests.
        bool scry_watcher = false;
        bool track_noncombat = false;
        // The look-top enter watcher (see GameState::deck_has_look_top_watcher): the param itself.
        bool look_top_watcher = false;
        // A same-phase mana untapper (see GameState::deck_has_mana_untapper): the params below.
        bool mana_untapper = false;
        std::uint16_t untap_cover = 0x7FFF | kUntapCoverAtWill;   // GameState::deck_untap_cover, min over the untappers
        // Courser of Kruphix's top-of-library land drop (see GameState::deck_has_top_land_play): the
        // same param TopLandPlayStaticSource tests on the battlefield.
        bool top_land = false;
        // Maze's End I3: Exploration's static drops / Burgeoning + Manabond's crossing puts (GameState flags).
        bool static_land_drops = false, crossing_land_put = false;
        // Shrines (GameState::deck_has_upkeep_shrines / deck_has_first_main_shrines), and the Paradox Haze refusal below.
        bool upkeep_shrines = false, first_main_shrines = false, enchantment_land = false;
        std::string extra_upkeep_card, other_upkeep_card;
        // The land-search cluster (see GameState::deck_has_land_search): the master param.
        bool land_search = false;
        // Panglacial Wurm (GameState::deck_has_library_search_cast).
        bool library_search_cast = false;
        // FireEtbWatchers' "another <subtype> enters: draw" walk (GameState::
        // deck_has_other_subtype_enter_draw): the param the walk tests.
        bool subtype_enter_draw = false;
        // Lizard Blades: the reconfigure refresh and the equipment-side double-strike walk (see
        // GameState::deck_has_reconfigure / deck_has_equip_ds_grant): the params the walks test.
        bool reconfigure = false, equip_ds_grant = false;
        // Forge Anew: the site-10 graveyard-Equipment window (GameState::deck_has_gy_equipment_return).
        bool gy_equipment_return = false;
        // Forge Anew / Kili: the first-equip waiver walk (GameState::deck_has_first_equip_waiver).
        bool first_equip_waiver = false;
        // Raubahn's attack attach: the axis fan-out + projection scans (GameState::deck_has_attack_attach).
        bool attack_attach = false;
        // Assault Formation / Arcades: toughness-as-combat-damage (GameState::deck_has_toughness_damage).
        bool toughness_damage = false;
        // Walking Ballista's counter ping (GameState::deck_has_counter_ping): the param its sites test.
        bool counter_ping = false;
        // Creature Burn's tap pingers (GameState::deck_has_tap_ping): Fireslinger / Vulshok / Pyromancer.
        bool tap_ping = false;
        // Teetering Peaks' targeted land-ETB pump (GameState::deck_has_land_etb_target).
        bool land_etb_target = false;
        // Abiding Grace's end-step mode/return (GameState::deck_has_endstep_reanimate).
        bool endstep_reanimate = false;
        // End-step blinkers and the creature-exiled watcher (Flicker 2026-12-18).
        bool endstep_blink = false, exile_watcher = false;
        bool venser_return = false, etb_choose = false, aura_card = false;   // the end-step return route of a searched enter choice
        // Sterling Grove's shroud grant (GameState::deck_has_enchantment_shroud): the param the walk tests.
        bool ench_shroud = false;
        // Tectonic Giant's modal attack trigger: the Tectonic axis's cast route (GameState::deck_has_attack_modal).
        bool attack_modal = false;
        // Goblin Lackey's combat-damage put: the Lackey axis's cast route (GameState::deck_has_combat_put).
        bool combat_put = false;
        // Emeria, the Sky Ruin's upkeep return (GameState::deck_has_upkeep_reanimate).
        bool upkeep_reanimate = false;
        // Squee / Master of Death's upkeep self-return and Ivory Tower's upkeep lifegain (Recursion).
        bool upkeep_self_return = false, upkeep_hand_lifegain = false;
        bool cast_discard = false;   // GameState::deck_has_cast_discard (Recursion I3)
        // An echo card (GameState::deck_has_echo): the searched-echo axis's plan walk.
        bool echo = false;
        // Shadowborn INT-2 (GameState::deck_has_morbid / deck_has_count_anthem / deck_has_demon_triggers).
        bool morbid = false, count_anthem = false, demon_triggers = false, sac_named = false;
        bool least_power_destroy = false;   // Drop of Honey (GameState::deck_has_least_power_destroy)
        bool revolt = false;
        bool reads_damage_dealt = false;   // Needle Drop (GameState::deck_reads_damage_dealt)
        bool ripple = false;   // Shadowborn INT-3: Thrumming Stone (grants_ripple) / innate ripple
        // An upkeep sac-tutor (GameState::deck_has_sac_tutor, Defense of the Heart): the searched put-list fan.
        bool sac_tutor = false;
        // The Niv-Mizzet draw/damage loop (GameState::deck_has_draw_ping): the four params its two
        // shared hooks (ResolveDrawTriggers, OnCreatureDealtDamageToOpponent) test.
        bool draw_ping = false;
        bool dredge = false;
        bool turn_gods = false;
        // Bloodghast's opponent-life conditional haste (GameState::deck_has_cond_haste).
        bool cond_haste = false;
        // Exquisite Blood's opponent-life-loss watcher (GameState::deck_has_opp_loss_lifegain).
        bool opp_loss_lifegain = false;
        // Madness (GameState::deck_has_madness): an own madness cost or Falkenrath Gorger's grant.
        bool madness = false;
        // Vampires B: an activated transform (GameState::deck_has_transform) and a tap-N steal
        // (GameState::deck_has_tap_steal) -- the params their scans test. NOTE for every stamp in this
        // scan: a transforming DFC's BACK face (Lord of Lineage) is never in the decklist, so its params
        // (its lord_effect, its tap_token_*) are invisible here. No stamp gates a lord or tap-token walk
        // today, so it plays correctly; a future stamp that does must follow transform_back_name.
        bool transform = false, tap_steal = false;
        bool land_ability_loss = false;   // Blood Sun (GameState::deck_has_land_ability_loss)
        bool land_wipe = false;           // Jokulhaups / Wildfire (GameState::deck_has_land_wipe)
        bool land_enter_draw = false;     // Guild Summit (GameState::deck_has_land_enter_draw)
        bool type_statics = false;        // Enchanted Evening / Opalescence (GameState::deck_has_type_statics)
        bool opp_discard_watcher = false; // Tourach (GameState::deck_has_opp_discard_watcher)
        bool player_curses = false, curse_pt = false;   // Curses (GameState::deck_has_player_curses / _curse_pt)
        auto scan = [&](const std::vector<Card>& zone)
        {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (!d) { continue; }
                if (d->params.garth_copy_ability)             { garth = true; }
                if (d->params.lands_lose_nonmana_abilities)   { land_ability_loss = true; }
                if (d->params.destroy_all_artifacts_creatures_lands || d->params.each_player_sacrifices_lands > 0)
                { land_wipe = true; }
                if (d->params.opponent_discard_plus_counters > 0) { opp_discard_watcher = true; }
                if (d->params.dredge > 0)                    { dredge = true; }
                if (d->params.keranos_first_draw || d->params.mogis_opponent_upkeep
                    || d->params.klothys_first_main || d->params.ephara_upkeep_draw)
                { turn_gods = true; }
                if (d->params.enchant_player)                 { player_curses = true; }
                if (d->params.enchant_player && (d->params.enchanted_creatures_power != 0
                                                 || d->params.enchanted_creatures_toughness != 0)) { curse_pt = true; }
                if (d->params.ascend)                         { ascend = true; }
                if (d->params.creature_requires_devotion > 0) { devotion = true; }
                if (d->params.static_all_permanents_enchantments
                    || d->params.static_animate_other_nonaura_enchantments_mv) { type_statics = true; }
                if (d->params.dragon_ping_on_enter)           { dragon_ping = true; }
                if (IsSacManaOutlet(d->params))               { sac_mana_outlet = true; }
                if (!d->params.granted_tap_mana_subtypes.empty()) { mana_grant = true; }
                if (d->params.equip_grants_tap_mana_any) { mana_grant = true; equip_mana_grant = true; }
                if (d->params.other_subtype_enters_counters_per_each > 0
                    && !d->params.other_subtype_enters_counters_subtype.empty())
                { subtype_enter_counters = true; }
                // Metallic Mimic's chosen-type as-enters counter rides the same presence gate.
                if (d->params.other_chosen_subtype_enters_counters > 0) { subtype_enter_counters = true; }
                // ...and Vampire Socialite's opponent-lost-life as-enters counter (same block).
                if (d->params.opp_lost_life_other_enters_counters > 0) { subtype_enter_counters = true; }
                if (d->params.other_creature_etb_counter_cost.has_value()
                    && d->params.other_creature_etb_counters > 0)
                { etb_counter_payer = true; }
                if (!d->params.self_bounce_on_etb_subtype.empty()) { self_bounce_etb = true; }
                if (d->params.doubles_tokens)   { token_doubler = true; }
                if (d->params.doubles_counters) { counter_doubler = true; }
                if (d->params.enter_trigger_doubler_mask != 0) { enter_trigger_doubler = true; }
                if (DefHasCreatureEnterWatcher(d->params)) { creature_enter_watcher = true; }
                if (d->params.soulbond)                    { soulbond = true; }
                if (d->params.is_land_aura)                { land_aura = true; }
                if (d->params.land_tap_bonus > 0)          { land_aura = true; land_tap_bonus = true; }
                // Liliana of the Dark Realms' -6 emblem rides the same readers (ForEachLandTapBonus).
                for (const auto& ab : d->params.loyalty_abilities)
                { if (ab.effect == "emblem_swamps_tap_bbbb") { land_aura = true; land_tap_bonus = true; } }
                if (d->params.land_aura_sets_island || d->params.kicked_etb_target_land_island
                    || d->params.tap_target_pump_sets_island) { islandize = true; }
                if (d->params.lands_you_control_all_basic_types || d->params.each_land_gains_basic_type_mask != 0)
                { land_type_grant = true; }
                if (d->params.chosen_color_pump_power != 0
                    || d->params.chosen_color_pump_tough != 0) { chosen_color_pump = true; }
                // Horn watches the land PLAY, so casting it before the drop is
                // a distinct line even though it is not a landfall ETB trigger.
                if (DefHasLandfallTrigger(d->params) || d->params.horn_draw_on_land_play)
                { landfall = true; }
                // Bloodghast's GRAVEYARD landfall (CardDefinition::gy_landfall_watcher): the same
                // chokepoint must run its graveyard walk, and LandOrderMatters must be live so the
                // searched land-after-the-activations position exists (design_A2 §4.2).
                if (d->params.landfall_return_self_from_gy) { landfall = true; }
                if (d->params.haste_if_opp_life_at_most > 0) { cond_haste = true; }
                if (d->params.opp_loses_life_gain_that_much) { opp_loss_lifegain = true; }
                if (d->params.madness_cost.has_value()
                    || !d->params.grants_madness_creature_subtype.empty()) { madness = true; }
                if (!d->params.transform_back_name.empty()
                    || !d->params.transform_front_name.empty())           { transform = true; }
                if (d->params.steal_tap_count > 0)                       { tap_steal = true; }
                // Ancestor's Prophet (Clerics C) rides the same stamp: it gates the hand-source scan that lets
                // a Prophet the plan casts tap itself. (The stamp also turns off the audit's goal fold, which
                // only costs that fold -- never play.)
                if (d->params.tap_subtype_cost_count > 0)                { tap_steal = true; }
                // Westvale Abbey (Clerics E): a LAND that becomes a creature mid-plan (its back face, Ormendahl, is not
                // in the decklist, so this front-face param is the only place the scan can see it). The stamp turns
                // off the mana oracle's goal fold, whose premise is that no permanent changes face.
                if (!d->params.tap_sac_transform_back_name.empty())       { transform = true; }
                if (d->params.enters_look_top_land_or_hand) { look_top_watcher = true; }
                if (d->params.etb_untap_lands > 0 || d->params.untap_x_mana_sources
                    || !d->params.mana_requires_land_subtype.empty() || d->params.untap_creature_cost.has_value()
                    || d->params.untap_target_creature_cost.has_value()
                    || d->params.soulbond_grants_untap_self_cost.has_value() || d->params.untap_pump_cost.has_value()
                    || d->params.untap_enchanted_cost.has_value())
                {
                    mana_untapper = true;
                    // GameState::deck_untap_cover: what this untapper is GUARANTEED to spend per untap. Only an
                    // untap-ONLY ability with a mana cost counts (Wirewood Lodge, Staff of Domination, Galvanic
                    // Alchemist's grant, Crab Umbra); a free one (an enter trigger, Arbor Elf / Voyaging Satyr's
                    // tap, Reality Spasm's X) or one that does more (Seedcradle Witch's +3/+3) covers nothing.
                    const bool free_untap = d->params.etb_untap_lands > 0 || d->params.untap_x_mana_sources
                                         || !d->params.mana_requires_land_subtype.empty()
                                         || d->params.untap_pump_cost.has_value();
                    // kUntapCoverAtWill: an untap the engine prices as a mana face (Arbor Elf, Voyaging Satyr --
                    // UntapCover.h). Every other untapper clears it.
                    const bool face_untap = !d->params.mana_requires_land_subtype.empty()
                        && d->params.etb_untap_lands == 0 && !d->params.untap_x_mana_sources
                        && !d->params.untap_pump_cost.has_value() && !d->params.untap_creature_cost.has_value()
                        && !d->params.untap_target_creature_cost.has_value()
                        && !d->params.soulbond_grants_untap_self_cost.has_value()
                        && !d->params.untap_enchanted_cost.has_value();
                    std::uint16_t cv = static_cast<std::uint16_t>((free_untap ? 0 : 0x7FFF)
                                                                  | (face_untap ? kUntapCoverAtWill : 0));
                    for (const std::optional<ManaCost>* oc : { &d->params.untap_creature_cost,
                                                               &d->params.untap_target_creature_cost,
                                                               &d->params.soulbond_grants_untap_self_cost,
                                                               &d->params.untap_enchanted_cost })
                    { if (oc->has_value()) { cv = UntapCoverMinAtWill(cv, static_cast<std::uint16_t>(UntapCoverOfCost(**oc) | kUntapCoverAtWill)); } }
                    untap_cover = UntapCoverMinAtWill(untap_cover, cv);
                }
                if (d->params.cost_less_per_opponent_noncombat_damage || d->params.incinerator_damage_trigger)
                { track_noncombat = true; }
                if (d->params.scry_reveal_land_to_battlefield) { scry_watcher = true; }
                if (d->params.play_lands_from_library_top) { top_land = true; }
                if (d->params.static_extra_land_drops > 0) { static_land_drops = true; }
                if (d->params.opponent_land_play_put_land_from_hand
                    || d->params.endstep_may_dump_hand_lands_discard_hand) { crossing_land_put = true; }
                if (d->params.upkeep_shrine_damage > 0 || d->params.upkeep_shrine_discard > 0 || d->params.upkeep_shrine_tokens > 0
                    || d->params.upkeep_shrine_life > 0 || d->params.upkeep_shrine_tutor) { upkeep_shrines = true; }
                if (d->params.first_main_shrine_mana || d->params.first_main_shrine_loot || d->params.first_main_shrine_drain)
                { first_main_shrines = true; }
                if (d->params.mana_per_own_enchantment) { enchantment_land = true; }
                if (d->params.extra_upkeep_after_first) { extra_upkeep_card = d->card.m_name.str(); }
                if (DefHasNonShrineUpkeepTrigger(d->params)) { other_upkeep_card = d->card.m_name.str(); }
                if (d->params.land_search_count > 0)       { land_search = true; }
                if (d->params.cast_from_library_while_searching) { library_search_cast = true; }
                if (d->params.etb_destroy_nonbasic_land_optional) { land_search = true; }   // White Orchid Phantom's basic search
                if (d->params.etb_exile_library_lands_set_base_pt) { land_search = true; }   // Trench Gorger's exile search (the in-plan pin fan)
                // Garruk, Caller of Beasts' -7 emblem: its creature-cast search rides the in-plan land-search pin
                // stream (ResolveCreatureCastTutorEmblem), so the in-plan pin fan must stay open for the deck.
                for (const auto& lab : d->params.loyalty_abilities)
                { if (lab.effect == "emblem_creature_cast_tutor_put") { land_search = true; } }
                // Wild Pair (B3): its fetch rides the same in-plan pin stream (ResolveWildPairTriggers).
                if (d->params.cast_creature_enter_tutor_same_total_pt) { land_search = true; }
                if (!d->params.draw_on_other_subtype_enter.empty()) { subtype_enter_draw = true; }
                if (DefDrawsOnLandSubtypeEnter(d->params)) { land_enter_draw = true; }
                if (d->params.reconfigure_cost.has_value())   { reconfigure = true; }
                if (d->params.equip_grants_double_strike)     { equip_ds_grant = true; }
                if (d->params.etb_return_equipment_from_gy)   { gy_equipment_return = true; }
                if (d->params.first_equip_free || d->params.storied_first_equip_free)
                { first_equip_waiver = true; }
                if (d->params.attack_attach_equipment)        { attack_attach = true; }
                if (d->params.own_creatures_toughness_damage || d->params.own_defenders_toughness_damage)
                { toughness_damage = true; }
                if (d->params.remove_counter_ping_damage > 0) { counter_ping = true; }
                if (d->params.tap_ping_damage > 0) { tap_ping = true; }
                if (d->params.etb_target_creature_pump_power > 0 || d->params.etb_target_creature_pump_toughness > 0)
                { land_etb_target = true; }
                if (d->params.endstep_modal_reanimate_mv >= 0) { endstep_reanimate = true; }
                if (d->params.endstep_blink_target != 0) { endstep_blink = true; }
                // A Venser-style delayed return (+2 exile, back at the end step) brings a permanent back at the end step
                // even with no blinker in the deck; an enter choice it carries (Aether Channeler) is searched by the end
                // step's ETB ordinals, so the stamp must open them. Both kinds present -> the stamp (Flicker int#4).
                if (d->params.etb_choose_one) { etb_choose = true; }
                if (ReturnsAsAura(*d)) { aura_card = true; }   // its host is chosen as it returns (CR 303.4f)
                for (const auto& ab : d->params.loyalty_abilities)
                { if (ab.effect == "blink_own_permanent_until_end_step") { venser_return = true; } }
                if (d->params.creature_exiled_self_counters > 0) { exile_watcher = true; }
                if (d->params.grants_other_enchantments_shroud) { ench_shroud = true; }
                if (d->params.attack_trigger_modal)            { attack_modal = true; }
                if (!d->params.combat_damage_puts_subtype_from_hand.empty()) { combat_put = true; }
                if (d->params.upkeep_gy_reanimate)             { upkeep_reanimate = true; }
                if (d->params.upkeep_return_self_gy_to_hand)   { upkeep_self_return = true; }
                if (d->params.upkeep_lifegain_hand_minus >= 0) { upkeep_hand_lifegain = true; }
                if (d->params.spell_discard_cost > 0 || d->params.cast_discard_x || d->params.flashback_discard_x
                    || d->params.search_creatures_to_graveyard > 0 || d->params.etb_discard_any_number
                    || d->params.discard_hand_draw_that_many || d->params.collective_defiance_modal) { cast_discard = true; }
                if (d->params.echo_cost.has_value())          { echo = true; }
                // Illusions of Grandeur's cumulative upkeep rides the echo family (HasUpkeepSacUnlessPay).
                if (d->params.cumulative_upkeep_cost.has_value()) { echo = true; }
                if (d->params.endstep_morbid_destroy_target_creature) { morbid = true; }
                if (d->params.revolt_destroy_max_mv > 0) { revolt = true; }
                if (d->params.target_dealt_damage_this_turn) { reads_damage_dealt = true; }
                if (!d->params.creature_count_anthem_tiers.empty())  { count_anthem = true; }
                if (d->params.sac_named_count > 0)                    { sac_named = true; }
                if (d->params.grants_ripple > 0 || d->params.ripple > 0) { ripple = true; }
                if (d->params.endstep_morbid_destroy_target_creature || d->params.upkeep_sacrifice_creature > 0
                    || d->params.endstep_each_player_discards_hand)
                { demon_triggers = true; }
                if (d->params.upkeep_destroy_least_power_creature || d->params.sacrifice_when_no_creatures)
                { least_power_destroy = true; }
                if (d->params.upkeep_sac_tutor_creatures > 0)  { sac_tutor = true; }
                if (d->params.draw_trigger_damage > 0 || d->params.cast_trigger_instant_sorcery_draw > 0
                    || d->params.aura_damage_trigger_draw || d->params.soulbond_damage_trigger_draw
                    || d->params.combat_damage_self_may_draw > 0)   // Hystrodon (Morph INT-2)
                { draw_ping = true; }
                if (d->params.storied_permanents > 0)      { storied = true; }
                // HasEndStepTokenTrigger, not `endstep_lifegain_tokens > 0`: The Mycotyrant's count
                // is dynamic (endstep_tokens_equal_descend) so it leaves that field at 0, and this
                // stamp is what stops the hoisted lifegain early-out from swallowing an
                // unconditional trigger on a deck that gains no life -- the exact bug Brightcap
                // Badger shipped with. See CardParams::endstep_tokens_equal_descend.
                if (d->params.endstep_tokens_unconditional && HasEndStepTokenTrigger(d->params))
                { uncond_endstep = true; }
            }
        };
        scan(deck.mainboard);
        scan(deck.sideboard);
        state.deck_has_ascend            = garth || ascend;
        state.deck_has_storied           = garth || storied;
        state.deck_has_devotion_creature = garth || devotion;
        // Same reasoning, no lever: a clear bit proves no type static (Enchanted Evening / Opalescence) can be on
        // the battlefield, so RefreshTypeStatics and TypeStaticsSbaCheckpoint are dead code for that deck.
        state.deck_has_type_statics      = garth || type_statics;
        // The lock pre-float's dual colour (GameState::deck_float_wild_exact; design §4.2): floating a multi-colour
        // land as `wild` is exact when every coloured pip of the list is a colour every such land makes (a hybrid
        // pip: either half). Phyrexian / twobrid pips are baked into the flat colours, so they count as required
        // (the conservative direction: a false stamp only leaves a dual unfloated).
        {
            std::vector<unsigned> dual_masks;   // bit = Color index (W U B R G)
            auto scan_lands = [&](const std::vector<Card>& zone)
            {
                for (const Card& c : zone)
                {
                    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                    if (d == nullptr || !d->card.IsLand()) { continue; }
                    unsigned m = 0;
                    for (Color col : d->params.produces)
                    { if (col != Color::Colorless) { m |= 1u << static_cast<int>(col); } }
                    if ((m & (m - 1)) != 0) { dual_masks.push_back(m); }   // two or more colours
                }
            };
            scan_lands(deck.mainboard);
            scan_lands(deck.sideboard);
            bool exact = true;
            auto scan_pips = [&](const std::vector<Card>& zone)
            {
                for (const Card& c : zone)
                {
                    if (!exact) { return; }
                    const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                    if (d == nullptr) { continue; }
                    const ManaCost& mc = d->card.m_mana_cost;
                    int flat[5] = { mc.white, mc.blue, mc.black, mc.red, mc.green };
                    for (unsigned m : dual_masks)
                    {
                        int left[5] = { flat[0], flat[1], flat[2], flat[3], flat[4] };
                        for (int h = 0; h < mc.hybrid_count && h < 6; ++h)
                        {
                            const int a = (mc.hybrid_pair[h] >> 4) & 0xF, b = mc.hybrid_pair[h] & 0xF;
                            if (a < 5) { --left[a]; }
                            const bool ok = (a < 5 && (m >> a & 1u)) || (b < 5 && (m >> b & 1u));
                            if (!ok) { exact = false; }
                        }
                        for (int k = 0; k < 5; ++k) { if (left[k] > 0 && !(m >> k & 1u)) { exact = false; } }
                    }
                }
            };
            scan_pips(deck.mainboard);
            scan_pips(deck.sideboard);
            state.deck_float_wild_exact = exact;
        }
        state.deck_has_dragon_ping       = garth || dragon_ping;
        state.deck_has_sac_mana_outlet   = garth || sac_mana_outlet;
        state.deck_has_mana_grant        = garth || mana_grant;
        state.deck_has_equip_mana_grant  = garth || equip_mana_grant;
        // Garth can COPY a card, so he holds every gate open -- same treatment as the five above.
        state.deck_has_unconditional_endstep_tokens = garth || uncond_endstep;
        // NO LEVER, deliberately -- same call as the BuildSimKey graveyard gate (94667fa1). A clear
        // bit PROVES the scan cannot find anything, so this is a dead-code elimination rather than a
        // narrowing, and CLAUDE.md's "collapse wasted search unconditionally" applies. The two
        // levers below exist because their families were measured as a group; this one is a single
        // provable fold and an extra MTG_* flag would only move the binary's flag registry.
        state.deck_has_soulbond          = garth || soulbond;
        // Same reasoning, and likewise no lever: a clear bit PROVES every land-Aura walk returns
        // nothing (each one tests is_land_aura on what it finds), so this is dead-code elimination.
        state.deck_has_land_aura         = garth || land_aura;
        state.deck_has_land_tap_bonus    = garth || land_tap_bonus;
        state.deck_has_islandize         = garth || islandize;
        // Same reasoning, no lever: a clear bit PROVES LandTypeGrantMask's walk finds no grantor.
        state.deck_has_land_type_grant   = garth || land_type_grant;
        // A granted no-mana land (a held fetchland under Prismatic Omen) taps through the ManaGrant chokepoint, whose
        // readers are gated on deck_has_mana_grant: hold it open for a grant deck.
        if (land_type_grant) { state.deck_has_mana_grant = true; }
        // THE LAND-TYPE GRANT HARD STOPS (named setup refusals, never a silent approximation): see
        // LandTypeGrantSelfGuard. Loud, at setup, before any game.
        if (land_type_grant)
        {
            const std::string why = LandTypeGrantSelfGuard(deck, islandize);
            if (!why.empty())
            {
                std::fprintf(stderr, "%s\n", why.c_str());
                std::fflush(stderr);
                std::exit(3);
            }
        }
        // Same reasoning, no lever: a clear bit PROVES no Blood Sun can be on the battlefield, so every
        // LandNonManaAbilitiesSuppressed walk is dead code for that deck (core/LandAbilityLoss.h).
        state.deck_has_land_ability_loss = garth || land_ability_loss;
        // Same discipline (Curses 2026-12-24): a clear bit proves no land wipe can resolve, so the land-position
        // axis stays closed for every deck without one (LandOrderMatters).
        state.deck_has_land_wipe         = garth || land_wipe;
        state.deck_has_land_enter_draw   = garth || land_enter_draw;
        // THE SELF-GUARD (docs/design/blood-sun-pipeline.md 2.4): a Blood Sun list must not hold a land whose
        // ability Blood Sun removes but no chokepoint gates -- that land would keep playing its ability. Loud, at
        // setup, before any game: the fix is to gate the ability (or drop the land), never to play on.
        if (land_ability_loss)
        {
            const std::string why = LandAbilityLossSelfGuard(deck);
            if (!why.empty())
            {
                std::fprintf(stderr, "%s\n", why.c_str());
                std::fflush(stderr);
                std::exit(3);
            }
        }
        state.deck_has_chosen_color_pump = garth || chosen_color_pump;
        // Same reasoning, and no lever either: a clear bit PROVES no landfall or
        // land-play watcher can make this deck's land position matter.
        state.deck_has_landfall          = garth || landfall;
        // Same reasoning, no lever: a clear bit proves FireScryWatchers' walk finds no scry watcher.
        state.deck_has_scry_watcher      = garth || scry_watcher;
        state.deck_tracks_noncombat_damage = garth || track_noncombat;
        // Same reasoning, no lever: a clear bit proves no look-top trigger (Risen Reef) can be recorded.
        state.deck_has_look_top_watcher  = garth || look_top_watcher;
        // Not a walk gate but a dominance premise (the payment refine's float-for-source trade). NOT held open
        // by Garth: his copies are six fixed cards (Disenchant, Braingeyser, Terror, Shivan Dragon, Regrowth,
        // Black Lotus), none of which untaps anything, and Regrowth returns only this deck's own cards -- the
        // ones scanned here. (Holding it open cost FiveColour every trade: 2,019 refines -> 0 on 3 games.)
        state.deck_has_mana_untapper     = mana_untapper;
        state.deck_untap_cover           = mana_untapper ? untap_cover : 0;
        // Same reasoning, no lever: a clear bit PROVES TopLandPlayStaticSource's walk finds no
        // play-from-top permanent, so every library-top land read is dead code for that deck.
        state.deck_has_top_land_play     = garth || top_land;
        // Same reasoning, no lever (Maze's End I3): a clear bit proves no Exploration / Burgeoning / Manabond exists,
        // so the untap walk, the site-10 extra-drop route and the crossing-land digit are dead code for that deck.
        state.deck_has_static_land_drops = garth || static_land_drops;
        state.deck_has_crossing_land_put = garth || crossing_land_put;
        state.deck_has_upkeep_shrines     = garth || upkeep_shrines;
        state.deck_has_first_main_shrines = garth || first_main_shrines;
        state.deck_has_enchantment_land   = garth || enchantment_land;
        // Paradox Haze's additional upkeep repeats only the Shrine triggers (PerformUpkeepShrines). Any other upkeep trigger in
        // the deck would silently fire once instead of twice, so refuse the deck and name the card.
        if (!extra_upkeep_card.empty() && !other_upkeep_card.empty())
        {
            throw std::runtime_error(extra_upkeep_card + ": its additional upkeep repeats only Shrine triggers, and this deck also "
                                     "holds " + other_upkeep_card + ", which acts at the upkeep. Model that card's second upkeep first.");
        }
        // Same reasoning: a clear bit proves no land-search source can exist (the stamp IS the
        // master param every land-search site tests), so skipping its walks is dead-code elimination.
        state.deck_has_land_search       = garth || land_search;
        // No Garth clause: a Garth copy is cast from no library, so only the param itself can matter.
        state.deck_has_library_search_cast = library_search_cast;
        // Same reasoning, no lever: a clear bit proves FireEtbWatchers' subtype-enter draw walk finds no
        // watcher (the stamp tests the very param the walk tests).
        state.deck_has_other_subtype_enter_draw = garth || subtype_enter_draw;
        // Same reasoning, no lever: a clear bit proves the reconfigure refresh and the equipment
        // double-strike walk find nothing (each stamp tests the very param its walk tests).
        state.deck_has_reconfigure       = garth || reconfigure;
        state.deck_has_equip_ds_grant    = garth || equip_ds_grant;
        // Same reasoning, no lever: a clear bit proves no card can return a graveyard Equipment to the
        // battlefield, so the site-10 window's snapshot is provably empty and its test provably false.
        state.deck_has_gy_equipment_return = garth || gy_equipment_return;
        // Same reasoning, no lever: a clear bit proves FirstEquipWaiverOnBattlefield's walk finds no
        // waiver source (the stamp tests the very params the walk tests).
        state.deck_has_first_equip_waiver  = garth || first_equip_waiver;
        // Same reasoning, no lever: a clear bit proves no Raubahn can exist, so the attack-attach axis
        // scan and the projection's CountAttackAttachPump scan are provably empty.
        state.deck_has_attack_attach       = garth || attack_attach;
        // Same reasoning, no lever: a clear bit proves AssignsCombatDamageByToughness's walk finds no source.
        state.deck_has_toughness_damage    = garth || toughness_damage;
        // Same reasoning, no lever: a clear bit proves no counter pinger can exist, so CounterPingFinish,
        // the CounterPingReach projection term and the Heliod bump scan are dead code for that deck.
        state.deck_has_counter_ping        = garth || counter_ping;
        // Same reasoning, no lever: a clear bit proves no tap pinger can exist, so the Browbeat pre-ping
        // variant is never emitted and the opt-ping record is never written.
        state.deck_has_tap_ping            = garth || tap_ping;
        // Same reasoning, no lever: a clear bit proves no targeted land-ETB pump can exist, so its target axis
        // and its land-position variant are never emitted.
        state.deck_has_land_etb_target     = garth || land_etb_target;
        // Same reasoning, no lever: a clear bit proves no end-step reanimator can exist, so the end-step
        // Grace walk (both worlds) and the plan axis's consumer scan are dead code for that deck.
        state.deck_has_endstep_reanimate   = garth || endstep_reanimate;
        state.deck_has_endstep_blink       = garth || endstep_blink || (venser_return && (etb_choose || aura_card));
        state.deck_has_exile_watcher       = garth || exile_watcher;
        // Same reasoning, no lever: a clear bit proves no Sterling Grove can exist, so the shroud grant's
        // board walk (EnchantmentShroudFromGrant) finds nothing for that deck.
        state.deck_has_enchantment_shroud  = garth || ench_shroud;
        // Same reasoning, no lever: a clear bit proves no modal attack trigger can exist, so the Tectonic
        // axis's cast-route scan is dead code for that deck.
        state.deck_has_attack_modal        = garth || attack_modal;
        state.deck_has_combat_put          = garth || combat_put;
        // Same reasoning, no lever: a clear bit proves no upkeep graveyard reanimator (Emeria) can exist,
        // so the upkeep walk (both worlds) and the plan axis's consumer scan are dead code for that deck.
        state.deck_has_upkeep_reanimate    = garth || upkeep_reanimate;
        state.deck_has_upkeep_self_return   = garth || upkeep_self_return;
        state.deck_has_upkeep_hand_lifegain = garth || upkeep_hand_lifegain;
        state.deck_has_cast_discard         = garth || cast_discard;
        // Same reasoning, no lever: a clear bit proves no echo permanent can exist, so the echo axis's
        // per-plan walk (AppendSubdecisionAxes) finds no obligation and is dead code for that deck.
        state.deck_has_echo                = garth || echo;
        // Shadowborn INT-2, same reasoning, no lever: a clear bit proves no morbid reader / count anthem /
        // demon trigger can exist, so the morbid key fold, the count-anthem pass and the three trigger
        // walks (both worlds) and the demon-trigger plan axis are dead code for that deck.
        state.deck_has_morbid              = garth || morbid;
        state.deck_has_revolt              = garth || revolt;
        // Same reasoning, no lever: a clear bit proves no card reads player_dealt_damage_this_turn, so
        // its key folds are dead for that deck.
        state.deck_reads_damage_dealt      = garth || reads_damage_dealt;
        // A provider main-2 rule reading the NONCOMBAT damage bit (GameState::deck_m2_tracks_noncombat). The
        // scenario harness attaches the provider before this stamp; SetupGame attaches it after and re-stamps.
        state.deck_m2_tracks_noncombat     = state.deck_reads_damage_dealt && state.m_provider != nullptr
                                          && state.m_provider->Main2RuleReadsNoncombatDamage();
        StampWaveOpalSweep(state, deck);   // Parallax Wave + Opalescence (USER ruling 7); re-stamped in SetupGame
        state.deck_has_count_anthem        = garth || count_anthem;
        state.deck_has_demon_triggers      = garth || demon_triggers;
        state.deck_has_least_power_destroy = garth || least_power_destroy;   // Drop of Honey
        state.deck_has_opp_discard_watcher = garth || opp_discard_watcher;   // Tourach, Dread Cantor
        state.deck_has_sac_named           = garth || sac_named;
        // Same reasoning, no lever: a clear bit proves no spell can have ripple (no granter, no innate
        // instance), so every ripple scan (RippleInstances, the pin pass, the upkeep fan) is dead code.
        state.deck_has_ripple              = garth || ripple;
        // Same reasoning, no lever: a clear bit proves no Defense of the Heart can exist, so the searched put-list
        // fan's battlefield walk at every turn boundary (BoundaryFan) is dead code for that deck.
        state.deck_has_sac_tutor           = garth || sac_tutor;
        // Same reasoning, no lever: a clear bit proves no permanent can carry a draw trigger or a
        // damage->draw grant, so every ResolveDrawTriggers flush and the combat hook are dead code.
        state.deck_has_draw_ping           = garth || draw_ping;
        state.deck_has_turn_gods            = garth || turn_gods;
        // Curses (enchant_player): a clear bit proves no permanent can be a player Curse, so the upkeep walk, the
        // opponent-turn kill credit, the P/T scan and the negative-static SBA sweeps are dead code. Garth copies
        // no Aura, so he does not hold these open.
        state.deck_has_player_curses        = player_curses;
        state.deck_has_curse_pt             = curse_pt;
        state.deck_has_dredge              = garth || dredge;
        state.deck_has_cond_haste          = garth || cond_haste;
        // Same reasoning, no lever: a clear bit proves no permanent can watch the opponent's life loss,
        // so FireOppLifeLossWatchers' battlefield walk is dead code.
        state.deck_has_opp_loss_lifegain   = garth || opp_loss_lifegain;
        // Same reasoning, no lever: a clear bit proves no discard can be a madness discard (the stamp
        // tests the very params MadnessCostsFor reads), so the per-discard lookup is dead code.
        state.deck_has_madness             = garth || madness;
        // Graveyard ORDER (Krovikan Horror): the behavioural gate of every order-aware site (GameState::deck_reads_gy_order).
        // Read off the same mask EOT dominance uses, so the two can never disagree about whether order is observable.
        state.deck_reads_gy_order          = (DeckGraveyardReaders(deck) & GyR_GraveyardOrder) != 0;
        // Same reasoning, no lever: a clear bit proves no transform source / steal source can exist.
        state.deck_has_transform           = garth || transform;
        state.deck_has_tap_steal           = garth || tap_steal;
        // MTG_ETB_WATCHER_GATES (default ON): with the lever off the two new flags stay at their
        // GameState default of TRUE, i.e. both scans keep running exactly as before -- which is the
        // control arm of the cost A/B, carried per job so one pooled batch measures both.
        if (EtbWatcherGatesEnabled())
        {
            state.deck_has_subtype_enter_counters = garth || subtype_enter_counters;
            state.deck_has_etb_counter_payer      = garth || etb_counter_payer;
            state.deck_has_self_bounce_etb        = garth || self_bounce_etb;
            state.deck_has_token_doubler          = garth || token_doubler;
            state.deck_has_counter_doubler        = garth || counter_doubler;
        }
        // Exact, no lever: a clear bit proves EnterTriggerCount is 1 for every entrant (no doubler can exist).
        state.deck_has_enter_trigger_doubler = garth || enter_trigger_doubler;
        EnterDoublerDeckGate(state, deck);
        // Its own lever (MTG_ENTER_WATCHER_GATE), not MTG_ETB_WATCHER_GATES: this one is worth a
        // slot of its own because it is the largest of the family and must be measurable alone --
        // sharing the lever above would have made its control arm turn off six gates at once.
        if (EnterWatcherGateEnabled())
        {
            state.deck_has_creature_enter_watcher = garth || creature_enter_watcher;
        }
    }
    // PREVENT DAMAGE (2026-09-27): arm the damage-event model (core/DamageEvents.h) iff the deck --
    // main OR sideboard, since a wish reaches the sideboard -- carries a card that makes our own
    // damage or our lifegain observable: Tamanoa (noncreature damage -> lifegain), Manabarbs (land
    // taps deal damage), Purity (prevention -> lifegain), Rhox Faithmender / Bilbo (lifegain
    // replacement). Vito / Dina are deliberately NOT arming terms: their watchers are param-gated in
    // FireLifegainWatchers and need nothing else, so a deck running only a drain watcher keeps the
    // legacy pain model. Stamped HERE because every entry point -- GoldFishRunner::SetupGame (the
    // runner, the batch, the analyzer, the keep generators), the scenario harness and the
    // cast-order report -- calls this one function; nothing may arm it anywhere else.
    // own_death_live: armed decks, plus every deck under the measurement-only MTG_OWN_DEATH_ALL=1
    // (default OFF, so every unarmed deck is byte-identical).
    {
        auto arms = [](const std::vector<Card>& zone)
        {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (!d) { continue; }
                const CardParams& p = d->params;
                if (p.noncreature_damage_lifegain || p.land_tap_damage_each_player > 0
                    || p.prevent_noncombat_to_self_gain || p.lifegain_multiplier > 1
                    || p.lifegain_plus > 0)
                { return true; }
            }
            return false;
        };
        state.dmg_events_armed = arms(deck.mainboard) || arms(deck.sideboard);
        // DAMAGE REFLECTION (Stuffy Doll, 2026-11-17): arm the creature-damage pipeline
        // (core/DamageReflection.h) iff the deck -- main OR sideboard, the same reach as above --
        // carries a card whose trigger reads "is dealt damage". Boros Reckoner arms Minotaur too; that
        // deck never damages a creature, so no pipeline code runs in its games.
        auto rfx_arms = [](const std::vector<Card>& zone)
        {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (d->params.reflect_dealt_damage != CardParams::ReflectTo::None
                          || d->params.grants_reflect_to_subtype != CardParams::ReflectTo::None   // Spiteful Sliver
                          || d->params.aura_host_damage_back                       // + Guilty Conscience
                          || d->params.redirect_shield                             // + en-Kor shields
                          || d->params.redirect_pull_cost.has_value())) { return true; }   // + Shaman's pull
            }
            return false;
        };
        state.reflect_armed = rfx_arms(deck.mainboard) || rfx_arms(deck.sideboard);
        // inf_life_possible (see GameState): the one card class that can stamp inf_life_turn.
        auto inf_arms = [](const std::vector<Card>& zone)
        {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.persist && d->params.etb_self_lifegain > 0) { return true; }
            }
            return false;
        };
        state.inf_life_possible = inf_arms(deck.mainboard) || inf_arms(deck.sideboard);
        static const bool s_own_death_all = EnvOn("MTG_OWN_DEATH_ALL");   // DEFAULT OFF; measurement only
        // VAMPIRES (A1, 2026-10-18; ledger open question 6 -- default ON, PROVISIONAL): Asylum Visitor's
        // MANDATORY upkeep life loss (hellbent_upkeep_life_loss) and Voldaren Estate's pay-1-life
        // coloured mana (tap_blood_cost marks the Estate; its pain is tap_self_damage) can take our
        // own life to 0 in a long game, so our own death must be able to end it (CR 704.5a).
        // Midrange Burn adds Fiery Islet's explicit life cost and Price of Progress's self damage.
        auto life_cost_live = [](const std::vector<Card>& zone)
        {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (d->params.hellbent_upkeep_life_loss > 0 || d->params.upkeep_life_loss > 0   // + Phyrexian Arena
                          || d->params.tap_blood_cost.has_value()
                          || d->params.tap_is_life_payment || d->params.damage_per_nonbasic_land > 0
                          // A life lock does not prevent losing at a nonpositive total. Keep the
                          // ordinary own-loss checks live before, during and after its presence.
                          || d->params.controller_life_cant_change
                          || d->params.etb_damage_each_player_per_nonbasic_land > 0
                          // WORLDFIRE (2026-11-21): "each player's life total becomes 1" leaves us at 1,
                          // where a fetchland's 1 life is lethal; the executor already loses at the turn's
                          // end, so the rollout must see the same death.
                          || d->params.each_player_life_becomes >= 0
                          // BLOOD SUN (D1, USER 2026-11-20: "Yes, running out of life is a loss, so the deck
                          // should not fastbond so much that it loses."): armed from each card's OWN param, the
                          // Stuffy Doll precedent. These params are carried by no other list's cards.
                          || d->params.land_play_damage_after_first > 0     // Fastbond (step 4)
                          || d->params.lose_life_on_resolve > 0             // Grim Tutor (step 5)
                          // WILD PAIR B2 (2026-12-25): Griselbrand's "Pay 7 life" can be paid down to exactly 0
                          // (CR 119.4), which loses at the next state-based check (CR 704.5a) -- armed from the
                          // card's OWN param (the Stuffy Doll precedent). With it armed, Ancient Tomb's 2 damage
                          // per tap can kill us too.
                          || d->params.pay_life_draw_life > 0
                          // Firestorm's exact-X target set can name us, so self-damage must be a real loss.
                          || d->params.cast_discard_x
                          // Master of Death's upkeep return pays life.
                          || d->params.upkeep_return_self_gy_life_cost > 0
                          // Human Reservoir activations may legally pay down to zero. The
                          // resulting state-based loss must precede the damage resolving.
                          || (HumanReservoirManualActivationOn() && d->params.pay_life_damage > 0)))
                { return true; }
            }
            return false;
        };
        // STUFFY DOLL (step 4, 2026-11-17): a Doll whose chosen player is US deals us the damage it is
        // dealt, so our own death must be able to end the game (CR 704.5a; the Doll ruling "you lose the
        // game before its triggered ability goes on the stack"). Armed from the Doll's OWN param, never
        // from reflect_armed -- that would move Minotaur (Boros Reckoner), whose play this must not touch.
        auto doll_live = [](const std::vector<Card>& zone)
        {
            for (const Card& c : zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && d->params.etb_choose_player) { return true; }
            }
            return false;
        };
        state.own_death_live = state.dmg_events_armed || s_own_death_all
                            || life_cost_live(deck.mainboard) || life_cost_live(deck.sideboard)
                            || doll_live(deck.mainboard) || doll_live(deck.sideboard);
    }
    // SPELL-COST REDUCERS (see GameState::deck_has_cost_reducer): can anything that ever reaches a
    // battlefield in this game reduce the cost of a spell we cast? EffectiveSpellCost walks the
    // whole battlefield three times for these, two of those walks gated only on the spell having
    // ANY subtype -- true of every creature and every Equipment -- so on a deck with no reducer the
    // walks are provably no-ops that cost 33M of the run's 130M LookupCached calls.
    //
    // THE PREDICATE MIRRORS THE CONSUMER'S exactly, clause for clause, because a stamp that is
    // narrower than the walk it gates silently drops a real discount (which UNDERCHARGES a spell and
    // changes play). Widen both together or neither.
    //
    // Mainboard + sideboard (a wish reaches the sideboard) + the selected passive opponent list: the
    // opponent never casts, so this function's answer can only ever be about our own spells, but
    // scanning their 60 makes the gate true by construction instead of by that argument. Garth
    // One-Eye materialises cards from outside every decklist, so he holds the gate open.
    {
        auto reduces = [](const CardParams& p)
        {
            return !p.reduces_spell_color.empty()
                || !p.reduces_spell_subtype.empty()
                || p.anvil_spell_discount > 0
                || p.chooses_creature_type
                || (!p.reduces_subtype_colored_subtype.empty()
                    && p.reduces_subtype_colored_cost.has_value());
        };
        bool any = false;
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (reduces(d->params) || d->params.garth_copy_ability)) { any = true; break; }
            }
            if (any) { break; }
        }
        if (!any)
        {
            for (const std::pair<const char*, int>& e : opponentdeck::List(state.game_seed,
                                                              DeckUsesDiverseOpponentPool(deck)))
            {
                const CardDefinition* d = CardDatabase::Instance().Lookup(e.first);
                if (d && reduces(d->params)) { any = true; break; }
            }
        }
        state.deck_has_cost_reducer = any;
        // Thalia's SYMMETRIC noncreature tax: same scanned set (mainboard + sideboard + the
        // selected passive opponent's 60), so the gate is sound for an opponent taxer too.
        bool tax = false;
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d && (d->params.noncreature_spell_tax > 0 || d->params.garth_copy_ability))
                { tax = true; break; }
            }
            if (tax) { break; }
        }
        if (!tax)
        {
            for (const std::pair<const char*, int>& e : opponentdeck::List(state.game_seed,
                                                              DeckUsesDiverseOpponentPool(deck)))
            {
                const CardDefinition* d = CardDatabase::Instance().Lookup(e.first);
                if (d && d->params.noncreature_spell_tax > 0) { tax = true; break; }
            }
        }
        state.deck_has_spell_tax = tax;
    }
    // CREATURE-SPELL COLOURS (see GameState::deck_creature_pip_colors): which colours a
    // colored_creature_only source's restricted half could ever pay in this game. Every creature
    // card's coloured pips -- the flat ints carry hybrid / phyrexian / twobrid pips baked into their
    // FIRST colour, so a hybrid's second half is added from hybrid_pair. Mainboard + sideboard (a
    // wish reaches it). Garth materialises cards from outside every list, so he holds every bit, as
    // he holds every gate above. Erring WIDE only keeps the historical ladder for a source.
    // ...and the same over EVERY NONLAND card (GameState::deck_spell_pip_colors; read by Maze's End's rank only).
    {
        std::uint8_t mask = 0, spell_mask = 0;
        int colour_copies[5] = {};   // nonland mainboard copies per colour (GameState::deck_spell_major_color)
        bool garth = false;
        for (const std::vector<Card>* zone : { &deck.mainboard, &deck.sideboard })
        {
            for (const Card& c : *zone)
            {
                const CardDefinition* d = CardDatabase::Instance().LookupCached(c);
                if (d == nullptr) { continue; }
                if (d->params.garth_copy_ability) { garth = true; }
                if (d->card.IsLand()) { continue; }
                const ManaCost& m = d->card.m_mana_cost;
                std::uint8_t cm = 0;
                const int pips[5] = { m.white, m.blue, m.black, m.red, m.green };
                for (int k = 0; k < 5; ++k) { if (pips[k] > 0) { cm |= static_cast<std::uint8_t>(1u << k); } }
                for (int h = 0; h < m.hybrid_count && h < 6; ++h)
                {
                    const int a = m.hybrid_pair[h] >> 4, b = m.hybrid_pair[h] & 0xF;
                    if (a < 5) { cm |= static_cast<std::uint8_t>(1u << a); }
                    if (b < 5) { cm |= static_cast<std::uint8_t>(1u << b); }
                }
                spell_mask |= cm;
                if (d->card.IsCreature()) { mask |= cm; }
                if (zone == &deck.mainboard)
                { for (int k = 0; k < 5; ++k) { if (cm & (1u << k)) { ++colour_copies[k]; } } }
            }
        }
        state.deck_creature_pip_colors = garth ? std::uint8_t{0x1F} : mask;
        state.deck_spell_pip_colors    = garth ? std::uint8_t{0x1F} : spell_mask;
        int major = -1, top = 0, second = 0;
        for (int k = 0; k < 5; ++k)
        {
            if (colour_copies[k] > top) { second = top; top = colour_copies[k]; major = k; }
            else if (colour_copies[k] > second) { second = colour_copies[k]; }
        }
        state.deck_spell_major_color = (garth || major < 0 || top == second) ? std::uint8_t{0xFF}
                                                                             : static_cast<std::uint8_t>(major);
    }
    // NOTE: opponent_library_dealt is deliberately NOT stamped here. It means "a library was
    // actually dealt", and only opponentdeck::Deal may raise it -- see the comment there. Callers
    // that stamp traits without running SetupGame (the scenario harness) must otherwise get the
    // old, safe model rather than a flag promising a zone nobody filled.
}


void GoldFishRunner::StampReachableOpponentRules(GameState& state, const Decklist& own_deck)
{
    for (const Permanent& permanent : state.battlefield)
    {
        const auto* d = CardDatabase::Instance().LookupCached(permanent.card);
        if (d && (d->params.draw_next_turn_upkeep > 0 || d->params.etb_ring_tempts > 0 || d->params.cast_trigger_instant_sorcery_damage_each_opponent > 0
            || !d->params.cast_token_keywords.empty())) { state.stack_rules_observable = true; }
    }
    if (!state.triad_rules_observable)
    {
        // A scenario may stage the enabler directly instead of listing it in
        // its own library. This is setup only, before any decision is made.
        for (const Permanent& permanent : state.battlefield)
        {
            const auto* definition = CardDatabase::Instance().LookupCached(permanent.card);
            if (definition && definition->params.upkeep_triad_exile_free_play)
            { state.triad_rules_observable = true; break; }
        }
    }
    if (!state.triad_rules_observable) { return; }
    Decklist reachable = own_deck;
    auto append = [&](const auto& zone)
    { reachable.mainboard.insert(reachable.mainboard.end(), zone.begin(), zone.end()); };
    append(state.players[1].library); append(state.players[1].hand);
    append(state.opponent2_library); append(state.opponent2_hand);

    // Reuse the authoritative parameter predicates once at setup. The probe
    // owns no live zones or provider policy. Preserve the thread's event state;
    // StampDeckTraits normally resets these when creating a brand-new game. (Pending own enter triggers live in
    // GameState::pending_etb_bounces, so the fresh `rules` state cannot disturb the caller's.)
    struct PreserveSetupQueues
    {
        decltype(g_pending_self_bounces) self = std::move(g_pending_self_bounces);
        decltype(g_pending_look_top) look = std::move(g_pending_look_top);
        decltype(g_pending_zero_toughness) zero = std::move(g_pending_zero_toughness);
        int depth = g_own_etb_depth;
        bool draining = g_look_top_draining;
        ~PreserveSetupQueues()
        {
            g_pending_self_bounces = std::move(self);
            g_pending_look_top = std::move(look);
            g_pending_zero_toughness = std::move(zero);
            g_own_etb_depth = depth;
            g_look_top_draining = draining;
        }
    } preserve;
    GameState rules;
    rules.game_seed = state.game_seed;
    StampDeckTraits(rules, reachable);

    // Presence/readers are monotone across the actually dealt reachable pool.
    // Own-deck provider, dependency policy, Vial ceiling, phase classification,
    // major colour and all live counters/zones remain authoritative in state.
    state.deck_has_annihilator = state.deck_has_annihilator || rules.deck_has_annihilator;
    state.deck_has_ascend = state.deck_has_ascend || rules.deck_has_ascend;
    state.deck_has_attack_attach = state.deck_has_attack_attach || rules.deck_has_attack_attach;
    state.deck_has_attack_choose_one = state.deck_has_attack_choose_one || rules.deck_has_attack_choose_one;
    state.deck_has_attack_count = state.deck_has_attack_count || rules.deck_has_attack_count;
    state.deck_has_attack_dig_hand = state.deck_has_attack_dig_hand || rules.deck_has_attack_dig_hand;
    state.deck_has_attack_modal = state.deck_has_attack_modal || rules.deck_has_attack_modal;
    state.deck_has_attack_reanimate = state.deck_has_attack_reanimate || rules.deck_has_attack_reanimate;
    state.deck_has_attack_threshold = state.deck_has_attack_threshold || rules.deck_has_attack_threshold;
    state.deck_has_attack_untap = state.deck_has_attack_untap || rules.deck_has_attack_untap;
    state.deck_has_cast_target_trigger = state.deck_has_cast_target_trigger || rules.deck_has_cast_target_trigger;
    state.deck_has_chosen_color_pump = state.deck_has_chosen_color_pump || rules.deck_has_chosen_color_pump;
    state.deck_has_combat_damage_dig = state.deck_has_combat_damage_dig || rules.deck_has_combat_damage_dig;
    state.deck_has_combat_proliferate = state.deck_has_combat_proliferate || rules.deck_has_combat_proliferate;
    state.deck_has_combat_put = state.deck_has_combat_put || rules.deck_has_combat_put;
    state.deck_has_cond_haste = state.deck_has_cond_haste || rules.deck_has_cond_haste;
    state.deck_has_cost_reducer = state.deck_has_cost_reducer || rules.deck_has_cost_reducer;
    state.deck_has_count_anthem = state.deck_has_count_anthem || rules.deck_has_count_anthem;
    state.deck_has_counter_doubler = state.deck_has_counter_doubler || rules.deck_has_counter_doubler;
    state.deck_has_counter_ping = state.deck_has_counter_ping || rules.deck_has_counter_ping;
    state.deck_has_creature_enter_watcher = state.deck_has_creature_enter_watcher || rules.deck_has_creature_enter_watcher;
    state.deck_has_crossing_land_put = state.deck_has_crossing_land_put || rules.deck_has_crossing_land_put;
    state.deck_has_upkeep_shrines = state.deck_has_upkeep_shrines || rules.deck_has_upkeep_shrines;
    state.deck_has_first_main_shrines = state.deck_has_first_main_shrines || rules.deck_has_first_main_shrines;
    state.deck_has_enchantment_land = state.deck_has_enchantment_land || rules.deck_has_enchantment_land;
    state.deck_has_cycle_draw_replacement = state.deck_has_cycle_draw_replacement || rules.deck_has_cycle_draw_replacement;
    state.deck_has_damage_replacement = state.deck_has_damage_replacement || rules.deck_has_damage_replacement;
    state.deck_has_opp_damage_replacement = state.deck_has_opp_damage_replacement || rules.deck_has_opp_damage_replacement;
    state.deck_has_wild_pair = state.deck_has_wild_pair || rules.deck_has_wild_pair;
    state.deck_has_sac_power_etb = state.deck_has_sac_power_etb || rules.deck_has_sac_power_etb;
    state.deck_has_enter_dies_choice = state.deck_has_enter_dies_choice || rules.deck_has_enter_dies_choice;
    state.deck_has_type_protection = state.deck_has_type_protection || rules.deck_has_type_protection;
    state.deck_has_deeproot_pilgrimage = state.deck_has_deeproot_pilgrimage || rules.deck_has_deeproot_pilgrimage;
    state.deck_has_demon_triggers = state.deck_has_demon_triggers || rules.deck_has_demon_triggers;
    state.deck_has_devotion_creature = state.deck_has_devotion_creature || rules.deck_has_devotion_creature;
    state.deck_has_discard_land_damage = state.deck_has_discard_land_damage || rules.deck_has_discard_land_damage;
    state.deck_has_discard_scry_watcher = state.deck_has_discard_scry_watcher || rules.deck_has_discard_scry_watcher;
    state.deck_has_dragon_ping = state.deck_has_dragon_ping || rules.deck_has_dragon_ping;
    state.deck_has_draw_cap = state.deck_has_draw_cap || rules.deck_has_draw_cap;
    state.deck_has_draw_ping = state.deck_has_draw_ping || rules.deck_has_draw_ping;
    state.deck_has_dredge = state.deck_has_dredge || rules.deck_has_dredge;
    state.deck_has_echo = state.deck_has_echo || rules.deck_has_echo;
    state.deck_has_empty_hand_draw_replacement = state.deck_has_empty_hand_draw_replacement || rules.deck_has_empty_hand_draw_replacement;
    state.deck_has_enchantment_shroud = state.deck_has_enchantment_shroud || rules.deck_has_enchantment_shroud;
    state.deck_has_endstep_reanimate = state.deck_has_endstep_reanimate || rules.deck_has_endstep_reanimate;
    state.deck_has_endstep_self_sac = state.deck_has_endstep_self_sac || rules.deck_has_endstep_self_sac;
    state.deck_has_eot_tap_put = state.deck_has_eot_tap_put || rules.deck_has_eot_tap_put;
    state.deck_has_equip_ds_grant = state.deck_has_equip_ds_grant || rules.deck_has_equip_ds_grant;
    state.deck_has_equip_mana_grant = state.deck_has_equip_mana_grant || rules.deck_has_equip_mana_grant;
    state.deck_has_etb_counter_payer = state.deck_has_etb_counter_payer || rules.deck_has_etb_counter_payer;
    state.deck_has_extra_combat = state.deck_has_extra_combat || rules.deck_has_extra_combat;
    state.deck_has_extra_turn = state.deck_has_extra_turn || rules.deck_has_extra_turn;
    state.deck_has_first_equip_waiver = state.deck_has_first_equip_waiver || rules.deck_has_first_equip_waiver;
    state.deck_has_free_turn = state.deck_has_free_turn || rules.deck_has_free_turn;
    state.deck_has_gy_equipment_return = state.deck_has_gy_equipment_return || rules.deck_has_gy_equipment_return;
    state.deck_has_gy_shuffle = state.deck_has_gy_shuffle || rules.deck_has_gy_shuffle;
    state.deck_library_ids |= rules.deck_library_ids;
    state.deck_has_islandize = state.deck_has_islandize || rules.deck_has_islandize;
    state.deck_has_land_type_grant = state.deck_has_land_type_grant || rules.deck_has_land_type_grant;
    state.deck_has_land_ability_loss = state.deck_has_land_ability_loss || rules.deck_has_land_ability_loss;
    state.deck_has_land_wipe = state.deck_has_land_wipe || rules.deck_has_land_wipe;
    state.deck_has_land_enter_draw = state.deck_has_land_enter_draw || rules.deck_has_land_enter_draw;
    state.deck_has_land_aura = state.deck_has_land_aura || rules.deck_has_land_aura;
    state.deck_has_land_etb_target = state.deck_has_land_etb_target || rules.deck_has_land_etb_target;
    state.deck_has_land_search = state.deck_has_land_search || rules.deck_has_land_search;
    state.deck_has_library_search_cast = state.deck_has_library_search_cast || rules.deck_has_library_search_cast;
    state.deck_has_land_tap_bonus = state.deck_has_land_tap_bonus || rules.deck_has_land_tap_bonus;
    state.deck_has_landfall = state.deck_has_landfall || rules.deck_has_landfall;
    state.deck_has_least_power_destroy = state.deck_has_least_power_destroy || rules.deck_has_least_power_destroy;
    state.deck_has_look_top_watcher = state.deck_has_look_top_watcher || rules.deck_has_look_top_watcher;
    state.deck_has_madness = state.deck_has_madness || rules.deck_has_madness;
    state.deck_has_mana_grant = state.deck_has_mana_grant || rules.deck_has_mana_grant;
    // The cover is a min over the untappers: both sides' untappers bind (an unstamped side reads 0).
    if (rules.deck_has_mana_untapper)
    {
        state.deck_untap_cover = state.deck_has_mana_untapper
                               ? UntapCoverMinAtWill(state.deck_untap_cover, rules.deck_untap_cover) : rules.deck_untap_cover;
    }
    state.deck_has_mana_untapper = state.deck_has_mana_untapper || rules.deck_has_mana_untapper;
    state.deck_has_miracle = state.deck_has_miracle || rules.deck_has_miracle;
    state.deck_has_morbid = state.deck_has_morbid || rules.deck_has_morbid;
    state.deck_has_morph = state.deck_has_morph || rules.deck_has_morph;
    state.deck_has_ondemand_sac = state.deck_has_ondemand_sac || rules.deck_has_ondemand_sac;
    state.deck_has_opp_discard_watcher = state.deck_has_opp_discard_watcher || rules.deck_has_opp_discard_watcher;
    state.deck_has_opp_loss_lifegain = state.deck_has_opp_loss_lifegain || rules.deck_has_opp_loss_lifegain;
    state.deck_has_other_subtype_enter_draw = state.deck_has_other_subtype_enter_draw || rules.deck_has_other_subtype_enter_draw;
    state.deck_has_prophets = state.deck_has_prophets || rules.deck_has_prophets;
    state.deck_has_reconfigure = state.deck_has_reconfigure || rules.deck_has_reconfigure;
    state.deck_has_revolt = state.deck_has_revolt || rules.deck_has_revolt;
    state.deck_has_ripple = state.deck_has_ripple || rules.deck_has_ripple;
    state.deck_has_sac_mana_outlet = state.deck_has_sac_mana_outlet || rules.deck_has_sac_mana_outlet;
    state.deck_has_sac_named = state.deck_has_sac_named || rules.deck_has_sac_named;
    state.deck_has_sac_tutor = state.deck_has_sac_tutor || rules.deck_has_sac_tutor;
    state.deck_has_scry_watcher = state.deck_has_scry_watcher || rules.deck_has_scry_watcher;
    state.deck_has_self_bounce_etb = state.deck_has_self_bounce_etb || rules.deck_has_self_bounce_etb;
    state.deck_has_self_gy_cast = state.deck_has_self_gy_cast || rules.deck_has_self_gy_cast;
    state.deck_has_soulbond = state.deck_has_soulbond || rules.deck_has_soulbond;
    state.deck_has_spell_target_watch = state.deck_has_spell_target_watch || rules.deck_has_spell_target_watch;
    state.deck_has_spell_tax = state.deck_has_spell_tax || rules.deck_has_spell_tax;
    state.deck_has_static_land_drops = state.deck_has_static_land_drops || rules.deck_has_static_land_drops;
    state.deck_has_static_life_locks = state.deck_has_static_life_locks || rules.deck_has_static_life_locks;
    state.deck_has_storied = state.deck_has_storied || rules.deck_has_storied;
    state.deck_has_subtype_enter_counters = state.deck_has_subtype_enter_counters || rules.deck_has_subtype_enter_counters;
    state.deck_has_tap_ping = state.deck_has_tap_ping || rules.deck_has_tap_ping;
    state.deck_has_tap_steal = state.deck_has_tap_steal || rules.deck_has_tap_steal;
    state.deck_has_token_doubler = state.deck_has_token_doubler || rules.deck_has_token_doubler;
    state.deck_has_top_land_play = state.deck_has_top_land_play || rules.deck_has_top_land_play;
    state.deck_has_toughness_damage = state.deck_has_toughness_damage || rules.deck_has_toughness_damage;
    state.deck_has_transform = state.deck_has_transform || rules.deck_has_transform;
    state.deck_has_turn_gods = state.deck_has_turn_gods || rules.deck_has_turn_gods;
    state.deck_has_type_statics = state.deck_has_type_statics || rules.deck_has_type_statics;
    state.deck_has_unconditional_endstep_tokens = state.deck_has_unconditional_endstep_tokens || rules.deck_has_unconditional_endstep_tokens;
    state.deck_has_upkeep_reanimate = state.deck_has_upkeep_reanimate || rules.deck_has_upkeep_reanimate;
    state.deck_has_upkeep_self_return = state.deck_has_upkeep_self_return || rules.deck_has_upkeep_self_return;
    state.deck_has_upkeep_hand_lifegain = state.deck_has_upkeep_hand_lifegain || rules.deck_has_upkeep_hand_lifegain;
    state.deck_has_cast_discard = state.deck_has_cast_discard || rules.deck_has_cast_discard;
    state.deck_reads_gy_order = state.deck_reads_gy_order || rules.deck_reads_gy_order;
    state.deck_reads_damage_dealt = state.deck_reads_damage_dealt || rules.deck_reads_damage_dealt;
    state.deck_reads_life_total = state.deck_reads_life_total || rules.deck_reads_life_total;
    state.deck_reads_lifegain_in_play = state.deck_reads_lifegain_in_play || rules.deck_reads_lifegain_in_play;
    state.deck_reads_mv_cast = state.deck_reads_mv_cast || rules.deck_reads_mv_cast;
    state.deck_spends_c_pip = state.deck_spends_c_pip || rules.deck_spends_c_pip;
    state.deck_tracks_attacks = state.deck_tracks_attacks || rules.deck_tracks_attacks;
    state.deck_tracks_noncombat_damage = state.deck_tracks_noncombat_damage || rules.deck_tracks_noncombat_damage;
    state.deck_gy_readers |= rules.deck_gy_readers;
    state.deck_float_wild_exact = state.deck_float_wild_exact && rules.deck_float_wild_exact;
    state.deck_creature_pip_colors |= rules.deck_creature_pip_colors;
    state.deck_spell_pip_colors |= rules.deck_spell_pip_colors;
    state.deck_poison_hit_bound = std::max(state.deck_poison_hit_bound, rules.deck_poison_hit_bound);
    state.deck_endstep_lifegain_max_threshold = std::max(state.deck_endstep_lifegain_max_threshold,
                                                       rules.deck_endstep_lifegain_max_threshold);
    state.deck_life_inert = state.deck_life_inert && rules.deck_life_inert;
    state.deck_free_turn_hand_intact = state.deck_free_turn_hand_intact && rules.deck_free_turn_hand_intact;
    state.deck_has_opp_cast_color_block = state.deck_has_opp_cast_color_block || rules.deck_has_opp_cast_color_block;
    state.dmg_events_armed = state.dmg_events_armed || rules.dmg_events_armed;
    state.reflect_armed = state.reflect_armed || rules.reflect_armed;
    state.own_death_live = state.own_death_live || rules.own_death_live;
    state.inf_life_possible = state.inf_life_possible || rules.inf_life_possible;
}

GameState GoldFishRunner::SetupGame(const Decklist& deck, uint64_t seed, int game_index,
                                    bool legacy_passive_opponent_lands,
                                    bool legacy_shared_shuffle_ordinal)
{
    GameState state;
    state.game_seed = seed; // Trait stamps must see the same opponent list that Deal selects.
    // Before anything can shuffle: a replay of a reference recorded on the shared opponent shuffle
    // ordinal (no `opponent_shuffle_ordinal` stamp; see GameState::legacy_shared_shuffle_ordinal).
    state.legacy_shared_shuffle_ordinal = legacy_shared_shuffle_ordinal;

    // Starting life: per-job override -> MTG_START_LIFE -> 20 (see core/GameSetup.h). BOTH
    // players, because 2HG starts both teams at 30; our own total is inert for a goldfish (the
    // passive opponent never attacks) but there is no reason to model it unfaithfully.
    const int start_life = gamesetup::StartingLife();
    state.players[0].life = start_life;
    state.players[1].life = start_life;

    StampDeckTraits(state, deck);

    state.players[0].library.assign(deck.mainboard.begin(), deck.mainboard.end());

    // Supplied numbering (see DeckNumbering above): apply the caller's map PRE-shuffle, then order
    // the opening library by those stable identities instead of by position, so two combinations of
    // one pool draw the same cards except where the edit actually reaches. nullptr (the default) ->
    // the historical positional shuffle, byte-identical.
    // Per-job override (decknumbering::t_map) wins; nullptr falls back to the env static, so a
    // single run and every pre-existing manifest are byte-identical.
    const std::map<std::string, std::vector<int>>* supplied =
        decknumbering::t_map ? decknumbering::t_map : DeckNumbering();
    if (supplied != nullptr)
    {
        // Pre-shuffle the library is in decklist order, so AssignCardNumbers' per-name copy counter
        // hands copy k of a card the map's k-th entry -- independent of where the file lists it.
        AssignCardNumbers(state, *supplied);
        const Library& nlib = state.players[0].library;
        for (std::size_t li = 0, ln = nlib.size(); li < ln; ++li)
        {
            const Card& c = nlib.RawAt(li);   // same setup-only exemption as AssignCardNumbers
            // m_number 0 == the name is absent from the map, or this deck holds more copies than the
            // map allots. Either way ShuffleByKey would key every such card identically and clump
            // them: refuse rather than silently measure a broken shuffle.
            if (c.m_number == 0)
            {
                throw std::runtime_error("MTG_DECK_NUMBERING: no number for '" + c.m_name.str()
                                         + "' (the map must cover every card, with enough copies)");
            }
        }
        state.players[0].library.ShuffleByKey(SaltSeed(seed, state.shuffle_salt_opening));
    }
    else
    {
        state.players[0].library.Shuffle(SaltSeed(seed, state.shuffle_salt_opening));
    }

    // Assign stable per-copy card numbers at the single setup choke point, ALWAYS -- so every
    // caller (batch GT / goldfish CLI / analyzer / viewer / references) numbers identically and
    // the CRN mid-game reshuffle (Library::ShuffleByKey, keyed on m_number) is REAL and CONSISTENT
    // everywhere. Previously numbering happened only under --log-dir / forced-mulligan, so the
    // batch (which never numbered) ran ShuffleByKey with all m_number==0 -> every key equal ->
    // stable_sort a no-op -> the "reshuffle" left the library untouched, diverging from the
    // numbered viewer/reference/audit runs. Numbering is post-shuffle-order based (same as the old
    // logging path) and independent of the opening Fisher-Yates shuffle, so opening hands are
    // unchanged; only decks that mid-game reshuffle (Hinata Ponder, antilife fetch) move.
    // Escape hatch MTG_LEGACY_UNNUMBERED restores the old number-only-when-logging behavior for A/B.
    // A SUPPLIED numbering has already been applied (pre-shuffle) and MUST NOT be renumbered here:
    // per-deck numbering would overwrite the caller's stable identities with deck-local ones and undo
    // the alignment the ShuffleByKey above just bought.
    static const bool s_legacy_unnumbered = EnvOn("MTG_LEGACY_UNNUMBERED");
    if (supplied == nullptr && !s_legacy_unnumbered)
    {
        AssignCardNumbers(state, BuildCardNumbering(deck));
    }

    // The passive opponent's own library + opening hand, on a DERIVED seed so player 0's shuffle
    // above is untouched (core/OpponentDeck.h). EVERY deck's opponent is a real list from the
    // fifty-deck pool (seed-selected, as for Mill) and plays the leftmost land from its hand each
    // turn (USER 2026-11-17: "change it to use the approach that mill does where the decks are
    // randomized and the left land is played from hand. That way, they all generate something." /
    // "Ideally, I would like to do that for all decks."). A stolen or targeted opponent land is
    // then a real land with real mana. Only a reference recorded before that model replays the
    // historical three-placeholder board (--legacy-passive-opponent-lands).
    // 2HG deals both heads a list (opponentdeck::Deal); a legacy replay keeps its single one.
    const bool play_opponent_lands = !legacy_passive_opponent_lands;
    opponentdeck::Deal(state, DeckTouchesOpponentZones(deck) || play_opponent_lands, seed,
                       DeckUsesDiverseOpponentPool(deck) || play_opponent_lands,
                       play_opponent_lands ? gamesetup::OpponentHeads() : 1);
    StampReachableOpponentRules(state, deck);
    state.opponent_library_read = DeckTouchesOpponentZones(deck) || DeckUsesDiverseOpponentPool(deck);
    if (legacy_passive_opponent_lands) { state.opponent_plays_lands = false; }
    // FREE TURNS (MTG_FREE_TURNS only): the screw / flood / bounceland hurdles on the opponent's opening hand(s),
    // so mana screw alone cannot lock the opponent (core/FreeTurns.h). A no-op with the flag off, except that
    // MTG_OPP_BOUNCE_OPENING (default ON) applies the bounceland opening rule in every game.
    freeturn::ApplyOpeningHurdles(state);

    DealWishPool(state, deck);

    state.active_player_index   = 0;
    state.priority_player_index = 0;
    state.turn_number           = 0;
    state.game_seed             = seed;

    // Alternate play/draw by seed parity. Every caller iterates games as
    // base_seed + i, so consecutive games flip on_the_play, giving a balanced
    // 50/50 split within any run without a separate play/draw parameter.
    state.on_the_play = (seed % 2 == 0);

    // Attach the deck's decision heuristics. This is the single choke point all callers
    // (GoldFishRunner / BatchRunner / AnalyzerEngine / main) funnel through, and every
    // search/rollout state is a copy of this one, so the pointer reaches every node.
    state.m_provider = &SelectDecisionProvider(deck);
    // "A provider heuristic is EXPECTED" (ProviderHeuristicRequired.h, USER 2026-11-20): a deck holding a registered
    // card under a provider with no policy for it gets a RED-FLAG warning (once per process) and plays the engine's
    // searched default. Reads nothing into the state.
    WarnRequiredHeuristics(deck, *state.m_provider, "");
    // The one deck trait that needs the provider (StampDeckTraits ran above, before it was attached).
    state.deck_m2_tracks_noncombat = state.deck_reads_damage_dealt && state.m_provider->Main2RuleReadsNoncombatDamage();
    StampWaveOpalSweep(state, deck);   // the Parallax Wave + Opalescence sweep's provider rule (lock step 4)

    // LEGACY BOARD (--legacy-passive-opponent-lands only): the passive opponent starts with three
    // inert lands. Across ten game indices, two have
    // 0 nonbasics, two have 1, three have 2, and three have 3. The extra slots go to buckets
    // 2 and 3: the modal counts among three lands for the 40 unique regression-suite lists
    // were 0:10, 1:6, 2:12, 3:12 (one vote per list). Both play/draw parity halves contain
    // every bucket. Standalone analyzer probes use seed modulo ten as a deterministic fallback.
    static constexpr int kNonbasics[10] = {0, 2, 1, 3, 2, 0, 3, 1, 2, 3};
    const int pattern_index = game_index >= 0 ? game_index % 10 : static_cast<int>(seed % 10);
    const int nonbasics = kNonbasics[pattern_index];
    const bool numbered_land_targets = std::any_of(deck.mainboard.begin(), deck.mainboard.end(),
        [](const Card& c) { return c.m_name == "Tide Shaper" || c.m_name == "Spreading Seas"
                                  || c.m_name == "Sink into Stupor" || c.m_name == "Expropriate"
                                  || c.m_name == "Tidal Warrior" || c.m_name == "Rishadan Dockhand"; });
    for (int i = 0; i < (state.opponent_plays_lands ? 0 : 3); ++i)
    {
        Card land;
        land.m_name = i < nonbasics ? "Opponent Nonbasic Land" : "Opponent Basic Land";
        land.RehashName();
        // Expropriate's MONEY vote and the Merfolk land-target abilities address
        // physical opponent lands by number. Give each target a distinct ID.
        if (numbered_land_targets) { land.m_number = 600000 + i; }
        land.AddType(CardType::Land);
        if (i >= nonbasics) { land.AddSupertype(Supertype::Basic); }
        Permanent perm;
        perm.card             = land;
        perm.controller_index = 1;
        perm.owner_index      = 1;
        state.battlefield.push_back(perm);
    }

    return state;
}
