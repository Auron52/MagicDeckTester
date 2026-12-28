#pragma once
// PER-MATCHUP OPPONENT PROFILE (docs/design/duel-audit-round2.md G8 and Q1; WP11). The conditions in the USER's duel
// rulings 6, 7, 8 and 10 (2026-12-06) name properties of the OPPONENT's deck:
//   6  Ghalta hold-back:        "Yes, if the opponent has sweepers or sweeper-like effects."
//   7  Stompy Vaultborn:        "... if our opponent is known for removal and especially the type that exiles ..."
//   8  PD Living Wish:          "... pruning it if the cards are poor against the opponent."
//   10 Flamekin Harbinger:      "When your opponent plays small creatures you might want Fury and when they rely on
//                                certain Artifacts or Enchantments you might want Foundation Breaker."
// The profile answers them from the opponent's DECKLIST card data at duel setup (Q1 default (a): matchup knowledge, as a
// player who knows the opposing archetype has; deterministic; the USER's answer to Q1 is pending). It lives in the
// side's duel provider instance (DuelBase), so every search copy of that side's state sees it with no GameState field.
// The thresholds are the round-2 Q1 agent defaults:
//   * has_sweepers       = any card with a mass CREATURE-removal param, or the Parallax Wave + Opalescence pair;
//   * exile_removal      = any card whose removal does not put the creature into a graveyard (exile; a tuck counts);
//   * small_creatures    = at least 1/3 of the creature cards have toughness <= 2 (Opalescence bodies count, P/T = MV);
//   * relies_on_art_ench = at least 8 nonland artifact / enchantment cards, or any card the deck's duel provider names
//                          as a lock or combo piece (DecisionProvider::IsLockOrComboPiece).
//   * pressures_life     = at least kLifePressureCards copies of early-mid LIFE PRESSURE (WP21, the USER's fetch ruling
//                          2026-12-06: "We only need to worry about life if we need the mana this turn, need more colours
//                          and are against a deck that threatens our life total in the early-mid game."): a
//                          non-mana-creature creature of mana value <= 2 and power >= 1, a nonland noncreature spell of
//                          mana value <= 3 that can damage a player (Bolt / Lava Spike / Searing Blaze / Boltwave / Boros
//                          Charm / Rolling Earthquake), or a repeating player-damage source (Eidolon / Spellshock's cast
//                          trigger, Manabarbs). Each copy counts once. The threshold is the agent's proposal (reported).
// Cards are counted per COPY. The evidence counts ride along so a later package can use a finer test without
// re-deriving, and so the [play] line and the unit test can print why each bit is set.
#include <string>
#include <utility>
#include <vector>

class DecisionProvider;

namespace duelprov
{
struct LifeDanger;   // LifeDanger.h

struct OpponentProfile
{
    // LIFE DANGER (LifeDanger.h; docs/design/duel-colour-need-life-danger.md section 3): the measured curve of this
    // opponent (interned, process lifetime), or nullptr = the built-in default by pressures_life (DangerFor). Read only
    // behind MTG_DUEL_COLOUR_NEED / MTG_DUEL_LIFE_LEAF (both default off). NOT in Bits(): read after the mulligan only.
    const LifeDanger* life_danger = nullptr;

    // The opponent's duel class (the interned probe instance SelectDuelProvider asks for its lock pieces): the OWNER
    // of the permanents a threat-tier read asks (DecisionProvider::ThreatTier, duel-threat-tiers-draft.md E1). Set by
    // SelectDuelProvider; nullptr = no declaration (every permanent untagged). Process-lifetime (interned).
    const DecisionProvider* threat_owner = nullptr;

    bool has_sweepers = false;
    bool exile_removal = false;
    bool small_creatures = false;
    bool relies_on_art_ench = false;
    // Early-mid game pressure on OUR life total (WP21; read by DuelBase's ruled fetch prune). NOT in Bits(): the fetch
    // prune runs only after the mulligan, so the shared-mulligan key must not split on it.
    bool pressures_life = false;
    static constexpr int kLifePressureCards = 12;
    // ANY INTERACTION with an opposing threat or swing (ST3, USER 2026-12-20: "we need to consider all removal,
    // counterspells etc., not even just Parallax Wave"): a counterspell, targeted removal of any kind (destroy, exile,
    // bounce, tuck, damage that can hit a creature), a sweeper, or a flash creature (a surprise blocker). Read by
    // StompyDuel's tutor (a "certain lethal" read is not certain against it). NOT in Bits().
    bool has_interaction = false;
    // HAND DISRUPTION (the land-drop prune's exception; USER 2026-12-19: "skipping land drops is the kind of thing we
    // can heuristically prune for many decks as there is little to no benefit except perhaps against discard decks"):
    // any card that makes US discard from our hand (Sire of Insanity's end-step hand discard, Neheb's combat-damage
    // discard). NOT in Bits(): read only by the land-drop prune after the mulligan.
    bool hand_disruption = false;
    // NONBASIC PUNISHER (USER 2026-12-26: "Yes, against burn we should be using basics whenever possible. (as long as it
    // doesn't mess up our mana)"): any card that punishes the other player for controlling NONBASIC lands (Price of
    // Progress: damage_per_nonbasic_land). Read off card data, never a deck name. Read by DuelBase's basics rule
    // (duelprov::BasicsRuleLive): fetch targets and land searches ORDER a basic first (USER 2026-12-28: "not a hard
    // prune"; no land-drop rule). NOT in Bits(): read only after the mulligan.
    bool punishes_nonbasics = false;

    // Evidence (copies).
    int creature_sweepers = 0;     // mass creature removal (damage / debuff / exile / bounce all, Pyrohemia, Ajani 0)
    bool wave_opal_pair = false;   // Parallax Wave + Opalescence (EE's end-step sweep)
    int enchantment_sweepers = 0;  // destroy-all-enchantments (Reverent Silence): recorded, NOT part of has_sweepers
    int exile_removal_cards = 0;
    int creature_cards = 0;        // printed creatures + enchantments an in-deck Opalescence animates
    int small_creature_cards = 0;  // of those, toughness <= 2
    int printed_creature_cards = 0;   // PRINTED creatures only (an Opalescence body is not a tribal attacker; Terastodon's
                                      // fast-opponent read, DuelProviders.cpp TeraFastOpponent)
    int art_ench_cards = 0;        // nonland artifacts / enchantments (artifact and enchantment creatures included)
    int lock_pieces = 0;           // copies the deck's duel provider names (IsLockOrComboPiece)
    int life_pressure_cards = 0;   // cheap attackers + cheap player burn + repeating player damage (pressures_life)
    int interaction_cards = 0;     // counterspells + removal + sweepers + flash creatures (has_interaction)
    int discard_cards = 0;         // copies that make the other player discard from hand (hand_disruption)
    int nonbasic_punisher_cards = 0;   // copies that punish nonbasic lands (punishes_nonbasics)

    // The opponent's printed MAINBOARD as (name, copies) in first-occurrence order (WP18 / R2-52: Mill's Surgical
    // Extraction ranking reads the REAL opponent's list in a duel, not the goldfish pool's). Not part of Bits() / Key():
    // it is matchup knowledge for a ranking, not a profile condition.
    std::vector<std::pair<std::string, int>> decklist;
    // The printed names of the cards the opponent's duel class names as lock / combo pieces (IsLockOrComboPiece; EE:
    // Opalescence, Enchanted Evening, Parallax Wave). Matchup knowledge for target ORDER / the Terastodon value rule
    // (DuelProviders.h TeraOpposingOrder / TeraMenuPrune), not a profile condition: not in Bits() / Key().
    std::vector<std::string> lock_piece_names;

    bool operator==(const OpponentProfile&) const = default;

    // Four bits, "S E C A" order (has_sweepers, exile_removal, small_creatures, relies_on_art_ench).
    unsigned Bits() const
    {
        return (has_sweepers ? 8u : 0u) | (exile_removal ? 4u : 0u) | (small_creatures ? 2u : 0u)
             | (relies_on_art_ench ? 1u : 0u);
    }
    // The mulligan-key form of the bits (DecisionProvider::DuelMulliganKey for a profile-reading duel class).
    std::string Key() const { return "opp=" + std::to_string(Bits()); }
    std::string Describe() const
    {
        auto b = [](bool v) { return v ? "1" : "0"; };
        return std::string("sweepers=") + b(has_sweepers) + " exile=" + b(exile_removal) + " small=" + b(small_creatures)
             + " art_ench=" + b(relies_on_art_ench) + " [sw=" + std::to_string(creature_sweepers)
             + (wave_opal_pair ? "+wave_opal" : "") + " ench_sw=" + std::to_string(enchantment_sweepers)
             + " exile_cards=" + std::to_string(exile_removal_cards) + " creatures=" + std::to_string(creature_cards)
             + " small_t<=2=" + std::to_string(small_creature_cards) + " art_ench_cards=" + std::to_string(art_ench_cards)
             + " lock=" + std::to_string(lock_pieces) + "] pressure=" + b(pressures_life) + "["
             + std::to_string(life_pressure_cards) + "] interaction=" + b(has_interaction) + "["
             + std::to_string(interaction_cards) + "] discard=" + b(hand_disruption) + "["
             + std::to_string(discard_cards) + "]"
             + (nonbasic_punisher_cards > 0 ? " nonbasic_hate=" + std::to_string(nonbasic_punisher_cards) : std::string());
    }
};
}  // namespace duelprov
