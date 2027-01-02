#pragma once
#include <algorithm>
#include <atomic>
#include "../core/Card.h"
#include "../core/ModalPlan.h"   // P4: ModalMode (CardParams::modal_modes)
#include "CardTemplate.h"
#include <cstdint>
#include <filesystem>
#include <limits>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <nlohmann/json.hpp>
#include <vector>

// What a spell or ability can legally target.
// Used by the AI to check for legal targets before casting,
// and by CastSpellFromHand to build the correct Target list.
enum class Targeting
{
    None,     // no target required (creatures, draw spells, etc.)
    Any,      // any target: player, planeswalker, or creature (e.g. Lightning Bolt)
    Player,   // players/planeswalkers only
    Creature, // creatures only (e.g. Searing Blood)
    Multi,    // one player target AND one creature that player controls (e.g. Searing Blaze)
    NonlandPermanent, // any nonland permanent (Unexpectedly Absent) -- a one-line !IsLand()
                      // widening of Creature; opponent side loses nothing (spawns are always
                      // creatures), and with allow_self_target the controller's own equipment
                      // becomes a legal (self-tuck) target.
};

// Fastbond (CardParams::unlimited_land_plays): the extra land drops ONE copy grants. Exact, not a cap: no decklist
// holds this many lands (the Blood Sun list holds 33), so a turn can never run out of Fastbond drops.
constexpr int kUnlimitedDrops = 64;

// P1a: the type bits of CardParams::destroy_target_type_mask ("destroy_target_types" in cards.json) and of
// DestroyTargetSpec::type_mask (SpellEffects.h). A permanent qualifies when it has ANY listed type on its CURRENT
// characteristics (Pillage: "artifact or land").
constexpr std::uint8_t kDestroyTypeArtifact    = 1u << 0;
constexpr std::uint8_t kDestroyTypeEnchantment = 1u << 1;
constexpr std::uint8_t kDestroyTypeLand        = 1u << 2;
// P1b: "target planeswalker" (Sword of Sinew and Steel's trigger; DestroyTargetSpec::type_mask only -- no cards.json
// destroy_target_types spelling: no P1 spell names it).
constexpr std::uint8_t kDestroyTypePlaneswalker = 1u << 3;
// W1-9 (S-DESTROY-N, Curtains' Call "Destroy two target creatures"): "target creature", read on the permanent's CURRENT
// characteristics (an animated land, an Opalescence enchantment, a Karn-animated artifact count). cards.json spelling
// "Creature" in destroy_target_types; no card before W1-9 names it, so every existing mask is unchanged.
constexpr std::uint8_t kDestroyTypeCreature     = 1u << 4;

// Parameters extracted from a card's JSON definition, forwarded to the template handler.
struct CardParams
{
    // Phenax: each creature we control gains a tap ability that mills a target
    // player equal to the source creature's current toughness.
    bool grants_tap_mill_toughness = false;
    std::optional<ManaCost> pharika_exile_cost;
    std::optional<ManaCost> bronze_put_cost;
    bool kruphix_banks_mana = false;
    bool cost_less_per_opponent_noncombat_damage = false;
    bool incinerator_damage_trigger = false; // transient chooser filter and Incinerator trigger marker

    int damage       = 0;
    bool damage_each_opponent = false; // Boltwave: untargeted damage to every opponent
    bool boros_charm_modal = false; // three cast-time modes
    bool players_cant_gain_life_this_turn = false;
    bool damage_cant_be_prevented_this_turn = false;
    // P11 THE CAST LOCK (core/CastLock.h). Orim's Chant: "Target player can't cast spells this turn" -- resolved by
    // ResolveTargetPlayerCastLock in both worlds onto the cast's player rider (Action::player_target: 0 us, 1 the
    // opponent). kicked_creatures_cant_attack_this_turn: "If this spell was kicked, creatures can't attack this turn",
    // read ONLY on the DB-synthesized "(Kicked)" face (kicked_base_name set; the kicked_power_bonus convention).
    // grandeur_cant_cast_and_attack (Oriss, Samite Guardian): the lock effect P10's grandeur activation applies
    // (ApplyCastLock with the target's own no-attack bit); nothing reads it until P10 lands. All false elsewhere.
    bool target_player_cant_cast_spells_this_turn = false;
    bool kicked_creatures_cant_attack_this_turn = false;
    bool grandeur_cant_cast_and_attack = false;
    // P10 GRANDEUR (CR 702.103; PermAbilityMode::Grandeur / GrandeurLandSearch; SpellEffects.h "P10 GRANDEUR"): an
    // activated ability whose WHOLE cost is "Discard another card named <this>" (no {T}, no mana; repeatable, legal
    // while summoning-sick). A card carries grandeur iff one of these effect params is set (CardHasGrandeur):
    //   grandeur_cant_cast_and_attack (above, P11) -- Oriss: target player can't cast spells / attack this turn;
    //   grandeur_bounce_each_type -- Linessa, Zephyr Mage: "Target player returns a creature they control to its
    //     owner's hand, then repeats this process for an artifact, an enchantment, and a land" (the TARGET player
    //     chooses each permanent -- ResolveGrandeurBounceEachType);
    //   grandeur_land_search_count / grandeur_land_search_subtype -- Korlash, Heir to Blackblade: "Search your library
    //     for up to N <Subtype> cards, put them onto the battlefield tapped, then shuffle" (GrandeurLandSearchSpecOf;
    //     deliberately NOT land_search_count, whose many readers mean "this card's CAST or a land's crack searches").
    // All false / 0 elsewhere: byte-identical for every other card.
    bool grandeur_bounce_each_type = false;
    int  grandeur_land_search_count = 0;
    std::string   grandeur_land_search_subtype;
    std::uint16_t grandeur_land_search_subtype_id = 0;
    // P3: EVERYBODY LIVES! ("All creatures gain hexproof and indestructible until end of turn. Players gain hexproof
    // until end of turn. Players can't lose life this turn and players can't lose the game or win the game this
    // turn."), decomposed so Angel's Grace / Platinum Angel / Teferi's Protection-shaped cards can reuse the pieces.
    // Resolved by ApplyEverybodyLives (SpellEffects.h), both worlds. mass_temp_*: every creature on the battlefield AT
    // RESOLUTION (CR 611.2c), both sides -> Permanent::temp_indestructible / temp_hexproof. players_*: the per-player
    // GameState::turn_player_locks bits for BOTH players (CR 702.11d hexproof; CR 119.8 no life payment; CR 104.3 /
    // 704.5 no loss or win). All false for every other card.
    bool mass_temp_indestructible = false;
    bool mass_temp_hexproof = false;
    bool players_hexproof_this_turn = false;
    bool players_cant_lose_life_this_turn = false;
    bool players_cant_lose_or_win_this_turn = false;
    // P24: VEIL OF SUMMER ("Draw a card if an opponent has cast a blue or black spell this turn. Spells you control
    // can't be countered this turn. You and permanents you control gain hexproof from blue and from black until end of
    // turn."), decomposed. Resolved by ApplyVeilOfSummer (SpellEffects.h), both worlds. All 0 / false elsewhere.
    //   * draw_if_opponent_cast_colors (JSON colour letters -> Card::Bit(Color) mask) + _count: draw `count` on
    //     resolution if an opponent's Player::colors_cast_this_turn meets the mask;
    //   * spells_cant_be_countered_this_turn: GameState::turn_player_locks2 kLock2Uncounterable for the caster, read
    //     through SpellUncounterableNow (core/Uncounterable.h);
    //   * temp_hexproof_from_colors (letters -> mask): the caster's Player::hexproof_from_colors_this_turn and every
    //     permanent the caster controls AT RESOLUTION (Permanent::SetTempHexproofFromMask; CR 611.2c).
    std::uint32_t draw_if_opponent_cast_colors_mask = 0;
    int draw_if_opponent_cast_colors_count = 0;
    bool spells_cant_be_countered_this_turn = false;
    std::uint32_t temp_hexproof_from_colors_mask = 0;
    // P25: ARCANE DENIAL's two DELAYED TRIGGERS ("Its controller may draw up to two cards at the beginning of the next
    // turn's upkeep. You draw a card at the beginning of the next turn's upkeep."), both set when the counter RESOLVES
    // (a countered or fizzled counter schedules nothing, CR 608.2b; against a can't-be-countered spell it still resolves
    // and both are scheduled -- C3). They ACCUMULATE on Player::pending_upkeep_draws / pending_upkeep_may_draw and
    // resolve at the next upkeep (ResolvePendingUpkeepDraws, SpellEffects.h, both worlds). 0 for every other card.
    //   * delayed_draw_next_upkeep: the CASTER draws N (mandatory);
    //   * delayed_target_controller_may_draw_next_upkeep: the countered spell's CONTROLLER may draw up to N (its
    //     choice 0..N, a searched BoundaryFan digit for the searching side; a human is asked).
    int delayed_draw_next_upkeep = 0;
    int delayed_target_controller_may_draw_next_upkeep = 0;
    bool attack_defending_player_reveal_land_to_hand = false;
    int damage_per_nonbasic_land = 0; // each player takes their own live nonbasic-land count
    // SUNSPINE LYNX. The ETB twin of damage_per_nonbasic_land: "When this creature enters, it deals
    // damage to each player equal to the number of nonbasic lands that player controls" (x the value),
    // resolved by the shared ResolveNonbasicLandDamage in the universal own-ETB cascade -- so it hits US
    // for our own nonbasic lands. Arms own_death_live (GoldFishRunner). 0 for every other card.
    int etb_damage_each_player_per_nonbasic_land = 0;
    // ...and its two STATICS, live while the permanent is on the battlefield (the permanent forms of
    // Skullcrack's this-turn flags above): "Players can't gain life." (GainLife / OpponentGainsLife via
    // PlayersCantGainLifeNow) and "Damage can't be prevented." (every modelled prevention site via
    // DamageCantBePreventedNow). Deck-gated by GameState::deck_has_static_life_locks.
    bool static_players_cant_gain_life  = false;
    bool static_damage_cant_be_prevented = false;
    bool chain_lightning_copy = false; // damaged player/controller may pay RR and copy
    bool sacrifice_mountains_alternative = false; // Fireblast: sacrifice two Mountains instead of mana
    int draw         = 0;
    // Mill deck: spells remove cards from the passive opponent's real library.
    int spell_mill_opponent = 0;
    bool spell_mill_target_player = false;
    int spell_exile_opponent_until_mv = 0;
    int draw_if_any_graveyard_at_least = 0;
    int draw_instead_if_threshold = 0;
    int cycling_mill_opponent = 0;
    bool surgical_extraction = false;
    bool archive_trap_free_if_opponent_searched = false;
    bool modal_counter_or_destroy_by_controller_graveyard = false;
    int destroy_target_creature_max_mv = 0;
    int revolt_destroy_max_mv = 0;
    // W1-3: the Fatal Push / Drown family's target RESTRICTIONS beyond mana value (MillRemovalTargetLegal reads
    // them, so the enumerator, both worlds' casts, the resolution re-check and the viewer share one predicate).
    //   destroy_target_creature_any_mv (JSON only) -- "destroy target creature" with NO mana-value cap: the loader
    //     stores destroy_target_creature_max_mv = kDestroyAnyManaValue, so every family gate admits the card.
    //   destroy_target_nonartifact  -- Go for the Throat: "target nonartifact creature" (the permanent's type NOW).
    //   destroy_target_non_subtype  -- Rend Flesh: "target non-Spirit creature"; Victim of Night: "target non-Vampire,
    //     non-Werewolf, non-Zombie creature". ANY listed subtype makes the target illegal (PermCountsAsSubtype: the
    //     live subtypes, an all-types animation counts as every one). JSON: a string (one subtype) or an array.
    static constexpr int kDestroyAnyManaValue = 1000000;
    bool destroy_target_nonartifact = false;
    std::vector<std::string> destroy_target_non_subtype;
    // 8 Rack R8-H: "Target creature gets -N/-N until end of turn" on a removal-template SPELL (Dismember: 5/5). The loader
    // also sets destroy_target_creature_max_mv = kDestroyAnyManaValue, so the card rides the Fatal Push family's target
    // enumeration, legality (MillRemovalTargetLegal), both worlds' casts and the duel W3-OFF menus; the RESOLUTION
    // (ResolveCreatureRemovalAt) shrinks instead of destroying (ShrinkCreatureUntilEot: a toughness <= 0 death is an SBA,
    // so indestructible and regeneration do not save it). Magnitudes (positive). 0 = off.
    int spell_target_minus_power = 0;
    int spell_target_minus_tough = 0;
    int dredge       = 0; // optional replacement of one draw by milling this many cards
    int power_bonus  = 0;
    int tough_bonus  = 0;
    Targeting targeting = Targeting::None;
    bool sacrifice_land = false;              // additional cost: sacrifice a land (e.g. Shard Volley)
    std::string reveal_subtype_or_pay;         // Silvergill Adept: reveal another card or pay surcharge
    bool bounce_opponent_nonland_permanent = false;
    bool bounce_target_spell = false;          // Sink into Stupor: return a spell from the stack
    // Boomerang: "Return target permanent to its owner's hand." ANY permanent, either side, lands included
    // (BounceScope::AnyPermanent, SpellEffects.h). Rides Sink into Stupor's single-target route
    // (IsSingleTargetBounceSpell): the target is the searched enchant_target (one cast variant per identity
    // class, keyed #BN), resolved by the shared BounceTargetIndex + ReturnPermanentToOwnersHand. Kept apart from
    // bounce_opponent_nonland_permanent so Sink's opponent-nonland scope is unchanged. false = byte-identical.
    bool bounce_target_permanent = false;
    // Step Through: "Return two target creatures to their owners' hands." N > 0 = exactly N DISTINCT target
    // creatures, either side (BounceScope::AnyCreature); castable only with N legal targets (CR 601.2c). N = 2 is
    // the one supported count: the unordered pair is the searched axis (enchant_target = the first number,
    // tutor_target = the second as a decimal, one cast variant per identity-folded pair, keyed #B2). 0 = off.
    int  bounce_target_creatures = 0;
    // Karakas: "{T}: Return target legendary creature to its owner's hand." A {T}-only activated ability of a
    // permanent (PermAbilityMode::TapBounceLegend), target searched (one action per identity class,
    // BounceScope::LegendaryCreature). The {T} is shared with the mana ability. false = byte-identical.
    bool tap_bounce_legendary_creature = false;
    // P10 Linessa, Zephyr Mage: "{X}{U}{U}, {T}: Return target creature with mana value X to its owner's hand." The
    // non-X part of the cost ("{U}{U}"); X is the target's mana value (PermAbilityMode::TapBounceMvX, target searched
    // per identity class over BounceScope::AnyCreature, either side). nullopt = off (byte-identical).
    std::optional<ManaCost> tap_bounce_creature_mv_x_cost;
    std::optional<ManaCost> spectacle_cost;  // alternate cost when opponent lost life this turn
    std::vector<Color> produces;   // mana colors this card produces
    std::optional<ManaCost> self_bounce_cost; // Oboro: {1}: return this land to hand
    // Modal double-faced LAND (MDFC Pathway lands, e.g. Branchloft // Boulderloft): the FRONT face
    // is this card (name + `produces` above); the BACK face is a distinct single-color land the
    // player may CHOOSE to play instead. When `mdfc_back_name` is set the DB synthesizes a back-face
    // CardDefinition of that name that taps for `mdfc_back_produces`, and land enumeration offers BOTH
    // faces as distinct land-play options (the played permanent's IDENTITY locks its colour, read live
    // by name). Empty name = not an MDFC. In hand the card counts as its FRONT `produces` for colour
    // eval (a minor, disclosed simplification for Pathway lands; the played battlefield face is exact).
    std::string        mdfc_back_name;
    std::vector<Color> mdfc_back_produces;
    // The inverse link, set ONLY by the DB's back-face synthesis (never hand-authored in JSON): the
    // name of the FRONT face this synthesized back belongs to. Needed because a synthesized back is
    // a face, not a card: if it ever LEAVES the battlefield it must become the whole card again
    // (CR 712.2 -- a double-faced card in any zone but the battlefield has its front face up).
    // Without it, bouncing a Boulderloft Pathway to hand returns a faceless {W}-only land and
    // silently destroys the modal choice. Empty on every real card and on every front face.
    std::string        mdfc_front_name;
    std::vector<std::string> subtypes_affected;  // for lord effects

    // On-cast trigger: when the controller casts a spell with MV <= on_cast_trigger_max_mv,
    // deal on_cast_trigger_damage to that player. Used for Eidolon of the Great Revel.
    int on_cast_trigger_max_mv  = 0;
    int on_cast_trigger_damage  = 0;
    // The widened cap for on_cast_trigger_any_mv (Spellshock) -- above any reachable mana value.
    static constexpr int kOnCastAnyMv = 1 << 20;

    // Mana Cannons: whenever the controller casts a multicolored spell, this permanent deals
    // (that spell's color count) damage "to any target" -- collapsed to the opponent's face,
    // provably optimal vs the passive opponent (etb_damage_any precedent). Fired from
    // FireOnCastTriggers alongside Eidolon/Aria. Needs card colors populated (BuildCardFromJson
    // colors pass).
    bool multicolor_cast_damage_per_color = false;

    // Ancient Cornucopia: whenever the controller casts a spell that's one or more colors,
    // gain life equal to its color count ("may" always taken -- free resource, no anti-lifegain
    // tech in-deck). ONCE each turn per permanent (Permanent::colored_cast_lifegain_used_this_turn,
    // reset at both untap sites). Fired from FireOnCastTriggers.
    bool colored_cast_lifegain = false;

    // Two-Headed Hellkite: "Whenever this creature attacks, draw two cards." Self-only attack
    // trigger, once per attacking copy, applied at declare-attackers alongside
    // ApplyAttackSelfPumps (ApplyAttackDrawTriggers) in BOTH executor and rollout. Also flips
    // DeckUsesSecondMain (cards drawn in combat are a combat-generated resource, 2c-bis).
    int attack_draw_cards = 0;

    // Jorn, God of Winter: "Whenever Jorn attacks, untap each snow permanent you control." Self-only
    // attack trigger, in BOTH executor and rollout: AttackUntapSnowFires at declare-attackers, and
    // UntapSnowPermanents right after ResolveCombatDamage (where this engine taps attackers). The untapped mana is only spendable after
    // attackers are declared, i.e. in the post-combat main -- which is played on exactly the turns
    // the untap fired (UntapSecondMainLive), NOT deck-wide via DeckUsesSecondMain.
    bool attack_untap_snow_permanents = false;

    // Blossoming Bogbeast: "Whenever this creature attacks, you gain 2 life. Then creatures you
    // control gain trample and get +X/+X until end of turn, where X is the amount of life you
    // gained this turn." ONE printed trigger, TWO params, so the read ORDER is structural rather
    // than a comment: the gain must route through the shared GainLife() hook (a real life-gain
    // EVENT -- it bumps life_gained_this_turn AND fires the "whenever you gain life" watchers)
    // and the pump must read life_gained_this_turn AFTER it ("Then" = oracle order). Applied at
    // declare-attackers per attacking copy in BOTH worlds from ONE shared helper
    // (ApplyAttackLifegainTeamPump) and projected by PendingAttackDamage
    // (CountAttackLifegainTeamPump) so the search does not under-rate attacking.
    //   attack_trigger_lifegain          -- the "you gain N life" half. FLIPS DeckUsesSecondMain:
    //                                       life gained during COMBAT is a resource generated
    //                                       during combat (2c-bis) and Accomplished Alchemist
    //                                       turns it into mana, so only a post-combat main can
    //                                       spend it -- the attack_draw_cards class above.
    //   attack_team_pump_per_life_gained -- the "then creatures you control get +X/+X until end of
    //                                       turn" half, X = life_gained_this_turn read after the
    //                                       gain. TEAM-WIDE (Craterhoof's recipient-loop shape),
    //                                       deliberately NOT pump_per_life_gained_power/_tough,
    //                                       which are a TARGETED single-creature trick payload
    //                                       (ApplyTrickPayload writes one battlefield index). Also
    //                                       the SECOND battlefield reader of life_gained_this_turn,
    //                                       so it is a term in BuildSimKey's fold gate and in
    //                                       GoldFishRunner's deck_reads_lifegain_in_play stamp.
    // The trample grant is NOT modelled -- provably inert (the passive opponent never blocks; the
    // accepted Craterhoof collapse). No choice anywhere on the card -> no viewer decision.
    int  attack_trigger_lifegain          = 0;
    bool attack_team_pump_per_life_gained = false;

    // Inferno Titan: "Whenever this creature enters OR ATTACKS, it deals 3 damage divided as you
    // choose among one, two, or three targets." The ENTERS half is etb_damage_any; this is the
    // ATTACKS half -- self-only, once per attacking copy, applied at declare-attackers in BOTH
    // worlds (GameEngine::CombatPhase + TurnSolver::SimulateCombat) and projected by
    // PendingAttackDamage so the search does not under-rate attacking.
    // "Divided as you choose" COLLAPSES to the opponent's face: the passive opponent never blocks
    // or attacks, so its spawn creatures are worth 0 and the face is strictly optimal (the
    // established etb_damage_any / sac_outlet_damage convention).
    // x1 -- deliberately NOT multiplied by gamesetup::OpponentHeads(): this is a divided-among-
    // targets effect, not an "each opponent" effect (contrast attack_trigger_damage_each_opponent).
    // Real DAMAGE, and it does NOT flip DeckUsesSecondMain (damage is not a castable resource).
    int attack_trigger_damage_any = 0;

    // Surtland Flinger: "Whenever this creature attacks, you may sacrifice another creature. When
    // you do, this creature deals damage equal to the sacrificed creature's power to any target.
    // If the sacrificed creature was a Giant, this creature deals twice that much damage instead."
    // The sacrifice is an action taken ON RESOLUTION, not an additional cost (CR 601.2h does not
    // apply); "When you do" is a reflexive trigger (CR 603.2c) resolved inline, as every trigger
    // in this stackless engine is. "ANOTHER creature" -> the victim filter excludes the source by
    // m_number, so a SECOND Flinger is legal fodder. Damage = the victim's EffectivePower() +
    // ComputeLordBonus read as LAST-KNOWN INFORMATION immediately BEFORE the erase, so a lord's
    // +N/+N is counted. "Any target" collapses to the opponent's FACE (the etb_damage_any
    // convention). Deliberately does NOT set sac_creature_outlet: this is a TRIGGER, not an
    // activated outlet, and that param alone sets the Goblin routing signature.
    // Tectonic Giant: "Whenever this creature attacks [or becomes the target of a spell an
    // opponent controls], CHOOSE ONE -- * deals 3 damage to each opponent; * exile the top two
    // cards of your library, choose one of them, until the end of your next turn you may play
    // that card." The MODE is a SEARCHED plan axis (Plan::tectonic_mode_choice ->
    // GameState::scripted_tectonic_mode), never a heuristic pick: both modes are live every
    // turn and the crossover moves with board and life.
    //   attack_trigger_modal                    -- gates the 2-way axis (kept explicit so a
    //                                              future single-mode impulse card does not
    //                                              accidentally open one).
    //   attack_trigger_damage_each_opponent     -- mode A. Real DAMAGE, x OpponentHeads() (this
    //                                              IS an "each opponent" effect, unlike
    //                                              attack_trigger_damage_any above), so a
    //                                              pre-2HG card is not silently single-head.
    //   attack_trigger_impulse_exile            -- mode B: how many to exile off the top.
    //   attack_trigger_impulse_playable         -- how many of those become playable (the rest
    //                                              stay exiled and inert = deck thinning).
    //   attack_trigger_impulse_expiry_next_turn -- "until the end of your NEXT turn".
    // m_impulse_no_land is deliberately NOT set: the card says "you may PLAY that card", so an
    // exiled land is playable (Apex of Power's no-land bit is for its "cast SPELLS" wording).
    // attack_trigger_impulse_exile FLIPS DeckUsesSecondMain -- the staged card is a resource
    // generated DURING combat and is only spendable in a post-combat main.
    bool        attack_trigger_modal = false;
    int         attack_trigger_damage_each_opponent = 0;
    int         attack_trigger_impulse_exile = 0;
    int         attack_trigger_impulse_playable = 0;
    bool        attack_trigger_impulse_expiry_next_turn = false;
    // ELDER GARGAROTH (Beasts C, 2026-11-21): "Whenever this creature attacks or blocks, choose one --
    // * Create a 3/3 green Beast creature token. * You gain 3 life. * Draw a card." A SEPARATE modal
    // attack trigger from Tectonic Giant's attack_trigger_modal (that param is the Giants provider
    // signature and Giants cast-order rank; reusing it would misroute the deck). The MODE is a SEARCHED
    // plan axis (Plan::attack_choose_mode_choice -> GameState::scripted_attack_choose_mode, packed 2 bits
    // per trigger ordinal), resolved by the shared ApplyAttackChooseOneTriggers in BOTH worlds at
    // declare-attackers. Mode ids: 0 = token, 1 = life, 2 = draw; a mode is legal when its payload is set.
    //   attack_choose_one                  -- gates the trigger and the axis.
    //   attack_choose_token_power/_toughness/_subtypes/_color -- mode 0's token (enters NOT attacking,
    //                                        through the shared CreateToken: doublers + the enter cascade).
    //   attack_choose_lifegain             -- mode 1: GainLife amount.
    //   attack_choose_draw                 -- mode 2: cards drawn (a real CR 121 draw).
    // NOT in DeckUsesSecondMain (USER 2026-11-21: the second main is unsettled; a per-turn gate is planned).
    bool                     attack_choose_one = false;
    int                      attack_choose_token_power = 0;
    int                      attack_choose_token_toughness = 0;
    std::vector<std::string> attack_choose_token_subtypes;
    std::string              attack_choose_token_color;
    int                      attack_choose_lifegain = 0;
    int                      attack_choose_draw = 0;

    bool        attack_sac_fling = false;
    // Non-empty = the subtype that DOUBLES the damage ("was a Giant" -- past tense, so it is
    // checked on the dead card's last-known characteristics).
    std::string attack_sac_fling_double_subtype;
    // Thalia and The Gitrog Monster (W1-4): "Whenever this creature attacks, sacrifice a creature or land, then draw a
    // card." The number of cards drawn per trigger (0 = no such trigger); nonzero also means ONE MANDATORY sacrifice of
    // a creature or land we control (the source included). The victim is SEARCHED on the fling pin
    // (Plan::fling_victim_choice -> GameState::scripted_fling_victim; SpellEffects.h FireAttackSacGitrog).
    int         attack_sac_creature_or_land_draw = 0;

    // Progenitus: "If ~ would be put into a graveyard from anywhere, reveal it and shuffle it
    // into its owner's library instead." Wired at the cleanup-discard sites (executor
    // CleanupStep + rollout scripted-discard mirror) -- the only graveyard path reachable for
    // this card in the current engine (it cannot die: no opponent damage/removal, no self-sac).
    bool graveyard_replace_shuffle_library = false;

    // Progenitus: "Protection from everything." Vs the passive goldfish opponent this is inert
    // for THEIR actions, but it also blocks our OWN equipment -- equip targets (CR 702.6b), so
    // a protected creature can never be a host (Lightning Greaves haste was an illegal line,
    // found 2026-08-19). Read by the equip host enumeration (TurnSolver); no general targeting
    // sites need it today (nothing else of ours targets our creatures in this deck class).
    bool protection_from_everything = false;
    // W3-TRIG E28: WARD (CR 702.21a: "Whenever this permanent becomes the target of a spell or ability an opponent
    // controls, counter it unless that player pays [cost]"). Keyword::Ward stays the faithful Scryfall tag; these carry
    // the COST, read by core/Ward.h at the resolution of every targeting effect that can reach an opposing permanent
    // (the SacrificeTargetedImageCopy sites). `ward_mana`: ward {N} (generic). `ward_life`: "Ward--Pay N life".
    // `ward_life_power`: "Ward--Pay life equal to <this>'s power" (Raubahn). All 0/false = no ward cost (a Keyword::Ward
    // card without one is taken as ward {0}: nothing to pay, the trigger is inert). Inert in goldfish (the passive
    // opponent never targets, and our own targeting of our own permanents does not trigger ward).
    int  ward_mana = 0;
    int  ward_life = 0;
    bool ward_life_power = false;
    // PROTECTION FROM COLOURS (duel R2-4, duel-audit-round2.md; CR 702.16b: it can't be the target of spells or abilities
    // of that colour). `protection_from_colors`: a Card::Bit(Color) mask (Auriok Champion: black and red; Goblin
    // Piledriver: blue). `protection_from_colored_spells`: "protection from spells that are one or more colors" (Emrakul,
    // the Aeons Torn) -- spells only, so an ability (Parallax Wave) still targets it. Inert against the goldfish (it never
    // targets); read by ProtectedFromSource (SpellEffects.h) at the duel's targeting of a side's own real permanents.
    // The combat halves (2026-12-28, Tourach, Dread Cantor vs Enchanted Evening's white animated enchantments; CR
    // 702.16e): a creature with protection can't be blocked by a creature of that colour (ctrlblock::CanBlock), and
    // combat damage from a source of that colour is prevented (Combat.cpp SplitAttackerDamage, ctrlblock::
    // ApplyCombatCreatureDamage, and the block planner's OneOnOne / FactOf). Oblivion Ring's enters trigger respects it
    // (EtbExileNonlandLegal). NOT modelled: a white AURA spell's targeting (CreatureTargetableByAuraSpell) and
    // noncombat damage prevention (no such source in a matchup yet).
    std::uint32_t protection_from_colors = 0;
    bool protection_from_colored_spells = false;

    // Maelstrom Archangel: "Whenever this creature deals combat damage to a player, you may cast
    // a spell from your hand without paying its mana cost." Modelled as BANKING (user-approved
    // 2026-08-06): connecting increments GameState::free_casts_available (Combat.cpp, shared
    // rollout+executor), spent as a free-cast plan variant in the post-combat main. CAUTION
    // (user): banking is only safe because the free cast itself carries nothing across a phase
    // boundary -- a future card producing MANA mid-combat (or otherwise benefiting from resolving
    // in a different phase) must NOT reuse this pattern blindly. Also flips DeckUsesSecondMain.
    bool combat_damage_free_cast = false;

    // Drana, Liberator of Malakir (Vampires, 2026-10-18): "Whenever Drana deals combat damage to a
    // player, put a +1/+1 counter on each attacking creature you control." N counters (through the
    // doubler-aware PutPlusCounters) on every creature still attacking, once per damage STEP in which
    // this source connects (FireCombatDamageTeamCounters, inside ResolveCombatDamage). It is the card
    // the CR 510.4 two-step split exists for: Drana strikes first, so her counters are on every
    // regular-step attacker before it deals damage. One trigger per damage event, never scaled by
    // opponent heads. 0 = no such trigger -> byte-identical.
    int combat_damage_counters_each_attacker = 0;

    // Landfall: if > 0 and a land entered the battlefield under the caster's control
    // this turn, use this value instead of `damage` (e.g. Searing Blaze). NOT a trigger: a
    // condition read at resolution (LandEnteredUnderControlThisTurn, SpellEffects.h), and NOT one of
    // the DefHasLandfallTrigger terms below.
    int  landfall_damage = 0;

    // ---- LANDFALL TRIGGERS (CR 207.2c ability word; the trigger is CR 603.2) -------------------
    // "Landfall -- Whenever a land you control enters, <payload>." One trigger PER LAND, for a land
    // PLAYED and a land PUT onto the battlefield by an effect alike (the trigger watches the zone
    // change, not the land drop). Dispatched from ONE chokepoint, OnLandEntered (SpellEffects.h),
    // which every land-entry route reaches -- see its header for the contract. Every field is
    // inert at its default, and DefHasLandfallTrigger is the lockstep disjunction (a new payload
    // needs a term there, or the per-definition `landfall_watcher` byte skips it on every board).
    //
    // Token payload (Rampaging Baloths: a 4/4 green Beast; Omnath, Locus of Rage: a 5/5 red and
    // green Elemental). `landfall_token_color` is a colour-letter STRING and may hold several
    // letters ("RG") -- BuildTokenProto adds every letter it recognises.
    int                      landfall_creates_tokens   = 0;
    int                      landfall_token_power      = 0;
    int                      landfall_token_toughness  = 0;
    std::vector<std::string> landfall_token_subtypes;
    std::string              landfall_token_color;
    std::vector<std::string> landfall_token_keywords;
    // "If you control N or more lands, create a token that's a copy of this creature instead" (Scute
    // Swarm: 6; 2026-10-23). Rides landfall_creates_tokens: at RESOLUTION (CR 608.2 -- the condition is
    // in the effect, not an intervening "if"), with N+ lands we control the payload is ONE token copy of
    // the watcher (CR 707.2: its copiable values, i.e. Permanent::card -- no counters, damage or
    // until-EOT effects; Scryfall ruling 2020-09-25) through CreateTokenCopyOfCard, instead of the
    // landfall_token_* token. The copy carries the ability, so the swarm doubles per landfall from then
    // on; a copy made while a SIMULTANEOUS land entry resolves did not exist when those lands entered and
    // does not trigger for them (LandfallSimultaneousScope). 0 = never a copy.
    int                      landfall_copy_self_at_lands = 0;
    // W1-4: Field of the Dead's INTERVENING IF on its landfall token -- "if you control N or more lands with different
    // names" (the entering land and the Field included; FireLandfallTriggers, read off the E12 entry census). 0 = none.
    int                      landfall_if_distinct_land_names = 0;
    // "you may put a +1/+1 counter on each <subtype> creature you control" (Avenger of Zendikar:
    // 1 on each Plant). The set is read at RESOLUTION (CR 608.2), so Plants made earlier in the same
    // cascade receive it. The "may" is resolved as YES by a dominance argument stated at the
    // resolution site (FireLandfallTriggers).
    int                      landfall_counters_each        = 0;
    std::string              landfall_counters_each_subtype;
    // "put N +1/+1 counters on target <subtype> you control" (Phylath, World Sculptor: four on target
    // Plant). A TARGETED trigger: the target is chosen as it is put on the stack (CR 603.3d), so a
    // landfall from a SIMULTANEOUS entry (Genesis Wave) may only target a permanent that existed when
    // the event completed (LandfallBatch's snapshot). WHICH target is a SEARCHED choice over the
    // identity-folded candidate classes (Plan::landfall_target_choice), ordered by the provider's
    // LandfallCounterTargetOrder; the human picks on the board (`target`, loyalty-prompt shape).
    int                      landfall_target_counters      = 0;
    std::string              landfall_target_subtype;
    // "...on target CREATURE you control" (Scythecat Cub, 2026-10-23): the targeted payload above with no
    // subtype filter -- every creature we control (an animated land included) is legal, minus shroud. The
    // same searched / provider-ordered target machinery as Phylath's Plant (DefHasTargetedLandfall).
    bool                     landfall_target_any_creature  = false;
    // "If this is the second time this ability has resolved this turn, double the number of +1/+1
    // counters on that creature instead" (Scythecat Cub). PER OBJECT, read at RESOLUTION: the watcher's
    // own Permanent::landfall_resolved_once / _twice bits (reset at our untap step in both worlds) say
    // whether this resolution is its second this turn; that one DOUBLES the target's counters through
    // DoublePlusCounters (CR 701.10e) instead of putting landfall_target_counters, and the provider
    // orders its target by LandfallDoubleTargetOrder. The first and the third-and-later resolutions put
    // the counters as usual. A trigger removed for want of a target (CR 603.3d) never resolved, so it
    // is not counted.
    bool                     landfall_target_second_doubles = false;
    // "you gain N life" (Courser of Kruphix). Through the shared GainLife hook: one life-gain EVENT.
    int                      landfall_lifegain             = 0;
    // "you may put a quest counter on this enchantment" (Khalni Heart Expedition). Through
    // PutQuestCounters (Doubling Season doubles it). The "may" is resolved as YES by dominance (see
    // FireLandfallTriggers).
    int                      landfall_quest_counters       = 0;
    // "This creature gets +P/+T until end of turn" (Akoum Hellhound, Brushfire Elemental: +2/+2). A
    // SELF pump: no target, no choice, MANDATORY. Through Permanent::temp_power_bonus /
    // temp_tough_bonus, which BOTH cleanup sites clear (GameEngine::CleanupStep and the rollout's
    // twin in TurnSolver) -- so a pump from a land played in main 1 is on the attacker at combat
    // damage and gone next turn, in the executor and the search alike. Power and toughness are
    // separate fields so a +1/+0 landfall body (a later card) reuses them.
    int                      landfall_self_pump_power      = 0;
    int                      landfall_self_pump_toughness  = 0;
    // "double the number of +1/+1 counters on this creature" (Mossborn Hydra, 2026-10-22). The
    // keyword action DOUBLE (CR 701.10e): put on it as many +1/+1 counters as it has AT RESOLUTION,
    // through DoublePlusCounters (SpellEffects.h) -- the shared routine a later "double the counters"
    // card (Kalonian Hydra's attack trigger, Primordial Hydra's upkeep) reuses with its own trigger.
    // The doubling IS a "put", so a counter doubler (Doubling Season / Primal Vigor) applies to it
    // again: N -> N + 2N = 3N under one. MANDATORY, no target, no choice. Commutes with every other
    // landfall payload in the pool (none of them puts a counter on the doubling creature), so the
    // sequential-entry argument in OnLandEntered's contract still holds.
    bool                     landfall_double_self_counters = false;
    // "Landfall -- Whenever a land you control enters, if it's your main phase, there's an additional combat
    // phase after this phase. At the beginning of that combat, untap all creatures you control." (Moraug,
    // Fury of Akoum; 2026-10-23). An intervening "if" (CR 603.4): only while OUR main phase is the current
    // phase (GameState::phase, kept faithful in both worlds for a deck that runs one). Each trigger queues one
    // ADDITIONAL COMBAT (GameState::pending_extra_combats) that runs after the main phase it came from -- from
    // main 1 BEFORE the regular combat, from main 2 before the end step -- with NO additional main phase after
    // it (Scryfall ruling 2020-09-25), each untapping our creatures at its beginning (the regular combat does
    // not untap). MANDATORY, no target, no choice.
    bool                     landfall_additional_combat    = false;

    // ETB per-land tokens (Avenger of Zendikar: "create a 0/1 green Plant creature token for each
    // land you control"; Phylath, World Sculptor: "...for each BASIC land you control"). N tokens of
    // the shared etb_created_token_* spec as ONE event (CreateTokens), N = the count at RESOLUTION
    // (so lands that entered simultaneously -- a Genesis Wave -- are counted). Multiplier, normally 1.
    int                      etb_tokens_per_land            = 0;
    bool                     etb_tokens_per_land_basic_only = false;

    // ---- THE LIBRARY TOP AS A ZONE YOU MAY PLAY FROM (Courser of Kruphix, 2026-10-15) -----------
    // "Play with the top card of your library revealed." DISPLAY-ONLY in goldfish: the search is
    // clairvoyant over the deterministic library already and the passive opponent reads nothing, so
    // the only consumer is the viewer (WriteBoardContext's `library_top`, LibraryTopVisible). Kept
    // separate from the play permission below so a later "look at the top card any time" card
    // (Radha / Augur) and a "revealed" one (Future Sight / Oracle of Mul Daya) stay distinguishable
    // when an opponent that reads public information arrives (phase 2).
    bool                     library_top_revealed           = false;
    // "You may play lands from the top of your library." A STATIC permission on the battlefield
    // (TopLandPlayStaticSource, SpellEffects.h): while its controller is the active player, the
    // library TOP is a second source for the turn's land drop -- the SAME drop, not an extra one
    // (2021-03-19 ruling). Played through PlayLandFromLibraryTop (LandPlay.cpp), the hand drop's own
    // body, so every land ETB and the landfall dispatch fire exactly as for a hand land. Searched as
    // its own land option (Plan::land_from_top); never folded into a same-name hand land.
    bool                     play_lands_from_library_top    = false;
    // P6: "You may play lands from your graveyard." (Crucible of Worlds; Icetill Explorer's second clause). The
    // GRAVEYARD twin of play_lands_from_library_top: a STATIC permission of a permanent we control
    // (GyLandPlayStaticSource, SpellEffects.h) making every PlayableAsLand card in our graveyard a source for the
    // turn's land drop -- the SAME drop, never an additional one (CR 305.1; Crucible's rulings). Played through
    // PlayLandFromGraveyard (LandPlay.cpp), the hand drop's own body, so a fetch cracks, a shock pays, a Karoo
    // bounces and landfall fires exactly as for a hand land. Searched as its own land option per distinct NAME
    // (Plan::land_from_gy; graveyard copies of a name are interchangeable -- a sound identity fold); never folded
    // into a same-name hand land.
    bool                     play_lands_from_graveyard      = false;
    bool                     cast_merfolk_from_library_top  = false;

    // If true, drawn cards are placed in the staged exile zone rather than the hand
    // and expire at the end of the player's next turn (e.g. Light Up the Stage).
    bool stages_cards = false;

    // Death trigger: if > 0 and the targeted creature dies from this spell's damage,
    // deal this much damage to its controller (e.g. Searing Blood).
    int death_trigger_damage = 0;

    // Lord scaling: if true, the P/T bonus scales per other matching creature on the
    // battlefield rather than being a flat bonus. No cards.json entry sets it today (Predatory
    // Sliver is a FLAT lord, "Sliver creatures you control get +1/+1", not an example).
    bool scales_per_matching = false;

    // Attack trigger: deal this much damage to the opponent per attacker that matches
    // subtypes_affected (e.g. Leeching Sliver: 1 per attacking Sliver).
    int attack_trigger_life_loss = 0;

    // Keyword lords: grant the named keyword to all creatures matching subtypes_affected.
    bool grants_haste        = false;  // Cloudshredder Sliver, Thrumming Hivepool
    bool grants_double_strike = false; // Thrumming Hivepool
    // Lyra Dawnbringer: "Other Angels you control get +1/+1 and HAVE LIFELINK." The static
    // subtype lifelink grant -- the engine's prior lifelink grants were all attachment- or
    // duration-scoped (aura_grants_lifelink, equip_grants_lifelink, Heliod's until-EOT
    // Permanent::temp_lifelink and its lifelink_grant_cost activation), none of them a lord.
    // Resolved INSIDE CreatureHasLifelink -- the single shared lifelink oracle that
    // ResolveCombatDamage consults -- so executor, rollout and the search's projections are
    // lockstep for free. Honours lord_excludes_self via per-instance Card::m_number (3 copies of
    // Lyra coexist only transiently under the legend rule, but "Other" must still be faithful).
    // NOT goldfish-inert: each lifelinking attacker's damage is its own GainLife EVENT (CR
    // 119.10), so N granted Angels connecting is N life-gain events -- N team-wide +1/+1 counter
    // waves from each Archangel of Thune, and the fuel for Righteous Valkyrie's life-threshold
    // anthem and Resplendent Angel's gained-5-life end step.
    bool grants_lifelink     = false;  // Lyra Dawnbringer
    // Drogskol Captain: other Spirits of the same controller have hexproof. A duel projection carries a live twin
    // with this grant only, so killing either Captain during the other side's turn removes the protection at once.
    bool lord_grants_hexproof = false;
    // VIGILANCE subtype lord (Kaheera, the Orphanguard; Beasts 2026-11-21): "Each other creature you control that's a
    // <subtypes_affected> ... has vigilance." The grants_lifelink shape (same-controller, subtypes_affected any-of,
    // affects_all_creatures, an all-types animated land, lord_excludes_self by per-copy m_number), read ONLY by
    // CreatureHasVigilance -- the combat core's attack-tap -- and admitted to BoardSources::vigilance.
    bool grants_vigilance    = false;
    // FIRST STRIKE subtype lord (Vampires, 2026-10-18): "<subtypes_affected> [you control] have first
    // strike" -- Stromkirk Captain, Field Marshal, Neheb, the Worthy, Striking Sliver. The sibling of
    // grants_double_strike / grants_lifelink; honours lord_excludes_self by per-copy m_number (the
    // Lyra precedent). Read ONLY by CreatureHasFirstStrike (SpellEffects.h), whose sole consumers are
    // the CR 510.4 two-step combat damage split (Combat.cpp ResolveCombatDamage, shared by executor
    // and rollout) and the attack projection's step-sensitive addend (TurnSolver.cpp). First strike
    // changes a goldfish outcome only through something that happens BETWEEN the two damage steps
    // (Drana's counters, a first-step lifelink gain feeding Archangel of Thune / a life anthem, a
    // first-step combat-damage trigger), which is exactly when the split is observable.
    bool grants_first_strike = false;
    bool grants_deathtouch = false; // Death Baron: Skeletons and other Zombies

    // Affinity for subtype: reduce this card's generic mana cost by 1 per matching
    // permanent you control (e.g. Thrumming Hivepool — Affinity for Slivers).
    bool affinity_for_subtype = false;
    // Blasphemous Act: "This spell costs {1} less to cast for each creature on the battlefield." Every
    // creature, BOTH sides (the opponent's Forbidden Orchard Spirits included), counted where every
    // cost is priced (EffectiveSpellCostImpl, before payment -- so the total is locked in before any
    // mana ability is activated, ruling). Generic only, so the total never drops below the coloured
    // pips ({R}, ruling). A board-counted reducer exactly like affinity_for_subtype above: its price
    // falls as creatures enter THIS turn, so every site that treats affinity's per-subset discount as
    // invisible to a scalar bound reads it through CostFallsAsCreaturesEnter below.
    bool cost_less_per_creature_on_battlefield = false;
    // W1-7: The Great Henge -- "This spell costs {X} less to cast, where X is the greatest power among creatures you
    // control." Generic only (the {G}{G} is always paid), read off the CASTER's board before payment (locked in,
    // ruling) through GreatestPowerAmongOwnCreatures (combat power; Karn-animated artifacts count). A
    // CostFallsAsCreaturesEnter term (the price falls as creatures enter or grow this turn).
    bool cost_less_greatest_power_own = false;
    // Medallion static cost reducer: a permanent (e.g. Ruby Medallion = "R") that reduces the
    // GENERIC cost of every spell of this colour YOU cast by 1 (floored at 0, stacks per copy).
    // Empty = not a reducer. Applied in EffectiveCost off permanents already in play; a Medallion
    // cast the SAME turn as the spell it discounts is handled by the ManaPruneBound bail.
    std::string reduces_spell_color;

    // Aether Vial: if true, this permanent gains a charge counter each upkeep (with
    // AI heuristic to stop at the optimal count), and can tap to put a creature from
    // hand with MV equal to the counter count onto the battlefield.
    bool upkeep_adds_charge = false;

    // Animated land (e.g. Mutavault): if true, the AI may pay animate_cost during the
    // main phase to make this permanent a creature with animate_power/animate_toughness
    // and all creature types until end of turn.
    bool                   can_animate      = false;
    int                    animate_power    = 0;
    int                    animate_toughness = 0;
    std::optional<ManaCost> animate_cost;

    // Replicate: if true, this permanent itself has replicate (cost = its own mana cost),
    // creating a token copy for each additional time the cost is paid at cast time.
    bool has_replicate = false;

    // Replicate lord: if true, Sliver spells (or matching subtypes_affected) you cast
    // have replicate (e.g. Hatchery Sliver). Checked on permanents already in play when
    // a new matching creature is cast.
    bool grants_replicate_to_subtypes = false;

    // Archmage of Echoes: "Whenever you cast a Faerie or Wizard permanent spell, copy it. (The copy becomes a
    // token.)" The subtypes the cast trigger watches (any one matches; a changeling has every creature type).
    // Resolved in the shared FireOnCastTriggers (every cast site of both worlds, before the original resolves):
    // one token copy per such permanent we control, entering through the full enter cascade (ResolveCastCopies).
    // Empty = no such trigger (every pre-existing card: byte-identical).
    std::vector<std::string> cast_copy_permanent_spell_subtypes;

    // P12: REPLICATE ON A SPELL (CR 702.56 -- Shattering Spree "Replicate {R}"): the replicate cost of an INSTANT or
    // SORCERY, kept SEPARATE from has_replicate / grants_replicate_to_subtypes above (those mean "the cost is the
    // card's own mana cost, and each copy becomes a TOKEN creature" throughout TurnSolver / AIEngine). Here each paid
    // replicate makes a COPY OF THE SPELL (StackEntry::is_copy, CR 707.10, never cast) with its OWN target. The count
    // is SEARCHED jointly with the target set (Action::replicate_count = k, Action::tutor_target = the k+1 distinct
    // targets "FV<n0>,<n1>,..."), priced into the cast's own bill (cost + k x this), the CollectActions SPELL
    // REPLICATE post-pass. Flat cost; THROWN at load on a non-instant/sorcery or a non-flat cost. nullopt = none.
    std::optional<ManaCost> spell_replicate_cost;

    // P18: "{cost}, {T}, Discard a card: <effect>" ACTIVATED ABILITIES (Jaya Ballard, Task Mage's three modes; Plargg,
    // Dean of Chaos's rummage "{T}, Discard a card: Draw a card" -- an empty `cost`). One row per ability, applied by
    // PermAbilityMode::TapDiscardAbility (ApplyTapDiscardAbility, both worlds through the shared ApplyPermAbility). The
    // {T} is paid first (summoning sickness applies, CR 302.6), then the mana, then the DISCARD (a COST, CR 602.2b: the
    // madness / Monument to Endurance triggers resolve BEFORE the effect). The ability index, its target, the
    // discarded card, the madness answer, the Monument modes and a Rings of Brighthearth copy are SEARCHED pins of the
    // Action (TapDiscardPin, carried in Action::tutor_target as "@tda/..." + discard_name + madness_*). Effects:
    //   draw                             -- draw `amount` cards
    //   destroy_target_color_permanent   -- destroy target permanent of colour `color` (W/U/B/R/G; never a land
    //                                       unless the land itself has that colour -- basic lands are colourless)
    //   damage_any_target                -- `amount` damage to any target (face, creature, planeswalker);
    //                                       `no_regen`: "can't be regenerated this turn" -- the creature dealt the
    //                                       damage gets Permanent::cant_regen_this_turn (P9 wired, CR 701.15c)
    //   damage_each_creature_and_player  -- `amount` to each creature and each player (PerformDamageEachCreatureAndPlayer)
    //   token_copy_self                  -- 8 Rack (Pack Rat): create a token that's a copy of the SOURCE (CR 707.2, its
    //                                       copiable values; last known information if it left, CR 113.7a)
    //   destroy_target_creature          -- Gorgons (Visara the Dreadful): destroy target creature (either side, current
    //                                       characteristics; the ABILITY form of DestroyTargetLegal: shroud, an opposing
    //                                       hexproof, protection from the source's colours); `no_regen`: "It can't be
    //                                       regenerated" (CR 701.15c: DestroyRemoveTogether may_regenerate = false)
    // Gorgons: `discard` (default true) = the row's cost includes "Discard a card". FALSE = a plain "{cost}, {T}: <effect>"
    // row (Visara's "{T}: Destroy target creature."): no card is discarded, no madness / Monument fan, no hand needed,
    // and it is NOT a discard outlet for the hand-count walks (TapDiscardActionDiscards). The family name is historical.
    // `src_colors` is NOT read from JSON: CardDatabase::LoadFromJson stamps the source card's colour mask on every row
    // (the ability's protection test, CR 702.16b), so every legality caller gets it without a source lookup.
    struct TapDiscardAbilityParam
    {
        ManaCost    cost;
        std::string effect;
        int         amount   = 0;
        char        color    = 0;
        bool        no_regen = false;
        // 8 Rack R8-G (Pack Rat: "{2}{B}, Discard a card: Create a token that's a copy of this creature."): NO {T} in the
        // cost -- repeatable, legal while summoning-sick or tapped (CR 302.6). The K repeats of one main are ONE action
        // (TapDiscardKBlock): K x the cost folded into Action::cost, one discard pin per activation in discard_name
        // (oppdiscard-free: kMultiDiscardSep-joined names), the resolver looping K times.
        bool        no_tap   = false;
        bool        discard  = true;          // Gorgons: false = no discard cost (Visara)
        std::uint32_t src_colors = 0;         // Gorgons: the source card's colours (stamped at load)
    };
    std::vector<TapDiscardAbilityParam> tap_discard_abilities;
    // P18: MONUMENT TO ENDURANCE -- "Whenever you discard a card, choose one that hasn't been chosen this turn --
    // Draw a card. / Create a Treasure token. / Each opponent loses 3 life." A discard WATCHER fired by the shared
    // DiscardCardFromHand hook (one trigger per card discarded, per Monument). The modes already chosen this turn are
    // tracked PER MONUMENT (Permanent::MonumentModesChosen, reset at our untap in both worlds). WHICH mode is a
    // SEARCHED pin (the "@tda/.../m<id>=<seq>" part of a discard-bearing Action) -- unpinned only beyond the horizon /
    // at cleanup (the provider's MonumentModeDefault). 0 = mode absent.
    bool discard_trigger_modal    = false;
    int  discard_trigger_draw     = 0;
    int  discard_trigger_treasure = 0;
    int  discard_trigger_drain    = 0;
    // P18: RINGS OF BRIGHTHEARTH -- "Whenever you activate an ability, if it isn't a mana ability, you may pay {2}. If
    // you do, copy that ability. You may choose new targets for the copy." The copy is a SEARCHED pin of the
    // activation (decline = the base action; one copy variant per copy target). Wired for the abilities the Madness
    // list activates: the TapDiscardAbility family (Jaya, Plargg) and Chandra Ablaze's loyalty abilities; every other
    // activation kind is a counted, disclosed gap (g_rings_copy_unwired). nullopt = not a Rings.
    std::optional<ManaCost> copy_activated_ability_cost;

    // Creature-only mana: if true, mana from this land may only be spent to cast creature
    // spells (e.g. Ancient Ziggurat). Enforced at payment time and in solver pool checks.
    bool creature_mana_only = false;
    // Narrows creature_mana_only from "any creature spell" to "a creature spell with THIS subtype"
    // (Giada, Font of Hope: "Spend this mana only to cast an Angel spell"). Empty = the historical
    // Ancient-Ziggurat behaviour, so every existing card is byte-identical. Enforced through
    // RestrictedManaUsable at the payment sites, with the paying spell carried on the
    // SpellSubtypePayScope thread_local -- see the long note there for why "any creature" is NOT an
    // acceptable collapse for this deck.
    std::string mana_only_subtype;
    // BIG-SPELL-ONLY mana (Troyan, Gutsy Explorer: "{T}: Add {G}{U}. Spend this mana only to cast
    // spells with mana value 5 or greater or spells with {X} in their mana costs."). > 0 arms it: the
    // source may pay only a SPELL whose printed mana value is >= this (or, with mana_only_spell_or_x,
    // whose cost has {X}) -- never an activated ability (an equip, an Aura swap, its own loot), and
    // never a mana ability's feed. Unlike creature_mana_only this does not ride `for_creature` (the
    // test is the spell's MV, creature or not: Colossification qualifies, Linvala does not), so it is
    // read off the paying spell's identity (PayingSpellCard / the batch-prepay scope) inside
    // RestrictedManaUsable. A unit it produces beyond the paid spell's need floats in the BIG-SPELL-ONLY
    // reserve (GameState::floating_bigspell_mana, spendable only by a later qualifying spell this phase),
    // never as general float (the laundering class of Bruna sweep finding A-i). 0 = unrestricted
    // (byte-identical for every other source).
    int  mana_only_spell_min_mv = 0;
    bool mana_only_spell_or_x   = false;
    // W1-7: POWERSTONE mana ("{T}: Add {C}. This mana can't be spent to cast a nonartifact spell.", README-D E4). A
    // second shape of the same SPELL-RESTRICTED machinery (BigSpellOnlySource is true for it): the qualifying test is
    // "the paying spell is an ARTIFACT" (SpellQualifiesForBigMana), and unlike Troyan it MAY pay an activated ability --
    // admitted when the payment names its ability (PayingAbilitySource / PayingCreatureAbility); an UNNAMED ability
    // payment (equip, a land's activation) stays refused, the safe direction (a null spell identity also covers the
    // madness / Garth / probe spell payments that set no scope). Its surplus floats in the same restricted reserve. False
    // for every other source (byte-identical). Only the Powerstone Token def sets it.
    bool mana_not_for_nonartifact_spells = false;

    // Colored-creature-only mana (Unclaimed Territory / Cavern of Souls / Secluded Courtyard):
    // "{T}: Add {C}. {T}: Add one mana of any color -- spend only on a creature spell of the chosen
    // type." Unlike creature_mana_only, the {C} is UNRESTRICTED; only the COLORED mana is creature-
    // Haven of the Spirit Dragon: "{2}, {T}, Sacrifice this land: Return target Dragon creature card
    // from your graveyard to your hand." Set gy_return_cost to enable (empty = no such ability).
    // gy_return_requires_subtype narrows the legal targets ("Dragon"; empty = any creature card);
    // gy_return_requires_creature gates on the graveyard card being a creature.
    // WHICH card to return is a real choice: the enumeration emits one Action per distinct legal
    // graveyard card NAME (carried on Action::tutor_target and folded into the plan signature), so
    // the search picks among them and the viewer surfaces every option -- never a "first match".
    // gy_return_sacrifices_source (default TRUE = Haven's printed cost, so every existing card is
    // byte-identical): when true the source is TAPPED and SACRIFICED as part of the cost, so it can
    // never pay its own {2} and never targets itself. Cid, Freeflier Pilot sets it FALSE -- it taps
    // but survives, which makes the ability REPEATABLE (once per turn) rather than one-shot, and
    // means tapping it forgoes that turn's attack. Cid still never targets itself (not an
    // Equipment), but a false value does NOT license assuming that in general.
    std::optional<ManaCost> gy_return_cost;
    std::string             gy_return_requires_subtype;
    bool                    gy_return_requires_creature = false;
    bool                    gy_return_sacrifices_source = true;
    // Haunted Fengraf: "Return a creature card AT RANDOM from your graveyard to your hand." The card is
    // NOT targeted and NOT chosen: the enumeration emits ONE activation per source (tutor_target =
    // kGyReturnRandom) and ApplyGraveyardReturnAbility draws the card from a deterministic hash of
    // (game_seed, turn, eligible count) over the eligible set in canonical (m_number) order -- the
    // Gamble model, minus the search_count term so the search has no intra-turn lever on the draw.
    bool                    gy_return_at_random = false;

    // restricted. Modelled as produces = [C, <colors>] + this flag: at payment time a non-creature
    // spell may take only {C} from the source (ProducesForPayment strips the colours), a creature
    // spell may take any colour. The chosen creature TYPE is simplified to "any creature" (these
    // lands are played in single-tribe decks, so type == any-creature for every deck tested). See
    // docs/design/unclaimed-territory-restricted-mana.md.
    bool colored_creature_only = false;
    // D12 (Secluded Courtyard): the restricted coloured mana is ALSO legal for an activated
    // ability whose source is a creature of the chosen type (Cavern of Souls / Unclaimed
    // Territory / Sliver Hive lack this clause -- casts only). Consulted by ProducesForPayment
    // under the CreatureAbilityPayScope payment context.
    bool colored_creature_ability_ok = false;

    // Upkeep token creation: at the beginning of upkeep, create N creature tokens
    // with the given power/toughness/subtypes (e.g. Thrumming Hivepool: 2 × 1/1 Sliver).
    int upkeep_creates_tokens     = 0;
    int upkeep_token_power        = 0;
    int upkeep_token_toughness    = 0;
    std::vector<std::string> upkeep_token_subtypes;
    // Colour of the upkeep token ("G"), passed through to CreateToken. Empty = the historical
    // colourless token, so every existing upkeep-token card is byte-identical.
    std::string upkeep_token_color;
    // Mycoloth: "create a 1/1 green Saproling token FOR EACH +1/+1 counter on this creature."
    // A DYNAMIC upkeep count -- it rides the same `count +=` accumulator that already serves
    // Kemba's upkeep_tokens_per_equipment, so this is an existing precedented mode rather than a
    // new one. The count is read from the PERMANENT's live +1/+1 counters at upkeep, never from a
    // remembered devour count (WotC ruling: "It doesn't matter where the +1/+1 counters came
    // from"), which is also what makes the Doubling Season interaction fall out for free.
    bool upkeep_tokens_per_plus_one_counter = false;
    // W1-4 (control decks): Assemble the Legion -- "put a muster counter on this enchantment. Then create a 1/1 ...
    // token with haste for EACH muster counter": +1 muster counter (stored in Permanent::age_counters through
    // PutAgeCounters, doubler-aware; read only for a card with this param) then count += that total, in the shared
    // upkeep-token loop of both worlds. upkeep_token_keywords: the upkeep token's keywords (["Haste"]). Off by default.
    bool upkeep_muster_tokens = false;
    std::vector<std::string> upkeep_token_keywords;
    // W1-4: Phyrexian Arena -- "At the beginning of your upkeep, you draw a card and lose 1 life": per copy, no
    // intervening-if (PerformUpkeepDrawLossAndSelfReturn, both worlds). 0 = off.
    int upkeep_draw = 0;
    int upkeep_life_loss = 0;
    // Gorgons: Damia, Sage of Stone -- "Skip your draw step." (SkipsDrawStep: GameEngine::DrawStep and the rollout's
    // SimulateRolloutDrawToMain draw nothing while we control it) and "At the beginning of your upkeep, if you have fewer
    // than seven cards in hand, draw cards equal to the difference." (upkeep_draw_to_hand_size = 7;
    // PerformUpkeepDrawToHandSize, FIRST among our upkeep triggers, both worlds). false / 0 = off.
    bool skip_draw_step = false;
    int  upkeep_draw_to_hand_size = 0;
    // W1-4: Squee, Goblin Nabob -- "At the beginning of your upkeep, you may return this card from your graveyard to
    // your hand": read on GRAVEYARD cards (PerformUpkeepDrawLossAndSelfReturn); the "may" is a sound fold (always).
    bool upkeep_return_self_from_graveyard = false;

    // ---- SPORE COUNTERS (the Thallid family) --------------------------------------------------
    // Shared by five cards in the Fungus deck: Thallid, Thallid Shell-Dweller, Sporesower Thallid,
    // Psychotrope Thallid and Utopia Mycon. Counters live in the dedicated Permanent::spore_counters
    // int (see the rationale there); every one of these is 0/false by default, so the whole family
    // is inert -- never inspected -- for every other deck.
    //
    // "At the beginning of your upkeep, put a spore counter on THIS creature."
    int  spore_upkeep_self = 0;
    // Sporesower Thallid: "...put a spore counter on EACH FUNGUS you control" (itself included --
    // it is a Fungus). This STACKS with each Fungus's own spore_upkeep_self trigger. Sporesower has
    // no separate self-trigger, so it sets this and leaves spore_upkeep_self at 0.
    bool spore_upkeep_each_fungus = false;
    // "Remove three spore counters from this creature: Create a 1/1 green Saproling." The counters
    // are a COST paid on activation (CR 601.2h/602.2b), so they are NOT doubled by Doubling Season
    // -- which doubles only counters being PUT ON. 0 = this card has no spore outlet.
    int  spore_saproling_cost = 0;
    int  spore_creates_tokens = 0;
    int  spore_token_power = 0;
    int  spore_token_toughness = 0;
    std::vector<std::string> spore_token_subtypes;
    std::string spore_token_color;

    // ---- QUEST COUNTERS (Beastmaster Ascension) -----------------------------------------------
    // "Whenever a creature you control attacks, you may put a quest counter on this enchantment."
    // ONE separate trigger per DECLARED attacker (CR 508.2), all resolving in the declare-attackers
    // step BEFORE blockers and damage -- so the anthem below applies to the very combat that filled
    // the counters. The "you may" is modelled as always-take: declining is strictly dominated (no
    // counter cap, no sacrifice-at-N clause, no cost, and the passive goldfish opponent never makes
    // fewer counters better).
    int quest_counter_per_attacker = 0;
    // "As long as this enchantment has seven or more quest counters on it, creatures you control
    // get +5/+5." A CONDITIONAL STATIC (CR 604.3/611.3, continuously checked, no stack), evaluated
    // inside ComputeLordBonus beside hand_size_anthem_max and life_threshold_pump_life so every
    // combat/eval/SBA read site picks it up. Reads the LIVE counter total, never an attacker count,
    // which is what makes it automatically correct under Doubling Season and across turns. The card
    // is a noncreature with no static power_bonus, so IsLordPermanent stays correctly false and the
    // bonus is never applied unconditionally. 0 threshold = not a quest anthem.
    int quest_anthem_threshold = 0;
    int quest_anthem_power = 0;
    int quest_anthem_tough = 0;

    // ---- DOUBLING SEASON ----------------------------------------------------------------------
    // Two INDEPENDENT flags on purpose (the generic-cards rule): Parallel Lives / Anointed
    // Procession are tokens-only, Corpsejack Menace is counters-only, Doubling Season is both.
    // Both halves are static REPLACEMENT effects (CR 614) -- they never use the stack. N copies
    // multiply, so the multiplier is 2^N and is computed by DoublerShift() in SpellEffects.h.
    // Scope is per-CONTROLLER ("under YOUR control" / "a permanent YOU control"), which is what
    // keeps the engine's opponent-gifted tokens (Forbidden Orchard, Varchild's) correctly undoubled.
    bool doubles_tokens = false;
    bool doubles_counters = false;

    // ---- DEVOUR (Mycoloth) --------------------------------------------------------------------
    // "Devour N (As this creature enters, you may sacrifice any number of creatures. It enters with
    // N times that many +1/+1 counters on it.)" An AS-ENTERS REPLACEMENT (CR 702.81, 614.1c), not a
    // trigger: it is applied in the PRE-PUSH window at both enter sites -- the same window
    // loyalty_start uses -- so the creature is already the grown body when the ETB watchers run and
    // the fodder is already gone. It therefore cannot devour itself or a co-entrant, which falls out
    // by construction rather than needing a filter. The victims' dies-triggers are DEFERRED and fired
    // after the entrant's own cascade, per CR. 0 = no devour.
    int devour = 0;

    // ---- "THIS CREATURE ENTERS WITH N +1/+1 COUNTERS ON IT" (Mossborn Hydra: 1; 2026-10-22) ------
    // An AS-ENTERS REPLACEMENT (CR 614.1c), not an ETB trigger: the counters are on the body as it
    // enters, so a printed 0/0 never meets the toughness SBA (CR 704.5f) and every enter watcher and
    // trigger already sees the grown body. A counter put as a permanent enters is a "put" (CR 122.6),
    // so a counter doubler on the battlefield doubles it (PutPlusCounters). Applied at the UNIVERSAL
    // enter cascade (FireEtbWatchers, before anything observes the entrant), so it reaches every
    // enter route -- a cast, Genesis Wave, a tutor-to-battlefield, a graveyard return -- with no
    // per-route copy; a SIMULTANEOUS multi-put applies it in its own pass 1 instead (see
    // EntersWithPreappliedScope, SpellEffects.h), so a co-entrant's enter trigger resolving first
    // already sees the counters. 0 = none -> byte-identical for every other card.
    int enters_with_plus_counters = 0;
    // ---- "AS THIS ENTERS, REMOVE ALL COUNTERS FROM ANY NUMBER OF ARTIFACTS, CREATURES AND ENCHANTMENTS;
    // IT ENTERS WITH X +1/+1 COUNTERS, X = N x THE COUNTERS REMOVED" (Sin, Unending Cataclysm: N = 2;
    // Sea Creatures I5, 2026-11-17) ----------------------------------------------------------------
    // An AS-ENTERS REPLACEMENT (CR 614.1c / 614.12) that carries a real CHOICE (which permanents, any
    // controller, the empty set included; NOT targeted, so ward / hexproof never apply). Resolved in the
    // universal enter cascade (FireEtbWatchers -> ApplyCounterHarvestAsEnters, SpellEffects.h) before
    // anything observes the entrant, so every entry route gets it. The choice is SEARCHED: a cast carries
    // the sentinel Action::tutor_target "@H?", AppendSubdecisionAxes probes the live board at the entry
    // and fans one plan per candidate subset ("@H<n>,<n>", identical permanents folded to k-of-m), and the
    // pin reaches the entry through CounterHarvestPinScope (both worlds). Unpinned entries (the playout
    // beyond the horizon, a put / reanimation) take DecisionProvider::CounterHarvestDefault. 0 = not a
    // harvester -> byte-identical for every other card. The loader rejects a negative value.
    int as_enters_harvest_counters = 0;
    // Kinsbaile Borderguard: as this enters, count OTHER creatures of the named
    // subtype already controlled and put that many +1/+1 counters on it.
    std::string enters_with_plus_counters_per_other_subtype;

    // ---- WALKING BALLISTA (LifegainHeliodCombo, 2026-10-27) ------------------------------------------
    // "This creature enters with X +1/+1 counters on it." -- the X of the CAST (CR 107.3m): an AS-ENTERS
    // replacement applied in the pre-push window of BOTH creature-enter sites (EffectHandler::
    // EnterBattlefield / TurnSolver apply_one), reading the cast's chosen_x, through PutPlusCounters (a
    // "put", CR 122.6). Any non-cast entry (a graveyard return) has X = 0 and enters as its printed 0/0,
    // which dies to the toughness SBA before its enter triggers resolve (g_pending_zero_toughness).
    // X is a SEARCHED axis 0..max (GenericProvider::XCandidates). false -> every other card unchanged.
    bool enters_with_x_plus_counters = false;
    // ---- X HYDRAS (Hydras I2, 2026-11-11) ---------------------------------------------------------------
    // Neverwinter Hydra: "As this creature enters, roll X d6. It enters with a number of +1/+1 counters on
    // it equal to the total of those results." With enters_with_x_plus_counters: the as-enters amount is
    // the total of X dice with this many sides instead of X (EntersWithXCounterCount). The dice come from a
    // seeded per-game stream (Player::dice_rolled; RollDiceTotal): rolling X dice takes the next X values,
    // so the total is a prefix sum and no X or timing choice can re-roll it. 0 = X counters (Ballista).
    int  enters_with_x_dice_sides = 0;
    // Primordial Hydra: "At the beginning of your upkeep, double the number of +1/+1 counters on this
    // creature." (PerformUpkeepDoubleSelfCounters, both upkeep sites; DoublePlusCounters, CR 701.10e).
    bool upkeep_double_self_counters = false;
    // Kalonian Hydra: "Whenever this creature attacks, double the number of +1/+1 counters on each creature
    // you control." One trigger per DECLARED copy (CR 508.2a; a creature put onto the battlefield attacking
    // never triggers it), resolving in the declare-attackers step BEFORE damage, so the doubled counters
    // swing this combat (ApplyAttackDoubleTeamCounters at the same point of GameEngine::CombatPhase and
    // SimulateOneCombatAfterTitan; DoublePlusCounters, CR 701.10e). The attack projection carries its
    // addend (CountAttackDoubleTeamCountersPump in PendingAttackDamageImpl).
    bool attack_double_team_counters = false;
    // Voracious Hydra: "When this creature enters, choose one -- * Double the number of +1/+1 counters on
    // this creature. * This creature fights target creature you don't control." Both set = the modal
    // trigger (the Voracious block in FireOwnEtbTriggersBody, SpellEffects.h). The mode and the fight
    // target ride the cast's tutor_target pin (VoraciousPin*): "VF<n>" = fight the creature numbered n,
    // anything else (incl. unpinned) = double; human play is asked at resolution.
    bool etb_modal_double_self_counters = false;
    bool etb_modal_fight_opp_creature   = false;
    // Apex Altisaur: "When this creature enters, it fights up to one target creature you don't control." /
    // "Enrage -- Whenever this creature is dealt damage, it fights up to one target creature you don't control."
    // (ResolveAltisaurFights, SpellEffects.h). The ETB and every enrage that ITS OWN fights raise resolve as one chain;
    // the chain is a SEARCHED cast axis (tutor_target "AF<n>.<n>..."; "AF" = decline) in a duel, the provider's
    // beyond-horizon / put-path pick otherwise (decline in every goldfish game, USER 2026-11-11).
    bool etb_fight_up_to_one_opp_creature    = false;
    bool enrage_fight_up_to_one_opp_creature = false;
    // Steelbane Hydra: "{2}{G}, Remove a +1/+1 counter from this creature: Destroy target artifact or
    // enchantment." (PermAbilityMode::CounterDestroyArtEnch). No {T}: repeatable, legal while
    // summoning-sick; the counter is part of the COST (CR 602.2b). nullopt = none.
    std::optional<ManaCost> remove_counter_destroy_art_ench_cost;
    // Migloz, Maze Crusher (Beasts E): "{3}, Remove three oil counters from Migloz: Destroy target artifact or
    // enchantment." The SAME route (PermAbilityMode::CounterDestroyArtEnch) with the counter half of the cost paid in
    // OIL: > 0 = remove this many Permanent::oil_counters instead of one +1/+1 counter (CounterDestroyCostPayable).
    int remove_counter_destroy_art_ench_oil = 0;
    // Migloz, Maze Crusher (Beasts E): "Migloz enters with five oil counters on it" -- an as-enters put on
    // Permanent::oil_counters at the universal enter cascade (FireEtbWatchers). 0 = none.
    int enters_with_oil_counters = 0;
    // Migloz, Maze Crusher (Beasts E): "{1}, Remove an oil counter from Migloz: It gains vigilance and menace until
    // end of turn." A main-phase ActivatePump MODE 8 (OilVigilanceActivationLive): temp_vigilance; menace is inert
    // (no blockers). The AUTONOMOUS SEARCH is not offered it unless the provider says so
    // (DecisionProvider::OffersOilVigilanceMenace -- the root says no, USER 2026-11-21 "The other two can be
    // heuristically pruned."; MTG_UNPRUNE=oilgrant restores it); human play always sees it. nullopt = none.
    std::optional<ManaCost> vigilance_menace_cost;
    int vigilance_menace_remove_oil = 0;
    // "{4}: Put a +1/+1 counter on this creature." (PermAbilityMode::PayCounterSelf). No {T}: repeatable
    // within a turn, legal while summoning-sick (CR 302.6); a put (PutPlusCounters). nullopt = none.
    std::optional<ManaCost> self_counter_cost;
    // Figure of Destiny: three permanent, untapped-source activations that set its creature
    // subtypes and base power/toughness. Costs are independently payable hybrid symbols.
    std::optional<ManaCost> figure_two_cost;
    std::optional<ManaCost> figure_four_cost;
    std::optional<ManaCost> figure_eight_cost;
    // "Remove a +1/+1 counter from this creature: It deals N damage to any target."
    // (PermAbilityMode::CounterPing, and the Heliod loop PermAbilityMode::PingLoop). The cost is a
    // COUNTER, so a body that drops to 0 toughness dies before the damage resolves; the damage and its
    // lifelink use last-known information (CR 608.2h / 702.15b). 0 = none.
    int remove_counter_ping_damage = 0;

    // ---- "EACH CREATURE YOU CONTROL GETS +1/+0 FOR EACH TIME IT HAS ATTACKED THIS TURN" (Moraug; 2026-10-23) --
    // A static ability (CR 611.3a, layer 7c): read in ComputeLordBonus off the creature's own count of
    // attacks this turn (Permanent::AttacksThisTurn, set at each declare-attackers in both worlds, reset at
    // our untap step), times the number of such sources we control. It counts attacks made before the
    // source arrived and stops applying when it leaves (Scryfall ruling 2020-09-25); the first attack of a
    // turn already counts for that combat's damage. false = no pump -> byte-identical for every other card.
    bool attack_count_team_power = false;

    // Tap-and-pay activated token creation: {tap_token_cost}, {T} creates 1 token
    // with the given power/toughness/subtypes. Only activatable when at least one
    // permanent matching tap_token_requires_subtypes is controlled (e.g. Sliver Hive).
    std::optional<ManaCost>  tap_token_cost;
    int                      tap_token_power     = 0;
    int                      tap_token_toughness = 0;
    std::vector<std::string> tap_token_subtypes;
    std::vector<std::string> tap_token_requires_subtypes;
    // The ability's cost ALSO exerts the source (CR 701.38): "{W}, {T}, Exert Basri: create a 1/1
    // Cat". Without this the {T} alone is paid back at the very next untap, making the ability
    // repeatable EVERY turn instead of every other one -- which measured 54% of games producing Cats
    // and up to four at once, i.e. roughly twice the printed card. Sets
    // Permanent::skip_next_untap at the single shared activation site (ActivateTapTokensShared), so
    // both worlds get it by construction. Default false keeps Sliver Hive byte-identical.
    bool                     tap_token_exerts    = false;
    // The token's colour and printed keywords ("a 4/4 WHITE Angel creature token WITH FLYING",
    // Speaker of the Heavens), passed straight to CreateToken's existing color / keywords
    // arguments. Empty = the historical colourless, keywordless token, so Sliver Hive and Basri
    // stay byte-identical.
    std::string              tap_token_color;
    std::vector<std::string> tap_token_keywords;
    // Speaker of the Heavens: "Activate only if you have at least 7 life MORE THAN YOUR STARTING
    // LIFE TOTAL". An activation RESTRICTION (CR 602.5b: checked when activating, before any cost
    // is paid), read by TapTokenSourceLive (SpellEffects.h) at enumeration AND at both apply sites.
    // THE THRESHOLD IS RELATIVE: life >= gamesetup::StartingLife() + N, never a literal 27 -- a
    // 2HG job (team life 30) needs 37, which is the 2020-06-23 ruling. Same reading as
    // life_above_start_anthem_life. 0 = no life restriction (Hive, Basri).
    int                      tap_token_min_life_above_start = 0;

    // Slimefoot, the Stowaway: "{4}: Create a 1/1 green Saproling creature token." A mana-only
    // activated token maker with NO {T} and NO sacrifice -- deliberately NOT tap_token_cost above,
    // whose {T} would wrongly make it once-per-untap and illegal on the turn the body lands.
    // Emitted as PermAbilityMode::PayToken, which is repeatable within a turn and bounded only by
    // mana, so the activation count K is a real searched axis: each Saproling is simultaneously a
    // future Slimefoot drain, Utopia Mycon mana, a Psychotrope Thallid card, Mycoloth devour fodder
    // and a Beastmaster Ascension quest counter, and those sinks CONTEST the same bodies.
    std::optional<ManaCost>  pay_token_cost;
    int                      pay_token_count     = 1;
    int                      pay_token_power     = 0;
    int                      pay_token_toughness = 0;
    std::vector<std::string> pay_token_subtypes;
    std::string              pay_token_color;

    // Enters tapped (e.g. Saprazzan Skerry, Lonely Sandbar, Temple of Epiphany).
    // If true, the permanent is placed on the battlefield tapped and cannot
    // produce mana until the next turn's untap step.
    bool enters_tapped = false;

    // Fastland (Razorverge Thicket): "enters tapped UNLESS you control N or fewer OTHER lands."
    // >= 0 gates it: enters untapped iff (other lands you control) <= this value (Razorverge: 2).
    // Evaluated in LandWouldEnterTapped (the ETB authority). -1 = not a fastland (default) ->
    // byte-identical for every other deck.
    int fastland_max_other_lands = -1;

    // No maximum hand size (e.g. Reliquary Tower). If true, the cleanup-step discard
    // to 7 is skipped while this permanent is on the battlefield.
    bool no_max_hand_size = false;
    // Triskaidekaphile: "At the beginning of your upkeep, if you have exactly N cards in your hand, you win the
    // game." An intervening-if upkeep trigger (CR 603.4), checked at both worlds' upkeep (ResolveUpkeepWinExactHand)
    // and setting GameState::won_by_effect. 0 = none.
    int  upkeep_win_exact_hand_size = 0;
    // Gods deck: combat, creature-cast, and death/leave triggers.
    bool xenagos_combat_pump = false;
    bool iroas_combat_guard = false;
    // W3-OFF: Maze of Ith -- "{T}: Untap target attacking creature. Prevent all combat damage that would be dealt to
    // and dealt by that creature this turn." A land with NO mana ability (template custom). Read only by the duel
    // windows (OffTurnResponses.inc: the responder's AfterAttackers / AfterBlockers, and the active side's own
    // after-blockers priority); the resolution is the shared ResolveMazeOfIth (SpellEffects.h).
    bool maze_untap_prevent_attacker = false;
    bool karametra_cast_land_search = false;
    bool athreos_passage = false;
    bool athreos_shroud = false;

    // Land's Edge pattern: "Discard a land card: deal this much damage to target player."
    // When > 0 this permanent provides the ability; AI will discard all hand lands for damage.
    int  discard_land_damage = 0;

    // Cascade: when cast, exile from library top until a nonland card with mana value
    // strictly less than cascade_max_mv is found; cast it for free; put the rest on the bottom.
    // 0 = no cascade.
    // Since the BreachingDragonstorm onboarding (2026-09-03) cascade is a real CAST TRIGGER:
    // CastSpellFromHand / PushFreeCast push one Triggered{Cascade} stack entry per instance
    // ABOVE the spell, so the cascade exile-walk and its free cast resolve BEFORE the casting
    // spell does (CR 601.2i / 702.85a) -- which is what lets cascade fire on CREATURE and
    // other permanent spells (previously it was reachable only on non-permanent resolution).
    int  cascade_max_mv = 0;

    // Number of cascade INSTANCES on the card ("Cascade, cascade" = 2 -- Maelstrom Wanderer,
    // Call Forth the Tempest). Read only when cascade_max_mv > 0. Each instance is its own
    // Triggered{Cascade} entry, resolving fully (exile walk + free cast) before the next
    // begins, so the second cascade sees the library the first one left. Default 1 keeps
    // every existing cascade card byte-identical.
    int  cascade_count = 1;

    // RIPPLE (CR 702.60; Shadowborn INT-3, 2026-11-03). `grants_ripple` = N on a PERMANENT whose
    // static ability reads "Spells you cast have ripple N" (Thrumming Stone, 4); `ripple` = N on a
    // spell with INNATE ripple (Surging Flame; none in the pool yet). Each instance -- the innate one
    // plus one per granter on the caster's battlefield AT CAST -- is its own Triggered{Ripple} entry
    // pushed ABOVE the spell by the single shared cast site (EffectHandler::PushCastTriggers, which
    // every hand cast and every free cast -- PushFreeCast -- runs), its rollout twin in apply_one, and
    // the inline twin in CastOffSuspend (no stack there). "You may reveal the top N; you may cast any
    // revealed card with the same name without paying its mana cost; put the rest on the bottom in any
    // order." The reveal and the casts are SEARCHED (plan pins, Action::ripple_*), with the sound folds
    // proved at RippleScript (SpellEffects.h, "RIPPLE"). Legendary granters: the legend rule is an SBA
    // run before any priority, so at most one Stone grants at any cast. 0 = no ripple (every other card).
    int  grants_ripple = 0;
    int  ripple        = 0;

    // Breaching Dragonstorm: "When this enchantment enters, exile cards from the top of your
    // library until you exile a nonland card. You may cast it without paying its mana cost if
    // that spell's mana value is 8 or less. If you don't, put that card into your hand."
    // THREE deliberate divergences from cascade, all oracle-faithful: the exile walk has NO
    // mana-value bound (the first nonland always stops it); the exiled non-hit LANDS stay in
    // state.exile PERMANENTLY (the oracle gives them no disposition -- cascade bottoms its
    // non-hits), which in a 37-land list is real cumulative library thinning; and a declined /
    // over-MV hit goes to HAND (cascade bottoms it). etb_exile_free_cast_max_mv is the
    // ORACLE-PRINTED constant (8), NOT this card's cmc (5) -- do not "correct" it, and do not
    // extend audit_card_costs.py's cascade_max_mv==cmc cross-check to it. Fired through the
    // universal enter path (FireOwnEtbTriggers -> pending queue), so a Sakashima's Protege
    // entering as a copy re-fires it.
    bool etb_exile_until_nonland    = false;
    int  etb_exile_free_cast_max_mv = 0;

    // Creative Technique: "Shuffle your library, then reveal cards from the top of it until
    // you reveal a nonland card. Exile that card and put the rest on the bottom of your
    // library in a random order. You may cast the exiled card without paying its mana cost."
    // The shuffle MUST go through ShuffleAfterSearch (CRN) -- an ad-hoc Shuffle() would desync
    // executor and rollout. The revealed non-hits bottom in reveal order, which off a
    // just-shuffled library IS a uniform random order (faithful; no second shuffle -- that
    // would burn a search_count ordinal). A declined hit stays in exile.
    bool shuffle_reveal_freecast = false;

    // Demonstrate (Creative Technique, CR 702.145): when you cast this spell, you may copy it.
    // The copy resolves BEFORE the original (2021-04-16 ruling), is NOT a cast (no cast
    // triggers, no spells_cast_this_turn increment) and ceases to exist on resolution (never
    // touches the graveyard -- StackEntry::is_copy). The opponent's copy ("choose an opponent
    // to also copy it") IS modelled (2026-09-03): when the opponent has a library
    // (opponent_library_dealt), their copy shuffles THEIR library and walks reveal-until-
    // nonland, resolving first (APNAP); their free cast is declined by the model (no opponent
    // casting machinery -- the engine boundary), so the hit stays exiled. No-op while no
    // demonstrate deck deals the opponent a library (see the card's bracket note).
    bool demonstrate = false;

    // Sakashima's Protege: "You may have this creature enter as a copy of any permanent that
    // entered this turn." As it enters, the entering Permanent's card is replaced by the chosen
    // source permanent's PRINTED card (CR 706.2 copiable values -- no counters, no attachments,
    // no temp pumps), keeping this cast's own m_number for per-copy identity; enter triggers
    // then fire for the COPIED card through the normal enter path (a copy of Breaching
    // Dragonstorm re-fires its exile trigger). Choice rides StackEntry/Action::copy_target
    // (searched plan variant / human chooser); 0 = heuristic pick (best-power entrant) /
    // decline when none. Scoped to permanents STILL on the battlefield with entered_this_turn
    // (the entered-and-left set is provably empty in this deck -- see the bracket note).
    bool enter_as_copy_of_entrant = false;
    bool enter_as_copy_of_creature = false; // Phantasmal Image: any battlefield creature
    // W1-4: Copy Artifact / Sculpting Steel -- "You may have this <type> enter as a copy of any ARTIFACT on the
    // battlefield": the Image machinery with a TYPE filter (CopySourceEligible: any listed type, matched on the
    // permanent's CURRENT card, either side, so a Mycosynth Lattice / Liquimetal grant counts). Empty = none.
    std::vector<std::string> enter_as_copy_of_types;
    // ...and the copy's EXCEPTION types (Copy Artifact: "except it's an enchantment in addition to its other types"),
    // part of the copiable values (CR 707.9b), added by ApplyEnterAsCopySwap. Empty = none.
    std::vector<CardType>    copy_adds_types;
    // Any enter-as-copy replacement (the three params above): the gate every copy site tests.
    bool EntersAsCopy() const
    { return enter_as_copy_of_entrant || enter_as_copy_of_creature || !enter_as_copy_of_types.empty(); }

    // Call Forth the Tempest clause 2: "deals damage to each creature your opponents control
    // equal to the total mana value of OTHER spells you've cast this turn." Damage source =
    // GameState::mv_cast_this_turn (summed at every cast site, lockstep with
    // spells_cast_this_turn) minus THIS card's own mana value ("other" excludes exactly one
    // instance of itself; a second copy cast earlier this turn counts). Cascade free-casts off
    // this very spell resolve BEFORE it (cast triggers), so their MV counts -- CR-correct, the
    // clause reads state at resolution. Real DAMAGE (marked, SBA death when damage >=
    // toughness, indestructible respected), not a debuff -- contrast etb_opp_creatures_debuff.
    // Untargeted sweep, no decision surface. Kills fire FireOppCreatureDies (Massacre Wurm
    // watchers). Opponent creatures exist in 8 of 10 goldfish games (the spawn schedule), so
    // this is live board contact; it cannot change the CLOCK in a deck without opponent-death
    // watchers (spawns never block/attack), which is why it was once deferred as inert.
    bool damage_opp_creatures_mv_cast = false;

    // Pyroclasm: "deals N damage to each creature". SYMMETRIC -- both controllers, which is the
    // ONLY thing distinguishing it from damage_opp_creatures_mv_cast directly above, and the
    // likeliest thing to be miscopied. Untargeted (no decision surface), real MARKED damage with
    // inline lethal pruning (the rollout has no SBA pass), indestructible respected. Because it
    // can kill OUR creatures it must also detach equipment from a dead host (CR 301.5c) and fire
    // OnCreatureDies -- neither of which the opponent-only twin ever needed. Damage clears in
    // CleanupStep (CR 514.2), so it does not accumulate across turns but DOES within one turn.
    // 0 = inert.
    int damage_all_creatures = 0;

    // Whelming Wave (Sea Creatures I2, 2026-11-17): "Return all creatures to their owners' hands except for
    // Krakens, Leviathans, Octopuses, and Serpents." An UNTARGETED, SYMMETRIC, simultaneous mass bounce through
    // the shared PerformBounceAllCreaturesExcept (SpellEffects.h; the executor's Custom-spell resolution and the
    // rollout's sorcery dispatch call it at the same point -- lockstep). Each creature that carries NONE of the
    // excepted subtypes (read off the permanent's own card subtypes, so tokens and a Mimic-appended type count; an
    // all-types animated land is excepted) goes to its OWNER's hand through ReturnPermanentToOwnersHand; a token
    // (or a scheduled opponent spawn) ceases to exist. A non-empty except list implies the bool; the bool alone
    // with an empty list is "return all creatures" (Evacuation-class). false = inert.
    bool                     bounce_all_creatures = false;
    std::vector<std::string> bounce_all_creatures_except_subtypes;
    // DAMAGE REFLECTION (Stuffy Doll deck, 2026-11-17; docs/design/damage-reflection-pipeline.md).
    // "Whenever this creature is dealt damage, it deals that much damage to <recipient>." The
    // recipient class is the whole card-specific part; the trigger itself is raised and resolved by
    // the shared pipeline in core/DamageReflection.h (dmgrx::), which executor and rollout both call.
    // Carrying it (main or sideboard) ARMS the pipeline for the deck (GameState::reflect_armed,
    // GoldFishRunner::StampDeckTraits); every other deck keeps its legacy damage bodies byte-for-byte.
    // JSON strings: "target_opponent" (Mogg Maniac), "any_target" (Boros Reckoner),
    // "any_other_target" (Screaming Nemesis), "target_player", "chosen_player" (Stuffy Doll: the
    // FIXED recipient its as-enters choice locked, Permanent::chosen_player -- never a target, never a
    // choice at resolution). None = inert. New values are APPENDED (the enum is cast to int for the
    // provider hook).
    enum class ReflectTo : std::uint8_t { None = 0, TargetOpponent, AnyTarget, AnyOtherTarget, TargetPlayer,
                                          ChosenPlayer };
    ReflectTo reflect_dealt_damage = ReflectTo::None;
    // Spiteful Sliver: "<subtypes_affected> creatures you control have 'Whenever this creature is dealt
    // damage, it deals that much damage to <recipient>.'" A GRANTED reflection (same JSON strings as
    // reflect_dealt_damage). The pipeline's snapshot (dmgrx::DealDamageBatch step 3, LKI) gives every
    // damaged creature of the granter's controller that has one of subtypes_affected (itself included)
    // ONE instance per granting permanent on the battlefield at that moment (CR 113.2c: each instance
    // triggers separately), so two Spiteful Slivers make each Sliver reflect twice. Carrying it ARMS the
    // pipeline (GameState::reflect_armed) like a reflector does. None = inert.
    ReflectTo grants_reflect_to_subtype = ReflectTo::None;
    // Stuffy Doll: "As this creature enters, choose a player." A REPLACEMENT (CR 614.12 "as ... enters"),
    // not a trigger: resolved in FireOwnEtbTriggersBody before any enter trigger, locked per OBJECT in
    // Permanent::chosen_player (dmgrx::EtbChoosePlayer; the fold / search of design 4.6). It also arms
    // GameState::own_death_live (GoldFishRunner::StampDeckTraits): a Doll that chose us can kill us.
    bool etb_choose_player = false;
    // 8 Rack R8-E ENSNARING BRIDGE: "Creatures with power greater than the number of cards in your hand can't attack."
    // A static attack restriction on EVERY creature (both players'), the cap = the fewest cards in hand among the
    // Bridges' controllers. Read at the attack DECLARATION (BridgeForbidsAttack) and by the attack projections.
    bool static_attack_max_power_hand_size = false;
    // Stuffy Doll: "{T}: This creature deals N damage to itself" (PermAbilityMode::SelfPing). One damage
    // event through the shared pipeline (dmgrx::DealDamageBatch), so the Doll's own reflection triggers.
    // 0 = inert. self_ping_cost is DERIVED by the loader as an EMPTY ManaCost when N > 0 (the tap is the
    // whole cost; the ModeSpec tables key on optional<ManaCost>::has_value() -- Wellwisher's shape).
    int self_ping_damage = 0;
    std::optional<ManaCost> self_ping_cost;
    // Nomads en-Kor / Shaman en-Kor: "{0}: The next 1 damage that would be dealt to this creature this turn
    // is dealt to target creature you control instead." A REDIRECTION shield (CR 614.9), activatable any
    // number of times. JSON `redirect_shield_cost` (only "{0}" is accepted: the shields are offered as a
    // free rider on our own creature sweeper, which carries no bill -- design 4.2 / section 14 step 8).
    // Read by dmgrx::Sweep (the rider) and dmgrx::ApplyOne step 1 (the replacement); arms reflect_armed.
    bool redirect_shield = false;
    // Shaman en-Kor: "{1}{W}: The next time a source of your choice would deal damage to target creature this
    // turn, that damage is dealt to this creature instead." A REDIRECTION effect (CR 614.9) that moves ALL the
    // damage one source deals one creature onto this en-Kor. JSON `redirect_pull_cost` (the activation's mana
    // cost). Hosted, like the {0} shields, as a rider on our own creature sweeper (dmgrx::AddShieldRider; the
    // source of our choice = the sweeper, design 4.3 / section 14 step 9): the pulls are SEARCHED on the pin
    // stream and their mana is PAID at the sweep (TapForCostDirect, both worlds). Arms reflect_armed.
    std::optional<ManaCost> redirect_pull_cost;
    // Screaming Nemesis's rider on its reflection: "If a player is dealt damage this way, they can't
    // gain life for the rest of the game." Sets GameState::cant_gain_life_rest_of_game_mask for each
    // player its reflection actually deals damage to (the bit outlives the creature, rulings).
    bool reflect_player_cant_gain_life = false;
    // Guilty Conscience (an Aura, is_aura): "Whenever enchanted creature deals damage, this Aura deals that
    // much damage to that creature." Raised by the shared pipeline's snapshot (dmgrx::ApplyOne: every GC
    // attached to a creature that is a SOURCE in a damage event, for the total it dealt there) and by the
    // combat hook (dmgrx::CombatDamageDealt, Combat.cpp, armed decks only). Resolves as GC (noncreature,
    // LKI) -> the host. Carrying it ARMS the pipeline (GameState::reflect_armed) like a reflector does.
    bool aura_host_damage_back = false;
    // Chain Reaction: "deals X damage to each creature, where X is the number of creatures on the
    // battlefield" -- the damage_all_creatures sweep with X counted AS IT RESOLVES (ruling), every
    // creature on both sides. See SweepDamageAmount (SpellEffects.h), read by both dispatch sites.
    bool damage_all_creatures_count_creatures = false;

    // Breaching Dragonstorm clause 2: "When a Dragon you control enters, return this
    // enchantment to its owner's hand." Non-empty = the watched subtype ("Dragon"). Fires from
    // the universal enter cascade (FireEtbWatchers) for ANY enter route -- cast, put, token,
    // copy -- via a pending-bounce queue (g_pending_etb_self_bounces) drained after the
    // resolution completes, because erasing a battlefield permanent mid-cascade would shift
    // callers' saved slot indices. Composition note: no current deck pairs this card with a
    // Dragon, so the trigger is live machinery that never fires today; it goes live the moment
    // any Dragon (including a Lathliss/Utvara token or a Protege copying a Dragon) enters
    // under the controller.
    std::string self_bounce_on_etb_subtype;

    // Retrace (e.g. Throes of Chaos): this card may be cast from the graveyard by
    // discarding a land card as an additional cost. It is not exiled, so it returns
    // to the graveyard on resolution and can be retraced again on a later turn.
    bool retrace = false;

    // Shock land (e.g. Steam Vents): "As this land enters, you may pay N life. If you
    // don't, it enters tapped." The AI pays the life (entering untapped) whenever it
    // can afford to, since early-game speed dominates in a goldfish.
    int etb_pay_life_to_untap = 0;

    // Conditional-untap reveal land (e.g. Frostboil Snarl): the land enters tapped
    // unless the player can reveal a card of one of these subtypes from hand. Empty =
    // no condition. Checked against m_subtypes of other cards in hand at ETB.
    std::vector<std::string> etb_untap_reveal_subtypes;

    // ETB scry (e.g. Temple of Epiphany: scry 1). When > 0, look at the top N cards on
    // ETB and bottom the unwanted ones via a deck-aware heuristic (see ScryTop).
    // On a NONLAND permanent (Faerie Seer: scry 2; Serum Visionary: draw a card, THEN scry 2 -- one trigger, after
    // etb_self_draw) it fires from FireOwnEtbTriggersBody on every enter route (ResolveOwnEtbLook, core/SpellEffects.h);
    // a land keeps its LandPlay / EnterLand sites. The disposition is SEARCHED: the cast and the Aether Vial put are
    // twinned per disposition on Action::scry_pin (CollectActions' cast-scry twin pass, TurnSolver.cpp).
    int etb_scry = 0;
    // Sage of Epityr: "When this creature enters, look at the top N cards of your library, then put them back in any
    // order." NO bottoming, NO shuffle (LookKind::ReorderNoShuffle, the Mirri's Guile kind). A nonland own-ETB look
    // resolved like the nonland etb_scry above (ResolveOwnEtbLook -> ReorderTopNoShuffle(searched) ->
    // ChooseTopDisposition), the ORDER searched on Action::scry_pin. 0 for every other card.
    int etb_self_reorder = 0;

    // ETB surveil (e.g. Thundering Falls: surveil 1). Like etb_scry but unwanted cards go
    // to the GRAVEYARD instead of the library bottom (true deck thinning). Same keep/bin
    // heuristic as ScryTop; see SurveilTop.
    int etb_surveil = 0;

    // Galadriel of Lothlorien: "Whenever you scry, you may reveal the top card of your library. If a
    // land card is revealed this way, put it onto the battlefield tapped." A SCRY WATCHER, fired at
    // the tail of the one scry chokepoint (ScryTop -> FireScryWatchers, core/SpellEffects.h) once per
    // copy we control. The land enters through EnterLand (tapped, not a land drop, landfall fires) and
    // its own etb_scry is a new scry, so the trigger CHAINS. The chain's dispositions are one searched
    // policy (GaladrielChainCandidates), bound by the land drop's scry pin. Gated per game by
    // GameState::deck_has_scry_watcher, so every deck without one is byte-identical.
    bool scry_reveal_land_to_battlefield = false;

    // Pain from tapping for mana (or a life cost when tap_is_life_payment is set).
    int tap_self_damage = 0;
    // Horizon lands pay life as an activation COST: never preventable damage or a damage trigger.
    bool tap_is_life_payment = false;
    // The pain applies to EVERY mode of the land's mana ability, including a {C} one (Ancient
    // Tomb: "{T}: Add {C}{C}. This land deals 2 damage to you."). Every pain site treats a {C} tap
    // of a land that HAS a {C} mode as the painless separate ability of a painland (Brushland's
    // "{T}: Add {C}."), which is right for a painland and wrong for a land whose ONLY ability hurts.
    // false (default) = the painland reading, so every existing card is unchanged.
    bool tap_self_damage_any_mode = false;
    // W1-4: Murmuring Bosk -- its INTRINSIC Forest ability ("({T}: Add {G}.)") is a separate, painless mana ability
    // beside the painful "{T}: Add {W} or {B}. This land deals 1 damage to you." Colours listed here tap without the
    // tap_self_damage (PainForTap), the coloured twin of a painland's painless {C}. Empty = none (every other land).
    std::vector<Color> tap_painless_produces;

    // Cycling (e.g. Lonely Sandbar, Forgotten Cave, Remote Isle): pay this cost and
    // discard the card from hand to draw a card. Modelled as an activated ability the
    // AI uses only when the card is surplus (see AIEngine cycling heuristic).
    std::optional<ManaCost> cycling_cost;

    // Life-cost cycling (Street Wraith: "Cycling--Pay 2 life."): the LIFE part of the cycling cost,
    // paid in addition to `cycling_cost`'s mana part (Street Wraith carries `cycling_cost: ""`, an
    // all-zero ManaCost, so the mana part is free). The loader REQUIRES cycling_cost alongside it.
    // Probed and paid at EVERY cycle site through CyclingLifePayable / PayCyclingLife (SpellEffects.h),
    // in lockstep with EffectiveCyclingCost's mana part. Payable only while life > N: CR 119.4 lets a
    // player pay life equal to their total, but paying to 0 loses at the next state-based check (CR
    // 704.5a), which happens before the cycling draw resolves, so a pay-to-0 cycle can never gain
    // anything -- a sound dominance prune, applied identically in human play. Fluctuator-style
    // reducers do not touch it (they reduce MANA, CR 601.2f). 0 = no life cost.
    int cycling_life_cost = 0;

    // TYPECYCLING (CR 702.29e-f: Wizardcycling, Islandcycling): a CYCLING ability whose effect is "search your
    // library for a <subtype> card, reveal it, put it into your hand, then shuffle" INSTEAD of the draw. It IS
    // cycling: cycling_cost is its cost (the loader requires it), EffectiveCyclingCost reducers apply, the card is
    // discarded through the shared cycle hook and "whenever you cycle" watchers fire (OnCardCycled); no card is
    // drawn, so draw replacements (Unpredictable Cyclone) and draw triggers do not apply. Every cycle site branches
    // on this one field (TypecyclingResolve, SpellEffects.h): a LAND subtype (Island) runs the shared land search
    // (LandSearchSpec{1, to hand, that subtype}); any other subtype (Wizard) the shared to-hand tutor. The found
    // card is a SEARCHED axis on the cycle seed (Action::tutor_target, one seed per distinct find). The legacy dig
    // loop never typecycles (a draw-dig policy). Empty = ordinary cycling (byte-identical).
    std::string cycling_search_subtype;
    bool        cycling_search_is_land = false;   // derived: cycling_search_subtype is a land type

    // Sacrifice-to-draw activated ability (e.g. Fiery Islet: {1}, {T}, Sacrifice: draw
    // a card). Cost is this mana plus tapping and sacrificing the source.
    std::optional<ManaCost> sacrifice_draw_cost;

    // Depletion land (e.g. Saprazzan Skerry, Sandstone Needle): enters tapped with this
    // many depletion counters; each tap removes one and adds two mana of `produces[0]`;
    // when the last counter is removed the land is sacrificed. 0 = not a depletion land.
    int enters_tapped_with_depletion = 0;

    // Gemstone Mine / Tendo Ice Bridge / Vivid Creek: counters available for the
    // coloured mana mode. Stored in Permanent::charge_counters; Gemstone displays
    // them as mining counters and is sacrificed after the last use. A spent Tendo
    // or Vivid still has its independent {C} or {U} mode.
    int  enters_with_mana_counters = 0;
    bool mana_counters_are_mining = false;
    bool sacrifice_when_mana_counters_empty = false;

    // Mana produced per tap (default 1). Depletion lands set this to 2 so one tap yields
    // two mana of `produces[0]` (the {U}{U} / {R}{R} ability). The extra mana is held in
    // a local floating pool during a single cost payment.
    int produces_amount = 1;

    // Storage-counter land (Dwarven Hold, Mercadian Bazaar): a battery that accumulates
    // storage counters over turns, then a single tap removes ANY NUMBER of counters to add
    // that many {R} (a VARIABLE-size burst; produces[0] is the burst colour). Distinct from a
    // depletion land: it is NOT sacrificed and its per-tap yield = the PERMANENT's current
    // storage_counters (not the static produces_amount). Both cards enter tapped. The per-tap
    // burst amount is read per-permanent via PermanentManaYield; storage_land gates every
    // storage path so a false value is byte-identical. false = not a storage land.
    bool storage_land = false;
    // How the battery charges: "upkeep_if_tapped" (Dwarven Hold: +1 at upkeep while held tapped)
    // or "tap" (Mercadian Bazaar: {T} main-phase action banking +1, no mana). Both are modelled
    // by the same weakly-dominant "charge an idle storage land at end of turn" rule (a storage
    // land left untapped this turn banks +1 counter), which reproduces the optimal +1/idle-turn
    // accumulation of BOTH modes for goldfish; the mode string is recorded for future fidelity.
    std::string storage_charge_mode;

    // Filter land (e.g. Cascade Bluffs): "{T}: Add {C}. {U/R}, {T}: Add {U}{U}/{U}{R}/
    // {R}{R}." Modelled as color-fixing, not ramp: a filter tap is fed one mana of a
    // `produces` colour from another source, then yields two of `produces`. It can only
    // make `produces` colours when such a feeder exists; otherwise it taps for {C}.
    bool is_filter = false;

    // Ramp filter (e.g. Ferrous Lake: "{1}, {T}: Add {U}{R}"). Distinct from is_filter:
    // the activation cost is {1} GENERIC (any mana, including a filter's {C}), not a
    // coloured pip, and there is NO free mode — it produces nothing without a feeder.
    // When fed it yields ONE of EACH `produces` colour (net +1 mana). Modelled in the
    // mana pool as +1 wild iff another untapped source can pay the {1}, else 0.
    bool ramp_filter = false;

    // ANY-COLOUR filter (Capital City: "{T}: Add {C}. {1}, {T}: Add one mana of any color").
    // The third conversion shape, and the only mana-NEUTRAL one -- neither of the two above
    // fits it:
    //   is_filter   feeds a COLOURED pip (one of its own `produces`) and yields TWO;
    //   ramp_filter feeds a GENERIC {1} and yields one of EACH `produces` colour (net +1);
    //   any_color_filter feeds a GENERIC {1} and yields exactly ONE mana, the controller's
    //                    CHOICE from `produces` -- net ZERO. It is pure colour fixing.
    // Like is_filter (and unlike ramp_filter) it also has the free "{T}: Add {C}" mode, which
    // is implicit in every any_color_filter branch rather than listed in `produces`; `produces`
    // is the FED mode's colour set (WUBRG for Capital City), exactly as it is for is_filter.
    // Because a tap yields at most one mana either way, its pool contribution is one unit --
    // wild when a feeder exists, {C} otherwise. That over-credits COLOUR (spending the feed is
    // what buys the colour, so the two units are not both available), never AMOUNT, which is
    // the permissive direction every other conversion source is credited in.
    bool any_color_filter = false;
    // Arcum's Astrolabe ("{1}, {T}: Add one mana of any color" -- and NOTHING else): an
    // any_color_filter WITHOUT the free "{T}: Add {C}" mode Capital City has. Every site that
    // credits the free mode (UnconditionalProduces, AddSourceToPool's colorless fallback,
    // AnyColorFilterFedSlots' filters-feed-each-other arithmetic, HasUntappedRampFeeder,
    // SourceMaxNet, ManaSourceRank's early-tap tier, ManaPayment's free-{C} steps, the flow
    // oracle's Colorless join) must gate on this flag: crediting Astrolabe the free mode is an
    // AMOUNT over-credit (up to +4 mana/turn on 4 copies), not the colour-only optimism the
    // any_color_filter comment above justifies. A no-free filter can never FEED another filter.
    bool filter_no_free_colorless = false;

    // --- Knights tribal (white aggro) extensions ---

    // Anthem for ALL creatures you control (e.g. Benalish Marshal: "Other creatures you
    // control get +1/+1"). On a lord_effect this applies power_bonus/tough_bonus to every
    // creature the controller controls, regardless of subtype. Distinct from
    // subtypes_affected (which matches only listed subtypes). Empty subtypes_affected has
    // always meant "match nothing"; this flag is the explicit "match all creatures" case.
    bool affects_all_creatures = false;

    // Lord that excludes itself from its own buff (e.g. "Other Knights you control get
    // +1/+1" — Inspiring Veteran, Knight Exemplar, Benalish Marshal, Marshal of Zhalfir,
    // Haytham Kenway). When true, the lord does NOT apply its bonus to the very permanent
    // granting it. Default false keeps the existing "All/your Slivers get +1/+1" lords
    // (which DO buff themselves) byte-identical.
    bool lord_excludes_self = false;
    std::string self_pump_if_other_subtype_or_land;
    // "This creature gets +1/+1 as long as you control a <land subtype>." Read in ComputeLordBonus. With
    // self_pump_if_other_subtype_or_land (Kumena's Speaker) it is that card's land half; ON ITS OWN
    // (Flinthoof Boar, "as long as you control a Mountain") it is the whole condition -- one +1/+1 however
    // many such lands, by CURRENT subtype (LandHasSubtypeNow).
    std::string self_pump_if_land_subtype;
    // Flinthoof Boar: "{R}: This creature gains haste until end of turn." A SELF keyword grant, enumerated as
    // a searched main-phase Action::Kind::ActivatePump MODE 6 (ApplyActivatePump sets Permanent::temp_haste)
    // and offered only while it can matter (SelfHasteActivationLive: the creature could attack only with the
    // grant, combat still ahead). Deliberately NOT team_pump_grants_haste: that is a Minotaur routing
    // signature term and feeds the combat firebreathing converter. nullopt = no such ability.
    std::optional<ManaCost> self_haste_cost;
    bool self_pump_if_opponent_island = false;

    // Characteristic-defining ability: this creature's power equals the number of
    // creatures its controller controls (e.g. Adeline, Resplendent Cathar, printed */4).
    // Set card power to 0 in JSON; the count is added on top of counters/temp/lords at
    // damage time. Counts every creature the controller controls (including itself and
    // tokens), plus animated lands.
    bool power_equals_creature_count = false;
    // Toughness twin of the above (Voice of Resurgence's Elemental token: "This token's power and
    // toughness are each equal to the number of creatures you control"). Applied via
    // DynamicBaseToughness at every DynamicBasePower call site + the SBA toughness checks (a CDA
    // 0/0 token with zero other creatures is 0/0 and dies to SBA -- rules-correct).
    bool toughness_equals_creature_count = false;
    // Daxos, Blessed by the Sun (printed 2/*): "Daxos's toughness is equal to your devotion to
    // white." A CDA read live by DynamicBaseToughness via DevotionTo (CR 700.5 -- counts the
    // permanent's OWN pips, so on the battlefield it is never below its own cost's count). Colour
    // letter ("W"); empty = off. Toughness-only: deliberately NOT in DynamicBasePower and NOT in
    // the combat-feeder lists (a toughness CDA feeds no damage).
    std::string toughness_equals_devotion_color;
    // The Mycotyrant (printed */*): "power and toughness are each equal to the number of creatures
    // you control that are Fungi and/or Saprolings." The subtype-FILTERED twin of
    // power_equals_creature_count above, setting BOTH axes through
    // DynamicBasePower/DynamicBaseToughness (JSON power/toughness are 0). An OR-filter over the
    // list, and each creature is counted ONCE however many entries it matches -- "Fungi and/or
    // Saprolings" is one pool, the same reading as RefreshStoriedLatch's "artifacts, legendaries,
    // and/or Sagas". That is not theoretical here: this card's own end-step tokens are Fungi, the
    // deck's Saprolings are Saprolings, and nothing stops a permanent being both.
    //
    // Matched with CardHasSubtype against the PERMANENT'S OWN Card, never a definition lookup --
    // the token-safe route Sporecrown Thallid's lord and Brightcap Badger's mana grant already
    // take, and mandatory here for the same reason: every Saproling in this deck is a TOKEN and a
    // token has no CardDefinition, so a definition-keyed predicate would be dead on the entire
    // population the card exists to count.
    //
    // It counts ITSELF (it is a Fungus), so alone on an empty board it is a 1/1 and never dies to
    // the toughness SBA -- which is load-bearing, because printed */* is 0/0 and the SBA reads
    // DynamicBaseToughness.
    std::vector<std::string> pt_equals_creatures_you_control_subtypes;
    // W1-4: Nightmare -- "power and toughness are each equal to the number of Swamps you control": a LAND-subtype
    // count (CountControlledLandsWithSubtype -> LandHasSubtypeNow: a Swamp turned into an Island does not count) on
    // BOTH axes through DynamicBasePower / DynamicBaseToughness. Does not count itself. Empty = off.
    std::string pt_equals_lands_you_control_subtype;

    // --- Snow (the Snow deck, 2026-09-06: first engine readers of Supertype::Snow) ------------
    // Snow-ness is decided by the shared IsSnowPermanent/SnowPermanentCount helpers in
    // SpellEffects.h: a permanent is snow if its card carries Supertype::Snow OR (Rimefeather
    // Owl's layer-4 type-changing static, ice_counters_are_snow) it has an ice counter while an
    // Owl is on the battlefield. The grant is evaluated LIVE at every read -- never baked into
    // the card's supertype mask, because it ends when the Owl leaves and a mutated mask would
    // corrupt copiable values (CR 706.2). NOTE for cost strings deck-wide: ManaCostFromString
    // has no {S} pip (it would silently parse to zero) -- {S} costs are written as their generic
    // total, exact for this deck because every mana source it runs is itself snow.

    // Abominable Treefolk (printed */*): P/T each = number of snow permanents YOU CONTROL.
    // Sets BOTH axes via DynamicBasePower/DynamicBaseToughness (the Adeline / Voice-token CDA
    // pattern; JSON power/toughness are 0). Counts itself, so on the battlefield it is never a
    // 0/0 and never dies to the toughness SBA.
    bool pt_equals_snow_permanents_you_control = false;
    // Rimefeather Owl (printed */*): as above but counting snow permanents ON THE BATTLEFIELD,
    // both players' -- global because the Owl's ice ability can make an OPPONENT permanent snow.
    bool pt_equals_snow_permanents_on_battlefield = false;
    // P10 Korlash, Heir to Blackblade (printed */*) reuses W1-4's pt_equals_lands_you_control_subtype (declared above
    // with Nightmare; PREMERGE: P10 had declared the same field independently -- deduplicated).

    // Skred (direct_damage rider): damage = number of snow permanents you control, computed on
    // RESOLUTION (CR 608.2b) as a live battlefield scan, never baked at cast. JSON `damage` is 0.
    bool damage_equals_snow_permanents = false;
    // W1-3 dynamic burn amounts (DynamicBurnAmount, SpellEffects.h -- read for the CASTER on resolution):
    //   damage_x_per_land_subtype     -- Consuming Corruption: X = lands with this subtype the caster controls.
    //   damage_equals_graveyard_subtype -- Ire of Kaminari: X = cards with this subtype in the caster's graveyard.
    //   cast_lifegain_equals_x        -- Consuming Corruption's "and you gain X life" (only when the spell resolves).
    //   target_creature_or_planeswalker -- Targeting::Creature widened to planeswalkers ("target creature or
    //     planeswalker"); the fixed-burn pin list (FixedBurnCandidates) adds every legal walker.
    std::string damage_x_per_land_subtype;
    std::string damage_equals_graveyard_subtype;
    bool cast_lifegain_equals_x = false;
    bool target_creature_or_planeswalker = false;

    // Rimefeather Owl: "{1}{S}: Put an ice counter on target permanent." Non-tap, repeatable
    // (bounded only by mana); rides PermAbilityMode::IceCounter with the K count capped by the
    // number of NON-snow permanents on the battlefield (icing an already-snow permanent changes
    // nothing -- every permanent this deck plays is snow, so the live targets are opponent
    // spawns and a Marit Lage token). Cost written as generic "{2}" per the {S} note above.
    std::optional<ManaCost> ice_counter_cost;
    // Rimefeather Owl's static: "Permanents with ice counters on them are snow." Read by
    // IsSnowPermanent (live scan for a source with this flag, two-pass with an early-out on
    // "no permanent has an ice counter" so P/T reads stay O(battlefield)).
    bool ice_counters_are_snow = false;
    // Rimescale Dragon's static: "Creatures with ice counters on them don't untap during their
    // controllers' untap steps." Ships as a PAIR with ice_counter_cost (never one alone): it is
    // the only cost of icing one of our own creatures (e.g. the Marit Lage token for the snow
    // count), so omitting it would hand the search a free pump the real card punishes. Gates
    // the untap in GameEngine::UntapStep and the rollout's untap mirror. The Dragon's OWN
    // {2}{S} tap-target activation stays unmodelled (opponent tapped state is unobservable).
    bool ice_counters_dont_untap = false;

    // --- Heliod, Sun-Crowned (CritterLifegain, 2026-09-08) --------------------------------------
    // "As long as your devotion to white is less than five, Heliod isn't a creature." A layer-4
    // type-changing static: creature_requires_devotion N + devotion_color "W". Evaluated by
    // RefreshDevotionCreatures (SpellEffects.h), which toggles CardType::Creature on the
    // PERMANENT's own Card copy so every existing IsCreature() read is correct at once. Called at
    // the shared membership chokepoints (enter cascade top, death, legend rule, exile/tuck, both
    // turn-start resyncs, attacker collection); early-outs when no permanent carries it, so every
    // other deck pays one scan of a flag per call. 0 = not devotion-gated.
    int         creature_requires_devotion = 0;
    std::string devotion_color;
    // "{1}{W}: Another target creature gains lifelink until end of turn." PermAbilityMode::
    // GrantLifelink -- no {T}, no sacrifice, so repeatable within a turn and bounded only by mana
    // (the Drain/ExileTop/IceCounter shape). Sets Permanent::temp_lifelink on the target (reset at
    // both cleanup sites). The K axis is capped by the count of OTHER own creatures that can attack
    // this turn and do not already have lifelink (past that, activations are pure waste).
    std::optional<ManaCost> lifelink_grant_cost;

    // "As this permanent enters, choose a color. {T}: Add one mana of the chosen color."
    // (Coldsteel Heart). The card's `produces` stays the FULL menu of colours the choice may pick
    // from; this flag says the menu is resolved ONCE, PER OBJECT, at entry -- stored in
    // Permanent::chosen_color -- rather than re-chosen at every tap.
    //
    // Why it needs a flag at all: an unflagged multi-colour `produces` means a genuinely flexible
    // source (Birds of Paradise), where the controller really does choose per tap. Modelling
    // Coldsteel Heart that way is over-permissive IN THE ENGINE'S FAVOUR -- a real Heart is locked
    // and a 3-colour deck running four of them has colour-screw risk the engine never faces. USER
    // 2026-09-08: "Coldsteel heart is also not asking for a colour. That is kind of an issue."
    //
    // A card in HAND has made no choice yet, so `in_hand` readers keep the full menu -- correct,
    // since the choice WILL be made optimally on entry.
    bool etb_choose_color = false;

    // Marit Lage's Slumber clause 1: "Whenever this or another snow permanent you control
    // enters, scry N." A WATCHER on the enter cascade, fired once per copy per entering snow
    // permanent, from BOTH FireEtbWatchers (nonland enters) and the tail of LandPlay's ETB
    // block (land drops do NOT route through FireEtbWatchers; ~21 of this deck's snow
    // permanents are lands). Routes through the shared ScryTop so the human scry chooser
    // surfaces it unchanged.
    int snow_enter_scry = 0;
    // Marit Lage's Slumber clause 2: "At the beginning of your upkeep, if you control ten or
    // more snow permanents, sacrifice this. If you do, create <the token below>." The
    // intervening-if threshold is upkeep_snow_threshold (0 = no such trigger); MANDATORY (no
    // "may"). Modelled as PerformUpkeepSlumber, a clone of Defense of the Heart's
    // PerformUpkeepSacTutor: re-scan after each resolution (sacrificing one Slumber drops the
    // snow count, so chaining two in one upkeep needs 11+ -- CR-correct). The token spec uses
    // its own upkeep_sac_token_* prefix (repo convention: distinct prefix per mechanism;
    // upkeep_token_* already has two disjoint consumers). upkeep_sac_token_legendary sets
    // Supertype::Legendary on the token and the creation site calls EnforceLegendRule -- with
    // 4 Slumbers a second Marit Lage is genuinely reachable and keeping both 20/20s would be
    // an over-count.
    int                      upkeep_snow_threshold = 0;
    bool                     upkeep_sac_creates_token = false;
    int                      upkeep_sac_token_power = 0;
    int                      upkeep_sac_token_toughness = 0;
    std::vector<std::string> upkeep_sac_token_subtypes;
    std::vector<std::string> upkeep_sac_token_keywords;
    bool                     upkeep_sac_token_legendary = false;

    // Kaldring, the Rimestaff: "{T}: You may play target snow permanent card from your
    // graveyard this turn. If you do, it enters tapped." Cost is {T} only (gy_play_cost {0} --
    // the played card's OWN cost is still paid: a NONLAND target is cast for EffectiveCost, a
    // LAND target consumes the turn's land drop via the plan's land slot). The "this turn"
    // permission window is collapsed into one atomic action (single main phase, no instant
    // speed, activating without playing is strictly dominated). The enters-tapped rider is a
    // one-shot scoped pin (the ScriptedEtbDig RAII shape), NOT the static enters_tapped flag.
    // Graveyard predicates MUST route ZoneCard/LookupCached (placeholder masks are empty).
    std::optional<ManaCost>  gy_play_cost;
    std::string              gy_play_requires_supertype;  // "Snow"
    bool                     gy_play_permanent_only = false;
    bool                     gy_play_enters_tapped = false;

    // Cast-trigger token creation (e.g. Worthy Knight: "Whenever you cast a Knight spell,
    // create a 1/1 white Human token"). When cast_trigger_creates_tokens > 0, casting a
    // spell whose subtypes include cast_trigger_subtype makes that many tokens with the
    // given P/T and subtypes. Fired from FireOnCastTriggers (both real game and rollout).
    std::string              cast_trigger_subtype;       // subtype the CAST spell must have
    int                      cast_trigger_creates_tokens = 0;
    std::optional<ManaCost>  cast_subtype_pay_token_cost;
    int                      cast_token_power     = 0;
    int                      cast_token_toughness = 0;
    std::vector<std::string> cast_token_subtypes;

    // Cast-trigger token creation keyed on the CARD TYPE of the cast spell rather than a creature
    // subtype (Young Pyromancer: "Whenever you cast an instant or sorcery spell, create a 1/1 red
    // Elemental creature token"). Shares the cast_token_* spec above plus created_token_color.
    // Fired from the same FireOnCastTriggers pass as cast_trigger_creates_tokens, so executor and
    // rollout stay lockstep. A COPY is not cast (CR 707.10), so a Zada/Mirrorwing fan-out fires
    // this exactly once -- on the original cast -- which is the rules-correct count.
    // 0 = not an instant/sorcery cast-trigger -> byte-identical for every other deck.
    int                      cast_trigger_instant_sorcery_tokens = 0;

    // Herald of Ilharg (Boars I2b): "Whenever you cast a creature spell, put two +1/+1 counters on this creature.
    // If that spell has mana value 5 or greater, this creature deals damage equal to the number of counters on it
    // to each opponent." Fired from FireOnCastTriggers (every cast site, executor + rollout lockstep): the counters
    // go on through PutPlusCounters (the doubler chokepoint), THEN -- when the cast spell's PRINTED mana value
    // (CR 202.3; a reduction or emerge never changes it; X is not counted, no Boars creature has one) is >=
    // creature_cast_counter_damage_min_mv -- damage equal to ALL counters on it (TotalCountersOn, read after the
    // put) to each opponent (x OpponentHeads). A put onto the battlefield is not a cast and never reaches here.
    // 0 = none -> byte-identical for every other card.
    int                      creature_cast_trigger_plus_counters = 0;
    int                      creature_cast_counter_damage_min_mv = 0;   // 0 = no damage rider

    // Attack-trigger token creation (e.g. Adeline, Resplendent Cathar: "Whenever you
    // attack, for each opponent, create a 1/1 white Human token that's tapped and
    // attacking"). When attack_creates_tokens > 0, declaring at least one attacker makes
    // that many tokens (per opponent = 1 in goldfish) which are tapped and deal combat
    // damage this turn, then persist. Fired at combat (real game + rollout).
    int                      attack_creates_tokens = 0;
    int                      attack_token_power     = 0;
    int                      attack_token_toughness = 0;
    std::vector<std::string> attack_token_subtypes;
    // Does attack_creates_tokens scale with the OPPONENT COUNT? Adeline says "for each opponent,
    // create a ... token", so hers does (x2 in 2HG). Hero of Bladehold says "create TWO ... tokens"
    // -- a FLAT count that must NOT scale. The multiply by gamesetup::OpponentHeads() used to be
    // unconditional at both the apply site (FireAttackCreateTokens) and the projection
    // (TurnSolver::PendingAttackDamage), which is inert in 1-opponent goldfishing but doubles a
    // flat-count card in any 2HG case (this repo ships angels2hg / knights2hg / melira2hg).
    // DEFAULT true == the historical behaviour, so Adeline and every existing deck are
    // byte-identical; a flat-count card sets it false.
    bool                     attack_tokens_per_opponent = true;

    // Does the token trigger require the SOURCE ITSELF to be a declared attacker?
    //
    // THE TWO CARDS THAT USE attack_creates_tokens HAVE DIFFERENT TRIGGER SCOPES, and the
    // difference is one word of oracle text:
    //   Adeline:            "Whenever YOU attack, for each opponent, create a ... token"
    //                       -> PLAYER-scoped. Fires on any attack; she need not attack herself.
    //   Hero of Bladehold:  "Whenever THIS CREATURE attacks, create two ... tokens"
    //                       -> CREATURE-scoped. Requires Hero to be a DECLARED attacker (CR 508.1),
    //                          so a summoning-sick Hero makes nothing on the turn it lands.
    //
    // FOUND BY THE STAGE-5d CLAUDE-PLAY SWEEP, 2026-09-25, which is exactly what that sweep is for:
    // Hero was implemented by reusing Adeline's param family, inheriting her player-scoped gate, so
    // a sick Hero created two attacking Soldiers (plus their battle-cry pump) a full turn early --
    // measured in 9 of 40 games, and it moved a win turn. NO harness could have caught it: the
    // executor and the rollout share this function, so they were wrong in LOCKSTEP (no fd-diverge,
    // no nonconv), the digests were self-consistent, and the new unit tests all declared Hero as an
    // attacker, so the one untested branch was the only broken one.
    //
    // The same distinction was reasoned about correctly for battle cry on the SAME CARD (see
    // battle_cry_power below: "the source must ITSELF be attacking ... hence the sources are drawn
    // from attacker_indices, not from a battlefield scan") and simply not carried across to the
    // token half. DEFAULT false = the historical player-scoped behaviour, so Adeline is
    // byte-identical; Hero sets it true.
    bool                     attack_tokens_require_self_attacking = false;
    // Geist of Saint Traft (Spirits, 2026-11-13): "create a 4/4 white Angel creature token WITH FLYING
    // that's tapped and attacking. EXILE THAT TOKEN AT END OF COMBAT."
    //   attack_token_keywords            -- the token's printed keywords (BuildTokenProto's token-legal
    //                                       subset); the token's colour is the shared created_token_color.
    //                                       Both empty (Adeline, Hero) = the historical colourless,
    //                                       keyword-less token, byte-identical.
    //   attack_token_exile_end_of_combat -- every token this source's trigger made is exiled at the END OF
    //                                       COMBAT step (CR 511.1-2), after combat damage and before any
    //                                       post-combat main, in BOTH worlds (GameEngine::CombatPhase and
    //                                       TurnSolver's SimulateOneCombatAfterTitan) through the shared
    //                                       ExileEndOfCombatTokens. NOT Twinflame's Permanent::exile_at_end,
    //                                       which is swept at the END STEP and would leave the 4/4 on the
    //                                       board through main 2. The token numbers live only inside the
    //                                       combat function (no search node sits between the token block
    //                                       and the sweep), so there is no new state to fold into a key.
    // Spirit of the Labyrinth: "Each player can't draw more than one card each turn" (the per-turn cap;
    // 0 = none). MODELLED (integrator F, 2026-11-13): while a permanent carrying it is on the battlefield,
    // a player's draws past the cap this turn are ignored, in both worlds, at the one draw choke point
    // (AttemptDrawIntoHand) plus the opponent's raw draws. Armed by the deck constant
    // GameState::deck_has_draw_cap. Full rule set and wiring: core/DrawCap.h.
    int                      each_player_draw_cap_per_turn = 0;
    // W1-2 Narset, Parter of Veils: "Each opponent can't draw more than one card each turn" -- the same cap, applied
    // only to players other than the permanent's controller (drawcap::CapPerTurn's per-player read). Same deck gate.
    int                      each_opponent_draw_cap_per_turn = 0;
    std::vector<std::string> attack_token_keywords;
    bool                     attack_token_exile_end_of_combat = false;

    // "Whenever ONE OR MORE <matching> creatures you control attack, create <token>" (Mavren Fein,
    // Dusk Apostle; Vampires 2026-10-18). A PLAYER-scoped trigger that fires ONCE per combat (CR
    // 603.2c) in which at least one DECLARED attacker matches attack_one_or_more_subtypes (OR; empty =
    // any creature) and, with attack_one_or_more_nontoken, is not a token. The token is created
    // UNTAPPED and NOT attacking (it arrives after attackers are declared), through CreateToken, so
    // the enter cascade (lords, Vampire Socialite's static) reaches it. Fired by
    // FireAttackOneOrMoreTokens at declare-attackers in BOTH combat worlds, before the Adeline block.
    // Deliberately not Adeline's attack_creates_tokens (tapped-and-attacking, scales per opponent by
    // default) nor Utvara's attack_per_matching_creates_tokens (per attacker, after damage, a Dragons
    // routing signature). Never scaled by opponent heads. 0 = none -> byte-identical.
    int                      attack_one_or_more_tokens = 0;
    std::vector<std::string> attack_one_or_more_subtypes;
    bool                     attack_one_or_more_nontoken = false;
    int                      attack_one_or_more_token_power = 0;
    int                      attack_one_or_more_token_toughness = 0;
    std::vector<std::string> attack_one_or_more_token_subtypes;
    std::string              attack_one_or_more_token_color;
    std::vector<std::string> attack_one_or_more_token_keywords;

    // BATTLE CRY (CR 702.92) -- Accorder Paladin, Hero of Bladehold. "Whenever this creature
    // attacks, each OTHER attacking creature gets +1/+0 until end of turn." Applied at
    // declare-attackers by ApplyBattleCry (SpellEffects.h) in BOTH worlds (GameEngine::CombatPhase
    // executor + TurnSolver::SimulateCombat rollout) as Permanent::temp_power_bonus, which the
    // CR 514.2 cleanup already zeroes -- so the duration is free and executor/rollout stay lockstep.
    //
    // Deliberately NOT modelled by reusing attack_pump_matching_power (Kragma Warcaller), for two
    // independent reasons. Semantically: Kragma's source need not be attacking and does not
    // self-exclude, while battle cry requires BOTH ("whenever THIS creature attacks", "each OTHER").
    // Structurally: attack_pump_matching_power is OR-ed into the MINOTAUR archetype signature in
    // SelectDecisionProvider, so reusing it would silently route any battle-cry deck to
    // MinotaurProvider -- the archetype-neutral-param misroute class that has already caught
    // Mirrorwing, StompySurprise, Minotaur and Dragons.
    //
    // ON PROVIDER SIGNATURES, corrected: an earlier version of this comment said battle_cry_power
    // "must NOT be added to any provider signature". That overreached. The hazard above is REUSING a
    // param another archetype already claims; a NEW, gated param that no other deck sets is exactly
    // what a signature should be keyed on, and this one is OR-ed into the WhiteKnights signature
    // alongside soulbond and team_pump_grants_double_strike. What must not happen is adding it to
    // some OTHER deck's signature.
    //
    // Instances STACK and CROSS-PUMP: each attacker gets (sum of battle_cry_power over the
    // controller's ATTACKING sources) minus its own, so the team bonus is K*(A+T-1) for K
    // battle-cry attackers among A declared attackers and T tokens put in attacking -- NOT K.
    // Doubled on a double-striker. 0 = not a battle-cry creature -> byte-identical elsewhere.
    int                      battle_cry_power = 0;

    // --- Dragonstorm kill-engine (Scourge of Valkas / Lathliss / Utvara Hellkite) ---
    // All new paths are gated on these params, so decks that never set them are byte-identical.

    // Scourge of Valkas: "Whenever this creature or another Dragon you control enters, it deals
    // X damage to any target, where X is the number of Dragons you control." Modelled as
    // opponent LIFE LOSS of (Dragons you control, INCLUDING the just-entered one). Fired from
    // FireEtbWatchers (SpellEffects.h) at EVERY dragon-enter site -- executor EnterBattlefield,
    // rollout creature-enter, and every CreateToken (so a Lathliss/Utvara token also pings).
    // Multiple Scourges each ping. "Any target" collapses to the opponent's face (optimal /
    // byte-identical in a passive goldfish). Firebreathing "{R}: +1/+0" via firebreathing_* below.
    bool                     dragon_ping_on_enter = false;

    // Lathliss, Dragon Queen: "Whenever another nontoken Dragon you control enters, create a
    // 5/5 red Dragon creature token with flying." When set, FireEtbWatchers creates the token for
    // each NONTOKEN Dragon (Permanent::is_token == false) that enters, is not this Lathliss
    // itself, and whose subtypes include etb_token_requires_subtype. Token-first ordering: the
    // 5/5 is created (and re-pings Scourge via CreateToken) BEFORE the newcomer's own Scourge
    // ping resolves, so both see the higher Dragon count. The token is is_token=true so it never
    // re-triggers Lathliss (loop-safe). Team firebreathing "{1}{R}:" via team_pump_* below.
    bool                     etb_other_subtype_creates_tokens = false;
    std::string              etb_token_requires_subtype;      // "Dragon"
    int                      etb_created_token_power     = 0;
    int                      etb_created_token_toughness = 0;
    std::vector<std::string> etb_created_token_subtypes;
    // Keywords the created token is printed with (Lathliss/Utvara: "with flying"). Historically
    // dropped because Flying is inert in a goldfish; Dragon Tempest reads it ("a creature you
    // control WITH FLYING enters"), so it is now carried. Empty = the prior keywordless token.
    std::vector<std::string> etb_created_token_keywords;

    // Utvara Hellkite: "Whenever a Dragon you control attacks, create a 6/6 red Dragon creature
    // token with flying." PER attacking matching creature (not the flat tapped-and-attacking
    // Adeline shape above). Fired at declare-attackers (SimulateCombat / GameEngine::CombatPhase):
    // for each source, count declared attackers matching attack_token_requires_subtypes (empty =
    // any; animated land = all types) and create N x count tokens that enter UNTAPPED and
    // summoning-sick -- they do NOT join this combat (they attack next turn, or this turn only if
    // a haste-lord grants their "Dragon" subtype haste). Each token entering fires FireEtbWatchers
    // (Scourge ping / Lathliss token) via CreateToken.
    int                      attack_per_matching_creates_tokens = 0;
    int                      attack_per_token_power       = 0;
    int                      attack_per_token_toughness   = 0;
    std::vector<std::string> attack_per_token_subtypes;
    std::vector<std::string> attack_per_token_keywords;       // see etb_created_token_keywords
    std::vector<std::string> attack_token_requires_subtypes;  // attacker subtypes counted (empty = any)
    // Militia's Pride: one optional payment per declared nontoken attacker,
    // producing one tapped-and-attacking token per paid trigger.
    std::optional<ManaCost> attack_nontoken_pay_token_cost;

    // Saproling Burst -- FADING (CR 702.32), the engine's first. "Fading 7: this enchantment enters
    // with seven fade counters on it. At the beginning of your upkeep, remove a fade counter from
    // it. If you can't, sacrifice it."
    //
    // THE COUNT IS DOWNWARD AND THE SACRIFICE IS ON FAILURE TO REMOVE, not on reaching zero -- so
    // Fading 7 takes SEVEN decrements and dies on the EIGHTH upkeep, living eight of the
    // controller's upkeeps in total. Getting that off by one shortens or lengthens the card's whole
    // life.
    //
    // The counters are put on AS THE PERMANENT ENTERS, so Doubling Season DOUBLES them (CR 121.6 /
    // 614.1c, the planeswalker double-loyalty ruling that devour already relies on): under one
    // Season a Saproling Burst enters with FOURTEEN. Routed through PutFadeCounters beside the
    // other three chokepoints. Counter REMOVAL is a cost and is never doubled.
    int                      fading_counters = 0;
    // VANISHING N (CR 702.63; Keldon Marauders, Creature Burn 2026-11-20): "This permanent enters with N
    // time counters on it. At the beginning of your upkeep, remove a time counter from it. When the last
    // is removed, sacrifice it." The OPPOSITE edge from fading above: vanishing sacrifices WHEN THE LAST
    // COUNTER COMES OFF (Vanishing 2 = two upkeeps: 2 -> 1, then 1 -> 0 and sacrificed on the SECOND),
    // fading when one CANNOT come off. A permanent with no time counter (e.g. one that entered by a route
    // that put none) is never sacrificed by it (CR 702.63a's intervening "if"). The counters live in the
    // dedicated Permanent::time_counters int (the fade_counters pattern), are put AS IT ENTERS at the
    // universal enter cascade (FireEtbWatchers / ApplyEntersWithOnPut -- an as-enters replacement, so
    // Doubling Season doubles them, CR 614.1c), and come off in PerformUpkeepVanishing (both upkeep
    // sites, lockstep). The sacrifice goes through SacrificePermanentAt, so dies / LTB watchers fire.
    int                      vanishing_counters = 0;
    //   fade_saproling_cost      -- counters removed per activation (1). No {T}, no mana, so it is
    //                               legal the turn the enchantment lands and repeatable within a
    //                               turn; PermAbilityMode::FadeSaproling.
    //   fade_creates_tokens      -- tokens per activation, through CreateToken (so the Season
    //                               doubles this half INDEPENDENTLY: one Season is 4x throughput,
    //                               twice the counters AND two Saprolings per activation).
    //   fade_token_*             -- the token spec. Its printed P/T is 0/0 and its LIVE P/T is kept
    //                               equal to the source's remaining fade counters (the card's
    //                               characteristic-defining ability, CR 604.3) by RefreshFadeTokens,
    //                               which runs at both sites where the count can change. Modelled
    //                               as a refresh rather than a read-time CDA deliberately: the
    //                               dependency changes at exactly two known sites, so recomputing
    //                               there is equivalent and costs nothing on the hot board walks --
    //                               and it keeps the token DEFINITION-LESS, preserving the
    //                               def_absent short-circuit this 40-token deck depends on.
    //   fade_ltb_destroys_created_tokens -- "when this enchantment leaves the battlefield, destroy
    //                               all tokens created with it." THE CARD'S REAL COST, and without
    //                               it the card is badly over-rated. In a goldfish the only way the
    //                               Burst ever leaves is its own fading sacrifice (the passive
    //                               opponent has no removal and nothing here sacrifices an
    //                               enchantment), so every token it made dies on the eighth upkeep.
    //                               Mostly redundant with the 0/0 toughness SBA -- at zero counters
    //                               the tokens are already dead -- EXCEPT under a Sporecrown Thallid
    //                               or a live Beastmaster Ascension, which lift them off zero and
    //                               make this clause the thing that kills them.
    int                      fade_saproling_cost = 0;
    int                      fade_creates_tokens = 0;
    int                      fade_token_power = 0;
    int                      fade_token_toughness = 0;
    std::vector<std::string> fade_token_subtypes;
    std::string              fade_token_color;
    bool                     fade_ltb_destroys_created_tokens = false;

    // Shroofus Sproutsire: "Whenever a Saproling you control deals COMBAT DAMAGE TO A PLAYER,
    // create THAT MANY 1/1 green Saproling creature tokens." The Utvara block above is the same
    // shape one step earlier in combat -- Utvara counts DECLARED ATTACKERS at declare-attackers,
    // this counts DAMAGE DEALT in the combat-damage step -- so the two are deliberately separate
    // params rather than one overloaded family.
    //
    // THE COUNT IS THE DAMAGE, NOT THE PRINTED POWER, and that distinction IS the card: the amount
    // is read from the same post-lord / post-anthem / post-Jitte `power` the damage loop subtracted
    // from the opponent's life (Combat.cpp), so a 1/1 Saproling under a Sporecrown Thallid connects
    // for 2 and makes two, and with Beastmaster Ascension at seven quest counters it connects for 7
    // and makes SEVEN. Reading EffectivePower() instead would silently under-produce by 5-6x on
    // exactly the turns the card decides.
    //
    // Fired from FireCombatDamageTokens inside ResolveCombatDamage -- the ONE shared combat core
    // that GameEngine::CombatPhase and TurnSolver::SimulateCombat both call, so executor/rollout
    // lockstep is by construction rather than by discipline. One separate trigger per connecting
    // creature (CR 603.2). Tokens enter untapped and summoning-sick and do NOT join the combat that
    // made them; they also arrive strictly AFTER Beastmaster Ascension's quest counters, which come
    // from DECLARED attackers (CR 508.2/508.4), so they bank none for their own combat.
    //
    // The watch is on the ATTACKER's card subtypes (CardHasSubtype over Card::m_subtypes), never a
    // CardDefinition -- every Saproling is a TOKEN with def_absent set and no definition, so a
    // def-keyed test would see ZERO of the entire watched population.
    int                      combat_damage_tokens_per_damage = 0;
    std::vector<std::string> combat_damage_watch_subtypes;   // attacker subtypes watched (empty = any)
    int                      combat_damage_token_power     = 0;
    int                      combat_damage_token_toughness = 0;
    std::vector<std::string> combat_damage_token_subtypes;
    std::vector<std::string> combat_damage_token_keywords;   // see etb_created_token_keywords
    std::string              combat_damage_token_color;
    // Millicent, Restless Revenant: "Whenever Millicent or another NONTOKEN Spirit you control ... deals
    // combat damage to a player, create a 1/1 white Spirit creature token with flying." The FLAT sibling of
    // the per-damage count above: ONE token per connecting matching creature per combat-damage step (a
    // double striker triggers in each step it connects), NOT per point of damage. Fired by the same shared
    // FireCombatDamageTokens (both worlds). `combat_damage_watch_nontoken` skips connecting TOKENS (her own
    // Spirit tokens and Lingering Souls' never trigger her). Both default off -> Shroofus is unchanged.
    int                      combat_damage_tokens_per_trigger = 0;
    bool                     combat_damage_watch_nontoken     = false;
    // Koma, World-Eater (Sea Creatures I2): "Whenever KOMA deals combat damage to a player, create four 3/3 blue
    // Serpent creature tokens named Koma's Coil." SELF-SCOPED: the source watches ONLY its own connection (the
    // Drana / Hystrodon scope) instead of every matching creature its controller controls -- a Coil connecting
    // never makes Coils. Never combined with combat_damage_watch_subtypes / combat_damage_watch_nontoken (the
    // loader throws), and needs a per-damage or per-trigger count.
    bool                     combat_damage_watch_self         = false;
    // The created tokens' NAME when the card prints one ("named Koma's Coil"). Empty = the engine's generated
    // "<P>/<T> <Subtype> Token" (every other combat-damage token). Passed through CreateTokens.
    std::string              combat_damage_token_name;
    // Lorthos, the Tidemaker: "Whenever Lorthos attacks, you may pay {8}. If you do, tap up to eight target
    // permanents. Those permanents don't untap during their controllers' next untap steps." RECORDED, UNREAD
    // (the Raggadragga cast_trigger_untap_pump_grants_trample precedent): declining is a sound dominance in the
    // goldfish (paying only spends mana; tapping / freezing never helps against the passive opponent and only
    // costs us on our side), so the trigger is always declined and nothing executes. PROVISIONAL deferral
    // (ledger Q5). The value is the printed amount and the target count (8).
    int                      attack_may_pay_tap_permanents    = 0;

    // Firebreathing (activated pump; converts LEFTOVER combat mana -> attacker power = face
    // damage). Applied in the combat step of BOTH worlds (ApplyFirebreathing, SpellEffects.h) so
    // the win projection sees the extra damage and the search pumps for lethal. Self: Scourge
    // "{R}: this creature gets +1/+0 until end of turn" (firebreathing_cost {R}, power 1). Team:
    // Lathliss "{1}{R}: Dragons you control get +1/+0 until end of turn" (team_pump_cost {1}{R},
    // power 1, subtypes ["Dragon"]). Empty cost -> inert (other decks byte-identical).
    std::optional<ManaCost>  firebreathing_cost;
    int                      firebreathing_power = 0;
    // Toughness half of the self pump (Resplendent Angel's "+2/+2"). 0 for every classic
    // firebreather, so they are unchanged. Applied to Permanent::temp_tough_bonus, which already
    // exists, is cleared at both cleanup sites and is folded into the sim key.
    int                      firebreathing_tough = 0;
    // Resplendent Angel: the self pump ALSO grants lifelink until end of turn
    // (Permanent::temp_lifelink, Heliod's field). This bool doubles as the ROUTING flag that
    // excludes the card from the greedy combat-time firebreathing converter (ApplyFirebreathing) --
    // the same job firebreathing_discard does, and for the same reason. That converter ranks
    // activations by damage per MANA, and this ability's payoff is not damage, it is LIFE: six mana
    // for +2/+0 is a 0.33 ratio that ranks dead last, while the lifelink half is what turns a swing
    // into the 5th life that arms this very card's end-step trigger for a free 4/4 flier plus an
    // Archangel of Thune team pump. Pricing that at zero inside a greedy step would hide the trade
    // from the search, so the activation is enumerated as a searched main-phase ActivatePump
    // (mode 3) instead and the SEARCH owns the judgement.
    bool                     firebreathing_grants_lifelink = false;
    std::optional<ManaCost>  team_pump_cost;
    int                      team_pump_power = 0;
    std::vector<std::string> team_pump_subtypes;
    // A team pump that can affect a beginning-of-combat power read (Purphoros
    // before Xenagos) must also be a searched main-phase activation.
    bool                     team_pump_mainphase = false;

    // Inferno of the Star Mounts: "{R}: gets +1/+0 until end of turn. When its power becomes 20
    // THIS WAY, it deals 20 damage to any target." A threshold rider on the SELF firebreathing
    // above: after an activation lands on this permanent, if its power is now exactly
    // firebreathing_threshold_power, deal firebreathing_threshold_damage to the opponent's face
    // ("any target" collapses to the face -- optimal vs a passive opponent, the Scourge precedent).
    // "This way" = the increment that crosses the line must come from THIS ability, which is what
    // checking at the activation site gives; other pumps (a Lathliss team pump) legitimately count
    // toward the total. Fires at most once per permanent per turn (the equality test cannot
    // re-trigger, since further activations push power past the threshold), and the damage is
    // opponent LIFE LOSS so the rollout's win projection counts it toward lethal. 0 = inert.
    int                      firebreathing_threshold_power  = 0;
    int                      firebreathing_threshold_damage = 0;

    // Dragon Tempest: "Whenever a creature you control with flying enters, it gains haste until
    // end of turn." A permanent you control with this flag grants Permanent::temp_haste to every
    // entering controlled creature that has flying (read by CanAttackFull / CanTapNow, cleared each
    // cleanup -- the Expedite grants_temp_haste machinery). Fired from the universal enter cascade
    // (FireEtbWatchers' creature-enter watcher block), so it covers hard-cast Dragons AND every
    // token (Lathliss 5/5, Utvara 6/6 -- both enter with flying). Tempest's OTHER clause, the
    // Dragon-count ping, is exactly Scourge's and rides dragon_ping_on_enter above. false = inert.
    bool                     haste_on_flying_enter = false;

    // ETB library dig (e.g. Acclaimed Contender: "When this enters, if you control another
    // Knight, look at the top five cards of your library. You may reveal a Knight ... and
    // put it into your hand. Put the rest on the bottom of your library."). When
    // etb_dig_count > 0 and the controller controls another creature whose subtype is in
    // etb_dig_requires_subtypes (empty = no condition), look at the top etb_dig_count
    // cards, move the first whose subtype is in etb_dig_subtypes into hand, and put the
    // rest on the bottom (deterministic order; the printed "random order" is unobservable
    // in goldfishing). Done at resolution (EffectHandler) and in the rollout
    // (ApplyPlanDirect); the dug card is cast on a later turn (no same-turn re-solve).
    int                      etb_dig_count = 0;
    std::vector<std::string> etb_dig_subtypes;
    std::vector<std::string> etb_dig_requires_subtypes;
    // Sea Gate Oracle: "look at the top two cards of your library. Put one of them into your hand and the other on
    // the bottom" -- the take is MANDATORY (no "you may"). With etb_dig_subtypes ["Card"] (any card) every looked card
    // is legal. PerformLookTakeDig then (1) never takes nothing (the human dig chooser's -1 takes the AI's pick; the
    // frame carries role "dig_take_one"), and (2) folds same-NAME looks in the provider's ranking (keep the first): two
    // Islands on top leave an identical hand and library whichever is taken -- a SOUND identity fold that the searched
    // Plan::etbdig_choice axis sizes by the same list (EtbDigCandidateCountNow). false = the existing "may" digs,
    // byte-identical.
    bool                     etb_dig_mandatory = false;

    // --- Anti-Lifegain (Tainted Remedy / Aria of Flame) extensions ---

    // Static replacement (Tainted Remedy; Plague Drone's "Rot Fly"): while the controller
    // has a permanent with this flag, "an opponent would gain N life" becomes "that opponent
    // loses N life instead" (CR 614.12). This is the deck's entire damage engine -- every
    // "opponent gains life" rider below is routed through OpponentGainsLife (SpellEffects.h),
    // which checks RemedyActive. Default false -> no effect for other decks.
    bool lifegain_to_loss = false;

    // Resolution rider "target opponent / each opponent gains N life" (Fiery Justice: 5).
    // Applied at resolution via OpponentGainsLife, so Tainted Remedy reverses it into damage.
    int opponent_lifegain = 0;

    // ETB "each opponent gains N life" (Aria of Flame: 10). Applied via OpponentGainsLife
    // when the permanent enters -- with Tainted Remedy out it is 10 immediate damage.
    int etb_opponent_lifegain = 0;

    // Verse engine (Aria of Flame): when the controller CASTS an instant or sorcery, put a
    // verse counter on this permanent, then it deals (verse counters) damage to the opponent.
    // Fired from FireOnCastTriggers (real game + rollout). Counter stored on Permanent.
    bool verse_damage = false;

    // Alternate cost (Invigorate: 3 / Skyshroud Cutter: 5 / Reverent Silence: 6): "If you
    // control a <alt_cost_requires_subtype>, rather than pay this spell's mana cost, you may
    // have an opponent gain alt_lifegain_cost life." The spell still resolves its normal
    // effect; only the cost changes. The search offers it as a separate ZERO-mana Action
    // when the controller controls a permanent with alt_cost_requires_subtype, applying the
    // opponent lifegain (-> damage under Tainted Remedy) at cast time. 0 = no alt cost.
    int         alt_lifegain_cost = 0;
    std::string alt_cost_requires_subtype;
    // ADDITIONAL COST "reveal a <subtype> card from your hand or pay <cost>" (Daring Buccaneer:
    // Pirate / {2}; CR 601.2b/f). The shared EffectiveSpellCost adds reveal_or_pay_cost to the TOTAL
    // cost (before any reducer) iff the active player's hand holds NO OTHER card of the subtype
    // (CanRevealForAdditionalCost: one copy of this card's own name is skipped as "self"; staged
    // cards are not in hand; the test reads the printed CardDefinition, so a chosen-type Mimic in
    // hand does NOT count). Reveal-vs-pay is auto-resolved to REVEAL whenever possible (paying is
    // strictly dominated: nothing reads revealed information or mana spent). Same-turn order
    // matters -- a subtype card cast or Vial-put earlier leaves the hand -- so the enumerator debits
    // SameSubsetRevealSurcharge per subset. Empty subtype / unset cost = no such cost.
    std::string              reveal_or_pay_subtype;
    std::optional<ManaCost>  reveal_or_pay_cost;
    // The alt payload's wording: false = "an opponent gains N" (Invigorate) -- one player, always.
    // true = "EACH OTHER PLAYER gains N" (Skyshroud Cutter / Reverent Silence) -- in 2HG
    // (gamesetup::OpponentHeads() >= 2) that is BOTH opposing heads (x2 into their shared pool,
    // x2 damage under a Tainted Remedy) AND your partner, whose gain lands in YOUR team pool
    // (Remedy flips only opponents' gain, CR "If an opponent would gain life"). Inert at 1 head.
    bool        alt_lifegain_each_player = false;

    // Destroy all enchantments on resolution (Reverent Silence) -- includes the caster's own.
    bool destroy_all_enchantments = false;

    // WORLDFIRE (2026-11-21, docs/design/analysis-Worldfire.md): "Exile all permanents. Exile all cards
    // from all hands and graveyards. Each player's life total becomes 1." Two clauses, two params, one
    // shared resolver (ResolveExileAllAndSetLife, SpellEffects.h), called at the instant/sorcery
    // resolution site of BOTH worlds (EffectHandler::ResolveImpl / TurnSolver apply_one), in the oracle's
    // order: the exile first, then the life totals. Cards ALREADY in exile (suspended, staged, linked)
    // are untouched -- a suspended Rift Bolt keeps its time counter -- and floating mana survives (the
    // pool empties only at the end of a step). Both default OFF -> every other card is byte-identical.
    bool exile_all_permanents_hands_graveyards = false;
    // "Each player's life total becomes N" (CR 119.5: the player gains or loses the difference). -1 = off.
    // Also ARMS own_death_live (GoldFishRunner::StampDeckTraits): at life 1 every life payment (a fetch's
    // 1) kills us, so our own death must end the game in both worlds.
    int  each_player_life_becomes = -1;

    // Tutor: search the library for a card whose card type is in tutor_types and move it to
    // the hand (tutor_to_hand) or the top of the library (tutor_to_top). The target is the deck
    // provider's TutorCandidates (searched over the tutor axis; Anti-Lifegain narrows it). Idyllic
    // Tutor (enchantment -> hand), Enlightened Tutor (artifact/enchantment -> top).
    bool                     tutor_to_hand = false;
    bool                     tutor_to_top  = false;
    // A tutor_to_top whose card is NOT revealed (Liliana Vess -2: "search your library for a card, then shuffle and put
    // that card on top" -- Mystical / Enlightened / Worldly Tutor say "reveal it"; Vampiric Tutor would reuse this).
    // PerformTutor then leaves the card owner-known on top (Library known-insert) but never marks it public
    // (Card::m_public_known on a duel NC side). DERIVED-SPEC ONLY (AnyCardToTopTutorSpec, SpellEffects.h): never read
    // from cards.json, so no loader line -- tutor_to_top on a decklist card is an archetype signature for ~30 provider
    // sites (the Sterling Grove activated_tutor rationale), so the walker itself carries neither key.
    bool                     tutor_top_hidden = false;
    // "Search your library for a card, then shuffle and put that card N-th from the top" (Long-Term
    // Plans: 3). 0 = off; N >= 2 (1 IS tutor_to_top, and the loader refuses it and any combination
    // with tutor_to_hand / tutor_to_top). Deliberately NOT tutor_to_top: about 30 provider sites read
    // tutor_to_top as "the found card is the NEXT DRAW" (Stompy's Worldly Tutor line, the TopResolve
    // re-arm, Fluctuator's order slot, the Harbinger finders, top_stacked_turn), and tutor_to_top
    // alone sets the anti-lifegain routing signature. Every site that must treat this card as a
    // library tutor asks IsLibraryTutor() (below the struct). Resolution: PerformTutor inserts the
    // card at index min(N-1, library size) after the search shuffle -- with fewer than N-1 cards
    // left, that is the bottom (the Long-Term Plans ruling). Not a top stack (top_stacked_turn unset).
    int                      tutor_library_position = 0;
    // "You MAY search" -- opens a DECLINE arm on the searched tutor axis
    // (kTutorDeclineChoice, SpellEffects.h). Default false keeps every existing tutor deck
    // byte-identical, so this is opt-in per card rather than a blanket behaviour change.
    //
    // Worth setting for a tutor_to_top, where the fetch SPENDS the next draw step and declining
    // can be right; much weaker for a to-hand fetch, where searching is close to pure gain --
    // which is why Goblin Matron / Recruiter of the Guard / Ranger-Captain of Eos are left off
    // for now. Flipping them on is a one-line data change plus a measurement.
    bool                     tutor_optional = false;
    std::vector<std::string> tutor_types;
    // Numeric target filters, applied as EXTRA CONJUNCTS at all three tutor filter sites
    // (SpellEffects.h TutorCandidates' unpruned + heuristic branches, GenericProvider::
    // TutorCandidates). -1 = no filter, so every existing tutor is byte-identical.
    //   tutor_max_mv        -- "with mana value N or less" (Ranger of Eos 1). Printed MV.
    //   tutor_max_toughness -- "with toughness N or less" (Recruiter of the Guard 2). Printed
    //                          toughness off the CardDefinition (no continuous effect applies to a
    //                          card in a library).
    int                      tutor_max_mv = -1;
    int                      tutor_max_toughness = -1;
    //   tutor_max_power     -- "with power N or less" (Imperial Recruiter 2; W1-3). Printed power, same rules.
    int                      tutor_max_power = -1;
    // Woodland Bellower: "a NONLEGENDARY green creature card with mana value 3 or less". A SUPERTYPE
    // conjunct inside TutorNumericFilterOk (so it reaches every tutor filter site at once, the put
    // route's type match included), read off the printed definition. false = no filter, so every
    // other tutor is byte-identical.
    bool                     tutor_nonlegendary = false;
    // Ranger of Eos: "search your library for up to two creature cards with mana value 1 or less,
    // reveal them, put them into your hand, then shuffle." > 1 routes the ETB through
    // PerformEtbTutorToHandMulti (provider-ranked ordered list, one entry per library COPY, human-
    // overridable via the sac_tutor chooser; ONE ShuffleAfterSearch after both leave the library)
    // INSTEAD of the single-target PerformTutor, and is excluded from the cast-time tutor_target
    // plan axis (the pair is chosen once, at resolution, on both the cast and the put path).
    // 0/1 = the existing single-tutor path, byte-identical.
    int                      etb_tutor_hand_count = 0;
    // Chord of Calling: "{X}{G}{G}{G}, Convoke -- search your library for a creature card with mana
    // value X OR LESS, put it onto the battlefield, then shuffle." tutor_mv_max_is_x caps the fetch
    // at the cast's chosen_x (a LEGALITY filter, threaded identically through enumeration and
    // resolution off the same chosen_x -- diverging desyncs the human --choices index pin).
    // convoke marks the cast-time cost reduction (see ConvokeBodies in SpellEffects.h): each
    // untapped creature you control may be tapped while casting to pay {1} or one mana of its
    // colour; summoning sickness is irrelevant (no {T} symbol). Both false/absent = byte-identical.
    bool                     convoke = false;
    // W1-9 IMPROVISE (Whir of Invention, CR 702.126): "Your artifacts can help cast this spell. Each artifact you tap
    // after you're done activating mana abilities pays for {1}." Convoke's sibling, GENERIC only: each untapped
    // artifact you control may be tapped while casting to pay {1} (never a coloured pip); summoning sickness is
    // irrelevant. Modelled on the convoke machinery: the body class is ConvokeRules::artifacts (ConvokeRulesFor), the
    // tap count rides Action::convoke_other (convoke_green stays 0: no artifact pays a pip), and the artifacts tap AT
    // THE CAST (ConvokeCastTaps, ImproviseTapsAtCast) with the cost reduced by the artifacts actually tapped. Exclusive
    // with convoke (the loader rejects both: they would share the tap count). False/absent = byte-identical.
    bool                     improvise = false;
    bool                     tutor_mv_max_is_x = false;
    // Multi-mode creature tutors. The chosen mode is carried by Action::chosen_x.
    bool                     tooth_and_nail = false;
    bool                     finale_of_devastation = false;
    // Dragonstorm (Storm) tutor-TO-BATTLEFIELD: on resolution, put min(spells_cast_this_turn,
    // #library cards matching tutor_types) cards (Dragons) from the library ONTO THE BATTLEFIELD
    // (not hand/top). Each put routes through the shared FireEtbWatchers cascade (Scourge ping /
    // Lathliss token) via PerformTutorToBattlefield (SpellEffects.h), lockstep executor
    // (EffectHandler) + rollout (apply_one). Which/order of Dragons = the provider's TutorCandidates
    // (search enumeration; a future DragonstormProvider owns the Lathliss-first/Scourge-second
    // ranking). Empty tutor_types / false -> ordinary spell (every other deck byte-identical).
    bool                     tutor_to_battlefield = false;
    // "then shuffle your library" after a tutor/search (Dragonstorm KEEPS the shuffle, per user):
    // deterministic CRN reshuffle (Library::ShuffleByKey via ShuffleAfterSearch) exactly like a
    // fetch, so post-Dragonstorm draws come from a shuffled deck. Off -> no reshuffle.
    bool                     tutor_shuffle_after  = false;
    // DIABOLIC REVELATION ("Search your library for up to X cards, put those cards into your hand, then shuffle";
    // Blood Sun step 6, docs/design/blood-sun-pipeline.md §4). A modifier on tutor_to_hand: the cast carries its whole
    // PACKAGE (chosen_x = |S|, the names on Action::tutor_target, core/RevelationPackages.h), emitted by
    // CollectActions' {X} block as one cast per package (lazy waves, folds F-R1..F-R4), resolved by
    // PerformTutorPackageToHand (ONE shuffle) in both worlds, never by PerformTutor. The single-target tutor axes
    // (Plan::tutor_choice, the per-cast named axis) skip it. False = byte-identical.
    bool                     tutor_up_to_x        = false;
    // P8: OPPONENT-CHOICE PACKAGES (control-deck package P8; core/OpponentChoice.h, core/RevelationPackages.h). A
    // package tutor that is NOT tutor_to_hand (so no single-target tutor axis, PerformTutor or IsLibraryTutor reader
    // ever sees it): the cast carries its whole package on Action::tutor_target (revpkg::EncodePackage, the Revelation
    // shape), emitted by CollectActions in budget waves, and resolved by oppchoice::ResolvePackageWithOpponentChoice in
    // both worlds. Intuition: count 3 + exact (a multiset of exactly min(3, library)); Gifts Ungiven: count 4 +
    // distinct_names (a set of 1..4 different names). 0 = off -> every other card byte-identical.
    int                      tutor_package_count          = 0;
    bool                     tutor_package_exact          = false;
    bool                     tutor_package_distinct_names = false;
    // ...and the OPPONENT's part: "Target opponent chooses N of them" -- the chosen go to `opp_choice_to_graveyard ?
    // graveyard : hand`, the rest to the other zone (Intuition: 1 to hand; Gifts: 2 to the graveyard). Who decides is
    // oppchoice::OpponentChooses (the USER-owned opponent policy; default W0 adversarial). cards.json key
    // "opp_choice_to": "hand" | "graveyard".
    int                      opp_choice_count             = 0;
    bool                     opp_choice_to_graveyard      = false;
    // FACT OR FICTION (P8): "Reveal the top N cards of your library. An opponent separates those cards into two piles.
    // Put one pile into your hand and the other into your graveyard." N; 0 = off. The separation is the opponent's
    // (oppchoice::OpponentChooses, shared with Intuition / Gifts); the pile is OURS, searched as two cast variants
    // (Action::tutor_target = oppchoice::EncodePilePin(0 / 1)). Resolved by oppchoice::ResolveOpponentSeparatedPiles
    // in both worlds. Not a draw (no draw trigger, no deck-out loss).
    int                      opp_separates_piles          = 0;
    // WISH (Living Wish, "reveal a creature or land card you own from OUTSIDE THE GAME and put it
    // into your hand"). A wish is mechanically a tutor whose search ZONE is the sideboard rather
    // than the library (CR 400.11b: in constructed, a sideboard card is outside the game), so it
    // rides the whole searched-tutor apparatus -- tutor_to_hand + tutor_types, the Plan::tutor_choice
    // index axis, the plan-signature folds, the pin, the viewer chooser -- with only the pool
    // swapped. Building a parallel wish axis instead would have re-created the dedup bug that once
    // made the tutor target unsearched, and would need all five signature folds re-added by hand.
    //
    // Two consequences a reader must not miss. (1) Each sideboard card is a SINGLETON consumed on
    // fetch, so the pool is per-game state (Player::sideboard), not a static read of the decklist --
    // four Living Wishes must see a shrinking pool. (2) A wish does NOT search a library, so
    // CR 701.19c's shuffle never triggers: PerformTutor's ShuffleAfterSearch is explicitly SKIPPED
    // on this path. That is not covered by leaving tutor_shuffle_after false -- the call there is
    // unconditional -- and letting it run would advance search_count, which seeds every later
    // fetch's deterministic reshuffle.
    //
    // scripts/analyze_deck.py reads this param name as its most authoritative sideboard-reachability
    // detector, so renaming it silently un-scans a wish deck's toolbox.
    bool                     wish_from_sideboard  = false;
    // "...a card NAMED X" -- narrows a tutor/wish to a single card name (Legion Angel searches
    // outside the game only for another Legion Angel). Empty = unrestricted, so Living Wish and
    // every library tutor are byte-identical. Applied as one more conjunct inside
    // TutorNumericFilterOk, which is what makes it reach all four enumeration sites at once, plus
    // a resolution guard in PerformTutor so enumeration and resolution cannot drift apart if a
    // future archetype provider overrides TutorCandidates without consulting the helper.
    //
    // ALSO READ BY scripts/analyze_deck.py: it makes the sideboard-reachability scan NAME-AWARE,
    // so a name-restricted wish contributes only that one name to the reachable set instead of the
    // whole sideboard. Without that, this deck's two unreachable future-deckbuilding sideboard
    // cards would be reported as implementable gaps.
    std::string              wish_requires_name;
    // Glittering Wish: "...a MULTICOLORED card you own from outside the game" -- a colour-COUNT
    // filter (two or more colours, CR 105.2c), read off the card DEFINITION. A conjunct inside
    // TutorNumericFilterOk (so it reaches every enumeration site at once, like wish_requires_name)
    // plus a resolution guard in PerformTutor. ALSO READ BY scripts/analyze_deck.py's
    // sideboard-reachability scan. false = unrestricted (byte-identical).
    bool                     wish_requires_multicolored = false;
    // A REGROWTH -- "Return target [multicolored] card from your graveyard to your hand" (Auroral
    // Procession, Reborn Hope) -- modelled EXACTLY as the wish is: a tutor_to_hand whose search ZONE
    // is the GRAVEYARD (Player::graveyard), so it rides the whole searched-tutor apparatus (the
    // Plan::tutor_choice index axis ranked at RESOLUTION -- which sees a card that reached the
    // graveyard earlier in the same plan --, the plan-signature folds, the mid-phase acquisition
    // re-solve, the human tutor chooser) with only the pool swapped. Reborn Hope's "multicolored"
    // restriction is wish_requires_multicolored (the zone-agnostic TutorNumericFilterOk conjunct).
    // Three differences from a library tutor, each handled where the zone is chosen: (1) no
    // CR 701.19c shuffle (no library is searched); (2) the card enters hand as a Recur, not a Tutor;
    // (3) it is a TARGETED spell, so it cannot be CAST with no legal graveyard card (CR 601.2c --
    // the cast gate beside Unearth's), where a library tutor may legally whiff. false = every other
    // tutor byte-identical.
    bool                     tutor_from_graveyard = false;
    // "Exile <this card>" on resolution, instead of the graveyard (Living Wish). NOT inert, though
    // nothing in this deck can interact with an exiled card: MidGameFeature::GraveyardSize and
    // ExileSize are real learned-model features, and EOT dominance folds each zone when the attached
    // model reads it -- so four Living Wishes in the graveyard is a different state from four in
    // exile to any value leaf that splits on either size. Recording it as inert would be recording
    // an engine gap as a card fact, and would be wrong the day this deck's value leaf lands.
    bool                     exiles_self_on_resolve = false;
    // Gamble's downside: after the fetched card lands in hand, discard one uniformly-random card
    // (can be the tutored card). Deterministic seed (game_seed/turn/search_count), applied inside
    // PerformTutor so the rollout and executor stay lockstep. Off everywhere else.
    bool                     discard_random_after_tutor = false;

    // Removal rider (Swords to Plowshares): the exiled creature's controller gains life equal
    // to its power. Routed through OpponentGainsLife when that controller is the opponent (so
    // with Tainted Remedy it becomes damage equal to the exiled creature's power).
    bool controller_lifegain_equals_power = false;

    // Per-tap opponent lifegain (Grove of the Burnwillows: "{T}: Add {R} or {G}. Each opponent
    // gains 1 life."). When > 0, tapping this source for mana makes the opponent gain this much
    // (-> that much DAMAGE with a Tainted Remedy / Plague Drone). Applied via OpponentGainsLife
    // at tap time, mirroring tap_self_damage. Gated > 0 so other decks are unaffected.
    int tap_opponent_lifegain = 0;

    // Per-tap-for-mana damage to EACH opponent (Zhur-Taa Druid: "{T}: Add {G}. Whenever you tap this
    // creature for mana, it deals 1 damage to each opponent."). The Grove drip with the sign flipped:
    // every tap FOR MANA (any payment, both worlds, the backtracker, the mana-cache replay) deals this
    // much x OpponentHeads() via ApplyTapManaPing. Tapping for any other reason (attacking, convoke) does
    // not. A leftover untapped Druid is tapped for its free ping at the end step (PingDorkEndSweep), and
    // a lethal set is tapped right after combat damage (PingDorkFinish). 0 for every other card.
    int tap_mana_damage_each_opponent = 0;
    // W1-7: The Great Henge -- "{T}: Add {G}{G}. You gain 2 life." The life gain is part of the MANA ABILITY (no
    // trigger, no stack), so it happens at each tap FOR MANA, at the same three choke points as Zhur-Taa's ping
    // (TapSourceIntoFloat, the backtracker's activate(), the mana cache's hit replay) via ApplyTapSelfLifegain.
    // RAW life (Player::life only) -- exactly the field every payment rollback snapshots (the backtracker's
    // life_snap, the payer's life_pre), so a failed branch undoes it completely. It is NOT routed through GainLife:
    // a lifegain EVENT fires watchers and bumps life_gained_this_turn, neither of which a mid-payment branch can
    // undo; no suite or control deck pairs the Henge with a lifegain payoff (disclosed in its oracle bracket).
    // Honours "can't gain life" (Skullcrack, Screaming Nemesis). 0 for every other card.
    int tap_self_lifegain = 0;

    // TAP PINGERS (Creature Burn batch 2, 2026-11-20): "{T}: This creature deals N damage to target player or
    // planeswalker" (Goblin Fireslinger, Cinder Pyromancer) / "... to any target" (Vulshok Sorcerer). A free
    // {T} ability with NO mana: it rides Zhur-Taa Druid's two whole-turn folds (TapReadyPingDorks -- the
    // end-step sweep PingDorkEndSweep and the post-combat lethal finish PingDorkFinish, both worlds) plus the
    // Browbeat pre-ping sub-decision (Action::browbeat_flip, BrowbeatFlipPrePings). "Target player" is ONE
    // head (x1 in 2HG; the Druid's "each opponent" keeps x heads). tap_ping_target ("player" | "any") is a
    // DEDICATED targeting key -- deliberately NOT `targeting`, which ~29 readers treat as a SPELL's target --
    // and only shapes the human `target` decision (players-only vs the full legal set). 0 for every other card.
    int  tap_ping_damage     = 0;
    bool tap_ping_any_target = false;   // tap_ping_target == "any"
    // Cinder Pyromancer: "Whenever you cast a red spell, you may untap this creature." The colour of the
    // spell that triggers it (cast_color_untap_self: "R"); -1 = no such trigger. The "may" is always taken
    // (an untapped creature dominates a tapped one vs the passive goldfish), and an untapped able-to-tap
    // pinger pings IN RESPONSE first (TapPingCastUntap: ping, then untap -- +1 damage, same board).
    int  cast_color_untap_self = -1;    // a Color ordinal
    // TEETERING PEAKS (Creature Burn batch 3, 2026-11-20): "When this land enters, target creature gets +2/+0
    // until end of turn." A LAND enter trigger with a MANDATORY target -- any creature on either side; none ->
    // the trigger is removed (CR 603.3d). Resolved by ResolveLandEtbTargetPump (SpellEffects.h) at BOTH land-entry
    // sites (the land drop PlayLandCore, the effect put EnterLand), so executor and rollout are one code path.
    // The target is a SEARCHED rank (Plan::landfall_target_choice, gated on GameState::deck_has_land_etb_target)
    // over the sound-folded classes (LandEtbPumpReps); human play board-clicks the full legal set. The land's
    // POSITION is searched too (Plan::land_slot k = 1: right after the first haste-creature cast,
    // TurnSolver::LandSlotCounts). 0 for every other card.
    int  etb_target_creature_pump_power     = 0;
    int  etb_target_creature_pump_toughness = 0;

    // Fetchland (Windswept Heath etc.): "{T}, pay 1 life, sacrifice this land: search your
    // library for a land whose subtype is in this list, put it onto the battlefield, then
    // shuffle." When non-empty the land is resolved by PerformFetch (SpellEffects.h) instead
    // of entering itself: it pulls the heuristically/searched-chosen library land, makes IT
    // enter (resolving that land's own enters-tapped/shock choice), pays 1 life, and sends the
    // fetchland to the graveyard. The fetchland keeps a `produces` list purely so a copy in
    // HAND counts as a flexible colour source for color-fixing heuristics; it never taps for
    // mana (it never reaches the battlefield). Empty -> ordinary land (other decks unaffected).
    std::vector<std::string> fetch_land_types;

    // Pump spell that targets YOUR OWN creature (Invigorate: "Target creature gets +4/+4").
    // Default false keeps the existing pump/creature targeting (opponent creature). When true,
    // the spell targets the controller's best attacker and the bonus is applied until end of
    // turn. Gated so no existing deck is affected.
    bool target_own_creature = false;

    // Artifact mana source / mana rock (Sol Ring "{T}: Add {C}{C}", Izzet Signet "{1},{T}: Add
    // {U}{R}"). A noncreature permanent that taps for mana like a land but is CAST as a spell
    // (not a land drop) and, being a noncreature, has no summoning sickness -- it taps the turn
    // it enters (Permanent::CanTap() is always true for non-creatures). Recognised as a tappable
    // mana source everywhere a BasicLand/ManaDork is (BuildPool / TapForCost / ComputeAvailable-
    // Colors / ...), using the same `produces` / `produces_amount` / `ramp_filter` fields. Kept a
    // noncreature ON PURPOSE: unlike a creature mana dork it is NOT a legal target for Crackle /
    // Soulfire (which target creatures/players, not artifacts), so it never inflates Hinata's
    // per-target cost reduction. Gated > 0/false so other decks are unaffected.
    bool mana_rock = false;

    // Reflecting Pool: "{T}: Add one mana of any type that a land you control could produce."
    // The `produces` list is IGNORED for a reflecting source; its real colours are computed at
    // runtime as the union of the controller's OTHER non-reflecting lands (EffectiveProduces),
    // nothing if it controls no other land. Gated false -> every other card uses static produces.
    bool reflecting = false;

    // Faeburrow Elder / Bloom Tender: "{T}: For each color among permanents you control, add one
    // mana of that color." A DYNAMIC source like `reflecting`, but (a) the union is over card
    // COLORS of ALL controlled permanents (DomainColors, needs the colors pass), not land
    // produces, and (b) the YIELD is dynamic too -- one mana of EACH such colour per tap (2..5),
    // like a variable Karoo. EffectiveProduces returns DomainColors; AddSourceToPool / the greedy
    // tap_source / the backtracker override the static per-tap amount with the colour count.
    // The static `produces` list is kept (WUBRG) only as the in-hand fixing-heuristic hint.
    bool domain_mana = false;

    // The Grey Havens: "{T}: Add one mana of any color among legendary creature cards in your
    // graveyard." DYNAMIC colours, the `reflecting` shape: EffectiveProduces returns the static
    // `produces` (its free {C}) plus every colour of a LEGENDARY CREATURE card in the controller's
    // graveyard (GraveyardLegendColors). Read raw, `produces` is the {C} mode alone -- the
    // conservative under-credit, so a site that has not learned the dynamic union can never offer a
    // colour the land cannot make.
    bool mana_colors_of_graveyard_legends = false;

    // Planeswalkers (Jared Carthalion / Nicol Bolas, Planeswalker / Oko, Thief of Crowns).
    // loyalty_start > 0 marks a planeswalker card (enters with that many loyalty; the dedicated
    // Permanent::loyalty int is the source of truth, mirrored into Counter{Loyalty} for the
    // existing viewer badge). loyalty_abilities lists the once-per-turn choices as {delta,
    // effect, amount}; each is an Action::Kind::ActivateLoyalty plan variant (sorcery-speed,
    // usable the turn the walker enters -- loyalty abilities have no summoning sickness), applied
    // in ApplyLoyaltyAbility (both worlds). A walker at loyalty <= 0 after paying a cost goes to
    // its owner's graveyard there (the only loyalty-loss path vs a passive opponent). Effects are
    // small scripted primitives; per-ability modeling/deferral notes live on the cards.json entry.
    int loyalty_start = 0;
    struct LoyaltyAbilityParam
    {
        int         delta  = 0;   // signed loyalty change, paid as the activation cost (CR 606.5)
        std::string effect;       // kavu_token | counters_up_to_two | regrow_multicolored |
                                  // destroy_own_noncreature | face_damage | food_token | elk_transform |
                                  // animate_target_noncreature_artifact_mv | wish_artifact_or_own_exile (P16 Karn)
                                  // draw_two_discard_two_unless_artifact | animate_target_artifact_base_44 |
                                  // emblem_artifact_tapped_draw (Tezzeret, Betrayer of Flesh)
        int         amount = 0;   // effect-specific magnitude (face_damage 7, counters cap 2, ...)
        // W1-2: the life a damage-and-gain ability gains (damage_any_gain_life: Ajani Vengeant -2 3/3, Sorin the
        // Mirthless -7 13/13) -- its own field so the two magnitudes are never coupled.
        int         gain   = 0;
        // W1-2 Narset, Parter of Veils -2 (look_take_dig): the dig filter (DigFilterMatches: any positive name matches,
        // a "-Name" entry excludes -- {"Card","-Creature","-Land"} = "a noncreature, nonland card") and "the rest on
        // the bottom in a random order". `amount` = cards looked at.
        std::vector<std::string> dig_types;
        bool        dig_bottom_random = false;
    };
    std::vector<LoyaltyAbilityParam> loyalty_abilities;

    // Unite the Coalition (user-approved collapse 2026-08-06): "Choose five. You may choose the
    // same mode more than once." -> a SEARCHED split S in [0..modal_choose_n]: S picks of "deal
    // modal_damage_per_choice to any target" (collapsed to the opponent face) + (N-S) picks of
    // "target player draws modal_draw_per_choice" (each pick at us or at the opponent: Action::
    // draw_target counts the opponent's picks, pruned to a lethal count by the provider's
    // OpponentDrawCandidates, USER 2026-11-17). The three dead modes (phase out /
    // exile a graveyard / destroy artifact-or-enchantment) are dropped -- provably dead vs this
    // opponent model; disclosed. S rides Action::chosen_x / StackEntry::chosen_x; one CastFromHand
    // variant per S (shared hand_index -> mutually exclusive).
    int modal_choose_n          = 0;
    int modal_damage_per_choice = 0;
    int modal_draw_per_choice   = 0;

    // P4: THE MODAL MODE-MASK (core/ModalPlan.h, core/ModalSpell.h; docs/design/duel-control-response-architecture.md
    // section 8). "Choose one / two / one or more" with DISTINCT modes (CR 700.2d; Unite the Coalition's repeatable
    // modes stay on modal_choose_n above). modal_modes = the printed list (an unknown name is a load error); every
    // subset of size modal_choose_min..modal_choose_max whose chosen modes all have a legal target is a SEARCHED cast
    // variant (one per mask x per-mode target), resolved by the one shared ResolveModalSpell in both worlds. Do NOT
    // set counters_target_spell_to_graveyard on such a card (it would make it a rider-only card and hide the
    // non-counter modes). Empty = not a modal card (every existing card).
    std::vector<ModalMode> modal_modes;
    int  modal_choose_min           = 0;
    int  modal_choose_max           = 0;
    // DERIVED at load (never a cards.json key): modal_modes holds a destroy-all mode (Austere Command: ModalPlan.h
    // ModalModeDestroysAll). Read by the P2 pre-float axis (TurnSolver's #DV post-pass, the "DF"/"DN" pin, the
    // signatures) and the sweeper readers (duel opponent profile, Boros Charm's response, Blood Sun package test).
    bool modal_destroy_all          = false;
    int  modal_you_draw             = 1;    // YouDraw: cards drawn (Cryptic Command: 1)
    int  modal_target_player_draws  = 1;    // TargetPlayerDraws: cards the target draws (Archmage's Charm 2, Sublime 1)
    int  modal_steal_max_mv         = -1;   // GainControlNonlandMvLe: the MV cap (Archmage's Charm 1); -1 = unset
    int  modal_draw_cards           = 0;    // DrawCardsLoseLife: cards drawn (Promise of Power 5)
    int  modal_lose_life            = 0;    // DrawCardsLoseLife: life lost after the draw (Promise of Power 5)
    std::vector<std::string> modal_token_subtypes;   // CreateTokenPtEqualsHandSize: the token (Promise: Demon)
    std::string              modal_token_color;      // ... its colour letter ("B")
    std::vector<std::string> modal_token_keywords;   // ... its keywords (Flying)
    // ENTWINE (CR 702.42 -- Promise of Power {4}, Tooth and Nail {2}): an ADDITIONAL cost (CR 601.2b/f) that chooses
    // every mode. CardDatabase synthesizes "<name> (Entwined)" exactly as the kicker face (full copy, cost =
    // printed + entwine via PlusAdditionalCost, so every reducer applies to the TOTAL -- the E21 fix -- and
    // kicked_base_name links the printed card for the graveyard). A modal card's entwined cast is the kicked cast
    // of that face (Action::kicked, KickedFaceFor) with every mode in its plan. Must be a flat cost (thrown).
    std::optional<ManaCost> entwine_cost;
    bool                    modal_entwined = false;   // set ONLY on the synthesized "(Entwined)" face
    // P23: OVERLOAD (CR 702.96 -- Cyclonic Rift "Overload {6}{U}"): an ALTERNATIVE cost (CR 118.9), not an additional
    // one. CardDatabase synthesizes "<name> (Overloaded)" on the kicker / entwine face route: a full copy whose cost
    // REPLACES the printed cost (cost = overload_cost, so every reducer applies to it, CR 601.2f), with "target"
    // changed to "each" -- the face carries NO target and its own untargeted payload (bounce_all_opp_nonland), and
    // kicked_base_name links the printed card (the graveyard gets the printed card: UnkickedSpellCard). The
    // overloaded cast is the KICKED cast of that face (Action::kicked, KickedFaceFor), so both cast sites, the walks
    // and the plan signatures reuse the kicked axis; never combined with a free cast or another alternative cost
    // (CR 118.9a: the Archangel free-cast twin and CastCopyVariantAdmissible refuse it). Mana value is unchanged by
    // the alternative cost (CR 118.9c): the cast's Action::card_mv reads the PRINTED cost. Must be flat (thrown),
    // and a card carries no kicker / entwine / multikicker / squad beside it (one face per kicked axis).
    std::optional<ManaCost> overload_cost;
    // Set ONLY on the synthesized "(Overloaded)" face of a bounce_opponent_nonland_permanent card: "Return EACH
    // nonland permanent you don't control to its owner's hand." Untargeted (hexproof / shroud do not stop it; it
    // cannot fizzle). THE one resolver PerformBounceAllOppNonland (SpellEffects.h), called by the executor's
    // Custom-spell resolution and the rollout's apply_one chain (lockstep). false = inert.
    bool                    bounce_all_opp_nonland = false;

    // Garth One-Eye: "{T}: Choose a card name that hasn't been chosen -- Disenchant, Braingeyser,
    // Terror, Shivan Dragon, Regrowth, or Black Lotus. Create a copy of the card with the chosen
    // name. You may cast the copy." Modeled as GarthActivate plan variants (one per un-chosen,
    // affordable, goldfish-live name; the copy is cast AS THE ABILITY RESOLVES per the WotC
    // ruling -- no holding it). Once-per-game-per-name tracking is PER PERMANENT OBJECT
    // (Permanent::garth_chosen_mask). Name order for the mask bits: Disenchant=0, Braingeyser=1,
    // Terror=2, Shivan Dragon=3, Regrowth=4, Black Lotus=5. Disenchant is never enumerated
    // (structurally target-less vs this opponent model -- user-approved stub); Braingeyser's X is
    // auto-maxed from leftover mana at apply (disclosed).
    bool garth_copy_ability = false;

    // Regrowth (Garth conjure): "Return target card from your graveyard to your hand."
    // AUTO-RESOLVED pick = highest mana value (disclosed).
    bool return_target_from_graveyard = false;

    // Terror (Garth conjure): "Destroy target nonartifact, nonblack creature." First hard
    // single-target destroy primitive; vs this opponent model its only targets are opponent
    // spawn creatures (payoff ~0, but faithful and reusable). Pick = largest opponent creature.
    bool destroy_target_creature = false;

    // Equipment (Lightning Greaves). is_equipment marks an attach-to-creature artifact; the attach
    // state is Permanent::equipped_to and re-equipping is Action::Kind::Equip (sorcery-speed, cost
    // equip_cost_generic -- {0} for Greaves; promote to a full ManaCost if a costed Equipment ever
    // arrives). equip_grants_haste is read by CanAttackFull (attacking) and CanTapNow ({T}
    // abilities) -- CR 302.6 lifts one restriction covering both, so both consult the same three
    // haste sources (own keyword / lord / equipment). The former attack-only LIMITATION is FIXED;
    // a Greaves'd fresh mana dork taps this turn, and a Greaves'd fresh Deathrite may use its
    // graveyard-exile modes. equip_grants_shroud is ENFORCED against OUR OWN targeting (the
    // passive opponent never targets us, but shroud also blocks the controller -- CR 702.18b):
    // CreatureHasShroud (SpellEffects.h) gates equip hosts (equip targets, CR 702.6b), Jitte
    // -1/-1 targets, and removal retargets; Balan attach-all / Skyhunter attach-dig do not
    // target and stay legal. MTG_LEGACY_SHROUD=1 restores the old unenforced behavior.
    bool is_equipment       = false;
    int  equip_cost_generic = 0;
    // W1-4 Lashwrithe: a FULL printed equip cost ("{B/P}{B/P}"), for an Equipment whose equip is not pure generic.
    // Set -> it replaces equip_cost_generic (a load error if both are set). Read ONLY through EquipCostNow /
    // EquipPrintedCost (SpellEffects.h); the int readers see its mana value through EquipCostGenericNow. A Phyrexian
    // pip fans the pay-life twins in CollectActions' PHYREXIAN post-pass (Action::Kind::Equip), searched like Birthing
    // Pod's activation. Unset for every existing card -> byte-identical.
    std::optional<ManaCost> equip_cost;
    bool equip_grants_haste = false;
    bool equip_grants_shroud = false;
    bool equip_grants_first_strike = false;
    // KittyEquipment additions -- the first P/T-rider / keyword-grant / restricted equipment.
    // equip_power_bonus/equip_tough_bonus mirror aura_power_bonus/aura_tough_bonus and are summed
    // by EquipBonusFor (SpellEffects.h) at the SAME three attack-power sites as AuraBonusFor
    // (Combat.cpp ResolveCombatDamage; TurnSolver attacking-mana-source scorer +
    // PendingAttackDamage) plus the SBA toughness re-check. equip_grants_lifelink is read by
    // CreatureHasLifelink (equipment scan beside its aura scan). equip_min_power (O-Naginata):
    // legal-attach gate "power 3 or greater" -- enforced at Equip-candidate enumeration AND in
    // ApplyEquip's host check (host's effective power counts already-attached equipment, not the
    // one being placed); the continuous CR 704.5p re-check is deliberately NOT built (approved
    // deferral: this deck cannot reduce its own creatures' power, and the +3 self-sustains).
    // equip_sacrifices_prior_host (Grafted Wargear): per the 2020-11-10 ruling the unattach-
    // sacrifice only DOES something on a genuine re-host to a different creature, so it lives
    // solely in ApplyEquip's re-host branch (host death / equipment removal resolve as no-ops).
    int  equip_power_bonus  = 0;
    int  equip_tough_bonus  = 0;
    bool equip_grants_lifelink = false;
    // W1-2 PG5 (Basilisk Collar, Gorgon's Head): "equipped creature has deathtouch". Read by CreatureHasDeathtouch's
    // equipment arm (the one deathtouch oracle: combat, blocking, fight, the sim key, the duel projection) and so by
    // the sourced ability damage (AbilityDamageSource::deathtouch, captured at activation -- last-known information).
    bool equip_grants_deathtouch = false;
    // W1-2 Goblin Sharpshooter: "This creature doesn't untap during your untap step." (SkipsUntapStep, both worlds'
    // untap loops, lockstep; gated on GameState::deck_has_tap_ping -- reuse with a non-pinger needs its own stamp) and
    // "Whenever a creature dies, untap this creature." (UntapOnAnyCreatureDies, from OnCreatureDies -- the hub every
    // creature death reaches, either controller, tokens included).
    bool doesnt_untap_in_untap_step      = false;
    bool untap_self_on_any_creature_dies = false;
    // Gorgons: Reaper of the Wilds --
    //   any_other_creature_dies_scry N: "Whenever another creature dies, scry N." A dies-watcher on the OnCreatureDies hub
    //     (ResolveDeathScryWatchers): every creature death, either controller, tokens included, one scry per Reaper per
    //     OTHER dying creature; a co-dying Reaper still sees the others (CR 603.10a, DeathScryLkiScope). 0 = off.
    //   activate_self_deathtouch_cost: "{B}: This creature gains deathtouch until end of turn." (Permanent::
    //     temp_deathtouch). activate_self_hexproof_cost: "{1}{G}: This creature gains hexproof until end of turn."
    //     (Permanent::temp_hexproof). Instant-speed duel options only (OffTurnResponses.inc): inert in goldfish, where
    //     the passive opponent never blocks or targets. Absent = no ability.
    int any_other_creature_dies_scry = 0;
    std::optional<ManaCost> activate_self_deathtouch_cost;
    std::optional<ManaCost> activate_self_hexproof_cost;
    // W1-2 Chandra's Spitfire: "Whenever an opponent is dealt noncombat damage, this creature gets +N/+0 until end of
    // turn." One pump per noncombat damage EVENT to one of its controller's opponents, any source
    // (RecordNoncombatDamageToPlayer, one call per event); the deck stamp deck_tracks_noncombat_damage turns it on.
    int  opp_noncombat_damage_self_pump_power = 0;
    // W1-2 Master of Cruelties: "This creature can only attack alone." (CR 508.1c; DecisionProvider::AttackWith +
    // the searched attack-set fan) and "Whenever this creature attacks a player and isn't blocked, that player's life
    // total becomes N. This creature assigns no combat damage this combat." (Combat.cpp ResolveUnblockedSetLife;
    // 0 = no such trigger).
    bool attacks_alone_only         = false;
    int  unblocked_attack_sets_life = 0;
    // Cathar's Shield / Accorder's Shield ("equipped creature gets +0/+3 and has vigilance").
    // Read by CreatureHasVigilance (SpellEffects.h), consumed at the ONE shared site that reads
    // vigilance at all: Combat.cpp's attack-tap. Deliberately IMPLEMENTED rather than deferred --
    // vigilance is not a blocking keyword, so the usual "nothing blocks in the goldfish" argument
    // does not cover it, and it is reachable on KittyEquipment v2 (an attacking Cid, Freeflier
    // Pilot can still pay its {T} rebuy). Contrast the same cards' REACH grant, which stays a
    // bracket note because Keyword::Reach has no readers anywhere in the engine.
    bool equip_grants_vigilance = false;
    // Paradise Mantle: "Equipped creature has '{T}: Add one mana of any color.'" A STATIC grant of
    // an activated MANA ability (CR 605.1a) to the host (layer 6). Resolved by LiveManaGrant /
    // ManaDefOf (SpellEffects.h), the same chokepoint as Brightcap Badger's subtype grant: the
    // host is handed a synthetic any-colour ManaDork face, so every payment site taps it with no
    // per-site body change, and summoning sickness (CR 302.6) rides GrantedBodyCanTap/CanTapNow.
    // GameState::deck_has_mana_grant (and deck_has_equip_mana_grant) gate the board walk away for
    // every deck that plays no such Equipment.
    bool equip_grants_tap_mana_any = false;
    int  equip_min_power    = 0;
    bool equip_sacrifices_prior_host = false;
    // Dragonfire Blade: "Equip {4}. This ability costs {1} less to activate for each color of
    // the creature it targets." The amount per colour (1). Applied by EquipCostGenericNow at
    // ENUMERATION as well as at every payment site -- enumeration matters because the viewer
    // renders exactly the plans the enumerator produced, so a payment-only discount would
    // leave a legal line (equip onto a 2-colour host with only 2 mana up) un-expressible by
    // either the search or the human. That is unlike the metalcraft flip, which can only ever
    // make a cost CHEAPER mid-plan and so is safe to under-offer; here the host is known at
    // enumeration time, so the cost can and must be exact. Floored at {0} (CR 601.2f).
    int  equip_cost_less_per_target_color = 0;

    // Golem-Skin Gauntlets ("equipped creature gets +1/+0 for EACH Equipment attached to it") --
    // the first equipment bonus that is NOT a constant, the equipment analogue of the aura side's
    // aura_scale_power/aura_scale_tough. The scaler is multiplied by the number of Equipment
    // attached to the HOST, counted INCLUDING the scaling equipment itself (it is attached to that
    // creature), so a lone Gauntlets grants +1/+0. Summed in EquipBonusFor beside the flat
    // equip_power_bonus, so all of that helper's call sites -- Combat.cpp's real damage,
    // TurnSolver's two attack projections, EquipGatePowerOf and every SBA toughness re-check --
    // pick it up from the ONE place and cannot drift. Multiple copies multiply: g scalers on a host
    // holding k Equipment grant g*k (exact, because every scaler sees the same k).
    // CRITICAL: a dynamic bonus ALSO has to be priced where an attach is RANKED, or the equip
    // action is never emitted -- see EquipAttachDeltaFor (SpellEffects.h), which rider_delta
    // (TurnSolver) and AttackDigAttachHost (DecisionProviders) both call for exactly that reason.
    int  equip_scale_power_per_equipment = 0;
    int  equip_scale_tough_per_equipment = 0;

    // Adaptive Omnitool ("equipped creature gets +1/+1 for each ARTIFACT YOU CONTROL") -- the same
    // dynamic shape as the pair above but a DIFFERENT DENOMINATOR, and a strictly wider one: it
    // counts artifacts the controller has anywhere on the battlefield, attached or not, including
    // artifact LANDS (the 4 Ancient Den) and the Omnitool itself, where the Gauntlets count only
    // Equipment attached to the host. The two denominators coexist on one host and simply ADD.
    // The one-pass summation in EquipBonusFor stays EXACT, but its stated justification had to be
    // amended: it is not "every scaler on a host sees the same count" (false once there are two
    // denominators) but "every scaler WITH THE SAME DENOMINATOR sees the same count" -- so the pass
    // keeps one accumulator pair per denominator and multiplies each by its own count, once, after
    // the loop. The artifact count is HOISTED OUT of the per-Equipment loop and computed only when
    // an artifact scaler is actually present, because EquipBonusFor is one of the hottest helpers
    // in the engine (measured as the bulk of LethalToughness's samples under EnumeratePlans) and an
    // unconditional board walk per scored creature would undo the attached_idx prefilter that
    // exists precisely to stop board-level walks there.
    int  equip_scale_power_per_artifact = 0;
    int  equip_scale_tough_per_artifact = 0;
    // Lashwrithe (W1-4): "Equipped creature gets +1/+1 for each Swamp you control." The land subtype counted
    // (CountControlledLandsWithSubtype, the Nightmare helper -- live, the equipment's controller) and the per-land
    // power / toughness. Empty = none -> byte-identical (both readers are gated on the subtype).
    std::string equip_scale_per_land_subtype;
    int  equip_scale_power_per_land = 0;
    int  equip_scale_tough_per_land = 0;
    // Living weapon (CR 702.92a): "When this Equipment enters, create a 0/0 black Phyrexian Germ creature token, then
    // attach this to it." Resolved in the shared own-ETB cascade (FireOwnEtbTriggersBody), both worlds.
    bool living_weapon = false;

    // Umezawa's Jitte: equip_combat_damage_charges counters land on the Jitte each time the
    // equipped creature deals combat damage (collapsed to "to a player" -- approved: nothing
    // blocks; the counter GAIN itself is fully modeled, incl. the double-strike two-event
    // timing). Counters live in Permanent::charge_counters (Aether Vial storage: deep-copied,
    // sim-key-folded, viewer badge). charge_pump_power/_tough = the "+2/+2 until end of turn"
    // mode per counter removed, spent in ResolveCombatDamage via the provider's JitteSpendCount
    // (default greedy spend-all). The -1/-1 and gain-2-life modes are implemented as main-phase
    // actions (user-directed 2026-08-13): charge_minus_power/_tough on a target creature and
    // charge_lifegain for the controller, each costing one counter.
    int  equip_combat_damage_charges = 0;
    int  charge_pump_power  = 0;
    int  charge_pump_tough  = 0;
    int  charge_minus_power = 0;
    int  charge_minus_tough = 0;
    int  charge_lifegain    = 0;

    // Kor Duelist: the CREATURE gains double strike while ANY Equipment is attached to it
    // (checked via HasDoubleStrikeWhileEquipped beside the lord-granted ds sources). Balan:
    // double strike while >= N Equipment attached (double_strike_min_equipment = 2), plus the
    // "{1}{W}: Attach all Equipment you control to Balan" activated ability
    // (attach_all_equipment_cost, a full ManaCost string -- colored; rides Action::cost). The
    // attach-all routes through ApplyEquip per equipment so Grafted Wargear's re-host sacrifice
    // fires identically to a normal Equip.
    bool double_strike_while_equipped = false;
    int  double_strike_min_equipment  = 0;
    std::optional<ManaCost> attach_all_equipment_cost;   // nullopt = no such ability

    // Puresteel Paladin. draw_on_equipment_etb: "Whenever an Equipment you control enters, you
    // may draw a card" -- hooked at the UNIVERSAL enter cascade (FireEtbWatchers) so it fires on
    // cast AND on put-onto-battlefield (Stoneforge / Skyhunter); "may" always taken (draw is
    // strictly good in goldfish; empty-library guard skips -- disclosed 6a).
    // metalcraft_equip_zero_artifacts: "Equipment you control have equip {0} as long as you
    // control three or more artifacts" -- the threshold (3). The dynamic cost is computed by
    // EquipCostGenericNow at BOTH enumeration and every payment site (executor + rollout), so a
    // mid-plan metalcraft flip (cast artifact #3, then equip) stays lockstep.
    bool draw_on_equipment_etb = false;
    int  metalcraft_equip_zero_artifacts = 0;

    // ---- Kili the Resourceful -------------------------------------------------------------------
    // STORIED: "If you control three or more artifacts, legendaries, and/or Sagas, you have an
    // enduring story for the rest of the game." The threshold (3). Drives RefreshStoriedLatch ->
    // Player::has_enduring_story, a one-way per-player DESIGNATION; see that field. ONE pool: a
    // permanent that is several of artifact/legendary/Saga counts once.
    int  storied_permanents = 0;
    // "As long as you have an enduring story, you may pay {0} rather than pay the equip cost of the
    // FIRST equip ability you activate each turn." An ALTERNATIVE COST (CR 118.8), so it replaces
    // the whole equip cost rather than reducing it.
    //
    // DELIBERATELY NOT WIRED INTO EquipCostGenericNow, and this is the design decision that matters:
    // that function is a pure function of state, read per candidate at ENUMERATION, and at
    // enumeration no equip has been activated yet -- so a state-only read would price EVERY equip
    // candidate at {0} and under-state the plan's mana by the sum of all but one. Metalcraft can be
    // read that way because it really is all-or-nothing; a once-per-turn waiver cannot, and the
    // error would be OPTIMISTIC, the one direction a plan's mana term must never be.
    //
    // So the waiver is a PER-PLAN assignment instead: credited once at the affordability gate
    // (beside SameTurnMetalcraftEquipCredit, which is the same correction for the same reason) and
    // consumed at the payment sites. WHICH equip receives it is the plan's MOST EXPENSIVE one --
    // a sound dominance fold, not a greedy pick: every equip cost here is pure generic and the
    // attaches all happen either way, so the board is identical under any assignment and waiving
    // the max strictly minimises mana spent. Waiving by apply ORDER instead would be the forbidden
    // greedy pick, and would also play worse.
    //
    // REDUNDANT WHENEVER METALCRAFT IS LIVE (3+ artifacts implies 3+ artifacts/legendaries/Sagas),
    // and uncapped-worse there, so the credit yields to the metalcraft credit. Its non-redundant
    // slice is boards with NO Puresteel out -- where it is a one-per-turn Puresteel for Colossus
    // Hammer's equip {8}, the only cost on this list that another route cannot reach by turn 4.
    bool storied_first_equip_free = false;
    // Forge Anew: "You may pay {0} rather than pay the equip cost of the first equip ability you
    // activate during each of your turns." Kili's waiver WITHOUT the storied gate -- the same
    // per-plan max-cost assignment through ONE shared predicate (FirstEquipWaiverOnBattlefield,
    // SpellEffects.h), credited at the affordability gate, the scalar mana bound and the greedy leaf,
    // and consumed at both payment sites through StoriedWaivedCost. "During each of YOUR turns" is
    // structural in a goldfish (we act only on our own turns). Reconfigure is not an equip ability
    // (2023-06-16 ruling): never waived, never spends it.
    bool first_equip_free = false;
    // "Whenever another Dwarf or Equipment you control enters, draw a card. This ability triggers
    // only once each turn." ONE printed trigger with TWO subtype conditions, so one param holding
    // both, read at ONE site in the universal enter cascade -- beside Puresteel's
    // draw_on_equipment_etb but OUTSIDE its is_equipment gate, because Equipment is an artifact
    // subtype while Dwarf is a creature subtype and the cascade sees both. "ANOTHER" excludes the
    // source by card number. Fires for a CAST entrant and one PUT onto the battlefield alike.
    std::vector<std::string> draw_on_other_subtype_enter;
    // The "only once each turn" cap. Tracked on Permanent::storied_draw_used_this_turn, because the
    // restriction is a property of the ABILITY, not of the player (the Nykthos Paragon precedent):
    // a used copy NO LONGER TRIGGERS rather than triggering and resolving to nothing.
    bool draw_on_other_subtype_enter_once_each_turn = false;

    // Sigarda's Aid: "Whenever an Equipment you control enters, you may attach it to target
    // creature you control." Same trigger CONDITION as draw_on_equipment_etb above (and wired
    // inside the same is_equipment entrant gate in FireEtbWatchers, so it also fires on a PUT,
    // not just a cast), but two things differ and both matter:
    //   * it TARGETS, so the legal host set excludes shroud (CR 702.18b) -- unlike Balan's
    //     attach-all and the attack-dig attach, neither of which targets;
    //   * the printed "may" is a REAL decline arm, not an always-take like Puresteel's draw.
    // An entrant that arrived ALREADY attached is skipped (the attack-dig put attaches before the
    // cascade runs), which also keeps Grafted Wargear's prior-host sacrifice off this path.
    // WHICH host: provider EquipmentEtbAttachHost; the human gets the existing attach_host
    // chooser, whose -1 reply is the decline. The attach bypasses the equip COST entirely.
    bool attach_equipment_on_etb = false;

    // Dwalin, Weaponmaster: "Whenever Dwalin enters or attacks, put a hone counter on each
    // Equipment you control." ONE printed trigger with TWO conditions -> one param read at two
    // fire sites (the enters-or-attacks precedent already in cards.json): the own-ETB cascade and
    // declare-attackers in BOTH worlds. Because the attack half resolves IN the declare-attackers
    // step, the pump applies to the SAME combat -- so the attack PROJECTIONS need the addend too
    // or the search systematically under-rates attacking (an fd-diverge generator).
    // The +1/+0 is intrinsic to the COUNTER, not to Dwalin (the shield-counter class), so it is
    // summed inside EquipBonusFor and would be correct for any future hone source. Counters go on
    // EVERY Equipment you control, attached or not, so an unattached one banks the bonus and
    // cashes it on a later (metalcraft-free) equip. Stored in Permanent::hone_counters -- a
    // dedicated int, the spore/quest/fade pattern, NOT a Counter{} vector entry (BuildSimKey
    // records only counters.SIZE, which is the storage-counter key-hole defect this repo has
    // already paid for once).
    int  hone_counters_on_enter_or_attack = 0;

    // Ardenn, Intrepid Archaeologist: "At the beginning of combat on your turn, you may attach any
    // number of Auras and Equipment you control to target permanent or player." A BEGINNING-OF-
    // COMBAT trigger: it resolves BEFORE attackers are declared (CR 507 precedes 508), so the pieces
    // it moves pump THIS combat, can land on a creature that then attacks, and (Lightning Greaves)
    // can give a summoning-sick creature the haste to attack at all. Fired by FireBeginCombatAttach
    // from GameEngine::CombatPhase AND the rollout's SimulateCombat (lockstep, ONE shared body), and
    // applied on a scratch copy inside PendingAttackDamage so the attack PROJECTION prices the free
    // re-attach the realised combat will perform -- the Dwalin lesson: a combat-step pump the
    // projection cannot see is an fd-diverge generator.
    // WHICH target and WHICH pieces ("any number") are provider-owned (BeginCombatAttach; the human
    // picks the target through the attach_host board-click, -1 = the printed "may"). The trigger
    // TARGETS, so a shroud host is not legal (CR 702.18b). The target is collapsed to a controlled
    // creature: an opponent's permanent or a player is legal on paper, but our Equipment there only
    // ever helps them, and an Equipment attached to a non-creature or a player is illegal and does
    // not move (CR 301.5c; the 2020-11-10 ruling). "Attach" is not the Equip ability -- equip costs
    // are bypassed, equip_min_power still binds. Partner is a Commander-format ability: inert here.
    bool begin_combat_attach_all = false;

    // ---- Colossus Hammer deck (2026-10-17) -- the three attach routes that are NEW to the engine.
    // They also form the deck's provider signature (DetectDecisionProvider), so a list running any
    // one of them routes to ColossusHammerProvider rather than to KittyEquipment's EquipmentProvider.
    //
    // Raubahn, Bull of Ala Mhigo: "Whenever Raubahn attacks, attach up to one target Equipment you
    // control to target attacking creature."
    bool attack_attach_equipment = false;
    // Magnetic Theft: "Attach target Equipment to target creature." A spell whose two targets are a
    // searched plan axis.
    bool attach_target_equipment = false;
    // Lizard Blades: "Reconfigure {2}" (CR 702.151) -- attach to target creature you control, or
    // unattach, as a sorcery; while attached it is not a creature. Not an equip ability (2022-02-18
    // ruling), so equip-cost waivers never apply to it. nullopt = no reconfigure.
    //
    // HOW IT IS MODELLED (SpellEffects.h, "RECONFIGURE"):
    //   * the ATTACH half rides Action::Kind::Equip, priced by EquipCostGenericNow at THIS cost (a
    //     reconfigure piece has no equip ability of its own, so equip_cost_generic is never read for
    //     it -- the "phantom free equip" the default 0 would otherwise hand it). Under Puresteel's
    //     metalcraft the piece GAINS a real equip {0} ability (CR 301.5c lets an Equipment that is a
    //     creature equip only when it has reconfigure), so the attach is then that equip ability:
    //     {0}, and it counts as an equip activation. IsReconfigureAttach is the one predicate.
    //   * the UNATTACH half is PermAbilityMode::ReconfigureUnattach (no {T}; live only while attached).
    //   * "while attached it isn't a creature" is RefreshReconfigureCreatures, run at the end of
    //     EVERY ApplyEquip and at the battlefield-membership chokepoints.
    // MUST BE PURE GENERIC -- thrown at load: the Equip action pays generic mana only
    // (EquipActionCostNow builds a generic-only ManaCost).
    std::optional<ManaCost> reconfigure_cost;
    // Lizard Blades: "Equipped creature has double strike." Read by HasDoubleStrikeFromEquipment, the
    // ONE equipment-side ds helper every combat / projection / ranker site already calls through
    // CreatureHasDoubleStrike; its board walk is gated on GameState::deck_has_equip_ds_grant so no
    // other deck pays for it. The equip-host RANKERS (rider_delta, EquipmentEtbAttachHost,
    // AttackDigAttachHost) price it as ds_after = true.
    bool equip_grants_double_strike = false;

    // Kemba, Kha Regent: at the controller's upkeep, create upkeep_token_power/toughness tokens
    // -- one per Equipment attached to THIS permanent (counted via Permanent::equipped_to).
    // Rides the existing upkeep_token_* machinery; lockstep GameEngine::UpkeepStep +
    // TurnSolver::SimulateEndAndStartNextTurn. Token color (white) unmodeled -- approved
    // (CreateToken carries no color; nothing reads it).
    bool upkeep_tokens_per_equipment = false;

    // Armored Skyhunter: "Whenever this creature attacks, look at the top six cards of your
    // library. You may put an Aura or Equipment card from among them onto the battlefield. If an
    // Equipment is put onto the battlefield this way, you may attach it to a creature you
    // control. Put the rest ... on the bottom ... in a random order." attack_dig_attach_count =
    // 6. Fired by FireAttackDigAttach at declare-attackers BEFORE damage is read (lockstep
    // GameEngine::CombatPhase + TurnSolver rollout combat), so a put-and-attached Colossus
    // Hammer swings THIS combat. The put bypasses equip cost (attach, not the Equip action) and
    // routes through the shared equipment-enters path (Puresteel draw fires). Aura half of the
    // filter implemented but structurally dead here (deck has zero Auras -- approved deferral);
    // deterministic bottoming + battlefield trigger order (approved conventions).
    int  attack_dig_attach_count = 0;

    // Adaptive Omnitool: "Whenever equipped creature attacks, look at the top six cards of your
    // library. You may reveal an artifact card from among them and put it into your HAND. Put the
    // rest on the bottom ... in a random order." attack_dig_hand_count = 6,
    // attack_dig_hand_types = ["Artifact"]. The sibling of attack_dig_attach_count above, and it
    // differs structurally in ONE way that the fire site has to get right: this param lives on the
    // EQUIPMENT and triggers when its HOST attacks, where the Skyhunter's lives on the attacker.
    // Fired by FireAttackEquipDigHand from the same two lockstep sites; the payload is the shared
    // PerformLookTakeDig, so the type filter, the provider dig ranking, the human chooser (-1 = the
    // printed "may") and the rest-to-bottom are all inherited rather than rebuilt. Deterministic
    // bottoming in examined order (the approved convention this file already states for etb_dig,
    // etb_reveal and attack_dig_attach -- the printed "random order" is unobservable in a goldfish,
    // and a real randomisation would add an RNG draw that both worlds must advance identically for
    // no modelled gain). Needs NO attack-damage projection addend: a card entering hand adds no
    // power to a declared attacker, which is the opposite of Dwalin's hone counters.
    int                      attack_dig_hand_count = 0;
    std::vector<std::string> attack_dig_hand_types;

    // Stoneforge Mystic ability 2: "{1}{W}, {T}: You may put an Equipment card from your hand
    // onto the battlefield." tap_put_from_hand_cost is a full ManaCost string (colored -- the
    // int-generic shortcut deliberately not reused); tap_put_from_hand_types filters the hand
    // card (type or subtype match). Summoning-sick gate via CanTapNow; the put card enters
    // UNATTACHED (the put dodges only the CAST cost -- equipping is still the Equip action).
    std::optional<ManaCost> tap_put_from_hand_cost;      // nullopt = no such ability
    std::vector<std::string> tap_put_from_hand_types;

    // Unexpectedly Absent (removal-template extensions): tuck_to_library resolves the removal
    // as "put into its owner's library just beneath the top X cards" -- a real
    // Library::insert at min(X, size) for OUR OWN permanents; for opponent targets the spawn is
    // a token (CR 111.7) and simply ceases -- same erase Swords uses, X irrelevant (faithful,
    // not a simplification). allow_self_target widens candidates to the controller's own
    // permanents (the Stoneforge-reset line); with targeting "nonland_permanent" own equipment
    // is legal too. Pruned-path X candidates = {0} (higher X provably never better for either
    // use); unpruned/human-play exposes the full range (user-approved lean search 2026-08-13).
    bool tuck_to_library   = false;
    bool allow_self_target = false;

    // Deathrite Shaman ability 1: "{T}: Exile target land card from a graveyard. Add one mana of
    // any color." The {T} mana ability is FUELED by exiling a land card from the controller's OWN
    // graveyard ("a graveyard" collapses to ours -- the passive opponent's is always empty;
    // disclosed). NOT a live mana source while the graveyard holds no land card; each tap exiles
    // one (fungible -- the ability adds any color regardless of which land goes). Gated at the
    // payment usable()/backtracker sites (exact, sequential) and fuel-counted in the pool
    // builders (N Deathrites credit at most #graveyard-lands sources).
    bool gy_land_exile_mana = false;

    // Deathrite Shaman abilities 2/3 (GraveyardExileAbility actions, mutually exclusive with the
    // mana tap via the shared {T}):
    //   "{B}, {T}: Exile target instant or sorcery card from a graveyard. Each opponent loses
    //    2 life."  -> gy_exile_instant_sorcery_drain = 2 (cost fixed {B})
    //   "{G}, {T}: Exile target creature card from a graveyard. You gain 2 life."
    //    -> gy_exile_creature_lifegain = 2 (cost fixed {G})
    // The exiled card is fungible within its type filter (deterministic first-match pick, both
    // worlds).
    int tap_graveyard_exile_damage = 0; // {R}, {T}, exile two graveyard cards: damage to any target
    int gy_exile_instant_sorcery_drain = 0;
    int gy_exile_creature_lifegain     = 0;

    // Scavenging Ooze: "{G}: Exile target card from a graveyard. If it was a creature card, put a
    // +1/+1 counter on this creature and you gain 1 life." A REPEATABLE activated ability -- no
    // {T} in the cost (unlike Deathrite's gy_exile_* modes above), so N activations per turn
    // bounded only by green mana and graveyard size (Action::Kind::GraveyardExileGrow). WHICH card
    // is exiled is a SEARCHED choice, one action per distinct graveyard card NAME (the Haven of
    // the Spirit Dragon pattern): exiling our own creature cards strips Reveillark's LTB targets,
    // so it is not fungible. Explicitly NOT under the MTG_SKIP_INERT_LIFEGAIN cut -- the +1/+1
    // counter is a real clock; the 1 life is modelled but scored 0 vs the passive opponent.
    std::optional<ManaCost> gy_exile_grow_cost;
    int                     gy_exile_grow_counters = 0;
    int                     gy_exile_grow_lifegain = 0;

    // Faeburrow Elder: "This creature gets +1/+1 for each color among permanents you control."
    // A characteristic P/T buff on the creature ITSELF (not a lord effect); applied in
    // ComputeLordBonus (back-fills every combat/eval call site) and in the executor's SBA
    // toughness check (base 0/0 must not die on ETB -- it always counts its own G/W).
    bool domain_self_pump = false;

    // Scry-on-resolution for a draw spell (Preordain "Scry 2, then draw a card"). Scry lets you
    // put any of the top N on the BOTTOM and the rest on top: ScryTop keeps the wanted cards on
    // top via DecisionProvider::ScryKeepOnTop and bottoms the rest -- deck filtering. Applied
    // BEFORE the draw in BOTH the executor (ResolveDrawSpell) and the rollout (ApplyPlanDirect
    // DrawSpell branch), so the realised draw matches the searched line. Gated > 0.
    // NB: do NOT use this for Ponder -- Ponder cannot bottom cards (see cast_reorder).
    int cast_scry = 0;

    // Reorder-or-shuffle on resolution for a draw spell (Ponder: "look at the top three cards,
    // then put them back in ANY ORDER. You may shuffle. Draw a card."). Unlike Scry, Ponder
    // CANNOT send cards to the bottom -- it is all-or-nothing: either keep all N on top in your
    // best order (you then draw the best, but the rest stay on top and you are stuck drawing
    // them), or shuffle them all away and draw fresh. Modelled by ReorderTopOrShuffle: the
    // provider's ScryKeepOnTop decides keep-vs-shuffle (keep when at least one of the top N is
    // wanted, ordering wanted-first; shuffle the whole library when none are). The shuffle is
    // the same DETERMINISTIC, lockstep ShuffleAfterSearch used for fetch/tutor (CR "you may
    // shuffle"). Applied BEFORE the draw in both executor and rollout. Gated > 0.
    int cast_reorder = 0;

    // Put-back AFTER the draw (Brainstorm: "Draw three cards, then put two cards from your hand on top
    // of your library in any order"): the number of hand cards returned to the library top, in a
    // chosen order. Resolved by the shared ResolvePutBackFromHand (SpellEffects.h) inside the spell's
    // resolution in BOTH the executor (ResolveDrawSpell) and the rollout (apply_one's DrawSpell
    // branch), after `draw` and before the draw breakpoint. WHICH cards and in WHAT order is a
    // SEARCHED axis (Plan::putback_choice, an ordinal into PutBackCandidates, provider-ordered by
    // DecisionProvider::PutBackRanking, identity-folded only); human play asks the `dig` chooser once
    // per card. 0 = no put-back -> byte-identical for every other card.
    int put_back_from_hand = 0;

    // X-damage scaling for an {X} DirectDamage spell (Crackle with Power "deals five times X
    // damage" -> 5). The damage dealt per target is chosen_x * x_damage_multiplier; combined with
    // x_pips on the cost, Crackle = {X}{X}{X}{R}{R}, 5X to each target. Default 1 (plain {X} burn
    // like a hypothetical X-bolt). Applied in BOTH the search's X-enumeration (direct_damage/eval)
    // and ResolveDirectDamage. Gated (defaults to 1) so a plain X burn is unchanged.
    int x_damage_multiplier = 1;

    // "deals N damage divided as you choose among any number of targets" (Fiery Justice, Magma
    // Opus): the total `damage` is SPLIT across the chosen targets, not dealt in full to each.
    // Autonomously the model points all of it at the opponent face (optimal vs a passive opponent),
    // so this is byte-identical there; under --claude-play the player allocates per-target amounts
    // (the human-play target chooser enumerates allocations, heuristic-defaulted to all-to-face).
    bool damage_divided = false;

    // Goldfish-inert: the card has no productive use against a single passive opponent that
    // never casts spells, attacks, or blocks (counterspells with no spell to counter; "tap X
    // target creatures" / "return X target permanents" with no useful target). CollectActions
    // never offers it, so it is a faithful dead draw in hand. This is the allowed "provably
    // changes nothing for goldfishing" simplification (a counter/tap/bounce vs a do-nothing
    // opponent collapses to a do-nothing card). Default false; gated so other decks unaffected.
    bool goldfish_inert = false;

    // TOXIC DELUGE (Black Drain, 2026-12-04): "As an additional cost to cast this spell, pay X life. All creatures
    // get -X/-X until end of turn." The MODEL of the card, kept apart from goldfish_inert: the card stays inert
    // (never cast) for every provider that does not opt in (DecisionProvider::CastsModelledInertCard; Unpredictable
    // Cyclone's USER ruling 2026-10-27 is unchanged), and an opting-in provider (BlackDrainProvider) casts it with
    // X searched (Action::chosen_x; AllCreaturesMinusXCandidates). The life is a COST paid at the cast in both
    // worlds; the sweep resolves through ResolveAllCreaturesMinusX (SpellEffects.h).
    bool pay_x_life_all_creatures_minus_x = false;

    // REMAND (CR 701.5 + its own replacement): "Counter target spell. If that spell is countered this
    // way, put it into its owner's hand instead of into that player's graveyard. Draw a card." The
    // passive opponent never casts, so the ONLY legal target is a spell of OUR OWN on the stack
    // (CR 115.1: "target spell" is any spell) -- which is a real line, not a dead card: pay X's cost
    // plus {1}{U}, X's cast-time effects happen (storm, cast triggers, prowess, Phyrexian life), X
    // goes back to hand, and Remand draws. So the card is NEVER offered as its own cast (it has no
    // target alone, CR 601.2c); it rides a hand cast of X as the Action::remand_by rider (TurnSolver.h),
    // which the search branches over. The card's template is draw_spell (draw: 1), so its resolution
    // IS a plain cantrip in both worlds. See docs/design/remand-self-target.md.
    bool counters_target_spell_to_hand = false;
    bool counters_target_spell_to_graveyard = false;
    // ---- Counterspells (2026-12-24): the duel counter kinds beyond Counterspell / Remand ----------------------------
    // Memory Lapse: "Counter target spell. If that spell is countered this way, put it on top of its owner's library
    // instead of into that player's graveyard." The duel's LibraryTop counter kind (OpponentResponses CtrKind::
    // LibraryTop; the driver's Option::Counter::LibraryTop). The goldfish never casts it (goldfish_inert: its only
    // legal target there would be our own spell, a dominated self-counter).
    bool counters_target_spell_to_library_top = false;
    // Spell Snare: "Counter target spell with mana value 2." -1 = any spell; N >= 0 = only a spell whose mana value ON
    // THE STACK (X included, CR 202.3) is exactly N. Read by both counter legality predicates: CounterRiderCanTarget
    // (the goldfish self-target rider) and OpponentResponses' CounterLegal (the duel's counter and answer menus).
    int counter_target_spell_exact_mv = -1;
    // Miscalculation: "Counter target spell unless its controller pays {N}." A TAX counter (CR 701.5 + the payment is
    // chosen on resolution): the duel's CtrKind::Tax -- the responder's option carries Option::tax = N, so the active
    // side gets the driver's searched "pay {N}" answer; as the active side's answer it is offered only when the
    // responder cannot pay (the battlefield tax counters' stated prune). 0 = not a tax counter. Duel-only reader.
    int counter_unless_pays = 0;
    // W1-10 Perplex: "Counter target spell unless its controller discards their hand." An UNLESS-DISCARD-HAND counter
    // (the payment chosen on resolution, the tax counter's sibling). DUEL: CtrKind::DiscardHand -- the responder's option
    // carries Option::unless_discard_hand, so the active side gets the driver's searched "discard your hand" answer;
    // never offered against a spell whose controller has an EMPTY hand (discarding nothing is free, so the counter would
    // do nothing: a sound fold); not offered as the active side's answer (the responder's reply would be an unsearched
    // fold on a one-level window -- deferred to the W3 exchange). GOLDFISH (Q-B5-14 default: offered, not inert): the
    // self-target counter rider (Action::remand_by, CastAndResolveRemand) with the SEARCHED choice Action::remand_discard
    // -- 0 = keep the hand (X is countered to the graveyard), 1 = discard the hand (X resolves). Never castable on its own
    // (CastableOnItsOwn). Exclusive with every other counter kind (the loader throws).
    bool counter_unless_discards_hand = false;
    // A PITCH alternative cost (Force of Will: "You may pay 1 life and exile a blue card from your hand rather than
    // pay this spell's mana cost."; CR 118.9). pitch_alt_cost_color: the colour of the exiled card ("W" "U" "B" "R"
    // "G"; empty = no pitch cost); _count: how many such cards (this card itself never counts: it is on the stack while
    // the cost is paid, CR 601.2h); _life: the life paid with it (life LOSS, not damage; CR 119.4: payable only with
    // that much life -- an option that would take the caster to 0 is folded out as dominated by pass); _not_your_turn:
    // "If it's not your turn" (the Force of Vigor family). Never combined with another alternative cost (a graveyard
    // cast, CR 118.9a). Read by the duel's counter menus (OpponentResponses); the goldfish rider pays the mana cost.
    std::string pitch_alt_cost_color;
    int pitch_alt_cost_count = 1;
    int pitch_alt_cost_life = 0;
    bool pitch_alt_cost_not_your_turn = false;
    // ---- W1-5 (control decks, 2026-12-24): counter follow-ups -------------------------------------------------------
    // Muddle the Mixture: "Counter target instant or sorcery spell." The card types the targeted SPELL must have (any
    // one of them; CardMatchesTypeName names: "Instant", "Sorcery", "Creature", ...), read off the spell's definition
    // (CR 115.1). Empty = any spell. Read by both counter legality predicates, beside counter_target_spell_exact_mv:
    // CounterRiderCanTarget (the goldfish self-target rider) and OpponentResponses' CounterLegal (the duel menus).
    std::vector<std::string> counter_target_spell_types;
    // Foil: "You may discard an Island card and another card rather than pay this spell's mana cost." A DISCARD pitch
    // (CR 118.9; CR 701.8): the pitched cards are DISCARDED through the shared discard path (DiscardCardFromHand) instead
    // of exiled, pitch_alt_cost_count of them (Foil 2), none of them this card (it is on the stack, CR 601.2h). At least
    // pitch_alt_cost_subtype_count of them must carry pitch_alt_cost_subtype -- a card SUBTYPE ("Island card" = the land
    // subtype, CR 205.3i, never the colour) read off the definition; empty subtype = any cards. A colour requirement, when
    // pitch_alt_cost_color is also set, applies to every pitched card. Armed by pitch_alt_cost_discard (FoW's exile pitch
    // keeps its pitch_alt_cost_color route, byte-identical). WHICH cards: every distinct-name set is its own searched duel
    // option (OpponentResponses PitchSets). Read by the duel's counter menus; the goldfish rider pays the mana cost.
    bool pitch_alt_cost_discard = false;
    std::string pitch_alt_cost_subtype;
    int pitch_alt_cost_subtype_count = 0;
    // W3-EOT: Teferi, Mage of Zhalfir -- "Creature cards you own that aren't on the battlefield have flash." The
    // controller's creature cards pass the instant-timing test (core/FlashGrant.h CreatureHasFlashNow) while this permanent
    // is on the battlefield. Duel-only reader (the responder windows' flash family, OpponentResponses W3-EOT; DuelChannel
    // TricksOf); inert in goldfish (no window on the other side's turn).
    bool creature_cards_you_own_have_flash = false;
    // "This spell can't be countered." (Niv-Mizzet, Parun; Emrakul, the Aeons Torn). A Remand
    // aimed at such a spell still resolves: the counter does nothing (CR 701.5a needs the spell to
    // be countered), the spell stays on the stack and resolves normally, and Remand still draws --
    // a pure cantrip that needs the spell on the stack. Read by the remand rider only.
    bool cant_be_countered = false;

    // Hinata, Dawn-Crowned's static: "Spells you cast cost {1} less to cast for each target."
    // hinata_cost_reducer marks the permanent that grants the reduction (on Hinata herself).
    // discount_targets is the per-spell target count used for the reduction (Hinata's spells
    // each subtract this many from their GENERIC cost, floored at 0); discount_targets_scale_x
    // makes the target count grow with the chosen X (Reality Spasm "untap X target permanents" ->
    // X targets, so a Hinata in play cancels its entire {X}, the ritual). The reduction is
    // applied at every cast-cost finalization site (both EffectiveCost copies for fixed costs +
    // the three X-cost payers), via HinataGenericDiscount, so planner/rollout/executor agree.
    bool hinata_cost_reducer       = false;
    // Board-aware multi-target discount inputs (Layer 2b). The discount = min(cap, available
    // beneficial targets on the board), where cap = discount_max_targets (or the chosen X when
    // discount_targets_scale_x). available = the opponent + your creatures + yourself (if
    // discount_self_safe -- the spell's per-target effect isn't self-lethal: Magma 1dmg / Soulfire
    // small MV = safe; Crackle 5X = NOT) + (every permanent, incl. the opponent's lands, if
    // discount_targets_permanents -- the spell taps/untaps/targets permanents: Magma's "tap two",
    // Reality Spasm's "untap X"). Computed in HinataAvailableTargets / HinataGenericDiscount.
    int  discount_max_targets      = 0;    // fixed cap (Magma 6 = 4 damage + 2 tap; Soulfire large)
    bool discount_targets_scale_x  = false; // cap = chosen X (Crackle up to X, Reality Spasm X)
    bool discount_self_safe        = false; // count yourself as a target (per-target effect non-lethal)
    bool discount_targets_permanents = false; // spell can target permanents (count all, incl. opp lands)

    // Karoo "bounce land" (Izzet Boilerworks: "This land enters tapped. When this land enters,
    // return a land you control to its owner's hand. {T}: Add {U}{R}"). On ETB, return one of
    // the controller's OTHER lands to hand (preferring a tapped one -> no mana lost this turn),
    // modelled by BounceKarooLand at every land-play ETB site. Combined with enters_tapped +
    // produces[U,R] + produces_amount 2. The bounce is the real tempo cost (a future land drop
    // re-plays the returned land) and is modelled so the deck's mana is not over-rated. Gated.
    bool etb_bounce_land = false;

    // Soulfire Eruption (partial): "for each target, exile the top card of your library, then
    // deal damage equal to that card's mana value." Modelled (single target = the opponent's
    // face) as DirectDamage whose damage = the top library card's mana value, exiling that card.
    // The multi-target + "you may play the exiled cards" DIG (Soulfire's real value -- targeting
    // yourself/creatures to draw into the combo) is the deferred Layer-2 item; this captures the
    // clairvoyant face-damage faithfully and under-rates the dig. Gated false.
    bool damage_equals_top_mv = false;

    // Reality Spasm (partial): "Untap X target permanents." On resolution, untap X of the
    // caster's tapped mana sources. With Hinata in play discount_targets_scale_x cancels the
    // {X}, the intended ritual. NOTE the static-pool planner does not yet CHAIN the freed mana
    // into a same-turn cast (the Reality Spasm -> Crackle combo), so in the current model this
    // is rarely productive -- the deferred Layer-2 HinataProvider search item. Gated false.
    bool untap_x_mana_sources = false;
    // Irencrag Feat: a fixed mana-burst RITUAL -- on resolution, add this much mana to the
    // turn-scoped reserve (state.floating_mana) for a same-turn payoff. 0 for non-ritual cards.
    int  ritual_floating_mana = 0;
    // Colour the ritual_floating_mana burst is added in ("R"/"U"/"B"/"G"/"W"/"C"). Empty = WILD
    // (the legacy default -- Irencrag Feat / Reality Spasm, which stay wild to preserve Hinata's
    // byte-identity). The Dragonstorm rituals set "R" so the burst is real RED mana that cannot
    // pay the off-colour {B}/{G} pips of dragons that only arrive via Dragonstorm.
    std::string ritual_float_color;
    // Rite of Flame: "then add {R} for each card named Rite of Flame in each graveyard." When true,
    // the resolution float = ritual_floating_mana + (count of cards with THIS card's name across all
    // graveyards at resolution) -- so a same-turn chain escalates (2,3,4,... as each prior copy hits
    // the graveyard). The planner credits the same escalation via a triangular term in Solve::consider.
    bool ritual_float_gy_self_bonus = false;
    // Desperate Ritual: "Splice onto Arcane {1}{R}." When you cast ONE copy you may reveal + splice k
    // OTHER copies from hand onto it, paying this card's splice cost ({1}{R}, == its own printed cost)
    // per spliced copy and adding their ritual float too -- the spliced copies STAY IN HAND (not cast,
    // not exiled), so they can be spliced again onto another base or hard-cast later the same/a future
    // turn. A search-chosen splice_count k (0..#other splice copies in hand) rides on the Action /
    // StackEntry; every cast path prices the COST as base + k*splice_cost and the FLOAT as (k+1) times
    // the per-copy effect, in lockstep (EffectiveCost / RitualFloatAmount). False = not a splice card
    // -> every non-splice deck is byte-identical.
    bool splice_onto_arcane = false;
    // Splice cost paid PER spliced copy (CR 702.47: an additional cost added to the base spell as it is
    // cast). UNSET defaults to the card's own printed mana cost -- exact for Desperate Ritual, whose
    // splice cost {1}{R} equals its {1}{R} mana cost, so EffectiveCost stays byte-identical. Set this
    // explicitly for any future splice card whose splice cost DIFFERS from its mana cost (the general
    // case, e.g. Glacial Ray, Kodama's Reach) so the (k+1)-copy price is correct rather than assuming
    // splice cost == cast cost.
    std::optional<ManaCost> splice_cost;
    // P19 (control-deck splice package; docs/design/splice-p19.md). All default off -> every existing card is unchanged.
    // NO MANA COST (CR 202.1b / 118.6): DERIVED at load, never read from JSON -- a NONLAND card whose JSON mana_cost is
    // "" can't be cast normally (Evermind; Lotus Bloom and Profane Tutor are suspend-only for the same reason, and
    // CollectActions' hand-cast skip now reads this one flag for all three -- the old "suspend_time_counters > 0 &&
    // MV == 0" test selected exactly those two cards, so the absorb is byte-identical). Tokens and back faces also
    // carry it; none of them is ever a hand card.
    bool no_mana_cost = false;
    // Psychic Puppetry: "You may tap or untap target permanent." (ResolveTapOrUntapTarget, both worlds; the hard
    // cast's pin rides tutor_target "@pup/<target>/<mode>", a spliced part's rides its SplicePart).
    bool tap_or_untap_target_permanent = false;
    // Pyromancer Ascension clause 1: "Whenever you cast an instant or sorcery spell that has the same name as a card in
    // your graveyard, you may put a quest counter on this enchantment." N counters per trigger (1); the "may" is
    // folded TAKE (no cost, no cap, no downside -- the quest_counter_per_attacker precedent). FireOnCastTriggers.
    int  cast_quest_counter_same_name_gy = 0;
    // Pyromancer Ascension clause 2: "Whenever you cast an instant or sorcery spell while this enchantment has N or
    // more quest counters on it, you may copy that spell. You may choose new targets for the copy." N (2); 0 = off.
    // Read BEFORE this cast's own clause-1 counter (CR 603.2: both trigger on the same event). The copy count is a
    // searched cast axis (Action::asc_copies); the copies ride P12's spell_copy_pins (SpellEffects.h
    // AscensionCopyTriggers).
    int  cast_copy_spell_min_quest = 0;

    // --- Lotus Bloom (Suspend 3-{0}; {T},Sacrifice: add 3 mana of ONE chosen color) ---
    // Suspend: the number of time counters the card is exiled with by the {0} suspend action (3 for
    // Lotus Bloom). > 0 gates the WHOLE suspend mechanic (a {0} main-phase action moves the card from
    // hand to Player::suspended_cards with arrive_turn = turn + this; at that upkeep the last time
    // counter is removed and the card is cast off suspend into play). 0 = not suspendable -> every
    // other deck is byte-identical.
    int suspend_time_counters = 0;
    // REBOUND (CR 702.88; Consuming Vapors): a spell cast FROM HAND that resolves is exiled instead of going to the
    // graveyard, as a Player::suspended_cards entry flagged rebound (due at the caster's next upkeep); at that upkeep
    // the caster MAY cast it free (CastOffRebound, both worlds' shared arrival path ProcessSuspendArrivals). Cast /
    // target / decline is a SEARCHED per-arrival upkeep pin (the suspend-burn stream). Countered / fizzled: no rebound.
    bool rebound = false;
    // The SUSPEND COST ("Suspend 2--{G}": Search for Tomorrow). nullopt = {0} (Lotus Bloom), so every
    // existing suspend card is byte-identical: the Suspend action's cost is suspend_cost.value_or({})
    // and the apply sites pay it only when its mana value is > 0 (stranded -> no suspend).
    std::optional<ManaCost> suspend_cost;
    // Sac-for-mana: "{T}, Sacrifice this artifact: Add N mana of any one color." N (3 for Lotus). > 0
    // gates a battlefield-activated ability enumerated as an Action::Kind::SacForMana (one variant per
    // candidate colour): it taps + SACRIFICES the permanent and floats N mana of a SEARCH-CHOSEN single
    // colour into state.floating_mana.<colour> (NOT wild -- wild could illegally pay a multicolour mix).
    // The chosen colour rides on Action::chosen_float_color and resolves via AddChosenColorFloat (the
    // reusable colour-float dimension Apex of Power's "add ten mana of one colour" shares). 0 = not a
    // sac-for-mana source -> byte-identical for every other deck.
    int sac_for_mana_amount = 0;

    // Colour PIN for the sac-for-mana ability above. Empty (the historical default) = "one mana of
    // any colour" (Black Lotus / Lotus Bloom / Treasure), which enumerates a colour fan and is
    // credited as WILD. A non-empty letter means the ability adds THAT mana only -- "C" for an
    // Eldrazi Spawn's "Sacrifice this creature: Add {C}", which pays generic costs but no coloured
    // pip. It collapses the colour fan to one action, pins Action::chosen_float_color at
    // enumeration, and narrows EffectiveProduces on the pay-sac path so the payment solver never
    // spends the Spawn on a {R} or {G} pip. Modelling it as any-colour would materially FLATTER a
    // Spawn-making card in a two-colour deck, which is exactly the comparison this pin protects.
    std::string sac_for_mana_color;

    // The sac-for-mana ability's cost includes {T} AND the source can be a CREATURE (Generator
    // Servant: "{T}, Sacrifice this creature: Add {C}{C}"). Summoning sickness (CR 302.6) then
    // forbids the activation the turn the creature arrives unless it has haste -- CanTapNow, read by
    // the SacForMana enumeration and re-checked at ApplySacForMana (both worlds). The artifact /
    // land sources (Lotus, Treasure, Dwarven Ruins) also tap, but CR 302.6 cannot bind a
    // noncreature, and an Eldrazi Spawn's "Sacrifice this creature" has no {T}; so this stays false
    // for all of them and they are byte-identical.
    bool sac_for_mana_requires_tap = false;

    // Generator Servant's rider: "If any of that mana is spent on a creature spell, it gains haste
    // until end of turn." The floated {C} units are tagged (GameState::floating_haste_c, a SUBSET
    // COUNT of floating_mana.colorless) by ApplySacForMana; a creature SPELL's payment spends one
    // tagged unit on its own cost FIRST (TakeHasteFloatForCreatureSpell, both cast sites) and the
    // creature enters with Permanent::temp_haste. The mana itself is unrestricted, so it pays
    // anything else exactly like plain {C}. Only "C"-pinned sources may set this (the tag counts
    // colourless units). false for every other card -> byte-identical.
    bool sac_for_mana_grants_haste = false;

    // --- Apex of Power ({7}{R}{R}{R} Sorcery: impulse-exile-7 + conditional 10-of-one-colour float) ---
    // "Exile the top seven cards of your library. Until end of turn, you may cast spells from among
    // them." impulse_exile = the number of top cards exiled as STAGED cards (7 for Apex). > 0 gates the
    // whole Apex mechanic (resolution in EffectHandler custom-else + TurnSolver::apply_one custom branch,
    // lockstep). The staged cards are marked m_impulse_no_land so their LANDS are non-playable ("cast
    // SPELLS" only). 0 = not an impulse-exile card -> byte-identical for every other deck.
    int  impulse_exile = 0;
    // Staged exile expires at turn_number (THIS turn only), like Expressive Iteration -- vs
    // turn_number+1 for Light Up the Stage. true for Apex ("Until end of turn").
    bool impulse_expiry_this_turn = false;
    // "If this spell was cast from your hand, add ten mana of any one color." N mana of ONE search-chosen
    // colour (Apex = 10) floated on resolution into state.floating_mana.<colour> (the reusable
    // AddChosenColorFloat dimension Lotus Bloom shares) -- ONLY when cast FROM HAND (StackEntry.cast_from_hand
    // == !m_is_staged; withheld for an Apex cast off another Apex's staged exile). NOT wild (a multicolour
    // float could illegally pay off-colour pips). The colour rides on Action::chosen_float_color (one cast
    // variant per candidate colour, opened to all five under MTG_UNPRUNED(SacColor)). 0 = no float.
    int  impulse_float_amount = 0;

    // Irencrag Feat: "You can cast only one more spell this turn." After this spell resolves, the
    // controller may cast at most this many MORE spells this turn. -1 = no restriction (default).
    // Enforced in Solve::consider (reject a subset with > this many spells ordered AFTER it by
    // CastOrderRank); the provider ranks the restricting ritual as the LAST ritual (just before the
    // payoff) so the only legal shape is ...setup -> Irencrag -> Crackle.
    int  max_casts_after = -1;
    // Forbidden Orchard: "whenever you tap this land for mana, target opponent creates a 1/1 Spirit."
    // Modelled as one opponent 1/1 colourless Spirit per turn the land is in play (assume tapped each
    // turn) -- created at turn start for existing copies + on-play for a freshly-played copy. The
    // Spirits are real opponent creatures -> first-class Soulfire/Crackle/removal targets.
    bool taps_spawn_opp_token = false;

    // ================= Creature Giving (gift-the-opponent drain) =================
    // The deck gives the opponent creatures (Forbidden Orchard above, Hunted Phantasm,
    // Varchild's War-Riders) and drains for each enter (Suture Priest) / death (Massacre
    // Wurm). Every param is 0/false by default -> byte-identical for every other deck.
    //
    // ETB opponent-token gift (Hunted Phantasm: "When this enters, target opponent creates
    // five 1/1 red Goblin creature tokens"). Uses the shared etb_created_token_* spec (a card
    // sets exactly one ETB-token gate, same reuse rule as Lathliss/Mogg). The tokens are real
    // opponent creatures -> they fire the enter-watchers below and feed DotH / Massacre Wurm.
    int  etb_opp_creates_tokens = 0;
    // Enter-watchers ("whenever a creature enters ..."), fired for every creature entering on
    // EITHER side via FireCreatureEnterWatchers (called from the universal enter cascade +
    // the opponent-spawn sites, lockstep executor + rollout):
    //   any_creature_enters_lifegain   -- "another creature enters, you gain N" (Soul Warden,
    //                                     Essence Warden: any controller, excludes itself).
    //   own_creature_enters_lifegain   -- "another creature YOU control enters, gain N"
    //                                     (Suture Priest clause 1; "you may" always taken).
    //   opp_creature_enters_life_loss  -- "a creature an OPPONENT controls enters, that player
    //                                     loses N" (Suture Priest clause 2 -- the drain engine).
    int  any_creature_enters_lifegain  = 0;
    int  own_creature_enters_lifegain  = 0;
    int  opp_creature_enters_life_loss = 0;
    // ---- "Whenever you gain life" watchers (CritterLifegain, 2026-09-08) --------------------
    // Fired by FireLifegainWatchers from the ONE shared GainLife(state, player, amount) hook that
    // every controller-side lifegain site routes through (enter-watchers, ETB lifegain, lifelink
    // combat damage, cast lifegain, gy-exile modes, drain self-gain, charge lifegain, land ETB
    // lifegain, Ajani's +1). ONCE PER LIFE-GAIN EVENT (CR 119.10): each source's gain is its own
    // event -- two Soul Wardens on one creature entering = two events, two lifelink attackers in
    // one combat = two events, a gain of 5 from one source = one event, a gain of 0 = no event.
    //   lifegain_self_counters              -- put N +1/+1 counters on THIS permanent (Ajani's
    //                                          Pridemate, Voice of the Blessed, the Ajani token).
    //   lifegain_self_counters_that_many    -- the AMOUNT form of the line above: a counter for
    //                                          EACH LIFE of the event, not a fixed N (Ageless
    //                                          Entity's "put THAT MANY"). A 10-life Feed the Clan
    //                                          is TEN counters here and ONE on a Pridemate, so the
    //                                          fixed-N int provably cannot express it. Deliberately
    //                                          an INDEPENDENT bool rather than a flag beside
    //                                          lifegain_self_counters, because that int ALONE sets
    //                                          the CritterLifegain archetype signature
    //                                          (SelectDecisionProvider) -- reusing it would hijack
    //                                          SelesnyaLifegain's routing to another deck's
    //                                          provider, the archetype-neutral-param misroute class.
    //   lifegain_each_own_creature_counters -- ... on EACH creature you control (Archangel of Thune).
    //   lifegain_target_own_counter         -- ... on TARGET creature or enchantment you control
    //                                          (Heliod, Sun-Crowned). ONE provider pick
    //                                          (LifegainCounterTarget), not a searched branch;
    //                                          human play picks off the board.
    //   own_creature_dies_lifegain          -- "whenever another creature you control dies, you
    //                                          gain N" (Daxos, Blessed by the Sun's second half),
    //                                          fired from OnCreatureDies via FireCreatureDiesWatchers.
    int  lifegain_self_counters              = 0;
    bool lifegain_self_counters_that_many    = false;
    //   counter_threshold_flying_vigilance  -- "As long as this creature has N or more +1/+1
    //                                          counters on it, it has flying and vigilance"
    //   counter_threshold_indestructible    -- same shape, indestructible at N (Voice of the
    //                                          Blessed: 4 / 10). Layer-6 keyword grants toggled
    //                                          on the permanent's Card copy at the two counter
    //                                          chokepoints (AddPlusCounters / AnnihilateCounters)
    //                                          -- RefreshCounterThresholdKeywords -- so the
    //                                          attack-tap, the lethal-damage SBA and the viewer
    //                                          all read the live keyword. 0 = no such clause.
    int  counter_threshold_flying_vigilance  = 0;
    int  counter_threshold_indestructible    = 0;
    int  lifegain_each_own_creature_counters = 0;
    //   lifegain_each_own_creature_counters_that_many
    //                                       -- the AMOUNT form of the int above: a counter for
    //                                          EACH LIFE of the event on each creature you control
    //                                          (Nykthos Paragon's "put THAT MANY +1/+1 counters on
    //                                          each creature you control"). Exactly the
    //                                          lifegain_self_counters_that_many split, for exactly
    //                                          the same TWO reasons. (1) ROUTING: the int above
    //                                          ALONE sets the CritterLifegain archetype signature
    //                                          in DetectDecisionProvider, so setting it on a
    //                                          Selesnya elf-ramp card would hijack that deck to
    //                                          another deck's provider -- the archetype-neutral-
    //                                          param misroute class, pinned as a tripwire in
    //                                          test/unit/test_pirates_provider.cpp. (2) The int=1
    //                                          sentinel would MISLEAD (1 reads as "one counter"
    //                                          while meaning "the amount gained") and that int is
    //                                          also consumed by the greedy leaf's valuation
    //                                          arithmetic. A card sets ONE of the two, never both.
    //   lifegain_counters_once_each_turn     -- "Do this only once each turn" on the team-counter
    //                                          clause above (Nykthos Paragon). PER PERMANENT, not
    //                                          per name: four copies each get one use, which is
    //                                          why the deck runs four. Tracked on
    //                                          Permanent::lifegain_counters_used_this_turn and
    //                                          reset at BOTH turn-boundary sites, exactly
    //                                          colored_cast_lifegain_used_this_turn. Two rulings
    //                                          shape it: DECLINING does not consume the use, and
    //                                          once a copy HAS been used it no longer TRIGGERS at
    //                                          all. The "you may" is a provider pick
    //                                          (LifegainCountersSpendCount) decided once per
    //                                          life-gain EVENT, plus a `lifegain_counters` viewer
    //                                          decision -- never a searched per-event branch.
    bool lifegain_each_own_creature_counters_that_many = false;
    bool lifegain_counters_once_each_turn              = false;
    //   lifegain_counters_subtypes          -- subtype OR-filter on the RECIPIENTS of the line
    //                                          above. EMPTY = every creature you control, so
    //                                          Archangel of Thune is byte-identical to before this
    //                                          field existed; ["Angel"] narrows it to Angels (Lyra,
    //                                          Archangel of Dawn). Filters the RECIPIENTS, where
    //                                          enters_watch_subtypes filters the ENTERING creature.
    std::vector<std::string> lifegain_counters_subtypes;
    bool lifegain_target_own_counter         = false;
    int  own_creature_dies_lifegain          = 0;
    // ---- Prevent Damage (2026-09-27): the damage-event / lifegain-replacement family ------------
    // Every one of these is ARMED only in a game whose deck carries one of them
    // (GameState::dmg_events_armed, stamped in GoldFishRunner::StampDeckTraits), so a deck without
    // them keeps its raw `life -=` pain and its un-replaced GainLife byte-for-byte. See
    // src/core/DamageEvents.h for the event model.
    //   noncreature_damage_lifegain        -- Tamanoa: "Whenever a noncreature source you control
    //                                         deals damage, you gain that much life." ONE trigger
    //                                         per damage EVENT for the event's TOTAL (every
    //                                         recipient), one per Tamanoa.
    //   land_tap_damage_each_player        -- Manabarbs: "Whenever a player taps a land for mana,
    //                                         Manabarbs deals N damage to that player." One event
    //                                         per land tap per Manabarbs.
    //   prevent_noncombat_to_self_gain     -- Purity: "If noncombat damage would be dealt to you,
    //                                         prevent that damage. You gain life equal to the damage
    //                                         prevented this way." A replacement (no stack).
    //   lifegain_multiplier                -- Rhox Faithmender: "If you would gain life, you gain
    //                                         twice that much life instead." 1 = none; two copies
    //                                         multiply (x4).
    //   lifegain_plus                      -- Bilbo, Birthday Celebrant: "If you would gain life,
    //                                         you gain that much life plus 1 instead." Applied
    //                                         BEFORE the multiplier (the affected player orders the
    //                                         replacements, CR 616.1, and (a+1)*2 > a*2+1).
    //   lifegain_target_opp_loses_that_much -- Vito, Thorn of the Dusk Rose: "Whenever you gain
    //                                         life, target opponent loses that much life."
    //   lifegain_each_opp_loses            -- Dina, Soul Steeper: "Whenever you gain life, each
    //                                         opponent loses N life." Per EVENT, not per point.
    bool noncreature_damage_lifegain         = false;
    int  land_tap_damage_each_player         = 0;
    bool prevent_noncombat_to_self_gain      = false;
    int  lifegain_multiplier                 = 1;
    // W1-4: Alhammarret's Archive -- "If you would draw a card except the first one you draw in each of your draw
    // steps, draw two cards instead" (DrawDoublersOf / AttemptDrawDoubledChain in HandEntry.h; HandEntryReason::Draw
    // only). Clause 1 is lifegain_multiplier 2, which also arms dmg_events_armed, the doubler's gate.
    bool draw_doubler = false;
    int  lifegain_plus                       = 0;
    bool lifegain_target_opp_loses_that_much = false;
    int  lifegain_each_opp_loses             = 0;
    // ---- Prevent Damage phase I2 (2026-09-27): the deck's spells ------------------------------
    //   on_cast_trigger_any_mv             -- Spellshock: "Whenever a player casts a spell, this
    //                                         enchantment deals 2 damage to that player." The
    //                                         Eidolon trigger with NO mana-value cap: the loader
    //                                         widens on_cast_trigger_max_mv to CardParams::kOnCastAnyMv, so
    //                                         every existing reader of the Eidolon pair (the cast
    //                                         trigger, the subset self-damage bill) sees it.
    //   ping_all_cost / ping_all_amount    -- Pyrohemia: "{R}: This enchantment deals 1 damage to
    //                                         each creature and each player." A repeatable, {T}-less
    //                                         permanent ability (PermAbilityMode::PingAll); EACH
    //                                         activation is its own damage event.
    //   endstep_sac_if_no_creatures        -- Pyrohemia: "At the beginning of the end step, if no
    //                                         creatures are on the battlefield, sacrifice this
    //                                         enchantment." Any creature -- the opponent's spawns
    //                                         count (PerformEndStepNoCreatureSacrifice).
    //   x_damage_each_creature_and_player  -- Rolling Earthquake: "deals X damage to each creature
    //                                         without horsemanship and each player." ONE damage
    //                                         event; X is a searched axis (XCandidates).
    //   tutor_max_mv_is_lands              -- Beseech the Queen: "a card with mana value less than
    //                                         or equal to the number of lands you control." Read
    //                                         at RESOLUTION (TutorLandCapOk); enumeration offers
    //                                         the cap one land higher when the land drop is open.
    //   shuffles_self_into_library_on_resolve -- Green Sun's Zenith: "Shuffle Green Sun's Zenith
    //                                         into its owner's library." Only the RESOLVED spell --
    //                                         deliberately NOT graveyard_replace_shuffle_library,
    //                                         which is a replacement from ANY zone (a discard too).
    bool on_cast_trigger_any_mv                 = false;
    std::optional<ManaCost> ping_all_cost;
    int  ping_all_amount                        = 0;
    bool endstep_sac_if_no_creatures            = false;
    // Abiding Grace: "At the beginning of your end step, choose one -- * You gain 1 life. * Return
    // target creature card with mana value 1 from your graveyard to the battlefield."
    //   endstep_modal_lifegain      -- mode 1's life amount (0 = no such trigger).
    //   endstep_modal_reanimate_mv  -- mode 2's EXACT mana value filter; -1 = absent (MV 0 is a real
    //                                  value, so 0 cannot be the sentinel). The trigger exists iff this
    //                                  is >= 0 (HasEndStepGraceTrigger). Resolved by the SHARED
    //                                  PerformEndStepAbidingGrace (GameEngine::EndStep + the rollout's
    //                                  SimulateEndAndStartNextTurn); mode + target are the searched
    //                                  Plan::grace_choice axis.
    int  endstep_modal_lifegain                 = 0;
    int  endstep_modal_reanimate_mv             = -1;
    // Emeria, the Sky Ruin: "At the beginning of your upkeep, if you control seven or more Plains, you
    // may return target creature card from your graveyard to the battlefield."
    //   upkeep_gy_reanimate                 -- the trigger exists (HasUpkeepGyReanimate).
    //   upkeep_gy_reanimate_land_subtype    -- the intervening-if counts LANDS you control with this
    //                                          subtype ("Plains": basic or not; Emeria is not one).
    //   upkeep_gy_reanimate_land_threshold  -- ...at least this many (0 = no condition). CR 603.4:
    //                                          checked when the upkeep begins AND at resolution.
    //   upkeep_gy_reanimate_may             -- "you may": declining is a real (searched) option.
    // Resolved by the SHARED PerformUpkeepGyReanimate (GameEngine::UpkeepTail + the rollout's
    // SimulateEndAndStartNextTurn); WHICH card (or decline) is the searched next-upkeep axis
    // Plan::upkeep_gy_reanimate_choice -> GameState::scripted_upkeep_gy_reanimate.
    bool upkeep_gy_reanimate                    = false;
    std::string upkeep_gy_reanimate_land_subtype;
    int  upkeep_gy_reanimate_land_threshold     = 0;
    bool upkeep_gy_reanimate_may                = false;
    bool x_damage_each_creature_and_player      = false;
    bool tutor_max_mv_is_lands                  = false;
    bool shuffles_self_into_library_on_resolve  = false;
    // ---- Prevent Damage phase I3 (2026-09-27): the deck's creatures + sideboard -----------------
    //   team_pump_grants_lifelink          -- Vito: "{3}{B}{B}: Creatures you control gain lifelink
    //                                         until end of turn." Rides team_pump_cost (power 0) and
    //                                         Action::Kind::ActivatePump mode 2, exactly like Valiant
    //                                         Knight's double strike (see team_pump_grants_double_
    //                                         strike for why not a PermAbilityMode): temp_lifelink on
    //                                         every creature we control AT RESOLUTION (CR 611.2c);
    //                                         keyword-only, so K is capped at 1 (idempotent).
    //   sac_outlet_self_pump_power_from_victim -- Dina: "{1}, Sacrifice another creature: Dina gets
    //                                         +X/+0 until end of turn, where X is the sacrificed
    //                                         creature's power." Rides the sac_creature_outlet
    //                                         machinery; X = the victim's LAST-KNOWN power (Scryfall
    //                                         ruling), read before the erase.
    //   etb_destroy_nonartifact_nonblack   -- Shriekmaw: "When this creature enters, destroy target
    //                                         nonartifact, nonblack creature." MANDATORY target
    //                                         (CR 603.3d) on EITHER side; removed if none is legal.
    //   etb_destroy_artifact_enchantment_land -- Acidic Slime: "destroy target artifact,
    //                                         enchantment, or land." MANDATORY, either side (the
    //                                         goldfish opponent controls none, so it hits OURS).
    //   etb_return_gy_to_hand              -- Timeless Witness: "return target card from your
    //                                         graveyard to your hand." MANDATORY when the graveyard
    //                                         is non-empty; the pick is a searched plan variant on
    //                                         the cast path (Action::tutor_target).
    //   eternalize_cost                    -- Timeless Witness: "{5}{G}{G}, Exile this card from
    //                                         your graveyard: Create a token that's a copy of it,
    //                                         except it's a 4/4 black Zombie ... with no mana cost.
    //                                         Eternalize only as a sorcery." (Action::Eternalize)
    //   transmute_cost                     -- Dimir House Guard: "{1}{B}{B}, Discard this card:
    //                                         Search your library for a card with the same mana
    //                                         value as this card, reveal it, put it into your hand,
    //                                         then shuffle. Transmute only as a sorcery."
    //                                         (Action::Transmute; the found card = tutor_target)
    //   life_gated_put_creatures_cost / activate_min_life -- Bilbo: "{2}{W}{B}{G}, {T}, Exile
    //                                         Bilbo: Search your library for any number of creature
    //                                         cards, put them onto the battlefield, then shuffle.
    //                                         Activate only if you have 111 or more life."
    //                                         (PermAbilityMode::LifeGatedPutCreatures)
    bool team_pump_grants_lifelink              = false;
    bool sac_outlet_self_pump_power_from_victim = false;
    bool etb_destroy_nonartifact_nonblack       = false;
    bool etb_destroy_artifact_enchantment_land  = false;
    // Foundation Breaker: "When this creature enters, you MAY destroy target artifact or enchantment."
    // The OPTIONAL twin of the mandatory pair above (same legal set over BOTH sides, minus lands):
    // ResolveEtbDestroyOptional takes DecisionProvider::EtbOptionalDestroyTargetPick (default: an
    // opponent's artifact/enchantment, else decline -- destroying one of our own with no leave/death
    // payoff is dominated by declining), the human picks from the full legal set or declines. Also
    // widens the evoke enumeration gate (TurnSolver CollectActions): an evoked creature's whole value
    // is its enter, so the evoke cast is offered whenever the deck watches creature entries or an
    // opponent target exists. false = inert.
    bool etb_destroy_artifact_enchantment_optional = false;
    // White Orchid Phantom: "When this creature enters, destroy up to one target nonbasic land. Its
    // controller may search their library for a basic land card, put it onto the battlefield tapped,
    // then shuffle." Legal set = every NONBASIC land on BOTH sides (the passive opponent's 0-3
    // "Opponent Nonbasic Land" placeholders and our own). ResolveEtbDestroyNonbasicLandOptional: an
    // OWN target rides the cast's / Vial put's searched pin (Action::tutor_target, one variant per
    // distinct own nonbasic name, TurnSolver's White Orchid post-pass); unpinned = the provider's fold
    // (DecisionProvider::EtbOptionalNonbasicLandDestroyPick: an opponent's, else none). Our destroyed
    // land -> the shared PerformLandSearch (basic, tapped, optional; the pick is a land_search_pins
    // ordinal); the opponent's -> an "Opponent Basic Land" placeholder enters tapped. false = inert.
    bool etb_destroy_nonbasic_land_optional     = false;
    bool etb_return_gy_to_hand                  = false;
    // Gorgons: Pharika's Mender -- "you may return target creature or enchantment card from your graveyard to your
    // hand." Two narrowings of etb_return_gy_to_hand (both default inert, so the Witnesses are byte-identical):
    //   etb_return_gy_type_mask -- the CardType bits (Card::Bit) a legal target must carry, read off the card's
    //     DEFINITION; parsed from the `etb_return_gy_types` name list; 0 = any card (the Witness behaviour).
    //   etb_return_gy_optional  -- "you MAY": a searched DECLINE (kGyReturnDeclineTarget pin, one more cast
    //     variant in TurnSolver's Witness post-pass; the human dig chooser's "take nothing").
    std::uint32_t etb_return_gy_type_mask       = 0;
    bool etb_return_gy_optional                 = false;
    // Forge Anew: "When this enchantment enters, return target Equipment card from your graveyard to
    // the battlefield." MANDATORY when our graveyard holds an Equipment card (no "up to", CR 603.3d);
    // the pick is a searched cast variant per distinct graveyard Equipment NAME (Action::tutor_target,
    // the Timeless Witness shape); resolved by ResolveEtbReturnGyEquipment (SpellEffects.h).
    bool etb_return_equipment_from_gy           = false;
    std::optional<ManaCost> eternalize_cost;
    // UNEARTH (CR 702.84a; Hellspark Elemental): "{cost}: Return this card from your graveyard to the
    // battlefield. It gains haste. Exile it at the beginning of the next end step or if it would leave
    // the battlefield. Unearth only as a sorcery." An ACTIVATED ability of the graveyard card (never a
    // cast): Action::Kind::Unearth, one action per graveyard copy (interchangeable copies folded to a
    // canonical prefix), applied by the shared ApplyUnearth (SpellEffects.h) in both worlds. The returned
    // permanent carries Permanent::unearthed: swept to exile at the beginning of the end step
    // (PerformEndStepUnearthExiles) and exiled INSTEAD on every other departure -- a CR 614 replacement
    // routed through every leave site (UnearthExileInstead / UnearthExileDeferred, SpellEffects.h:
    // sacrifice, destroy, the lethal-damage / toughness-0 SBAs, the legend rule, sweeps, bounce).
    // Unset (nullopt) for every other card.
    std::optional<ManaCost> unearth_cost;
    // Dread Wanderer: graveyard activated return, without unearth's haste/exile.
    // A nonnegative hand limit is checked when the action is activated.
    std::optional<ManaCost> gy_self_return_battlefield_cost;
    int gy_self_return_hand_max = -1;
    // Cemetery Reaper: tap to exile a creature card from either graveyard and
    // create a 2/2 black Zombie under the activator's control.
    std::optional<ManaCost> gy_exile_creature_zombie_cost;
    // Gravecrawler: self-cast permission from graveyard while controlling a
    // creature of this subtype. Unlike Lurrus, the permission is repeatable.
    std::string gy_self_cast_requires_control_subtype;
    // CHAMPION (CR 702.72; Nova Chaser "Champion an Elemental"): "When this enters, sacrifice it unless you
    // exile another <subtype> you control. When this leaves the battlefield, that card returns to the
    // battlefield under its owner's control." The subtype is read LIVE (PermCountsAsSubtype: a Metallic
    // Mimic that chose it counts, tokens count). WHICH permanent is exiled -- or declining, which
    // sacrifices the champion -- is SEARCHED: one CastFromHand / PutFromHandAbility variant per distinct
    // candidate (identity-folded, ChampionFoldKey) plus a decline, the pick riding Action::enchant_target
    // into the shared ResolveChampionEtb (FireOwnEtbTriggers) through g_champion_pin. The exiled card is
    // parked with an m_staged_expiry marker (kChampionExileBase) linked to the champion's m_number and
    // returns as a NEW object from FireLeavesBattlefieldTriggers. Empty for every other card.
    std::string champion_subtype;
    // THUNDERKIN AWAKENER (Red Elementals, 2026-11-14): "Whenever this creature attacks, choose target
    // <subtype> creature card in your graveyard with toughness less than this creature's toughness. Return
    // that card to the battlefield tapped and attacking. Sacrifice it at the beginning of the next end
    // step." attack_trigger_reanimate = the trigger exists (one per DECLARED attacking copy, CR 508.1m);
    // _subtype = the printed creature subtype the card must have (empty = any creature card);
    // _toughness_lt_self = the printed toughness must be LESS than the source's LIVE toughness (lords,
    // counters; checked when the trigger goes on the stack AND on resolution, CR 608.2b); _sac_end_step =
    // the returned OBJECT carries Permanent::sac_at_end_step (the delayed sacrifice keys on the object).
    // WHICH card is SEARCHED (Plan::attack_reanimate_choice -> GameState::scripted_attack_reanimate, a rank
    // per trigger ordinal into AttackReanimateOptions); the shared FireAttackReanimate runs in both combat
    // worlds and the attack projection. All default off for every other card.
    bool        attack_trigger_reanimate                 = false;
    std::string attack_trigger_reanimate_subtype;
    bool        attack_trigger_reanimate_toughness_lt_self = false;
    bool        attack_trigger_reanimate_sac_end_step    = false;
    std::optional<ManaCost> transmute_cost;
    std::optional<ManaCost> life_gated_put_creatures_cost;
    int  activate_min_life                      = 0;
    // NOT a cards.json field: set only on the SYNTHESIZED search params ApplyTransmute builds
    // ("a card with the same mana value as this card"), read by TutorNumericFilterOk. -1 = none.
    int  tutor_exact_mv                         = -1;
    // ---- Ocelot Pride: end-step token trigger + ASCEND (the city's blessing) ----------------
    // "At the beginning of your end step, if you gained life this turn, create a 1/1 white Cat
    //  creature token. Then if you have the city's blessing, for each token you control that
    //  entered this turn, create a token that's a copy of it."
    //   endstep_lifegain_tokens    -- how many tokens the trigger makes (N>0 arms the whole
    //                                 clause). The intervening-if reads Player::life_gained_this_turn
    //                                 (CR 603.4) -- ">0", never the amount, so ONE 13-life turn and
    //                                 one 1-life turn are the same to it.
    //   endstep_token_power/_toughness/_color/_subtypes -- the token's printed stats. The token
    //                                 enters through CreateToken -> FireEtbWatchers, so it is a
    //                                 creature ENTERING: in this deck each one feeds Soul Warden /
    //                                 Soul's Attendant / Auriok Champion / Daxos, i.e. it is not a
    //                                 body, it is N more life-gain EVENTS.
    //   endstep_token_ascend_copy  -- the city's-blessing half. Read ON RESOLUTION, after the
    //                                 token above is created, over every token you control that
    //                                 ENTERED THIS TURN (Permanent::is_token && entered_this_turn) --
    //                                 which is why a second copy's trigger doubles the first's
    //                                 output. The source set is SNAPSHOT before any copy is made,
    //                                 so the copies never feed back into it (they are created
    //                                 simultaneously as one resolution).
    int  endstep_lifegain_tokens     = 0;
    //   endstep_lifegain_threshold -- the MINIMUM life gained this turn the intervening-if
    //                                 demands. Default 1 IS Ocelot Pride's ">0" reading, so every
    //                                 prior card is byte-identical. Resplendent Angel sets 5
    //                                 ("if you gained 5 OR MORE life this turn"). The counter is
    //                                 CUMULATIVE across every life-gain event of the turn --
    //                                 Player::life_gained_this_turn sums amounts and is never
    //                                 reduced by life loss -- so Bishop of Wings' 4 plus Seraph
    //                                 Sanctuary's 1 arms it across TWO separate events; no single
    //                                 5-life event is required. Compared PER CARD inside the
    //                                 trigger loop, against a value snapshotted BEFORE any token
    //                                 is created (CR 603.4: the condition is checked as the
    //                                 ability would go on the stack, and the Angel this trigger
    //                                 makes is itself worth 4+ life off each Bishop -- that life
    //                                 must not retroactively arm a copy whose condition failed).
    int  endstep_lifegain_threshold  = 1;
    //   endstep_tokens_unconditional -- drop the "if you gained life this turn" intervening-if
    //                                 entirely, turning this family from the Ocelot Pride /
    //                                 Resplendent Angel shape into a plain "at the beginning of
    //                                 your end step, create a token" trigger (Brightcap Badger).
    //                                 The threshold above is clamped to a minimum of 1, so 0 does
    //                                 NOT express this -- an explicit flag is the only way, and it
    //                                 keeps every existing card's behaviour byte-identical.
    bool endstep_tokens_unconditional = false;
    int  endstep_token_power         = 0;
    int  endstep_token_toughness     = 0;
    std::string              endstep_token_color;
    std::vector<std::string> endstep_token_subtypes;
    //   endstep_token_keywords     -- printed keywords on the created token (Resplendent Angel's
    //                                 4/4 Angel has flying AND vigilance). Empty = the historical
    //                                 keywordless token. Carried rather than dropped as inert
    //                                 because Serra the Benevolent's +2 pumps "creatures you
    //                                 control with FLYING", so a keyword-less token would silently
    //                                 miss that anthem.
    std::vector<std::string> endstep_token_keywords;
    bool endstep_token_ascend_copy   = false;
    //   endstep_tokens_equal_descend -- the COUNT is dynamic (The Mycotyrant: "create X 1/1 black
    //                                 Fungus creature tokens ... where X is the number of times you
    //                                 descended this turn"). Every other card in this family has a
    //                                 FIXED N in endstep_lifegain_tokens; this one reads
    //                                 DescendedThisTurn(state, controller) at resolution instead, so
    //                                 the card leaves endstep_lifegain_tokens at 0 and X may legally
    //                                 be 0 (the trigger still goes on the stack -- there is no
    //                                 intervening-if, so this param pairs with
    //                                 endstep_tokens_unconditional).
    //
    //   X = 0 IS WHY THERE IS A SHARED PREDICATE. Three sites used to test
    //   `endstep_lifegain_tokens > 0` as "does this card have an end-step token trigger at all":
    //   the trigger-collection gate in PerformEndStepLifegainTokens, that function's creation loop
    //   bound, and GoldFishRunner's deck_has_unconditional_endstep_tokens stamp. A card whose count
    //   is dynamic answers 0 to all three and would never fire, never be collected, and never arm
    //   the stamp that keeps the hoisted lifegain early-out from swallowing it. All three now go
    //   through HasEndStepTokenTrigger / EndStepTokenCount (SpellEffects.h) so they cannot disagree
    //   -- the same half-fix shape as the SecondMainUnproductive gate that nearly un-fixed the
    //   Mycoloth main-2 pin.
    bool endstep_tokens_equal_descend = false;
    // ASCEND (CR 702.131): "If you control ten or more permanents, you get the city's blessing for
    // the rest of the game." A per-PLAYER designation (Player::has_city_blessing), not a permanent
    // state -- once gained it NEVER goes away, so losing the ascend permanent or dropping below ten
    // does not take it back. CR 702.131b makes it a STATE TRIGGER, so it is checked wherever the
    // count can RISE (the universal enter cascade + the shared land drop -- entering is the only way
    // to control more permanents) plus both turn-start resyncs as a backstop. Checking on the rise
    // is what makes a momentary peak count: an Orzhov Basilica that enters as your tenth permanent
    // and then bounces a land back to hand still grants the blessing.
    bool ascend = false;
    // Massacre Wurm ETB: "creatures your opponents control get -2/-2 until end of turn",
    // collapsed to "destroy each opponent creature with toughness - damage <= N at ETB"
    // (equivalent in goldfish: opp creatures never block/attack/get buffs, and the power
    // reduction on survivors is inert). Each kill fires FireOppCreatureDies.
    int  etb_opp_creatures_debuff = 0;
    // Massacre Wurm clause 2: "whenever a creature an opponent controls dies, that player
    // loses N". Summed over all watchers at every opponent-creature death site.
    int  opp_dies_life_loss = 0;
    // Varchild's War-Riders cumulative upkeep ("Have an opponent create a 1/1 red Survivor
    // token" per age counter). Modelled as ALWAYS PAID (weakly dominant vs the passive
    // opponent: the tokens only feed our drains/DotH and the body is kept): at each of the
    // controller's upkeeps, +1 Permanent::age_counters, then the OPPONENT creates
    // age_counters tokens using the shared upkeep_token_* spec. Pay-vs-sacrifice is a
    // disclosed auto-decision, not a surfaced choice.
    bool cumulative_upkeep_opp_token = false;
    // P21: Braid of Fire ("Cumulative upkeep--Add {R}."): the OTHER cumulative-upkeep payload. Colour letters from
    // WUBRGC, one unit of EACH letter per age counter ("R" = one {R} per counter), added to the active player's
    // floating pool when the upkeep is paid. Paying only adds mana (no mana burn; a sacrifice only loses future
    // mana), so it is always paid -- a sound dominance fold, never a surfaced choice. The mana exists only inside the
    // upkeep STEP: the own-upkeep instant window (ai/UpkeepWindow.h) can spend it, then the pool empties (CR 500.4).
    // Run by the shared cumulative-upkeep loop (PerformUpkeepCumulativeGifts, both worlds). Empty = not this payload;
    // a card carries at most one of this and cumulative_upkeep_opp_token (loader check).
    std::string cumulative_upkeep_add_mana;
    // Defense of the Heart: "At the beginning of your upkeep, if an opponent controls three
    // or more creatures, sacrifice this enchantment, search your library for up to two
    // creature cards, put those cards onto the battlefield, then shuffle."
    //   upkeep_sac_tutor_creatures -- max creature cards put (2); 0 = not this mechanic.
    //   upkeep_sac_tutor_opp_min   -- the intervening-if threshold (3).
    // WHICH creatures (and their enter ORDER) = DecisionProvider::SacTutorPutList (default:
    // closed-form immediate-drain maximisation, token-makers enter before sweepers), with a
    // human-play chooser override.
    int  upkeep_sac_tutor_creatures = 0;
    int  upkeep_sac_tutor_opp_min   = 0;
    // Crop Rotation: "search your library for a land card, put it onto the battlefield"
    // (with the existing sacrifice_land additional cost). Resolved by
    // PerformLandTutorToBattlefield through EnterLand (the fetched land resolves its own
    // shock/enters-tapped choice; a fetched Forbidden Orchard spawns its Spirit on entry,
    // mirroring the on-play hook). Target = the searched tutor axis (tutor_types [Land]).
    bool tutor_land_to_battlefield = false;

    // ---- LAND SEARCH (the land-search cluster, 2026-10-15; src/core/LandSearch.h) -----------------
    // "Search your library for up to N [basic] land card(s) [that share a land type], put them onto
    // the battlefield [tapped] [and/or into your hand], then shuffle." ONE resolution helper
    // (PerformLandSearch) and ONE pick generator (LandSearchPicks) serve every source; the params
    // below only describe the SEARCH, and the three `*_on_*` / activation fields say WHERE it fires.
    // Every field is inert at its default, so every card without them is byte-identical.
    //   count            "up to N" lands (0 = no land search at all -- the master gate).
    //   basic_only       "basic land card(s)": the Basic SUPERTYPE off the DEFINITION
    //                    (IsBasicLandCard), never the basic_land template.
    //   share_land_type  every pick shares at least one land subtype (Myriad Landscape).
    //   to_hand          how many of the picks go to HAND; the rest go to the battlefield, and a lone
    //                    find goes to the battlefield (Cultivate's ruling).
    //   tapped           battlefield entries are FORCED tapped (EnterLand's LandEntryTap::ForcedTapped:
    //                    the land's own enters-tapped / shock rule is not consulted -- no life is paid).
    //   optional         "you MAY search" (Primeval Titan): only the HUMAN is offered the decline.
    //   subtype          "a <Subtype> card" (Nature's Lore, Skyshroud Claim: "Forest card(s)"): only a library
    //                    land with that land subtype is a legal find -- a Stomping Ground qualifies, a
    //                    Mountain does not. JSON "land_search_subtype"; held as the interned SubtypeRegistry
    //                    id (kNone = no filter), resolved at load.
    int  land_search_count            = 0;
    bool land_search_basic_only       = false;
    bool land_search_share_land_type  = false;
    int  land_search_to_hand          = 0;
    bool land_search_tapped           = false;
    bool land_search_optional         = false;
    bool land_search_allow_partial    = false;
    std::uint16_t land_search_subtype_id = 0;
    // WHERE it fires. on_resolve: an instant/sorcery's resolution (Rampant Growth, Search for
    // Tomorrow -- also off suspend -- Cultivate). on_enter_or_attack: ONE printed trigger with two
    // fire sites (Primeval Titan): FireOwnEtbTriggers and FireAttackLandSearch (declare-attackers,
    // before damage, both worlds).
    bool land_search_on_resolve          = false;
    bool land_search_on_enter_or_attack  = false;
    // for_removal_controller: a creature REMOVAL's resolution, where the searcher is the removed
    // creature's CONTROLLER, not the caster (Path to Exile: "Its controller may search their library
    // for a basic land card, put that card onto the battlefield tapped, then shuffle"). Fires in the
    // removal template's exile/graveyard branch (ResolveCreatureRemovalAt, SpellEffects.h -- both
    // worlds) only when that controller is the caster; the passive opponent's search is a no-op
    // (PROVISIONAL, see Path's bracket note). Also opens the removal's SELF-target cast variants.
    // NOT land_search_on_resolve: that fires for the CASTER at every resolution, whatever the target.
    bool land_search_for_removal_controller = false;
    // ---- "WHEN THIS ENTERS, YOU MAY SEARCH YOUR LIBRARY FOR ANY NUMBER OF LAND CARDS, EXILE THEM, THEN
    // SHUFFLE. IF YOU DO, THIS CREATURE HAS BASE POWER AND BASE TOUGHNESS EACH EQUAL TO THE NUMBER OF CARDS
    // EXILED THIS WAY" (Trench Gorger; Sea Creatures I6, 2026-11-17) ----------------------------------------
    // A different search from land_search_count (exile, any number, a layer-7b base SET), so the two never share
    // a card (the loader throws). Resolved in BOTH worlds by ONE body, PerformExileLibraryLands (LandSearch.h),
    // from the universal own-ETB cascade (FireOwnEtbTriggersBody, beside Primeval Titan's ETB). WHICH lands is
    // the in-plan land-search pin over ExileLibraryLandsMenu (kLandSearchPinMask = the searched DECLINE: no
    // search, no shuffle, it stays at its printed base). The base it sets lives on the permanent's Card and is
    // dropped when the card leaves the battlefield (RevealedCard, CR 400.7). false -> byte-identical.
    bool etb_exile_library_lands_set_base_pt = false;
    // An ACTIVATED land search on a permanent (Evolving Wilds, Terramorphic Expanse, Myriad Landscape,
    // Khalni Heart Expedition). The cost arms it: "" = an all-zero ManaCost (the Wellwisher {T}-only
    // precedent), "{2}" = Myriad. taps -> PermAbilityMode::SacLandSearch ({T} in the cost);
    // remove_quest > 0 -> PermAbilityMode::QuestSacLandSearch (remove N quest counters, no {T}).
    // sacrifice_self: "Sacrifice this" is part of the cost (paid before the search, CR 602.2).
    std::optional<ManaCost> land_search_activation_cost;
    bool land_search_activation_taps             = false;
    int  land_search_activation_remove_quest     = 0;
    bool land_search_activation_sacrifice_self   = false;
    int  land_search_activation_life_cost         = 0; // fetchlands: pay life as activation cost
    // A battlefield-model fetchland whose battlefield HOLD exists for a HUMAN only (Misty Rainforest, Sea Creatures
    // I1 2026-11-16; USER: "We don't need the hold option for those decks or for this deck." "(in searched)" "The
    // viewer can keep it."). Autonomous play (HumanPlayActive() false) resolves it through the LEGACY immediate
    // route at every life total -- FetchCandidates + FetchSearchCandidates + PerformFetch at the land drop, never
    // held, never the <= 3-life hold -- exactly as before it had activation data (LegacyImmediateOutsideMill).
    bool fetch_hold_human_only                    = false;

    // Expressive Iteration: "look at the top 3; 1 to hand, 1 to bottom, 1 exiled & playable THIS
    // turn." Resolved by ResolveExpressiveIteration (NOT the normal draw/scry path). A DrawSpell so
    // the existing draw-breakpoint re-solve lets the staged (this-turn-only) card be played.
    bool expressive_iteration = false;
    // Magma Opus: a non-draw spell that ALSO draws on resolution ("draw two cards"). Drawn to
    // hand in both cast paths (executor + rollout) -- deterministic, lockstep. 0 = no draw rider.
    int  cast_draw = 0;
    // Needle Drop: "deals N damage to ANY TARGET THAT WAS DEALT DAMAGE THIS TURN". A target restriction
    // (CR 601.2c / 608.2b), not a cost: a player is legal only when GameState::player_dealt_damage_this_turn
    // is set for them (DAMAGE -- combat or noncombat -- never bare life loss); a creature only when it has
    // damage marked (Permanent::damage > 0, cleared at cleanup). With no legal target the spell cannot be
    // cast: both apply worlds refuse it before paying (DamagedTargetCastLegal), FixedBurnCandidates filters
    // the cast-time pin list (the viewer's `target` decision reads the same list), and the free-cast walks
    // read FreeCastHasLegalTargets. Instant: post-combat legality (combat damage) is why
    // GoldFishRunner::DeckUsesSecondMain detects it.
    bool target_dealt_damage_this_turn = false;
    // Careful Study / Faithless Looting: draw, then discard this many hand cards. The
    // existing post-draw hand-choice fan (`put_back_from_hand`) searches which cards;
    // resolution sends them through the discard hook instead of back to the library.
    int  post_draw_discard = 0;
    // Flow of Knowledge (W1-3): "Draw a card for each Island you control" -- the draw count is the caster's lands
    // with this subtype AT RESOLUTION (SpellDrawCount). `draw` stays 0, so fixed-draw readers do not credit it; the
    // put-back / discard fan sizes off SpellDrawUpperBound (the count now + the plan's land drop).
    std::string draw_per_controlled_land_subtype;
    bool enters_with_gy_creature_counters = false; // Golgari Grave-Troll
    int  return_up_to_gy_lands = 0; // Life from the Loam
    // Flashback: alternative cost when cast from the graveyard; that cast is exiled
    // whenever it leaves the stack. A hand cast still uses the printed cost and graveyard.
    std::optional<ManaCost> flashback_cost;

    // --- Auras (attach-to-creature enchantments; Bogles / hexproof-auras deck) ---
    // An Aura is an Enchantment that, when cast, targets a creature and enters attached to it,
    // granting the enchanted creature a P/T bonus and/or keyword. is_aura routes resolution to the
    // attach path (EffectHandler / TurnSolver apply_one), and its grant is applied to the enchanted
    // creature at every combat site via AuraBonusFor (SpellEffects.h). The enchant TARGET is a SEARCH
    // decision (Action/StackEntry::enchant_target, one plan variant per legal creature), because which
    // creature carries the auras changes the clock (summoning sickness + a Kor Spiritdancer's per-aura
    // self-buff). false => not an aura (every other deck byte-identical).
    bool is_aura = false;
    int  aura_power_bonus = 0;   // flat +P granted to the enchanted creature (Rancor +2, Daybreak +3)
    int  aura_tough_bonus = 0;   // flat +T (stored but currently INERT vs the passive goldfish opponent
                                 // -- nothing damages our creatures; kept for future life-total fidelity)
    // P14: "ENCHANT PLAYER" AURAS (CR 303.4a / 702.5a; control decks 2026-12-24: Curse of Death's Hold, Curse of
    // Misfortunes, Overwhelming Splendor, Paradox Haze). An Aura whose enchant target is a PLAYER. DELIBERATELY NOT
    // is_aura: every is_aura reader (LegalEnchantTargets, AuraBonusFor, the host walks, the Bogles injectors) is a
    // creature / land HOST reader and must never see one. The rules-level "is this an Aura" question (Opalescence's
    // "non-Aura", the control lock's Aura exemption) asks IsAuraDef below, which covers both. The cast targets a
    // player -- a SEARCHED cast variant per player (Action::player_target, 0 = the caster, 1 = the opponent; the
    // enumeration's post-pass, TurnSolver.cpp, ordered by DecisionProvider::EnchantPlayerOpponentFirst) -- and the
    // permanent records it in Permanent::chosen_player (see the note there). false => not this mechanic.
    bool enchant_player = false;
    // "Creatures enchanted player controls get +P/+T" (Curse of Death's Hold: -1/-1). A layer-7c static, summed per
    // CONTROLLER over every enchant_player Aura attached to that player (PlayerCursePT, SpellEffects.h) inside
    // ComputeLordBonus, so every combat / eval / SBA reader sees it. Negative values are why the toughness SBA's
    // "a static bonus is never negative" fast path is widened under GameState::deck_has_player_auras.
    int  curse_enchanted_player_creatures_power     = 0;
    int  curse_enchanted_player_creatures_toughness = 0;
    // Curse of Misfortunes: "At the beginning of your upkeep, you may search your library for a Curse card that
    // doesn't have the same name as a Curse attached to enchanted player, put it onto the battlefield attached to that
    // player, then shuffle." The put is a SEARCHED upkeep choice (decline, or one distinct eligible Curse name) riding
    // the Defense of the Heart boundary axis (GameState::scripted_doth_put ordinals after the sac-tutors';
    // PerformUpkeepCursePuts, SpellEffects.h; menu = DecisionProvider::UpkeepCursePutOptions). Stamps
    // GameState::deck_has_sac_tutor (the axis's gate).
    bool upkeep_put_curse_attached_same_player = false;
    // Overwhelming Splendor, clause 2: "Creatures enchanted player controls lose all abilities and have base power
    // and toughness 1/1." HOOK FOR P15 (layers 6 / 7b): parsed and stamped here; NOT YET APPLIED -- P15's
    // RefreshTypeStatics pass reads PlayerHasCreatureHumilityCurse(state, controller) (SpellEffects.h) for a creature's
    // controller and treats it like Humility for that creature only.
    bool curse_enchanted_player_creatures_humility = false;
    // Overwhelming Splendor, clause 3: "Enchanted player can't activate abilities that aren't mana abilities or
    // loyalty abilities." HOOK FOR P16 (the single ActivationBlocked predicate): parsed here; NOT YET APPLIED -- P16's
    // ActivationBlocked adds the player branch PlayerActivationLocked(state, activator) (SpellEffects.h).
    bool curse_enchanted_player_activation_lock = false;
    // Paradox Haze: "At the beginning of enchanted player's first upkeep each turn, that player gets an additional
    // upkeep step after this step." HOOK FOR P17 (the additional upkeep STEP): parsed here; NOT YET APPLIED -- P17's
    // upkeep loop runs 1 + ExtraUpkeepStepsFor(state, active) steps (SpellEffects.h), snapshotted at the start of the
    // first upkeep. The value is the number of extra steps one copy grants (1).
    int  extra_upkeep_steps_for_enchanted_player = 0;
    // ---- P26: THE ENCHANTED-PLAYER UPKEEP (EPU) SET + THE CURSE DRAW HOOK (Esper Curse Control, 2026-12-25) ---------
    // "At the beginning of ENCHANTED PLAYER'S upkeep, ..." -- triggers of an enchant_player Aura that fire on the upkeep
    // of the player it is attached to, whoever controls the Aura. Resolved by PerformEnchantedPlayerUpkeepCurses
    // (SpellEffects.h) at the passive opponent's notional upkeep (both worlds' opponent_turn), at the active player's
    // own upkeep (PerformUpkeepSacTutor, both worlds) and in every Paradox Haze additional upkeep step; in a duel each
    // resolves in exactly ONE process (EpuResolvesHere). Every default is 0/false: no existing card sets any of them.
    // Curse of Thirst: "this Aura deals damage to that player equal to the number of Curses attached to them".
    bool upkeep_enchanted_player_damage_per_curse = false;
    // Cruel Reality: "that player sacrifices a creature or planeswalker of their choice. If the player can't, they lose
    // N life" (N = 5). The victim is the ENCHANTED player's choice: searched on the upkeep axis when that player is the
    // active (searching) side, the opponent model (DecisionProvider::OpponentEdictVictimOrder) at a notional upkeep.
    int  upkeep_enchanted_player_edict_else_lose_life = 0;
    // 8 Rack R8-R: the PLAYER-KEYED UPKEEP triggers (PKU) of permanents that are not Auras, resolved by the P26 walk
    // (PerformEnchantedPlayerUpkeepCurses). THE RACK: "As The Rack enters, choose an opponent. At the beginning of the
    // chosen player's upkeep, The Rack deals X damage to that player, where X is 3 minus the number of cards in their
    // hand." -> N (X = N - hand; the choice rides Permanent::chosen_player via etb_choose_player). SHRIEKING AFFLICTION:
    // "At the beginning of each opponent's upkeep, if that player has one or fewer cards in hand, they lose 3 life." ->
    // the hand threshold (-1 = off; 0 is a legal threshold) and the life lost.
    int  upkeep_chosen_player_damage_hand_deficit = 0;
    int  upkeep_each_opponent_lose_life_hand_at_most = -1;
    int  upkeep_each_opponent_lose_life_amount = 0;
    // Curse of Surveillance: "any number of target players other than that player each draw cards equal to the number
    // of Curses attached to that player". Two-player: the Aura's controller draws N or declines -- the CONTROLLER's
    // searched choice, on the upkeep axis ordinals taken at the opponent's upkeep (GameState::doth_opp_upkeep_ord).
    bool upkeep_others_draw_per_curse = false;
    // Curse of Unbinding: "that player reveals cards from the top of their library until they reveal a creature card. Put
    // that card onto the battlefield under your control. That player puts the rest of the revealed cards into their
    // graveyard." Owner = the enchanted player, controller = the Aura's controller. GOLDFISH half only: the duel steal
    // needs the W3-CC control-change message (DEFERRED; the duel's EPU scope skips it, see EpuResolvesHere).
    bool upkeep_enchanted_player_reveal_until_creature_steal = false;
    // Curse of Fool's Wisdom: "Whenever enchanted player draws a card, they lose N life and you gain N life" (N = 2).
    // cursedraw::OnActualDraw (DrawCap.h) at every ACTUAL-draw chokepoint, keyed on the drawer. Deals the passive
    // opponent a library (GoldFishRunner DeckTouchesOpponentZones), or it never draws.
    int  curse_enchanted_player_draw_drain = 0;
    // ---- P17: OWN-UPKEEP TRIGGERS (Blue Lifegain; resolved by PerformP17UpkeepTriggers, SpellEffects.h, inside the
    // shared upkeep pass in BOTH worlds, again in every additional upkeep step; their searched decisions ride the
    // Defense of the Heart upkeep axis). Every default is 0/false: no existing card sets any of them.
    // Ivory Tower (1 / 4) and Venser's Journal (1 / 0): "At the beginning of your upkeep, you gain X life, where X is
    // [per x] (the number of cards in your hand minus OFFSET)" -- one life-gain EVENT per copy, X read on resolution
    // from the real hand (staged cards excluded), X <= 0 = no event (CR 119.10).
    int  upkeep_lifegain_per_hand_card = 0;
    int  upkeep_lifegain_hand_offset   = 0;
    // Land Tax: "At the beginning of your upkeep, if an opponent controls more lands than you, you may search your
    // library for up to N basic land cards, reveal them, put them into your hand, then shuffle." N (3). A param of
    // its own, NOT land_search_count: that key is read as a cast / ETB / fetch search by many provider heuristics.
    int  upkeep_land_tax_basics = 0;
    // The One Ring: "At the beginning of your upkeep, you lose 1 life for each burden counter on The One Ring."
    // Burden counters ride Permanent::charge_counters (a per-kind counter field: proliferate adds one of each kind
    // present, which is a burden counter on the Ring; the Vial charge loop is gated on upkeep_adds_charge).
    bool upkeep_life_loss_per_burden = false;
    // The One Ring: "{T}: Put a burden counter on The One Ring, then draw a card for each burden counter on The One
    // Ring." Modifies the PermAbilityMode::TapDraw resolution of a tap_draw_cost source (cost {0}).
    bool tap_draw_burden = false;
    // The One Ring: "When The One Ring enters, if you cast it, you gain protection from everything until your next
    // turn." Parsed; NOT modelled (no player-level protection exists; goldfish-inert -- nothing damages or targets us
    // -- and the duel half is deferred, see the card's oracle bracket).
    bool etb_cast_player_protection_everything = false;
    // Well of Lost Dreams: "Whenever you gain life, you may pay {X}, where X is less than or equal to the amount of
    // life you gained. If you do, draw X cards." Fired for the P17 upkeep gains (a searched X per event per Well);
    // NOT for gains outside the upkeep yet (see the card's oracle bracket).
    bool lifegain_pay_x_draw = false;
    // Lifelink grant (MODELED, per user 2026-07-22: life-total decks are coming). When true the enchanted
    // creature has lifelink -- combat damage it deals also gains its controller that much life (applied at
    // the combat sites). Daybreak Coronet, Armadillo Cloak ("deals damage -> gain that much life"), Spirit
    // Link. Every OTHER aura keyword (trample/flying/vigilance/reach/hexproof/protection/umbra armor) is
    // provably INERT vs the passive opponent and is NOT modeled (disclosed Stage 6a). First strike IS
    // modelled since 2026-10-18 (aura_grants_first_strike below; the CR 510.4 damage-step split).
    bool aura_grants_lifelink = false;
    // First-strike grant (Vampires 2026-10-18, with the CR 510.4 two-step combat damage model): the
    // enchanted creature has first strike (Hyena Umbra, Indrik Umbra, Ethereal Armor, Daybreak
    // Coronet). Read only by CreatureHasFirstStrike, i.e. by the damage-step split -- see
    // grants_first_strike above for when that is observable.
    bool aura_grants_first_strike = false;
    // Dynamic P/T scaling: the aura's grant grows with a board count. aura_scale_kind selects WHICH count
    // multiplies aura_scale_power/tough:
    //   "enchantments"            +N per enchantment you control, INCLUDING this aura (Ethereal Armor: 1/1)
    //   "other_enchantments"      +N per OTHER enchantment on the battlefield, any controller (Ancestral
    //                             Mask: 2/2; goldfish opp controls none -> = other enchantments you control)
    //   "artifacts_enchantments"  +N per artifact and/or enchantment you control, incl. this aura (All That
    //                             Glitters: 1/1)
    // Empty => flat aura (no scaling). Computed in AuraBonusFor / CountAuraScaleUnits.
    std::string aura_scale_kind;
    int  aura_scale_power = 0;   // per-unit +P for the scaling term
    int  aura_scale_tough = 0;   // per-unit +T for the scaling term
    // Casting restriction on WHICH creature may be enchanted (CR 601.2c legality, enforced in
    // LegalEnchantTargets so an aura with no legal target is uncastable and stays in hand):
    //   "another_aura"  Daybreak Coronet: the creature must ALREADY have another Aura attached
    //   "modified"      Lion Umbra: the creature must be MODIFIED (has an Aura you control, Equipment,
    //                   or a +1/+1 counter). No equipment in this deck; = has an aura or a +1/+1 counter.
    // Empty => any creature you control is a legal target.
    std::string aura_enchant_requires;
    // Almost Perfect: "Enchanted creature has base power and toughness 9/10". A LAYER-7b base SET
    // (CR 613.4b), not a +N/+N: AuraBonusFor returns the delta (set - (printed + CDA base)) once,
    // so every 7c modifier (other auras, counters, pumps, lords) still stacks on top -- Somberwald
    // Sage + Almost Perfect + Eldrazi Conscription = 19/20. The delta can be NEGATIVE (a host whose
    // base exceeds 9) and is not clamped. -1 = no base-set (0 is a legal set value).
    int  aura_set_base_power     = -1;
    int  aura_set_base_toughness = -1;
    // Steel of the Godhead: "As long as enchanted creature is white, it gets +1/+1 and has lifelink.
    // As long as enchanted creature is blue, it gets +1/+1 and can't be blocked." A COLOUR-CONDITIONAL
    // grant, one entry per printed condition, each read off the HOST's current colour (a battlefield
    // Permanent carries its real colour mask) inside AuraBonusFor (P/T) and CreatureHasLifelink (the
    // lifelink half) -- so a white-and-blue host (Bruna, Linvala) gets +2/+2 and both riders, a green
    // dork nothing. "can't be blocked" is carried for fidelity and read nowhere: the goldfish opponent
    // never blocks (the flying / trample precedent). Empty => no conditional grant (every other
    // card byte-identical).
    struct AuraColorBonus
    {
        Color color      = Color::Colorless;
        int   power      = 0;
        int   toughness  = 0;
        bool  lifelink   = false;
        bool  unblockable = false;
    };
    std::vector<AuraColorBonus> aura_color_bonuses;
    // Colossification: "When this Aura enters, tap enchanted creature." A mandatory ETB, resolved by
    // the shared ResolveAuraEnterTapHost right AFTER aura_attached_to is set, at EVERY aura-ENTER
    // site (cast executor + rollout, Bruna's put, Arcanum Wings' swap) -- CR 603.6a, a put fires it
    // just like a cast. Re-attaching an Aura already on the battlefield is not an enter (no tap).
    bool aura_etb_tap_host = false;
    // Internal (never read from JSON): set on the synthesized "<name> (Bestowed)" aura face. An
    // unattached bestowed Aura becomes a creature (CR 702.103e) instead of going to the graveyard,
    // so the CR 704.5m orphaned-Aura sweep skips it (it keeps the historical inert-orphan model).
    bool aura_is_bestow_face = false;
    // Arcanum Wings: "Aura swap {2}{U} ({2}{U}: Exchange this Aura with an Aura card in your hand.)"
    // Action::Kind::AuraSwap (main phase) + the in-combat swap pin (Plan::combat_aura_swap ->
    // GameState::scripted_combat_aura_swap), both resolved by the shared ApplyAuraSwap. The hand
    // Aura is PUT (not cast, does not target -- CR 303.4f), so shroud does not stop it.
    // nullopt = no aura swap (every other card byte-identical).
    std::optional<ManaCost> aura_swap_cost;
    // Bruna, Light of Alabaster: "Whenever Bruna attacks ..., you may attach to it any number of
    // Auras on the battlefield and you may put onto the battlefield attached to it any number of
    // Aura cards that could enchant it from your graveyard and/or hand." Resolved at declare-
    // attackers (after attack pumps, before damage) in BOTH worlds by FireAttackGatherAuras. WHICH
    // Auras is a SEARCHED subset (Plan::bruna_gather_choice -> GameState::scripted_bruna_gather);
    // the provider's BrunaGatherCandidates is the only narrower. Also the Bruna provider-routing
    // signature (DetectDecisionProvider).
    bool attack_gather_auras = false;

    // --- Kor Spiritdancer ---
    // "This creature gets +N/+N for each Aura attached to it." Applied to THIS permanent in AuraBonusFor
    // (per aura whose aura_attached_to == this creature's m_number). Kor: 2/2. 0 => no self-buff.
    int  aura_self_buff_power = 0;
    int  aura_self_buff_tough = 0;
    // "Whenever you cast an Aura spell, you may draw a card." Fired in FireOnCastTriggers when the cast
    // card is_aura, once per such permanent controlled. Drawn to hand (deterministic top-of-library,
    // lockstep in executor + rollout); NO same-turn re-solve (the drawn card is a resource for later
    // turns -- conservative, avoids an fd-diverge re-solve; disclosed 6a). false => no trigger.
    bool draw_on_aura_cast = false;
    // Sram, Senior Edificer: "Whenever you cast an Aura, Equipment, or Vehicle spell, draw a card."
    // Same site as draw_on_aura_cast above, but matched on the cast card's PRINTED SUBTYPE rather
    // than on a param, so all three printed arms are real code (the Vehicle arm fires the day a
    // Vehicle is implemented; none exists today). Three things differ from Kor Spiritdancer:
    //   * it is ON CAST, not on enter -- it must NOT fire for an Equipment PUT onto the battlefield
    //     (Stoneforge / the attack-dig put); that is Puresteel's draw_on_equipment_etb;
    //   * the draw is MANDATORY -- there is no "may" -- so nothing is auto-resolved and there is no
    //     viewer decision to surface;
    //   * it is gated on "whenever YOU cast" (watcher controller == active player).
    // Empty => inert => every other deck byte-identical.
    std::vector<std::string> draw_on_cast_subtypes;
    // Enchantress's Presence: "Whenever you cast an enchantment spell, draw a card." The Sram shape
    // (same FireOnCastTriggers site, same "whenever YOU cast", MANDATORY draw, no viewer decision) but
    // matched on the cast card's printed CARD TYPE rather than a subtype -- so an Aura (Utopia Sprawl,
    // Wild Growth) counts because its type line has Enchantment, and an instant/sorcery never does. It
    // reads the SPELL's own printed types (the stack object), so a static that changes PERMANENTS'
    // types (Enchanted Evening, Opalescence) never makes a non-enchantment spell count. Drawn through
    // TrickDraw (a real CR-121 draw: counted, logged, deck-out flagged). Site 10 (the put-in-hand
    // breakpoint) fans the cast exactly as for Sram (CastDrawWatcherMatches is the one predicate both
    // the effect and the site-10 clause read). Empty => inert => every other deck byte-identical.
    std::vector<std::string> draw_on_cast_types;

    // --- Light-Paws, Emperor's Voice ---
    // "Whenever an Aura you control enters, if you cast it, search your library for an Aura card with mana
    // value <= that Aura and with a different name than each Aura you control, put it onto the battlefield
    // attached to Light-Paws, then shuffle." Fired when an Aura YOU CAST resolves (not for the auras
    // Light-Paws itself puts into play -- the "if you cast it" intervening-if bounds the chain to one fetch
    // per cast aura). The fetched aura enters attached to THIS permanent. WHICH aura is a heuristic pick
    // (PerformLightPawsAttach: max power contribution; disclosed 6a as a heuristic-narrowed target, like a
    // cascade target) -- a future search-decision candidate. false => no trigger.
    bool aura_cast_tutor_attach = false;

    // ================= Niv-Mizzet draw/damage loop (NivMizzetCombo, 2026-10-17) =================
    // The combo is "every draw pings, every ping by the right creature draws". Two trigger families,
    // resolved by ONE shared iterative loop (ResolveDrawTriggers / OnCreatureDealtDamageToOpponent,
    // core/SpellEffects.h) that both worlds call, gated per GAME on GameState::deck_has_draw_ping.
    //
    // "Whenever you draw a card, this deals N damage to any target" (Niv-Mizzet, the Firemind; Niv-
    // Mizzet, Parun). One trigger PER CARD DRAWN by the controller, resolved after the effect that drew
    // finishes (CR 603.3 -- a Brainstorm's put-back / Ponder's reorder come first). "Any target" is
    // folded to the opponent's FACE (the etb_damage_any / Pashalik Mons precedent: in the goldfish
    // nothing else is worth hitting, and the face hit is what a Curiosity/Lookout on this creature
    // needs). 0 = no draw trigger -> byte-identical.
    int  draw_trigger_damage = 0;
    // "Whenever a player casts an instant or sorcery spell, you draw N cards" (Niv-Mizzet, Parun).
    // Fired from FireOnCastTriggers (both worlds), so a COPY never triggers it (CR 707.10 -- copies are
    // not cast). Mandatory: a draw from an empty library sets player_lost_on_draw. 0 = inert.
    int  cast_trigger_instant_sorcery_draw = 0;
    // Curiosity: "Enchant creature. Whenever enchanted creature deals damage to an opponent, you may
    // draw a card." An Aura (is_aura) whose HOST carries the trigger; the Aura's controller draws. One
    // trigger per damage EVENT (a Niv ping, one combat-damage step), never per point. The "may" is a
    // PROVISIONAL dominance fold: draw iff the library is non-empty (see OnCreatureDealtDamageToOpponent).
    bool aura_damage_trigger_draw = false;
    // Tandem Lookout: soulbond (the `soulbond` pairing below) + "As long as this is paired with another
    // creature, each of those creatures has 'Whenever this creature deals damage to an opponent, draw
    // a card.'" Granted to BOTH halves of the live pair; MANDATORY draw (a draw from an empty library
    // loses), stopped the instant the opponent has lost.
    bool soulbond_damage_trigger_draw = false;

    // ================= Goblins tribal (mono-red aggro/sacrifice) =================
    // Every field below is gated (0/false/empty = inert) so decks that don't run Goblins
    // stay byte-identical. See docs/design/analysis-goblins.md for the per-card mapping.

    // Subtype cost reducer (Goblin Warchief: "Goblin spells you cast cost {1} less"). A
    // permanent you control whose reduces_spell_subtype matches a SUBTYPE of the spell being
    // cast reduces that spell's GENERIC cost by 1, floored at 0, stacking per copy. The subtype
    // twin of reduces_spell_color (which keys on colour pips); matching scans def.card.m_subtypes
    // like affinity_for_subtype. Empty = not a reducer.
    std::string reduces_spell_subtype;

    // Stonybrook Banneret discounts Merfolk OR Wizard spells once per copy.
    // A spell with both subtypes still receives only one reduction.
    std::string reduces_spell_subtype_also;

    // How much GENERIC one matching reducer takes off (Goblin Warchief 1; Dragonspeaker Shaman
    // and Urza's Incubator both read "cost {2} less to cast" -> 2). Still floored at 0 and still
    // stacks per copy, so this only scales the per-reducer step. Defaults to 1 = the shipped
    // Warchief behaviour, so every existing deck is byte-identical.
    int reduces_spell_subtype_amount = 1;

    // Urza's Incubator: "CREATURE spells of the chosen type cost {2} less" -- the reduction
    // applies ONLY to creature spells. Dragonspeaker Shaman ("Dragon SPELLS you cast") leaves
    // this false and discounts any spell carrying the subtype. Inert for Warchief (false).
    //
    bool reduces_spell_subtype_creature_only = false;

    // Patrician Geist: "Spells you cast from your graveyard cost {N} less to cast." Per permanent you
    // control carrying it (stacks per copy), GENERIC only, floored at 0 (CR 601.2f), applied to EVERY
    // graveyard cast -- flashback, retrace, a Lurrus-style permission cast -- inside the shared
    // GraveyardCastSpellCost (ManaPayment.cpp), so the enumeration, the rollout apply and the executor
    // price it identically. A Geist cast / Vial-put earlier in the same plan is credited per subset by
    // TurnSolver's SameTurnReducer* (gy_cast). Deliberately NOT reduces_spell_subtype: that param is a
    // Goblins signature term and a different effect. 0 = inert.
    int reduces_graveyard_cast_generic = 0;

    // "As this permanent enters, choose a creature type" (Urza's Incubator). When true the reducer's
    // subtype is NOT the printed reduces_spell_subtype (which stays empty) but the type chosen at
    // ETB and carried on Permanent::chosen_subtype_id -- so the card is generic and works in ANY
    // tribal deck (Dragons picks Dragon, a Slivers deck picks Sliver) instead of being hard-coded.
    // The choice is made by the shared DominantCreatureSubtypeId: the creature subtype with the most
    // cards across the controller's zones, i.e. what the deck is actually built around. false =
    // a printed-subtype reducer (Goblin Warchief / Dragonspeaker Shaman) -> byte-identical.
    bool chooses_creature_type = false;
    // Type choice without a spell-cost discount (Three Tree City).
    bool choose_type_on_enter = false;
    // P13: Semblance Anvil: "Spells you cast that share a card type with the exiled card cost {N} less to cast."
    // N generic per permanent you control carrying it, against the CARD TYPES of the card its imprint exiled
    // (Permanent::lens_imprinted_land, the shared per-permanent imprint name; Land never counts -- the imprint is
    // a nonland card). Applied in EffectiveSpellCostImpl's reducer walk under the one floor (CR 601.2f). One of
    // the spell-cost reducer predicates below (ReducesSpellByImprint). 0 = not a reducer (every other card).
    int imprint_reduces_shared_type = 0;
    // Baral, Chief of Compliance: "Instant and sorcery spells you cast cost {1} less to cast." The spell-cost reducer
    // predicate family's clause (5) (ReducesSpellByCardType): a mask of Card::Bit(CardType) parsed from the JSON list
    // `reduces_spell_types` (["Instant", "Sorcery"]); each permanent you control carrying it takes
    // max(1, reduces_spell_type_amount) GENERIC off each spell you cast whose printed card types intersect the mask
    // (Land never counts), summed under the walk's one floor with clauses (1) (2) (4) (CR 601.2f). 0 = not a reducer.
    std::uint32_t reduces_spell_type_mask = 0;
    int reduces_spell_type_amount = 1;   // read only when the mask is set (the DragonsProvider default-1 trap)
    // Baral, Chief of Compliance: "Whenever a spell or ability you control counters a spell, you may draw a card. If you
    // do, discard a card." DUEL: fired at the one site every duel counter lands through (exch::Exchange::FinishResolve,
    // the counter block: not when the counter fizzles, not when a tax is paid / Perplex's hand discarded, never for a
    // counter of an ABILITY) as a follow-up choice node of the counter's controller -- decline (the "may") or the
    // trigger, which draws and then discards a SEARCHED card (opresp::CounterLootFollowUps). GOLDFISH: deferred (the
    // self-target counter rider does not fire it; see the card's bracket note). false = every other card.
    bool counters_spell_may_loot = false;
    // Herald's Horn: "At the beginning of your upkeep, look at the top card of your library. If it's a
    // creature card of the chosen type, you may reveal it and put it into your hand." The chosen type is
    // this permanent's chosen_subtype_id (chooses_creature_type). Resolved by PerformUpkeepHornReveal at both
    // upkeep sites (GameEngine::UpkeepTail and the rollout's SimulateEndAndStartNextTurn, lockstep). The
    // "may" is FOLDED to take where provably dominant (HornTakeFoldHolds) and otherwise SEARCHED
    // (GameState::scripted_upkeep_horn, Plan::upkeep_horn_choice -- a BoundaryFan digit).
    bool upkeep_look_top_chosen_type_to_hand = false;
    // Delver of Secrets // Insectile Aberration (Delver Counterspell, 2026-12-28): "At the beginning of your upkeep,
    // look at the top card of your library. You may reveal that card. If an instant or sorcery card is revealed this
    // way, transform this creature." On the FRONT face:
    //   upkeep_reveal_transform_types     -- the card types (any one, CardMatchesTypeName) of a revealed top card
    //                                        that transform it ({"Instant", "Sorcery"});
    //   upkeep_reveal_transform_back_name -- the BACK face's DB entry the permanent swaps to IN PLACE (same object:
    //                                        number, counters, damage, tapped / attacking / summoning-sick status,
    //                                        not an entering -- CR 701.28, 712.8). The back entry carries
    //                                        transform_front_name (the card it is in every other zone, CR 712.8a).
    // Both set = the trigger is armed. Resolved by PerformUpkeepRevealTransform (SpellEffects.h) at both upkeep sites
    // (GameEngine::UpkeepTail and the rollout's SimulateEndAndStartNextTurn, lockstep) and in each Paradox Haze
    // additional upkeep step. The "may reveal" is a FOLD (no searched digit): a non-instant/sorcery top is never
    // revealed (its only effect is information), an instant/sorcery top always is (the stated dominance in that
    // function's comment); the human is asked through the dig chooser. Deliberately NOT transform_back_name: that
    // arms Bloodline Keeper's ACTIVATED transform (PermAbilityMode::TransformSelf, deck_has_transform).
    std::vector<std::string> upkeep_reveal_transform_types;
    std::string              upkeep_reveal_transform_back_name;

    // ---- "As this creature enters, choose a creature type. This creature is the chosen type in
    // addition to its other types." (Metallic Mimic, Adaptive Automaton) -- 2026-09-26, Pirates.
    // DELIBERATELY SEPARATE from chooses_creature_type: that flag also means "subtype cost reducer"
    // at ~10 pricing sites (ManaPayment / TurnSolver / DecisionProviders), so reusing it would hand
    // Mimic a phantom {1} discount on every Pirate. Any of the three params below makes the card
    // choose a type at the universal enter cascade (FireEtbWatchers) via the shared
    // DominantCreatureSubtypeId -> Permanent::chosen_subtype_id (see ChoosesCreatureTypeOnEnter).
    //
    // chosen_type_added_to_self: the chosen id is APPENDED to the BATTLEFIELD permanent's own
    // card.m_subtypes (never the printed definition), so every CardHasSubtype(perm.card, ...) reader
    // -- lords, the Piledriver attack count, enters_watch_subtypes watchers -- sees it in executor
    // AND rollout, while hand/library cards (read via ZoneCard / printed defs) keep only their
    // printed Shapeshifter / Construct type (CR 205: the choice exists only on the battlefield).
    bool chosen_type_added_to_self = false;
    // Metallic Mimic: "Each OTHER creature you control of the chosen type enters with an additional
    // N +1/+1 counter(s)." A CR 614 replacement applied in FireEtbWatchers' as-enters counter block
    // (below the entrant's own type choice, above the enter-trigger watchers). NOT Giada's
    // other_subtype_enters_counters_* -- that param is the Angels routing signature.
    int  other_chosen_subtype_enters_counters = 0;
    // Adaptive Automaton: a lord_effect whose match set is THIS permanent's chosen_subtype_id instead
    // of the static subtypes_affected list (ComputeLordBonus::process_lord).
    bool lord_affects_chosen_subtype = false;

    // ---- "As long as you control N or more artifacts, this creature gets +P/+T [and has haste]"
    // (Goblin Tomb Raider, N=1). A conditional STATIC self-buff (CR 611.3), continuously checked:
    // P/T in ComputeLordBonus beside Serra Ascendant's life_threshold_pump; haste in CanAttackFull /
    // CanTapNow via HasConditionalSelfHaste. Deliberately NOT a printed Haste keyword (that would be
    // unconditional). 0 threshold = off -> byte-identical for every other card.
    int  static_artifact_threshold = 0;
    int  static_artifact_power     = 0;
    int  static_artifact_tough     = 0;
    bool static_artifact_haste     = false;

    // ---- "Whenever you cast your Nth spell each turn, ..." (Malcolm, the Eyes: N=2, investigate).
    // Fired in FireOnCastTriggers when GameState::spells_cast_this_turn == nth_spell_trigger_n (the
    // counter is incremented before the trigger at every cast site). nth_spell_investigate = Clues
    // created (CreateClueTokens, the "Clue Token" def). 0 = off.
    int  nth_spell_trigger_n   = 0;
    int  nth_spell_investigate = 0;

    // ETB fixed-token creation ("When THIS creature enters, create N 1/1 red Goblin tokens" —
    // Mogg War Marshal 1, Siege-Gang Commander 3). > 0 fires at THIS permanent's own ETB, using
    // the shared etb_created_token_power/toughness/subtypes spec (Lathliss). A card sets exactly
    // one ETB-token gate, so reusing that spec never conflicts with etb_other_subtype_creates_tokens.
    int etb_self_creates_tokens = 0;

    // ETB single-target burn ("When THIS enters, it deals N damage to any target" — Twinshot
    // Sniper 2). Collapses to the opponent's face vs a passive goldfish (optimal). > 0 gates it.
    int etb_damage_any = 0;
    // Ravenous Chupacabra: "When this creature enters, destroy target creature an opponent
    // controls." The ETB analogue of destroy_target_creature (Terror); pick = largest opponent
    // creature via the shared DestroyLargestOppCreature helper. Fires in any game whose index
    // draws a spawn pattern (GoldFishRunner::PopulateOpponentSpawns, 8 of every 10 -- USER
    // correction 2026-09-05: an earlier note claimed it could never fire in Melira Pod); payoff
    // stays ~0 because spawns never attack or block, so it carries no eval credit -- implemented
    // faithfully + reusable rather than stubbed.
    bool etb_destroy_opp_creature = false;
    // Abominable Treefolk: "When this creature enters, tap target creature an opponent controls.
    // That creature doesn't untap during its controller's next untap step." The tap half is the
    // Chupacabra shape with tapped=true instead of destruction (largest opponent creature via the
    // shared pick; fires in the 8-of-10 spawn game indices). Payoff is provably 0 -- no engine
    // path reads an OPPONENT permanent's tapped state (every `tapped` read is gated on
    // controller_index == active) -- so it carries no eval credit; implemented faithfully +
    // human-surfaceable rather than stubbed. The don't-untap rider is NOT modelled: the passive
    // opponent never takes a turn, so it has no untap step to skip (bracket-noted on the entry).
    bool etb_tap_opp_creature = false;
    // Skateboard: "When this Equipment enters, tap target permanent." MANDATORY and targeted, and
    // unlike etb_tap_opp_creature above the legal set is EVERY permanent on BOTH sides (CR 603.3d)
    // -- the Shriekmaw / Acidic Slime shape, which is why it needs its own param rather than
    // reusing the opponent-creature one (that would silently do nothing in the game indices with
    // no spawn, and could never express the own-side half of the legal set at all).
    // The PAYOFF is provably 0 (no engine path reads an OPPONENT permanent's tapped state), but the
    // TARGETING is NOT inert: our own untapped lands are legal targets and tapping one is a real
    // mana loss. So the auto-pick is a DOMINANCE LADDER, not a value heuristic -- an opponent
    // permanent if one exists, else the SOURCE ITSELF, which is a provable no-op (it has no {T}
    // ability, produces no mana, equip reads no tapped state since equipping is not a {T} cost, and
    // metalcraft's artifact count ignores tapped). The source is always on the battlefield when the
    // cascade runs, so a zero-cost legal target always exists and we never have to tap a land.
    // Keep the pick DETERMINISTIC: `tapped` is folded into BuildSimKey, so a scattered choice costs
    // memo hit-rate. The human picks freely over the full both-sides set (board-click `target`).
    bool etb_tap_target_permanent = false;
    // ETB "each opponent" ping ("deals N damage to each opponent and each creature/planeswalker
    // they control" — Goblin Chainwhirler 1). N to the opponent face (race-relevant, via the
    // OpponentGainsLife life-loss path so the win projection sees it) AND N to each permanent the
    // opponent controls (only nonzero when the opponent has spawn tokens). > 0 gates it.
    int etb_damage_each_opponent = 0;
    // Vexing Devil: "When this creature enters, any opponent may have it deal N damage to them. If a
    // player does, sacrifice this creature." The choice is the OPPONENT'S, so it is an ENVIRONMENT model
    // of the passive goldfish opponent, not a decision of ours (no search branch, no viewer decision):
    // VexingDevilOpponentTakesDamage (SpellEffects.h) is the ONE place the policy lives (USER 2026-11-17:
    // decline at life <= N with our hand empty, <= N + 3 while we hold a card). Resolved in the
    // universal own-ETB cascade (FireOwnEtbTriggers), so every enter route, executor and rollout alike,
    // applies the same rule. > 0 gates it; the value is N.
    int etb_opp_may_take_damage_to_sac = 0;
    // Browbeat (Creature Burn, 2026-11-20): "Any player may have Browbeat deal 5 damage to them. If no one
    // does, target player draws three cards." A PUNISHER on a draw_spell: the value is N (5). The choice that
    // matters is the OPPONENT's, an ENVIRONMENT model of the passive goldfish opponent (no search branch, no
    // viewer decision): BrowbeatOpponentTakesDamage (SpellEffects.h) is the ONE place the policy lives --
    // USER-ruled 2026-11-20 (the analog of the USER's Vexing Devil ruling: "take the damage unless it puts you
    // within 3 life" / "hand empty = take the damage unless lethal"): the opponent takes the N iff its life >
    // N + (we hold any card ? 3 : 0). Taken -> N damage to the opponent and NO
    // draw; declined -> the normal draw (params.draw). Resolved at the top of both draw resolutions
    // (EffectHandler::ResolveDrawSpell and the rollout's apply_one DrawSpell branch, through the shared
    // ResolveDamageInsteadOfDraw). Our OWN "take 5" option is never used (it is dominated: it neither
    // draws nor hurts the opponent). > 0 gates it.
    int opp_may_take_damage_instead_of_draw = 0;

    // ETB reveal-and-cheat (Muxus, Goblin Grandee: "reveal the top six cards; put all Goblin
    // creature cards with mana value 5 or less onto the battlefield and the rest on the bottom").
    // etb_reveal_count > 0 gates it: reveal the top N, put every revealed card matching
    // etb_reveal_put_subtypes (and, if etb_reveal_put_creatures_only, a Creature) with mana value
    // <= etb_reveal_put_max_mv onto the battlefield through the shared enter cascade (each put
    // creature's own ETB fires); the rest go to the library bottom (deterministic order — the
    // printed "random order" is unobservable in goldfishing, same rationale as etb_dig).
    int                      etb_reveal_count = 0;
    std::vector<std::string> etb_reveal_put_subtypes;
    bool                     etb_reveal_put_creatures_only = false;
    int                      etb_reveal_put_max_mv = 0;

    // Genesis Wave ({X}{G}{G}{G} Sorcery: "Reveal the top X cards of your library. You may put any
    // number of PERMANENT cards with mana value X or LESS from among them onto the battlefield.
    // Then put all cards revealed this way that weren't put onto the battlefield into your
    // graveyard.") -- the SPELL-resolution, X-SCALED twin of the Muxus ETB params above.
    //
    // ONE gate flag, deliberately, rather than reusing etb_reveal_count / etb_reveal_put_max_mv:
    // those are fixed ints, subtype-filtered, fire from an ETB and send the rest to the BOTTOM.
    // Here the reveal COUNT and the MV CAP are the SAME chosen X (read off Action/StackEntry
    // chosen_x, never recomputed -- the tutor_mv_max_is_x discipline) and the leftovers are MILLED.
    // Expressing that through the Muxus flags would have taken four more of them.
    //
    // Resolution is the shared PerformGenesisWave (SpellEffects.cpp), called by BOTH worlds
    // (EffectHandler + TurnSolver::apply_one) so the reveal, the put subset, the enter cascades and
    // the mill cannot drift. The put SUBSET is a DecisionProvider decision (GenesisWavePutPicks),
    // NOT a searched axis: a searched subset is 2^X plan variants. X *is* a searched cast axis and
    // needs its own branch in TurnSolver's {X} block -- without it that block's terminal
    // non-DirectDamage `continue` drops the card from enumeration entirely (the Luxurious Libation
    // trap) and it can never be cast.
    bool                     reveal_x_put_permanents = false;
    // Replenish: return every enchantment card from our graveyard in one entry event.
    bool                     replenish_enchantments = false;

    // Attack self-pump, base = other ATTACKING matching creatures (Goblin Piledriver: "Whenever
    // this attacks, it gets +2/+0 until end of turn for each other attacking Goblin"). > 0 gates
    // it; +power per OTHER declared attacker whose subtype is in subtypes_affected (self-excluded),
    // applied at declare-attackers in both worlds (mirrors attack_trigger_life_loss's scan).
    int attack_pump_power_per_other_matching = 0;
    // Toughness twin of the above, same crowd (Dire Fleet Captain: "+1/+1 until end of turn for each
    // other attacking Pirate"). Applied alongside the power half in ApplyAttackSelfPumps.
    int attack_pump_tough_per_other_matching = 0;
    // Attack self-pump, base = other CONTROLLED matching permanents (Muxus: "Whenever Muxus
    // attacks, it gets +1/+1 until end of turn for each other Goblin you control"). Non-empty
    // subtype gates it; +power/+tough per OTHER permanent you control whose subtype matches.
    std::string attack_self_pump_per_other_subtype;
    int         attack_self_pump_power = 0;
    int         attack_self_pump_tough = 0;
    // Jumbo Cactuar: fixed attack-triggered power gain, independent of other attackers.
    int         attack_self_pump_flat_power = 0;
    // STATIC twin of the three fields above (Borderland Behemoth: "This creature gets +4/+4 for
    // each other Giant you control"). A CONTINUOUS layer-7c self-modification (CR 611.3), NOT an
    // attack trigger and NOT a lord: it buffs only itself, so power_bonus/tough_bonus/
    // subtypes_affected are deliberately left unset and IsLordPermanent stays false (modelling it
    // as lord_effect + scales_per_matching would buff every Giant on the board). Evaluated inside
    // ComputeLordBonus beside domain_self_pump, so every combat/eval/SBA/viewer call site picks it
    // up and executor and rollout stay in lockstep. Self-excluded by permanent ADDRESS, so copies
    // stack correctly. Counts BODIES with the subtype, never their power -- so it is independent
    // of any lord's +N/+N (CR 613.8: no dependency) and the two simply add. Non-empty subtype
    // gates it. The field name must contain "subtype" so the loader's pre-intern walk interns it.
    std::string static_self_pump_per_other_subtype;
    int         static_self_pump_power = 0;
    int         static_self_pump_tough = 0;
    // The subtype above is an ARTIFACT (or other non-creature) subtype, not a creature type.
    // ONLY read to suppress the AnimatedAllTypes() arm of that loop: an animated land is a creature
    // with all CREATURE types (CR 205.3b), which makes it a Giant for Borderland Behemoth but does
    // NOT make it an Equipment for Adelbert Steiner. Adelbert is the first non-creature-subtype use
    // of this param family, which is what turned a dormant wart into a live one. Default FALSE is
    // today's behaviour, so every pre-existing card is byte-identical; there is no subtype-kind
    // registry to derive this from (SubtypeRegistry interns name<->id only).
    bool        static_self_pump_subtype_is_noncreature = false;

    // Permanent death-watcher ("Whenever [this or] another <subtype> you control dies, ...").
    // Fired from the SBA creature-death site (executor) and the rollout death path (lockstep) for
    // every creature the controller controls that dies while this permanent is in play. Gates:
    //   dies_watch_subtype  -- subtype the dead creature must have (empty = watch ONLY this
    //                          permanent's own death, e.g. Mogg War Marshal's self-death token).
    //   dies_watch_includes_self -- also fire on this permanent's own death (Pashalik/Rundvelt/
    //                          Mogg = true). With an empty subtype this must be true to fire.
    // Effects per matching death (any combination):
    //   dies_trigger_damage           -- deal N to any target -> opponent face (Pashalik 1).
    //   dies_trigger_creates_tokens   -- create N tokens (Rundvelt 1, Mogg 1) with dies_token_*.
    //   dies_trigger_impulse_exile    -- exile the top library card; if it matches
    //                          dies_impulse_requires_type/subtype, it is playable until end of
    //                          this turn (dies_impulse_expiry_next_turn=false) or end of the
    //                          controller's NEXT turn (true — Rundvelt) via the staged-exile zone.
    // These use the dies_* prefix to avoid colliding with death_trigger_damage (Searing Blood,
    // a spell-target-death rider, unrelated).
    std::string              dies_watch_subtype;
    bool                     dies_watch_includes_self = false;
    // dies_watch_nontoken -- the dead creature must NOT be a token ("another NONTOKEN Spirit you control
    //                          dies", Millicent, Restless Revenant). Applied to the watcher walk and the
    //                          self block of OnCreatureDies and to DeathOfWouldPay. Default off.
    bool                     dies_watch_nontoken = false;
    int                      dies_trigger_damage = 0;
    // Slimefoot, the Stowaway: "...deals 1 damage to EACH OPPONENT and you gain 1 life."
    //   dies_trigger_damage_each_opponent -- multiply the face damage by OpponentHeads(). NOT an
    //     inert collapse: OpponentHeads() is 1 or 2 (MTG_OPPONENT_HEADS / a two-headed setup), so
    //     folding "each opponent" into "the opponent" would silently halve the clock at 2 heads.
    //     Deliberately NOT modelled by reusing etb_damage_each_opponent, which ALSO pings every
    //     opponent creature (the Torbran/Chainwhirler clause) -- Slimefoot does not.
    //   dies_trigger_self_gain -- life gained per TRIGGER, through the shared GainLife hook so it
    //     is a real life-gain EVENT (CR 119.10) for any watcher. NOT head-multiplied: "you gain 1
    //     life" happens once however many opponents there are.
    bool                     dies_trigger_damage_each_opponent = false;
    int                      dies_trigger_self_gain = 0;
    int                      dies_trigger_creates_tokens = 0;
    // Kinsbaile Borderguard: its own death makes one token per counter of ANY
    // kind it carried immediately before leaving the battlefield.
    bool                     dies_trigger_tokens_per_counter = false;
    int                      dies_token_power = 0;
    int                      dies_token_toughness = 0;
    std::vector<std::string> dies_token_subtypes;
    // Printed keywords on the DEATH token (Bishop of Wings: "create a 1/1 white Spirit creature
    // token with FLYING"). Exact mirror of etb_created_token_keywords, passed through to
    // CreateToken's keyword argument. Empty default => every prior dies-token card (Mogg War
    // Marshal, Rundvelt Hordemaster) is byte-identical. Carried rather than dropped as inert
    // because a keyword on a token is READ by other cards in the same deck -- Serra the
    // Benevolent's +1 pumps "creatures you control with flying" -- so a flying-less Spirit would
    // silently under-count there even though flying itself never blocks in a goldfish.
    std::vector<std::string> dies_token_keywords;
    bool                     dies_trigger_impulse_exile = false;
    std::string              dies_impulse_requires_type;     // "Creature"
    std::string              dies_impulse_requires_subtype;  // "Goblin"
    bool                     dies_impulse_expiry_next_turn = false;

    // --- Persist (Kitchen Finks, Murderous Redcap) + the Melira Pod counter statics. ---
    // Persist (CR 702.79): "When this creature dies, if it had no -1/-1 counters on it, return it
    // to the battlefield under its owner's control with a -1/-1 counter on it." Modelled in
    // OnCreatureDies: every death site passes the dead permanent's -1/-1 counter count + token
    // flag; a persist card that died with ZERO -1/-1 counters (and is not a token, CR 111.7) is
    // pulled back from the graveyard (newest matching copy) and re-enters through both ETB
    // cascades, carrying MinusCounterReplacement(state, ctrl, 1) counters. The -1/-1 counter IS
    // the "already persisted" tracking -- no extra flag. Counter::Type::MinusOneMinusOne already
    // exists (Permanent.h) and EffectivePower/Toughness subtract it.
    bool                     persist = false;
    // Melira, Sylvok Outcast: "Creatures you control can't have -1/-1 counters put on them"
    // (a CR 614 replacement read by MinusCounterReplacement at the single site that puts -1/-1
    // counters -- the persist return). With it in play a persist creature returns clean and the
    // loop never spends itself.
    bool                     prevents_minus_counters = false;
    // Vizier of Remedies: "If one or more -1/-1 counters would be put on a creature you control,
    // that many -1/-1 counters minus one are put on it instead." Faithfully n -> max(0, n-1) --
    // NOT a Melira-equivalent boolean (differs for n >= 2); for persist (n=1) both yield 0.
    bool                     reduces_minus_counters_by_one = false;
    // Kitchen Finks: "When this creature enters, you gain 2 life." A CREATURE ETB lifegain fired
    // from FireOwnEtbTriggers -- deliberately NOT the land-only etb_lifegain (whose only firing
    // site is LandPlay), so no shipped land deck moves.
    int                      etb_self_lifegain = 0;
    // "When this [creature/artifact] enters, draw a card" (Ice-Fang Coatl, Arcum's Astrolabe:
    // both N=1). The entering permanent's OWN forced draw, fired from FireOwnEtbTriggers --
    // contrast own_creature_enters_draw, which is a WATCHER for other creatures entering and
    // would mis-fire here. The drawn card is not re-solved into the same turn's plan (the
    // shipped etb_dig shape; MTG_EQUIP_DRAW_BP stays the measurement lever for that question).
    int                      etb_self_draw = 0;
    // Murderous Redcap: "When this creature enters, it deals damage equal to ITS POWER to any
    // target." Rides etb_damage_any (set to the PRINTED power so every valuation reader keeps
    // working) but substitutes the entering permanent's live EffectivePower() at resolution --
    // a persisted 1/1 Redcap deals 1, not 2.
    bool                     etb_damage_equals_power = false;

    // --- Celes, Rune Knight. ---
    // ETB rummage: "discard any number of cards, then draw that many cards plus one." N is chosen
    // 0..hand (N=0 still draws etb_discard_any_draw_bonus, never a downside). On a CAST, N rides
    // the searched Action::etb_kx axis; on a PUT (Birthing Pod / Chord -- the deck's real route)
    // there is no cast to fan, so N comes from a provider resolution heuristic off the cleanup-
    // discard ranking.
    bool                     etb_discard_any_number = false;
    int                      etb_discard_any_draw_bonus = 0;
    // "Whenever one or more OTHER creatures you control enter, if one or more of them entered from
    // a graveyard or was cast from a graveyard, put a +1/+1 counter on each creature you control."
    // Fired from FireEtbWatchers when the enter came from a graveyard (persist returns,
    // Reveillark's LTB returns -- those sites set the g_enter_from_graveyard scope); simultaneous
    // entries fire ONCE (batch id). The cast-from-graveyard half is NOT modelled (no such route in
    // this deck or engine; bracket-noted on the card).
    int                      other_creature_gy_enter_team_counters = 0;

    // --- Reveillark. ---
    // LTB (leaves-the-battlefield -- NOT a dies watcher: fires on ANY leave, including the exile
    // half of a Felidar flicker and the evoke self-sac): "return up to two target creature cards
    // with power 2 or less from your graveyard to the battlefield." The power filter reads the
    // PRINTED card power (LookupCached), never a Permanent's modified power -- a Kitchen Finks
    // wearing a persist -1/-1 counter is a 2/1 on the battlefield but a power-3 CARD in the yard.
    // Which cards = DecisionProvider::ReviveCandidates (resolution-time; the trigger also fires on
    // paths no plan action carries), human-overridable via the `revive` decision type.
    int                      ltb_return_creatures = 0;
    int                      ltb_return_max_power = 0;
    // Keldon Marauders (Creature Burn, 2026-11-20): "When this creature enters or leaves the battlefield,
    // it deals 1 damage to target player or planeswalker." The ENTERS half is etb_damage_any; this is the
    // LEAVE half -- an LTB trigger (fires on ANY leave: the vanishing sacrifice, a sac outlet, combat
    // death, a bounce), resolved in the shared FireLeavesBattlefieldTriggers (both worlds, every leave
    // route that calls it) through DealPermanentAbilityDamage at the opponent's FACE ("target player or
    // planeswalker": the passive opponent has no planeswalker, and damage to ourselves never helps --
    // the etb_damage_any precedent; x1 in 2HG, a single target). The source is the departed creature
    // (last known information, CR 603.10a). > 0 gates it; the value is the damage.
    int                      ltb_damage_any = 0;
    // --- Thragtusk (Beasts 2026-11-21). ---
    // "When this creature leaves the battlefield, create a 3/3 green Beast creature token." The LEFT card's OWN
    // leaves trigger (the Reveillark family, NOT a dies watcher): fired from FireLeavesBattlefieldTriggers, so every
    // leave route counts -- death (OnCreatureDies), sacrifice, blink/exile -- in both worlds. N tokens of
    // ltb_token_power/ltb_token_toughness with ltb_token_subtypes, coloured by the shared created_token_color,
    // through CreateTokens (the doubler chokepoint and the enter cascade). 0 = none -> byte-identical.
    int                      ltb_self_creates_tokens = 0;
    int                      ltb_token_power         = 0;
    int                      ltb_token_toughness     = 0;
    std::vector<std::string> ltb_token_subtypes;
    // Evoke (Reveillark {5}{W}): an alternate-cost cast variant (Action::evoke, mutually exclusive
    // with the hard cast by hand_index) that self-sacrifices the just-entered creature -- which
    // routes through the ordinary death cascade and thus fires the LTB. Here evoke costs MORE than
    // the hard cast; it stays a searched mode because it is the only way to buy the LTB with no
    // sac outlet in play. nullopt = no evoke.
    std::optional<ManaCost>  evoke_cost;

    // ---- LandfallElementals cluster "lfe-fury" (2026-10-18): Fury / Incandescent Soulstoke /
    // Smokebraider. One block so the parallel card clusters merge cleanly. Every field is new and
    // gated (false / 0 / empty = inert), so no existing card moves.
    //
    // PITCH EVOKE (the Modern Horizons 2 Incarnations: Fury "Evoke--Exile a red card from your hand",
    // Solitude white, Subtlety blue, Grief black, Endurance green). A NON-MANA alternative cost: the
    // card also sets evoke_cost "{0}" (so every existing evoke cost-recompute site prices the variant at
    // zero mana unchanged), and this names the colour of the hand card exiled as the cost (CR 702.74a /
    // 118.9). The card being cast is on the stack while its cost is paid (CR 601.2a-h), so it can never
    // pitch itself -- another copy of it in hand is a legal pitch. A multicolour card with that colour
    // (Brushfire Elemental {R}{G}, Fulminator Mage {1}{B/R}{B/R}) is "a red card" (CR 105.2). WHICH card
    // is exiled is a SEARCHED axis: CollectActions emits one evoke variant per distinct legal hand name
    // (Action::pitch_name / pitch_slot), so the search and the human pick it. Empty = not a pitch evoke.
    std::string evoke_exile_color;   // "W" / "U" / "B" / "R" / "G"
    // Fury's ETB: "it deals N damage divided as you choose among any number of target creatures
    // and/or planeswalkers." ZERO targets is legal ("any number"), and no player is a legal target.
    // Resolved by the shared ResolveEtbDividedCreatureDamage (FireOwnEtbTriggers, so cast, evoke and
    // Soulstoke-put entries all fire it in both worlds); the allocation is the provider's
    // EtbDividedDamageAlloc (a stated dominance fold) and the human's `divide` decision. 0 = none.
    int etb_damage_divided_creatures = 0;
    // Incandescent Soulstoke's put ("{1}{R}, {T}: You may put an Elemental creature card from your hand
    // onto the battlefield. That creature gains haste until end of turn. Sacrifice it at the beginning
    // of the next end step."). Rides tap_put_from_hand_cost / _types (the Stoneforge PutFromHandAbility
    // action, enumeration, viewer verb and both apply sites) plus these riders:
    //   tap_put_from_hand_creature_only -- the hand card must ALSO be a creature card ("Elemental
    //       CREATURE card": _types is an OR list of type/subtype names, this ANDs IsCreature()).
    //   tap_put_grants_haste            -- the put creature gains haste until end of turn (temp_haste).
    //   tap_put_sac_at_end_step         -- a delayed trigger sacrifices it at the beginning of the next
    //       end step (Permanent::sac_at_end_step, swept at both end-step sites through the shared
    //       SacrificePermanentAt, so its dies/LTB triggers fire).
    bool tap_put_from_hand_creature_only = false;
    bool tap_put_grants_haste            = false;
    bool tap_put_sac_at_end_step         = false;
    // Smokebraider: "{T}: Add two mana in any combination of colors." produces = WUBRG, produces_amount
    // = 2, and this marks the yield as ANY COMBINATION -- neither the Karoo one-of-each bundle (which a
    // multi-colour produces_amount > 1 source otherwise is) nor a one-colour burst. The greedy payer taps
    // it for two of one colour; the backtracker branches over colour PAIRS; the flow oracle prices it
    // as `amt` units splittable across its colours; a unit it leaves over floats as WILD in the
    // restricted reserve (its colour was the player's choice at activation).
    bool produces_any_combination = false;
    // "...Spend this mana only to cast Elemental spells OR ACTIVATE ABILITIES OF ELEMENTALS." Extends
    // creature_mana_only + mana_only_subtype (which already restricts the SPELL half to creature spells
    // of the subtype) to an activated ability whose SOURCE has the subtype on the battlefield (Metallic
    // Mimic's chosen type included). The ability's source rides the PayingAbilitySource thread_local
    // (set where CreatureAbilityPayScope is). No Kindred (noncreature) spell of any subtype that a
    // card sets here exists in cards.json, so the creature-spell restriction is exact for the spell half.
    bool mana_only_subtype_abilities = false;

    // ADVENTURE (CR 715 -- Brightcap Badger // Fungus Frolic). One physical card, two spells: the
    // adventure half is cast from hand for its own cost and, on resolution, EXILES "on an
    // adventure" instead of going to the graveyard; the creature half may then be cast from that
    // exile later. Both halves are authored as separate top-level entries linked by these two
    // names, the same "a second face is genuinely a different DB entry" trick MDFC and bestow use
    // -- but AUTHORED rather than synthesized, because those two synthesize a face whose type is
    // always known (a land, an Aura) and an adventure's text is arbitrary.
    //
    // Only the CREATURE name ever appears in a decklist; the adventure entry is never drawn.
    // adventure_face_name on the creature names the spell half; adventure_parent_name on the spell
    // half names the creature (used by the viewer and the audits, and to assert the link both ways
    // at DB load). Empty on both = not an adventure card, which is every other card in the file.
    std::string              adventure_face_name;
    std::string              adventure_parent_name;

    // "Create N tokens" as the RESOLUTION of an instant or sorcery. New with Fungus Frolic, which
    // is the first plain token-making spell in this file -- the only prior instant/sorcery token
    // params are bolted to a combat trick (trick_token_*) or copy a target (token_copy_of_target),
    // and cast_token_* is a cast WATCHER (Young Pyromancer), not a payload. Tokens are created
    // through the shared CreateToken cascade, so they are doubled by Doubling Season and seen by
    // every ETB watcher exactly like any other token. 0 = inert.
    int                      cast_creates_tokens        = 0;
    // KICKER's payload (CR 702.33 -- Saproling Migration: "If this spell was kicked, create four of
    // those tokens INSTEAD"). It REPLACES cast_creates_tokens rather than adding to it, so the
    // kicked face is built with cast_creates_tokens = this. The token's power/toughness/subtypes
    // are shared with the unkicked mode above -- only the COUNT differs, which is true of every
    // kicker in the pool. 0 = the kicked mode makes no tokens (an effect-only kicker).
    int                      kicked_creates_tokens      = 0;
    int                      cast_created_token_power   = 0;
    int                      cast_created_token_toughness = 0;
    std::string              cast_created_token_color;
    std::vector<std::string> cast_created_token_subtypes;
    std::vector<std::string> cast_created_token_keywords;
    // Timely Reinforcements (W1-3): both halves are INTERVENING conditions read on RESOLUTION (CR 608.2c), each
    // independent of the other, inside ApplyCastCreatesTokens (both worlds):
    //   cast_lifegain_if_less_life     -- "If you have less life than an opponent, you gain N life."
    //   cast_tokens_if_fewer_creatures -- the cast_creates_tokens happen only "if you control fewer creatures than
    //                                     an opponent".
    int                      cast_lifegain_if_less_life = 0;
    bool                     cast_tokens_if_fewer_creatures = false;
    // Approach of the Second Sun (W1-3; shared resolver ResolveNamedRecastWin, cast bump NoteNamedRecastCast):
    //   win_on_named_recast_from_hand -- every CAST bumps the caster's Player::named_recast_casts; on resolution, cast
    //                                    from hand with another cast before this one -> you win (won_by_effect).
    //   library_position_on_resolve   -- otherwise the resolving spell goes into its owner's library this many from
    //                                    the top (min(N-1, size) index: the bottom when the library is shorter),
    //                                    NOT the graveyard. Read only beside win_on_named_recast_from_hand today.
    // The "gain 7 life" half is the existing cast_lifegain.
    bool                     win_on_named_recast_from_hand = false;
    int                      library_position_on_resolve   = 0;
    // Debt to the Deathless (W1-3): "Each opponent loses two times X life. You gain life equal to the life lost this
    // way." On resolution each opposing head loses multiplier * X life (life LOSS, not damage) and the caster gains
    // the total lost as ONE life-gain event (shared ResolveDrainXEachOpponent, both worlds). X is the cast's searched
    // chosen_x (GenericProvider::XCandidates returns the whole range for it). 0 = not such a spell.
    int                      drain_x_each_opponent_multiplier = 0;
    // Increasing Ambition (W1-3): "If this spell was cast from a graveyard, instead search your library for N cards and
    // put those cards into your hand." A graveyard cast (flashback) of a tutor_to_hand spell with this param fetches a
    // fixed-size PACKAGE of min(N, library) cards (the Diabolic Revelation package machinery: names on tutor_target,
    // PerformTutorPackageToHand, ONE shuffle), searched at the cast as one CastFromGraveyard per multiset. 0 = not such.
    int                      tutor_count_if_cast_from_graveyard = 0;
    // Creeping Renaissance (W1-3): "Choose a permanent type. Return all cards of the chosen type from your graveyard to
    // your hand." The type is a SEARCHED pin on the cast (Action/StackEntry tutor_target "CR:<type>" or "CR:-" for a
    // type no card of ours has = return nothing), one cast variant per type (ChosenTypePinMenu); resolved by the shared
    // ResolveReturnAllOfChosenType in both worlds off the LIVE graveyard. false = not such a spell.
    bool                     gy_return_all_of_chosen_type = false;
    // Pack Hunt (W1-3): "Search your library for up to N cards with the same name as target creature, reveal them, put
    // them into your hand, then shuffle." The TARGET is a searched cast pin (tutor_target "PH<card number>"), one cast
    // variant per creature NAME class on the battlefield (either side; PackHuntTargetPins); resolved by the shared
    // ResolvePackHunt in both worlds (target gone -> the spell does nothing, CR 608.2b). 0 = not such a spell.
    int                      tutor_same_name_as_target_count = 0;
    // Silundi Vision / Peer Through Depths (W1-3): an instant/sorcery whose resolution is the shared look-take dig
    // (PerformLookTakeDig): look at the top cast_dig_count, you may take one card matching one of cast_dig_types into
    // hand, the rest to the bottom -- in a RANDOM order when cast_dig_bottom_random (Silundi), else in look order
    // (Peer's "any order": the order is unobservable, an identity fold). The pick is the searched ETB-dig axis
    // (Plan::etbdig_choice / g_scripted_etbdig_choice), every legal pick, both worlds. 0 = not such a spell.
    int                      cast_dig_count = 0;
    std::vector<std::string> cast_dig_types;
    bool                     cast_dig_bottom_random = false;

    // BRIGHTCAP BADGER's static grant: "Each Fungus and Saproling you control has '{T}: Add {G}'."
    // A layer-6 ability grant (CR 611), NOT an ability of the granter -- the Badger may be tapped
    // or summoning-sick and the grant still applies, so nothing reads the granter's own state.
    //
    // WHY THIS IS NOT A TEMPLATE: the engine's "is this a mana source" question is open-coded at
    // ~20 payment sites as `tmpl == CardTemplate::ManaDork`, read off a CardDefinition -- and every
    // Saproling in this archetype is a TOKEN, for which LookupCached returns null and each of those
    // loops bails. A template- or param-keyed grant would therefore have been dead on the entire
    // population it exists to affect. The grant is instead resolved by ManaDefOf(), which hands
    // those sites a shared synthetic ManaDork definition for a granted body; the subtype test is
    // CardHasSubtypeId against the permanent's own Card, never a definition.
    //
    // Empty = no grant, which is every other card. GameState::deck_has_mana_grant gates the board
    // scan away entirely for decks that play no grant source, so this costs them one bool test.
    std::vector<std::string> granted_tap_mana_subtypes;
    std::string              granted_tap_mana_color;

    // Sacrifice-a-creature activated outlets. A permanent you control offers an activated ability
    // whose cost is {sac_creature_cost} mana + Sacrifice one creature you control whose subtype is
    // sac_creature_requires_subtype (self-inclusive). Distinct from sac_for_mana_amount (Lotus:
    // tap + sac SELF for mana). Enumerated as new Action kinds; each activation sacrifices one
    // chosen creature (firing its own dies-watchers) and applies exactly one payload:
    //   sac_outlet_add_mana_color  -- MANA ability (no stack): float this colour (Skirk Prospector
    //                                 "Sacrifice a Goblin: Add {R}"; sac_creature_cost empty).
    //   sac_outlet_damage          -- deal N to any target -> face (Siege-Gang "{1}{R}, Sacrifice a
    //                                 Goblin: 2 damage to any target").
    //   sac_outlet_creates_tokens  -- create N tokens with sac_outlet_token_* (Pashalik "{3}{R},
    //                                 Sacrifice a Goblin: create two 1/1 Goblins").
    bool                     sac_creature_outlet = false;
    std::optional<ManaCost>  sac_creature_cost;
    std::string              sac_creature_requires_subtype;
    std::string              sac_outlet_add_mana_color;   // "R" for Skirk (empty = not a mana outlet)
    int                      sac_outlet_add_mana_amount = 0;
    int                      sac_outlet_damage = 0;
    int                      sac_outlet_creates_tokens = 0;
    int                      sac_outlet_token_power = 0;
    int                      sac_outlet_token_toughness = 0;
    std::vector<std::string> sac_outlet_token_subtypes;
    //   sac_outlet_add_counter_to_self -- put N +1/+1 counters on the OUTLET ITSELF per activation
    //                                 (Carrion Feeder "Sacrifice a creature: Put a +1/+1 counter on
    //                                 this creature"). PERMANENT growth (Counter::PlusOnePlusOne) --
    //                                 under the Kitchen Finks persist loop this is the deck's combat
    //                                 wincon. If the outlet sacrificed ITSELF the payload fizzles
    //                                 (source gone; re-locate by id after the victim erase).
    int                      sac_outlet_add_counter_to_self = 0;
    //   sac_outlet_self_pump_power/_toughness -- the outlet gets +P/+T UNTIL END OF TURN per
    //                                 activation (Bloodthrone Vampire "Sacrifice a creature: This
    //                                 creature gets +2/+2 until end of turn"; temp_power_bonus /
    //                                 temp_tough_bonus, decays at cleanup). Distinct from
    //                                 sacrifice_watch_pump_power (Priest of Gix), a PASSIVE watcher
    //                                 that fires on ANY sacrifice and is power-only; this fires only
    //                                 on the outlet's OWN activation.
    int                      sac_outlet_self_pump_power = 0;
    int                      sac_outlet_self_pump_toughness = 0;
    //   sac_outlet_draw            -- DRAW N cards per activation (Psychotrope Thallid "{1},
    //                                 Sacrifice a Saproling: Draw a card"). No {T} in the cost, so
    //                                 it is repeatable within a turn, bounded by fodder and mana.
    //                                 NOTE the action's `eval` must include this term (1 card = 1
    //                                 DMG, the repo's draw convention) -- without it a draw payload
    //                                 scores ZERO and the search reads the activation as pure loss
    //                                 (it gives up a body for nothing) and never takes it.
    int                      sac_outlet_draw = 0;
    //   sac_outlet_grants_haste    -- TARGET CREATURE GAINS HASTE until end of turn (Vitaspore
    //                                 Thallid, "Sacrifice a Saproling: Target creature gains haste
    //                                 until end of turn"). Sets Permanent::temp_haste, read by
    //                                 CanAttackFull and CanTapNow and cleared each cleanup -- the
    //                                 Expedite machinery, reached from an outlet rather than a
    //                                 spell. Body-neutral on its face (one Saproling for one
    //                                 attacker) and therefore a real trade the search prices: it
    //                                 WINS when the hasted body outclasses the Saproling as an
    //                                 attacker (a fresh Mycoloth) or when the sacrificed Saproling
    //                                 was itself summoning-sick and could not have attacked, and it
    //                                 additionally buys a Beastmaster Ascension quest counter,
    //                                 which come from DECLARED attackers in the same combat.
    bool                     sac_outlet_grants_haste = false;
    //   sac_outlet_minus_power/_tough -- TARGET CREATURE gets -N/-N until end of turn (Deathspore
    //                                 Thallid, "Sacrifice a Saproling: Target creature gets -1/-1").
    //                                 SIGNED, so the values are negative (the Umezawa's Jitte
    //                                 charge_minus_power convention). Against a passive goldfish
    //                                 opponent whose spawns never block or attack this looks inert,
    //                                 AND IT IS NOT: pointed at one of OUR OWN 1/1 Saprolings it is
    //                                 a second free death, so with a "whenever a Saproling you
    //                                 control dies" watcher out (Slimefoot, the Stowaway) one
    //                                 activation is TWO deaths -- the sacrificed fodder plus the
    //                                 shrunk body -- for no mana and no combat. The death routes
    //                                 through OnCreatureDies so those watchers actually fire; see
    //                                 ShrinkCreatureUntilEot, and note the Jitte site does NOT
    //                                 (a latent gap, inert there, recorded rather than changed).
    int                      sac_outlet_minus_power = 0;
    int                      sac_outlet_minus_tough = 0;
    //   sac_outlet_add_mana_any_color -- MANA ability that adds one mana of ANY colour (Utopia Mycon
    //                                 "Sacrifice a Saproling: Add one mana of any color"). Distinct
    //                                 from sac_outlet_add_mana_color, which pins a letter: this card
    //                                 leaves that string EMPTY, so every site that infers "is a mana
    //                                 outlet" from `!sac_outlet_add_mana_color.empty()` must instead
    //                                 use the shared IsSacManaOutlet() reader below -- otherwise the
    //                                 card falls into the VALUE-outlet branch and sacrifices a
    //                                 Saproling for nothing. The concrete colour is resolved by the
    //                                 existing ChosenFloatColorCandidates fan (the Lotus Bloom /
    //                                 Apex of Power precedent) and realised at apply by
    //                                 AddChosenColorFloat -- a TYPED letter in the pool, never a wild
    //                                 token, per the pools-hold-typed-mana-only doctrine.
    bool                     sac_outlet_add_mana_any_color = false;

    // --- Birthing Pod ("{1}{G/P}, {T}, Sacrifice a creature: Search your library for a creature
    // card with mana value equal to 1 plus the sacrificed creature's mana value, put that card onto
    // the battlefield, then shuffle. Activate only as a sorcery."). pod_mv_delta != 0 is the gate
    // (Action::Kind::ActivatePod); the activation taps the Pod (pod_taps), pays pod_activation_cost,
    // sacrifices a chosen creature through the SHARED death cascade (persist / dies-watchers fire
    // BEFORE the search -- CR 601.2h, costs are paid before resolution, so a persisted Kitchen Finks
    // is itself back on the battlefield and its CARD is not in the graveyard), then puts a library
    // creature with MV == victim's MV + pod_mv_delta onto the battlefield via
    // PerformTutorToBattlefield(require_mv=...), then shuffles (tutor_shuffle_after). "Only as a
    // sorcery" needs no gate: CollectActions runs only in the mains. The (victim, fetch) pair is a
    // fully-enumerated searched axis (core invariant) with lossless folds only.
    std::optional<ManaCost>  pod_activation_cost;
    int                      pod_mv_delta = 0;
    bool                     pod_taps = true;

    // Krenko, Mob Boss: "{T}: Create X 1/1 red Goblin tokens, where X = the number of Goblins you
    // control." Non-empty subtype gates a {T}-activated (no mana) ability creating N tokens where
    // N = permanents you control whose subtype matches (counted at resolution, incl. self+tokens).
    // Summoning sickness applies (Krenko is a creature — the tap respects CanTap()).
    std::string              tap_creates_tokens_per_controlled_subtype;
    int                      tap_created_token_power = 0;
    int                      tap_created_token_toughness = 0;
    std::vector<std::string> tap_created_token_subtypes;

    // Channel (Twinshot Sniper: "Channel — {1}{R}, Discard this card: it deals 2 damage to any
    // target"). A from-HAND activated ability (not a battlefield permanent): pay channel_cost +
    // discard this card from hand -> deal channel_damage to the opponent face. Enumerated as a
    // hand action when the card is in hand. Empty cost / 0 damage = inert.
    std::optional<ManaCost>  channel_cost;
    int                      channel_damage = 0;

    // Echo (Mogg War Marshal {1}{R}, Stingscourger {3}{R}): "At the beginning of your upkeep, if
    // this came under your control since your last upkeep, sacrifice it unless you pay its echo
    // cost." Modelled as an upkeep pay-echo_cost-or-sacrifice decision. The pay-or-not is a real
    // choice (Mogg's death token means NOT paying keeps a body while saving mana). Empty = no echo.
    std::optional<ManaCost>  echo_cost;

    // Goblin Lackey: "Whenever this creature deals damage to a player, you may put a Goblin
    // permanent card from your hand onto the battlefield." Non-empty gates a combat-damage-to-
    // player trigger: after this creature deals combat damage, optionally put a hand card whose
    // subtype is in this list onto the battlefield (shared enter cascade). A "resource generated
    // during combat" -> DeckUsesSecondMain returns true for a deck running it (2c-bis), enabling
    // the post-combat second main so the cheated creature's follow-up plays are evaluated. WHICH
    // card is a search/viewer decision (bucket B).
    std::vector<std::string> combat_damage_puts_subtype_from_hand;

    // Three Tree City: "{2}, {T}: Choose a color. Add an amount of mana of that color equal to the
    // number of creatures you control of the chosen type." Non-empty subtype gates a {T}-activated
    // mana ability with a mana_per_creature_feeder generic cost, yielding N mana of a search-chosen
    // colour where N = creatures you control whose subtype matches. The chosen creature TYPE is
    // simplified to "any creature" (Cavern of Souls precedent — single-tribe decks). The basic
    // "{T}: Add {C}" lives in `produces`. Empty = not a scaled-mana land.
    std::string              mana_per_creature_subtype;
    int                      mana_per_creature_feeder_generic = 0;   // {2}

    // --- Zada / Mirrorwing spell-copy swarm (Mirrorwing Dragon deck) -----------------------------
    // Copy magnet (Zada, Hedron Grinder / Mirrorwing Dragon): "Whenever you cast an instant or
    // sorcery spell that targets only [this], copy that spell for each other creature you control
    // that the spell could target. Each copy targets a different one of those creatures." When a
    // solo_target_trick's ONLY target is a creature with this flag, ResolveSoloTargetTrick fans the
    // payload out: one copy per OTHER own creature, the original on the magnet. Copies resolve
    // BEFORE the original (they go on the stack above it, CR 601.2 order chosen by the controller);
    // the deterministic order used -- non-attack-eligible creatures first, then eligible, original
    // (the magnet) last -- is the goldfish-optimal choice for escalating payloads (Fists of Flame's
    // drawn-count, Gold Rush's treasure count grow with resolution position) and is disclosed in
    // the deck's Stage-6a report. Mirrorwing's "a player casts" collapses to our own casts (the
    // passive opponent never casts -- inert, bracket-noted on the entry).
    bool copies_solo_targeted_spells = false;

    // Solo-target trick (Expedite, Fists of Flame, Ancestral Anger, Gold Rush, Scale the Heights,
    // Twinflame): an instant/sorcery that targets ONE own creature. WHICH creature is a SEARCH
    // decision -- CollectActions emits one CastFromHand variant per own creature, carried on the
    // (widened) Action/StackEntry::enchant_target int (the aura-target precedent), so the search --
    // never a heuristic -- decides whether to point it at a copy magnet. Resolution runs the
    // payload params below once per recipient via ResolveSoloTargetTrick (shared executor/rollout).
    bool solo_target_trick = false;
    // "up to one target" (Gold Rush, Scale the Heights): also emit a NO-target variant
    // (enchant_target 0) -- the untargeted payloads (treasure/life/land-drop/draw) still resolve,
    // and an untargeted cast never triggers a copy magnet ("targets only" requires a target).
    bool trick_up_to_one = false;
    // "target creature YOU CONTROL" (Oracle's Restoration, Twinflame) vs the bare "target creature"
    // every other solo_target_trick prints. The distinction only bites in ONE place -- the
    // no-own-target opponent-target fallback in CollectActions -- which exists so a rider-carrying
    // trick can still cash its cantrip/Treasure/life on an empty board by pointing the inert pump
    // at the opponent's creature. That is legal for "target creature" and ILLEGAL here, and the
    // difference is not cosmetic: it invents a castable mode the real card does not have (a {G}
    // "draw a card, gain 1 life" with no board requirement), which OVERVALUES the card wherever it
    // is measured -- in a deck screen, every arm holding more copies gets more of the phantom mode.
    // Resolution was never wrong (ResolveSoloTargetTrick has always filtered to own creatures), so
    // the mana was simply paid for a pump that did nothing; only the ENUMERATION offered the line.
    //
    // Set from card data, NOT derived from oracle_text: the engine never reads oracle_text (it is
    // stripped from the canonical form in CardDatabase.cpp). Drift is caught instead by
    // audit_card_fields.py, which cross-checks this flag against the authoritative Scryfall text.
    bool trick_own_target_only = false;
    // Loran's Escape: "Target ARTIFACT OR CREATURE gains ..." -- the legal set is every artifact or
    // creature on the battlefield, EITHER side (no "you control"), minus what the spell cannot target
    // (shroud; an opponent's hexproof -- ArtifactOrCreatureTrickTargetLegal). Each legal target is its
    // own searched cast variant (CollectActions' artifact-or-creature branch, with the identity and
    // no-effect folds stated there) and ResolveSoloTargetTrick resolves the declared id on either side.
    // Every other solo_target_trick keeps the own-creature machinery (false = byte-identical).
    bool trick_targets_artifact_or_creature = false;
    // Loran's Escape: "gains ... indestructible until end of turn" -> Permanent::temp_indestructible
    // (the Boros Charm field: read by Permanent::HasKeyword(Indestructible), i.e. by every lethal-damage
    // and destroy kill path, and cleared at cleanup in both worlds).
    bool grants_temp_indestructible = false;
    // Loran's Escape: "gains hexproof until end of turn". RECORDED, NOT MODELLED (PROVISIONAL, goldfish-
    // inert): hexproof stops only OPPONENTS' spells and abilities (CR 702.11b) and the passive opponent
    // never targets; our own reflection triggers may still target it. No Permanent state is set. The one
    // place it would bite -- OUR spell targeting an OPPONENT's Loran'd creature -- is honoured by
    // ArtifactOrCreatureTrickTargetLegal (see there).
    bool grants_temp_hexproof = false;
    // Fists of Flame: "+N/+0 for each card you've drawn this turn", computed AT RESOLUTION per
    // copy, after that copy's own cast_draw (draw first, then count -- oracle order), off
    // Player::cards_drawn_this_turn. 0 = no drawn-count pump.
    int  pump_per_cards_drawn_power = 0;
    // Ancestral Anger: "+X/+0 where X is 1 plus the number of cards named [this] in your
    // graveyard" -> power bonus += this * (1 + graveyard copies of the card itself).
    int  gy_self_power_bonus = 0;
    // Gold Rush: "+N/+N for each Treasure you control", counted AT RESOLUTION per copy (after that
    // copy's own creates_treasures), so stacked copies escalate faithfully.
    int  pump_per_treasure_power = 0;
    int  pump_per_treasure_tough = 0;
    // Gold Rush: "Create a Treasure token." -> N "Treasure Token" permanents (existing cards.json
    // token def; its sac-for-mana machinery prices/spends them).
    int  creates_treasures = 0;
    // Corsair Captain: "When this creature enters, create N Treasure token(s)." An OWN-ETB mint, fired
    // in the universal FireOwnEtbTriggers cascade via CreateTreasureTokens (cast AND Aether Vial put,
    // executor and rollout alike). Deliberately NOT creates_treasures: that param is the Mirrorwing
    // solo-target-trick mint and ~a dozen trick-specific pricing/provider sites key on it.
    // The Treasure is fresh-hold EXEMPT (Permanent::fresh_hold_exempt; MTG_ETB_TREASURE_SPEND, default
    // ON): spendable the turn it enters, and credited to later casts of the same plan.
    int  etb_creates_treasures = 0;
    // Thraben Inspector: "When this creature enters, investigate." An OWN-ETB Clue mint, fired in the
    // universal FireOwnEtbTriggers cascade via CreateClueTokens (the "Clue Token" def, whose {2}-sac-draw
    // is a searched ActivatePermAbility), so every entry route counts (cast, put, graveyard return).
    // N = Clues created. 0 = off.
    int  etb_investigate = 0;
    // Lurrus of the Dream-Den: "Once during each of your turns, you may cast a permanent spell with mana
    // value N or less from your graveyard." A STATIC cast permission of the permanent carrying it, one use
    // per OBJECT per turn (Permanent::once_per_turn_used -- reset at our untap in both worlds; a Lurrus that
    // leaves and re-enters is a new object with a fresh use). Enumerated as CastFromGraveyard actions
    // carrying Action::gy_cast_source_id (one per distinct legal graveyard NAME, one activation family per
    // source); the cast is a REAL cast through the shared cast path. Legality is ONE predicate in both
    // worlds and the viewer (SpellEffects.h GyCastPermissionLegal). 0 = no permission.
    int  gy_cast_permanent_max_mv = 0;
    // ---- P5: GRAVEYARD CASTS (control decks 2026-12-24; one route -- docs in SpellEffects.h "P5 GRAVEYARD-CAST
    // ROUTE"). Every default is inert, so every existing card is byte-identical. ----
    // Snapcaster Mage: "When this creature enters, target instant or sorcery card in your graveyard gains flashback
    // until end of turn. The flashback cost is equal to its mana cost." The ETB target is a SEARCHED cast variant
    // (Action::tutor_target = the graveyard NAME, "#SN"); the grant is recorded on the TARGET card
    // (GameState::flashback_grants) and cast through the graveyard-cast route under kGyFlashbackGrantSourceId.
    bool etb_grant_flashback_instant_sorcery = false;
    // Torrential Gearhulk: "When this creature enters, you may cast target instant card from your graveyard without
    // paying its mana cost. If that spell would be put into your graveyard, exile it instead." WHICH instant (or
    // decline), and that instant's own modes / targets, are SEARCHED cast variants of the Gearhulk
    // (Action::tutor_target = EncodeGyRecastPin, "#GH"); the recast is a real free cast from the graveyard with
    // StackEntry::exile_if_to_graveyard (a replacement on the graveyard event only: CR 614.1a).
    bool etb_cast_instant_from_graveyard_free = false;
    // DELVE (CR 702.66; Treasure Cruise, Dig Through Time): while casting, exile k cards from your graveyard, each
    // paying {1} of the GENERIC part left after every reducer. k and WHICH cards are searched cast variants
    // (Action::delve_count / Action::delve_pick, "#DV"); the exile happens at cost payment in both worlds
    // (ApplyDelveExile). Mana value is unchanged.
    bool delve = false;
    // AFTERMATH (CR 702.127; Commit // Memory -- the first split card). aftermath_face_name on the physical card
    // names the half cast ONLY from the graveyard (its own entry, never in a decklist); aftermath_parent_name on that
    // face links back (asserted both ways at load). The face is cast through the graveyard-cast route under
    // kGyAftermathSourceId (its own cost and timing), and the physical card is EXILED when it leaves the stack.
    std::string aftermath_face_name;
    std::string aftermath_parent_name;
    // A split card's COMBINED off-stack mana value (CR 709.4: Commit // Memory = 10). 0 = not a split card. Read
    // through ZoneManaValue (off-stack readers only; on the stack the cast half's own cost is the truth).
    int  split_combined_mana_value = 0;
    // Commit: "put target spell or nonland permanent into its owner's library SECOND from the top" -- a FIXED tuck
    // depth (cards above it) for the tuck_to_library removal; 0 = the chosen X (Unexpectedly Absent, unchanged).
    int  tuck_fixed_depth = 0;
    // Memory: "Each player shuffles their hand and graveyard into their library, then draws N cards." 0 = none.
    int  wheel_each_player_draw = 0;
    // Expedite: "target creature gains haste until end of turn" -> Permanent::temp_haste (read by
    // CanAttackFull / CanTapNow -- a hasted fresh dork may tap for mana; reset each cleanup).
    bool grants_temp_haste = false;
    // ---- Morph deck pump family (INT-1, 2026-11-11). Every one is a payload term read inside the ONE
    // shared ApplyTrickPayload (executor EffectHandler + rollout apply_one), so parity is structural.
    // Wild Defiance: "Whenever a creature you control becomes the target of an instant or sorcery
    // spell, that creature gets +3/+3 until end of turn." A WATCHER on the permanent carrying it: for
    // every OWN-creature recipient of an instant/sorcery payload, +power/+tough per watcher copy we
    // control, applied FIRST (the trigger goes on the stack above the spell and resolves before it,
    // CR 603.3) so a later doubler (trick_double_power) doubles it. The scan is gated on the deck stamp
    // GameState::deck_has_spell_target_watch. 0 = not a watcher.
    int  spell_target_watch_pump_power = 0;
    int  spell_target_watch_pump_tough = 0;
    // Berserk ("+X/+0 where X is its power") / Legion Leadership ("double target creature's power",
    // CR 701.10): +X/+0 with X = the target's COMBAT power (CombatPowerOf) as the instance resolves --
    // after any watcher trigger and after this spell's own flat part. X locks at resolution, so pumps
    // resolving later are not doubled. Negative power would give -X (CR 701.10e); clamped at 0, which
    // is exact for every pool that has no -N/-N source.
    bool trick_double_power = false;
    // Temur Battle Rage: "Target creature gains double strike until end of turn" ->
    // Permanent::temp_double_strike (read only by CreatureHasDoubleStrike, the one oracle every damage
    // site consults; cleared at cleanup). Distinct from grants_double_strike (a static LORD grant).
    bool grants_temp_double_strike = false;
    // Might of Old Krosa: "+2/+2 ... If you cast this spell during your main phase, that creature gets
    // +4/+4 until end of turn INSTEAD." REPLACES power_bonus/tough_bonus when GameState::phase is a
    // main phase (cast and resolution share the phase in this engine). 0 = no main-phase clause.
    int  mainphase_power_bonus = 0;
    int  mainphase_tough_bonus = 0;
    // Vines of Vastwood: "If this spell was kicked, that creature gets +4/+4 until end of turn." Copied
    // onto the DB-synthesized "(Kicked)" face as its power_bonus/tough_bonus (the face is a full copy,
    // so solo_target_trick is inherited). Kicked solo-target tricks fan PER TARGET in CollectActions.
    int  kicked_power_bonus = 0;
    int  kicked_tough_bonus = 0;
    // Cragplate Baloth (Beasts 2026-11-21): "If this creature was kicked, it enters with four +1/+1 counters on it."
    // An AS-ENTERS replacement (CR 614.1c) read ONLY on the DB-synthesized "(Kicked)" face (kicked_base_name set), in
    // the pre-push window of both cast-entry sites (EffectHandler::EnterBattlefield and TurnSolver's apply_one twin),
    // through PutPlusCounters (a put: a counter doubler applies). Not enters_with_plus_counters: that one fires at the
    // universal enter cascade off the PRINTED card, which the kicked face has already been swapped back to. An
    // unkicked cast and every put route enter with none. 0 = none -> byte-identical.
    int  kicked_enters_with_plus_counters = 0;
    // Tourach, Dread Cantor (Discard Land Destruction 2026-12): "When Tourach enters, if it was kicked, target opponent
    // discards N cards at random." An intervening-if ETB (CR 603.4) read ONLY on the DB-synthesized "(Kicked)" face
    // (kicked_base_name set), AFTER the entry, at both cast-entry sites (EffectHandler::EnterBattlefield and TurnSolver's
    // apply_one twin) by oppdiscard::ResolveKickedEtbRandomDiscard (the shared P20 random body). 0 = none.
    int  kicked_etb_opp_discard_random = 0;
    // Berserk: "At the beginning of the next end step, destroy that creature if it attacked this
    // turn." -> Permanent::destroy_at_end_if_attacked on the target, swept at the beginning of the end
    // step in BOTH worlds (DestroyAttackedAtEndStep): DESTROYED (indestructible survives, no sacrifice
    // watchers) iff Permanent::AttacksThisTurn() > 0. Arms GameState::deck_tracks_attacks.
    bool trick_destroy_at_end_if_attacked = false;
    // Berserk: "Cast this spell only before the combat damage step." Never offered in a post-combat
    // main (GameState::phase == PostCombatMain). Main 1 always satisfies it.
    bool cast_only_before_combat_damage = false;
    // Spellskite: "{U/P}: Change a target of target spell or ability to this creature." Modelled for
    // OUR solo-target tricks only (the passive opponent casts nothing): a searched cast VARIANT of a
    // trick aimed at another own creature A, Action::trick_redirect = this permanent's number, costing
    // one extra {U/P} pip (the phyrexian post-pass emits the 2-life twin). At resolution A "became the
    // target" (watchers fire for A), then Spellskite does (watchers fire again), and the payload lands
    // on Spellskite. See ResolveSoloTargetTrick.
    bool redirects_spell_target_to_self = false;
    // Scale the Heights: "Put a +1/+1 counter on up to one target creature."
    int  counters_on_target = 0;
    // Scale the Heights: "You gain 2 life." (per resolved copy -- faithful escalation of life.)
    // REUSED as the BASE amount of an untargeted "you gain N life" spell (Feed the Clan; Heroes' Reunion
    // and Rest for the Weary, which print "target player" -- see cast_lifegain_target_player), which is
    // the same amount semantics with no target. Safe because every OTHER reader of this field is
    // trick-scoped -- TurnSolver's is inside the `IsSoloTargetTrick` block and DecisionProviders' is
    // MirrorwingProvider::TrickTargetCandidates -- and it is not part of any archetype signature in
    // DetectDecisionProvider, so reusing it cannot misroute a deck's provider.
    int  cast_lifegain = 0;
    // FEROCIOUS (Feed the Clan): "You gain 10 life INSTEAD if you control a creature with power 4 or
    // greater." The upgraded amount, and `ferocious_min_power` is its gate. Ferocious is an ability
    // word (CR 207.2c: italic flavour, no rules meaning of its own), so the CONDITION is the whole
    // thing to model, and per the 2014-09-20 ruling an "instead" ferocious spell gives you ONLY the
    // upgraded effect, never both -- so the resolver emits ONE life-gain event of either the base or
    // this amount, never base+this. 0 = no ferocious clause, whole feature inert.
    //
    // ferocious_min_power DEFAULTS TO 4, NOT 0, and that is deliberate: 4 is a printed constant of
    // the ability word, and the ARMING term is `cast_lifegain_ferocious > 0` (the
    // endstep_lifegain_tokens / endstep_lifegain_threshold precedent, where the threshold likewise
    // defaults nonzero and the count is what arms it). Do NOT "fix" it to 0 to match the
    // 0-is-inert convention: ControlsCreatureWithPower returns true for min_power <= 0, so a 0
    // default would turn the gate permanently ON and make every cast gain the upgraded amount.
    int  cast_lifegain_ferocious = 0;
    int  ferocious_min_power     = 4;
    // LANDFALL (Rest for the Weary): "Target player gains 4 life. Landfall -- If you had a land enter
    // the battlefield under your control this turn, that player gains 8 life INSTEAD." The upgraded
    // amount; the base is cast_lifegain. The same ability-word shape as ferocious directly above, with
    // a different CONDITION: LandEnteredUnderControlThisTurn (SpellEffects.h), checked AS THE SPELL
    // RESOLVES (Scryfall ruling 1) and counting a land PUT by an effect, or one that has since LEFT,
    // exactly like a played one (ruling 3) -- the condition is about the zone-change event, not the
    // land drop. NOT a landfall TRIGGER (no DefHasLandfallTrigger term, the landfall_damage precedent):
    // nothing fires when a land enters; the spell reads history. "Instead" = ONE life-gain event of
    // either amount (ruling 5), never base+this. 0 = no landfall clause, whole feature inert.
    int  cast_lifegain_landfall  = 0;
    // "TARGET PLAYER gains N life" (Heroes' Reunion, Rest for the Weary) rather than Feed the Clan's
    // "YOU gain". The target is a real two-way choice -- us, or the opponent -- carried on
    // Action::player_target (0 = us, 1 = the opponent) through CastRiders to both resolution sites,
    // and resolved by ApplyCastLifegain. The ENGINE enumerates both; DecisionProvider::
    // OffersLifegainOpponentTarget is the PRUNE that drops the opponent variant (default: dropped).
    // Human play is offered both, as a `target` decision at resolution (the Path to Exile shape).
    // false = "you gain": no target, nothing to choose, every existing card byte-identical.
    bool cast_lifegain_target_player = false;
    // STORM on a cast_lifegain spell (Weather the Storm: "You gain 3 life. Storm (When you cast this
    // spell, copy it for each spell cast before it this turn.)"). ApplyCastLifegain resolves the
    // original + one copy per earlier spell = max(1, spells_cast_this_turn) INSTANCES -- the counter
    // is ++'d at this spell's own cast in both worlds before it resolves (the Dragonstorm reading,
    // GameState::spells_cast_this_turn) -- each its OWN GainLife event (every copy is a separate
    // spell resolving, CR 702.40a / 707.10), so lifegain watchers fire once per copy. The count is
    // already folded into the sim key (BuildSimKey's storm fold). Only cast_lifegain consumes it
    // today; false = no storm (byte-identical).
    bool storm = false;
    // Fortifying Draught: "+X/+X where X is the amount of life you gained this turn", computed AT
    // RESOLUTION per copy AFTER that copy's own cast_lifegain (gain first, THEN count -- oracle
    // order), off Player::life_gained_this_turn. So a magnet fan-out escalates: each copy gains its
    // own 2 life before sizing its pump, and the count also picks up the turn's OTHER gains
    // (Kazandu Refuge's ETB, Scale the Heights). 0 = no lifegain-count pump.
    int  pump_per_life_gained_power = 0;
    int  pump_per_life_gained_tough = 0;
    // Luxurious Libation: "Target creature gets +X/+X until end of turn" where X is the {X} PAID.
    // A copy of a spell copies the value of X (CR 707.10), so every instance of a magnet fan-out
    // pumps by the SAME X -- unlike the escalating counters above. Multiplier per point of X.
    int  pump_per_x_power = 0;
    int  pump_per_x_tough = 0;
    // Luxurious Libation: "Create a 1/1 green and white Citizen creature token." Created once per
    // RESOLVED instance (a magnet fan-out makes one per copy, each of which is itself a further
    // copy target next cast). Power 0 AND toughness 0 => no token.
    int  trick_token_power = 0;
    int  trick_token_toughness = 0;
    std::vector<std::string> trick_token_subtypes;
    // Scale the Heights: "You may play an additional land this turn." -> +1
    // Player::bonus_land_drops_this_turn per resolved copy.
    int  grants_extra_land_drop = 0;
    // Twinflame: "create a token that's a copy of that creature, except it has haste. Exile those
    // tokens at the beginning of the next end step." Token = the target's BASE card (copies copy
    // printed characteristics, CR 707.2 -- not counters/until-EOT effects) + Haste keyword +
    // Permanent::exile_at_end (swept at both end-step sites). A token copy of a LEGENDARY target
    // legend-rules immediately; the engine keeps the earlier (original) copy.
    bool token_copy_of_target = false;
    // Twinflame "Strive -- this spell costs {2}{R} more for each target beyond the first." Set =>
    // CollectActions also emits multi-target variants: K extra targets (1..#creatures-1) on the
    // soulfire_own_targets count field (reused; both are "count of extra own-creature targets"),
    // cost += K * strive_cost. WHICH extras is resolved deterministically at resolution (highest
    // printed power first, battlefield order tiebreak) -- a provider-ownable narrowing, disclosed.
    // A strived (multi-target) cast never triggers a copy magnet ("targets only" fails).
    std::optional<ManaCost> strive_cost;

    // Kazandu Refuge: "When this land enters, you gain 1 life." (land ETB, controller gains.)
    int  etb_lifegain = 0;
    // MODAL ETB "choose one -- put a +1/+1 counter on this creature; or you gain N life" (Trufflesnout).
    // BOTH set = the modal trigger; either alone is inert. The MODE is a SEARCHED cast axis: the
    // decision-space post-pass in CollectActions (the ETB CHOICE AXIS) emits one cast variant per mode,
    // chosen_x 1 = the counter(s), 2 = the life, riding the etb_kx channel to FireOwnEtbTriggers in
    // both worlds (the Felidar Guardian vehicle). Unpinned (a put, a rollout leaf) = the provider's
    // EtbModalDefault; human play = the attack_mode chooser (generalised: "trigger":"etb").
    int  etb_modal_self_counters = 0;
    int  etb_modal_lifegain      = 0;
    // A DATA-DRIVEN modal ETB "When this creature enters, choose one -- * ... * ... * ..." (Aether Channeler,
    // W1-1 B: "Create a 1/1 white Bird creature token with flying. / Return another target nonland permanent to its
    // owner's hand. / Draw a card."). One entry per printed mode, in printed order; JSON strings "token" (the shared
    // etb_created_token_* spec + created_token_color, read ONLY when that mode resolves), "bounce_other_nonland" (the
    // Brinelin enter-bounce body made MANDATORY with the source EXCLUDED: PendingEtbBounce::mandatory/exclude_source),
    // "draw" (etb_modal_draw cards, TriggeredDraw). An unknown string is a load error. The MODE is the SEARCHED ETB
    // CHOICE AXIS: chosen_x = mode position + 1, riding etb_kx to FireOwnEtbTriggers in both worlds, on a cast AND an
    // Aether Vial put (E5); DecisionProvider::EtbChoiceCandidates returns the LEGAL modes (CR 700.2b: a mode needing a
    // target is offered only when a target can exist). Unpinned (beyond the horizon) = EtbModalDefault, never the
    // bounce. Human play = the attack_mode chooser (trigger etb), then the `target` decision for the bounce (min 1).
    // Empty = not this kind of modal ETB (byte-identical for every other card).
    enum class EtbModalMode : std::uint8_t { Token, BounceOtherNonland, Draw };
    std::vector<EtbModalMode> etb_modal_modes;
    int  etb_modal_draw = 0;   // the "draw" mode's card count (Aether Channeler: 1)
    // Check land (Rootbound Crag): "enters tapped UNLESS you control a [subtype] or a [subtype]".
    // Non-empty => LandWouldEnterTapped returns tapped iff NO controlled land carries any of these
    // subtypes (the fastland precedent: the shared predicate keeps enumeration pricing and the real
    // drop in lockstep). enters_tapped stays false on the entry (the static flag would double-tap).
    std::vector<std::string> checkland_subtypes;
    // How many such lands (Mystic Sanctuary: "unless you control THREE or more other Islands"). Untapped iff the
    // entering land's controller controls at least this many OTHER lands carrying any of checkland_subtypes. Default 1
    // = every existing check land ("a Mountain or a Forest"), byte-identical. Every reader of checkland_subtypes
    // honours it (LandWouldEnterTapped, the opponent-head mirror, BounceReplayEntersUntapped, WfLandOf) and the land
    // signature keys it (TurnSolver's land-identity string).
    int checkland_min_count = 1;
    // Mystic Sanctuary: "When this land enters untapped, you may put target instant or sorcery card from your graveyard
    // on top of your library." The card types eligible (read off the DEFINITION). Fires only when the land ENTERED
    // untapped (its entry state, before an Amulet's untap) and its abilities are not removed (Blood Sun). WHICH card --
    // or none -- is the land-entry pin (SpellEffects.h ResolveRecurToTopTrigger): 0 = decline, k >= 1 = the k-th
    // distinct eligible name in graveyard order (clamped), -1 = the provider's front (LandEntryPinCandidates).
    std::vector<std::string> etb_untapped_recur_to_top_types;
    int landfall_mill_opponent = 0;
    bool landfall_mill_target_player = false;
    // P6: "Landfall -- Whenever a land you control enters, mill a card." (Icetill Explorer). Mandatory, no target:
    // the CONTROLLER mills this many per land entering (played or put, on either player's turn). A separate key
    // from landfall_mill_opponent on purpose: that one flips DuelChannel's ReadsOpponentLibrary, a self-mill must not.
    int landfall_mill_self = 0;

    // ================= StompySurprise (mono-green elf ramp) =================
    // Every field below is gated (0/false/empty = inert) so other decks stay byte-identical.
    // See docs/design/analysis-stompysurprise.md for the per-card mapping.

    // Elderscale Wurm ETB: "if your life total is less than N, your life total becomes N."
    // (The ongoing damage-floor REPLACEMENT is not modelled -- provably inert: no damage-to-us
    // source exists in this sim; disclosed on the card entry.) 0 = no floor.
    int etb_life_floor = 0;

    // Priest of Titania: "{T}: Add {G} for each Elf ON THE BATTLEFIELD" -- with
    // mana_per_creature_subtype set and feeder 0 on a CREATURE, the dork's per-tap yield is the
    // live subtype count (see IsScaledManaDork / ScaledDorkCount). This flag widens the count to
    // BOTH players' creatures (Priest); false = own side only (Elvish Archdruid).
    bool mana_per_creature_count_all = false;

    // Accomplished Alchemist: "{T}: Add one mana of any color." AND "{T}: Add X mana of any one
    // color, where X is the amount of life you gained this turn." The SAME scaled-dork shape as
    // Priest of Titania, with Player::life_gained_this_turn in place of a subtype count -- so it is
    // the engine's first scaled yield that is NOT a board count.
    //
    // The two abilities collapse EXACTLY to one whose per-tap yield is max(1, life_gained_this_turn),
    // and that is a DOMINANCE argument, not a simplification: both cost only {T}, so exactly one is
    // usable per untap; at X >= 1 the second's option set {X of one chosen colour} contains the
    // first's {1 of that colour} and surplus mana is free (mana burn was removed in 2010); at X == 0
    // the first is strictly better. So there is never a reason to prefer the other mode, and nothing
    // to ask a human either.
    //
    // Unlike a Karoo's produces_amount bundle, the X mana are all ONE colour the controller picks,
    // so both payers must suppress the amt>1-across-multi-colour one-of-each rule for this source
    // (IsSingleColorBurstSource) -- the Three Tree City precedent. The yield RISES mid-turn as life
    // is gained, which is why the sim key folds life_gained_this_turn for a deck holding one and why
    // the mana ceiling declines to prune while a tappable copy is out. It is also never a dead
    // source, unlike a Priest at zero Elves: the floor is 1.
    bool mana_per_life_gained = false;
    // Somberwald Sage: "{T}: Add three mana of any ONE color." A FIXED produces_amount N>1 across a
    // multi-colour produces list that is all ONE chosen colour -- NOT a Karoo one-of-each bundle.
    // Routes through IsSingleColorBurstSource exactly like mana_per_life_gained, so both payers
    // suppress the bundle rule. false = historical behaviour (byte-identical).
    bool produces_one_color = false;

    // Arbor Elf: "{T}: Untap target Forest." Modelled as a G dork that is LIVE only while the
    // controller controls a land with this subtype -- equivalent in a single-main goldfish
    // (each Arbor untap lets one Forest tap once more: N Arbors + >=1 Forest = +N G).
    std::string mana_requires_land_subtype;
    // Human play of an untap-land mana source exposes the literal target as a
    // main-phase action. Autonomous search keeps the equivalent mana abstraction.
    bool untap_target_land = false;

    // Craterhoof Behemoth ETB: "creatures you control gain trample and get +X/+X until end of
    // turn, where X is the number of creatures you control" (X counted AFTER it enters, so it
    // includes itself). Applied as temp_power/tough bonuses to every own creature on the
    // battlefield at resolution (later arrivals correctly excluded, CR 611.2c). The trample
    // grant is inert (passive opponent never blocks) and not modelled -- disclosed.
    bool etb_team_pump_per_creature = false;
    // End-Raze Forerunners ETB (Boars I3a): "other creatures you control get +P/+T and gain vigilance and
    // trample until end of turn". Temp bonuses on every OTHER own creature / animated permanent at
    // RESOLUTION (CR 608.2h; later arrivals get nothing, CR 611.2c), in the shared FireOwnEtbTriggersBody
    // beside Craterhoof (both worlds, every entry route). The vigilance grant sets Permanent::temp_vigilance
    // (read by CreatureHasVigilance). The trample grant is inert (nothing blocks; D2, PROVISIONAL).
    int  etb_other_creatures_pump_power = 0;
    int  etb_other_creatures_pump_tough = 0;
    bool etb_other_creatures_grant_vigilance = false;
    // Raggadragga, Goreguts Boss (Boars I3b). Three clauses, each with ONE shared site in SpellEffects.h:
    //   * lord_affects_mana_ability_creatures (+ power_bonus / tough_bonus): "Each creature you control with a
    //     mana ability gets +2/+2" -- a ComputeLordBonus match on CreatureHasManaAbility (HAS the ability, not
    //     can-use: a summoning-sick Birds is pumped). Layer 7c, both worlds through the one lord walk.
    //   * attack_untap_mana_ability_attackers: "Whenever a creature you control with a mana ability attacks,
    //     untap it." DECLARED attackers only (AttackUntapManaAttackers at declare-attackers, UntapManaAttackers
    //     right after ResolveCombatDamage -- the Jorn shape, both combats); main 2 via UntapSecondMainLive.
    //   * cast_trigger_untap_pump_target_min_spent (+ _power / _tough / _grants_trample): "Whenever you cast a
    //     spell, if at least N mana was spent to cast it, untap target creature. It gets +P/+T and gains
    //     trample until end of turn." Read off FireOnCastTriggers' mana_spent; the target is the searched
    //     cast-trigger target (Plan::cast_trigger_target_choice, creatures only). Trample recorded, inert (D2).
    bool lord_affects_mana_ability_creatures = false;
    bool attack_untap_mana_ability_attackers = false;
    int  cast_trigger_untap_pump_target_min_spent = 0;
    int  cast_trigger_untap_pump_power = 0;
    int  cast_trigger_untap_pump_tough = 0;
    bool cast_trigger_untap_pump_grants_trample = false;
    // Hullbreaker Horror + Brinelin, the Moon Kraken (Sea Creatures I4). ONE optional, targeted "return target
    // nonland permanent to its owner's hand" trigger body (ChooseBounceTrigger / ResolveBounceTrigger, the shared
    // ReturnPermanentToOwnersHand), fired from two sites:
    //   * cast_trigger_bounce_nonland (+ cast_trigger_bounce_min_mv): a battlefield cast-watcher in the shared
    //     FireOnCastTriggers -- "Whenever you cast a spell [with mana value N or greater], you may return target
    //     nonland permanent ..." (Hullbreaker's "choose up to one" mode 2; Brinelin's MV>=6 clause). The PRINTED
    //     mana value gates (a reduction never changes MV). Never triggers off itself (it is on the stack).
    //   * cast_trigger_bounce_spell_opponent: Hullbreaker's mode 1, "return target spell you don't control to its
    //     owner's hand" -- the legal set is the opponent's spells on the stack (always EMPTY against the goldfish).
    //   * etb_bounce_nonland: Brinelin's "When Brinelin enters, you may return target nonland permanent ...",
    //     RECORDED by FireOwnEtbTriggersBody and resolved at each world's post-resolution drain (after the legend
    //     rule, DrainPendingEtbBounces).
    // Either side's permanents are legal (ours included); decline is always an option. In SEARCH the per-instance
    // target is the searched cast-trigger rank digit (Plan::cast_trigger_target_choice), unless the deck's
    // provider prunes to decline (BounceTriggerDeclineOnly: Sea Creatures, USER 2026-11-16); human play picks on
    // the board with a (no target) option.
    bool cast_trigger_bounce_nonland = false;
    int  cast_trigger_bounce_min_mv = 0;
    bool cast_trigger_bounce_spell_opponent = false;
    bool etb_bounce_nonland = false;
    // Decimator of the Provinces (Boars I4). Two clauses:
    //   * emerge_cost "{6}{G}{G}{G}": EMERGE (CR 702.119) -- an ALTERNATIVE cost, "sacrifice a creature and pay
    //     the emerge cost reduced by that creature's mana value". A searched cast variant (Action::emerge, one
    //     per victim class off the SAC-ANY-CREATURE post-pass, sharing hand_index with the hard cast). Bill =
    //     EmergeCastCost (ManaPayment.h): EffectiveSpellCostWithBase(emerge_cost) -- every reducer, so Herald's
    //     Horn applies (CR 601.2f) -- minus the victim's printed MV off GENERIC only, floored at 0. Mana value
    //     stays the printed one. Read the sacrifice through CastSacsCreature(params, emerge) -- NEVER fold it
    //     into HasSacCreatureAdditionalCost (that predicate is params-only and would sacrifice on the hard cast).
    //   * cast_trigger_team_pump_power / _tough (+ _trample, recorded, INERT -- D2): "When you cast this spell,
    //     creatures you control get +P/+T [and gain trample] until end of turn." TriggerKind::CastTeamPump in
    //     the executor, the inline twin in the rollout's apply_one, ONE resolver (ResolveCastTriggerTeamPump).
    //     It resolves before the spell, so the spell itself is never pumped.
    std::optional<ManaCost> emerge_cost;
    int  cast_trigger_team_pump_power = 0;
    int  cast_trigger_team_pump_tough = 0;
    bool cast_trigger_team_pump_trample = false;
    // Ilharg, the Raze-Boar (Boars I5a). Two clauses, split on purpose (a Sneak Attack-style card would put
    // without the return):
    //   * attack_put_creature_from_hand: "Whenever [this] attacks, you may put a creature card from your hand
    //     onto the battlefield tapped and attacking." CREATURE-SCOPED (the source must be a DECLARED attacker).
    //     ONE shared body, FireAttackPutFromHand (SpellEffects.h), at the same point in both combats. The card
    //     to put (or decline) is the searched GameState::scripted_attack_put pin (Plan::attack_put_choice).
    //   * attack_put_return_at_end_step: "Return that creature to your hand at the beginning of the next end
    //     step." -> Permanent::return_at_end_step on the put body, swept by PerformEndStepDelayedReturns at both
    //     end-step sites. Requires attack_put_creature_from_hand (the loader throws otherwise).
    bool attack_put_creature_from_hand = false;
    bool attack_put_return_at_end_step = false;
    // Ilharg, the Raze-Boar's death clause (Boars I5b item 3): "When [this] dies ..., you may put it into its
    // owner's library N-th from the top." A TRIGGER (CR 603.6c leaves-the-battlefield; CR 700.4 dies): the card did
    // reach the graveyard, so every dies-watcher still fires; then, if the "may" is taken, the newest graveyard copy
    // (by m_number) is inserted at library index min(N-1, size) -- a library shorter than N-1 cards takes it at the
    // bottom (the Long-Term Plans clamp). 0 = no such clause. Resolved in OnCreatureDies (SpellEffects.h), shared by
    // both worlds. The "may" is SEARCHED: the cast that causes the death carries Action::dies_tuck (an emerge victim,
    // a legend-rule loser), an attack put of a legendary duplicate carries it in Plan::attack_put_choice's tuck bit;
    // human play asks through the `dig` yes/no. The EXILE half ("or is put into exile from the battlefield") is not
    // wired (D3 PROVISIONAL: nothing in Boars can exile our permanent).
    int  dies_to_library_position = 0;
    // Sin, Unending Cataclysm's death clause (Sea Creatures, 2026-11-18): "When Sin dies, put its counters on target
    // creature you control, then shuffle this card into its owner's library." A TARGETED dies TRIGGER (CR 603.6c /
    // 700.4), resolved in OnCreatureDies (SpellEffects.h, ResolveDiesCountersToOwnCreature), shared by both worlds.
    // "Its counters" is LAST-KNOWN information (CR 608.2h): the same number of EACH KIND the permanent carried as it
    // left the battlefield (Scryfall ruling 2025-06-06: a PUT, not a move, so a doubler applies), captured at the
    // death site by DyingCountersTotal. No legal target as it triggers (CR 603.3d) -> the ability is removed and the
    // card stays in the graveyard (ruling: an illegal target -> "none of its effects will happen"). A token copy puts
    // the counters but is not a card, so nothing is shuffled (CR 111.7). false = no such clause.
    bool dies_put_counters_on_own_creature_shuffle_self = false;
    // Ghalta, Stampede Tyrant: "When this creature enters, put any number of creature cards from
    // your hand onto the battlefield." Modelled as ALL creature cards -- see the resolution site in
    // SpellEffects.h for why that is weakly dominant against a passive opponent, and for the
    // enter-then-trigger ordering that makes a deployed Craterhoof count the whole team.
    bool etb_put_creature_cards_from_hand = false;

    // Mirri's Guile: "At the beginning of your upkeep, you may look at the top three cards of
    // your library, then put them back in any order." N = 3. NO bottoming, NO shuffle (the
    // Ponder family, not scry). Provider-ordered wanted-first; human reorder chooser fires in
    // the viewer. 0 = no upkeep reorder.
    int upkeep_reorder = 0;

    // ---- SAGA (CR 714) -- the scheduling half, shared by every Saga --------------------------
    // saga_chapters = the number of chapters (III -> 3); 0 means "not a Saga" and keeps every
    // other card byte-identical. The permanent carries Permanent::lore_counters: one as it enters
    // (CR 714.2a, an as-enters replacement -- so chapter I resolves the turn it lands), one more
    // after its controller's draw step (CR 714.2b), and the Saga is sacrificed once the final
    // chapter has resolved (CR 714.4). Advanced by AdvanceSagas() in BOTH worlds.
    int  saga_chapters = 0;

    // ---- SAGA chapter effects, keyed by chapter number ---------------------------------------
    // Each is inert when 0/empty, so a partially-modelled Saga still ticks and sacrifices on time.
    //
    // Chapter I (World War Hulk): "The next red or green creature spell you cast this turn can be
    // cast without paying its mana cost." Grants ONE charge on the shared free-cast bank
    // (GameState::free_casts_available) carrying the colour restriction named here, which expires
    // with the turn because both worlds zero the bank at untap. Empty = no chapter-I free cast.
    std::string saga_ch1_free_cast_creature_colors;

    // Chapter II (World War Hulk): "Put three +1/+1 counters on target creature you control."
    int  saga_ch2_counters_on_target = 0;

    // Chapter III (World War Hulk): "Choose target creature you control. Until end of turn, double
    // its power and toughness and it gains trample." The trample half is NOT modelled and is
    // provably inert (the passive opponent never blocks, so excess damage through blockers never
    // occurs -- the same disclosure Craterhoof's trample grant carries).
    bool saga_ch3_double_pt_target = false;

    // ---- Sea Creatures I3 (2026-11-17): Kiora Bests the Sea God + Summon: Leviathan ----------
    // Chapter I token (Kiora: "Create an 8/8 blue Kraken creature token with hexproof."): one token
    // through the shared CreateToken chokepoint (Doubling Season-aware). power 0 = no chapter-I token.
    // The flat per-trigger token-spec convention of landfall_token_* / attack_token_*.
    int                      saga_ch1_token_power = 0;
    int                      saga_ch1_token_toughness = 0;
    std::vector<std::string> saga_ch1_token_subtypes;
    std::string              saga_ch1_token_color;          // colour-letter string (BuildTokenProto)
    std::vector<std::string> saga_ch1_token_keywords;       // token-legal subset (BuildTokenProto)
    // Chapter I mass bounce (Summon: Leviathan: "Return each creature that isn't a Kraken, Leviathan,
    // Merfolk, Octopus, or Serpent to its owner's hand."): the shared PerformBounceAllCreaturesExcept
    // (Whelming Wave's body) with THIS list as the exception. Non-empty = the chapter bounces.
    std::vector<std::string> saga_ch1_bounce_creatures_except_subtypes;
    // Chapter II (Kiora): "Tap all nonland permanents target opponent controls." The "they don't untap
    // during their controller's next untap step" rider is a PROVISIONAL deferral (ledger Q13).
    bool                     saga_ch2_tap_opp_nonland = false;
    // Chapter III (Kiora): "Gain control of target permanent an opponent controls. Untap it." Searched
    // target via the chapter-target rank pin (GameState::scripted_saga_target).
    bool                     saga_ch3_gain_control_opp_permanent = false;
    // P27 (control batch 5): Confusion in the Ranks -- "Whenever an artifact, creature, or enchantment enters, its
    // controller chooses target permanent another player controls that shares a card type with it. Exchange control of
    // those permanents." An ANY-SIDE enter watcher, itself included, on EVERY enter route (FireExchangeWatchers); the
    // ENTRANT's controller chooses (searched: Action::exchange_pin -> GameState::scripted_exchange_*); resolved by
    // ExchangeControl (CR 701.12b void checks). Stamped per game as GameState::kCtlExchangeWatcher (CtlLayerBits).
    bool                     enters_exchange_control_shared_type = false;
    // Summon: Leviathan II, III: "Until end of turn, whenever a Kraken, Leviathan, Merfolk, Octopus, or
    // Serpent attacks, draw a card." Bit n set = chapter n creates one until-end-of-turn INSTANCE
    // (GameState::eot_attack_draw_n). JSON: saga_eot_attack_draw_chapters, a list of chapter numbers.
    std::uint8_t             saga_eot_attack_draw_chapter_mask = 0;
    std::vector<std::string> saga_eot_attack_draw_subtypes;

    // Vaultborn Tyrant: "Whenever this creature or another creature you control with power 4 or
    // greater enters, you gain 3 life and draw a card." Extends the own_creature_enters_lifegain
    // watcher with a minimum-power filter (effective power incl. counters/lords), a draw rider,
    // and self-inclusion (the watcher fires for its OWN enter too).
    int  creature_enters_min_power     = 0;
    int  own_creature_enters_draw      = 0;
    bool creature_enters_includes_self = false;
    // W1-7: GENESIS CHAMBER (control batch 5). "Whenever a nontoken creature enters, if this artifact is untapped, that
    // creature's controller creates a 1/1 colorless Myr artifact creature token." An ANY-SIDE watcher clause in
    // FireCreatureEnterWatchers (the Soul Warden scope): the ENTRANT must be nontoken; intervening-if "untapped"
    // (watcher_requires_untapped) checked as it triggers and again as it resolves (CR 603.4); the token goes to the
    // entrant's CONTROLLER read on resolution. The token spec: watcher_token_power / _toughness / _subtypes / _color /
    // _types (the S6 ARTIFACT TOKEN CORE: _types ["Artifact"] makes it an artifact creature, CreateTokenWithTypes).
    // A DefHasCreatureEnterWatcher term. Zero / false / empty on every existing card.
    // W1-7: The Great Henge -- "Whenever a nontoken creature you control enters, put a +1/+1 counter on it and draw a
    // card." own_nontoken_creature_enters_counter = the counters (a DefHasCreatureEnterWatcher term; Surrak's counter
    // path without the haste); the draw is own_creature_enters_draw with creature_enters_nontoken_only (a FILTER on the
    // draw-only block: a token entrant draws nothing). The draw happens even if the counter cannot be placed (ruling).
    int  own_nontoken_creature_enters_counter = 0;
    bool creature_enters_nontoken_only        = false;
    bool nontoken_creature_enters_token_for_its_controller = false;
    bool watcher_requires_untapped = false;
    int  watcher_token_power       = 0;
    int  watcher_token_toughness   = 0;
    std::vector<std::string> watcher_token_subtypes;
    std::vector<std::string> watcher_token_types;
    std::string              watcher_token_color;
    // Enduring Innocence: "Whenever one or more other creatures you control with power 2 or LESS enter,
    // draw a card. This ability triggers only once each turn." A DRAW-ONLY own-lane enter watcher (no
    // lifegain payload) read in FireCreatureEnterWatchers:
    //   creature_enters_max_power -- the ENTRANT's live power (counters + lords + Serra Ascendant's
    //     30-life pump, the same entered_power_now() read the min-power filter uses) must be <= this.
    //     < 0 = no maximum (byte-identical for every other watcher).
    //   own_creature_enters_draw_once_each_turn -- once each turn PER COPY, tracked on
    //     Permanent::storied_draw_used_this_turn (reset at OUR untap in both worlds and already folded
    //     everywhere a mid-turn flag must be). "One or more ... enter" fires per entrant under this cap,
    //     which is the same thing.
    int  creature_enters_max_power = -1;
    bool own_creature_enters_draw_once_each_turn = false;
    // Enduring Innocence: "When Enduring Innocence dies, if it was a creature, return it to the
    // battlefield under its owner's control. It's an enchantment. (It's not a creature.)" OnCreatureDies:
    // a NONTOKEN that was a creature (LKI: the battlefield copy's type mask) is returned from the
    // graveyard through PutCardOntoBattlefield with CardType::Creature REMOVED before it enters
    // (Permanent::enduring_noncreature), so it cannot attack, is not a creature entering, and a later
    // death does not return it (the intervening if). false = off.
    bool dies_return_as_noncreature_enchantment = false;

    // ---- TRIBAL enter-watcher filter + payloads (Angels, 2026-09-17) -------------------------
    // enters_watch_subtypes: a subtype OR-filter on the ENTERING creature, the same shape and the
    // same site as creature_enters_min_power above -- one axis over. Empty = unfiltered, so every
    // prior watcher (Soul Warden, Suture Priest, Daxos, Vaultborn Tyrant) is byte-identical and
    // no ground truth moves. A VECTOR, not a scalar, because Righteous Valkyrie watches "another
    // Angel OR CLERIC you control"; a scalar would have forced a second competing param. Three
    // Angels-deck cards share this one filter: Bishop of Wings (gain 4), Seraph Sanctuary (gain
    // 1 -- note the watcher is a LAND, which works because the watcher loop scans every
    // battlefield permanent, not only creatures) and Righteous Valkyrie (gain the entrant's
    // toughness).
    std::vector<std::string> enters_watch_subtypes;
    // Forerunner of the Coalition: "Whenever another Pirate YOU CONTROL enters, each opponent LOSES
    // N life." Filtered by enters_watch_subtypes; fired in FireCreatureEnterWatchers as life LOSS
    // (not damage) x gamesetup::OpponentHeads(). NOT opp_creature_enters_life_loss (Suture Priest:
    // the ENTRANT's controller loses, and it is the `gift` routing signature).
    int  own_creature_enters_opp_life_loss = 0;
    // Purphoros, God of the Forge: same "another creature you control enters" scope,
    // but this is damage (not life loss), so damage watchers must see each event.
    int  own_creature_enters_opp_damage = 0;
    // Giada, Font of Hope: "Each OTHER Angel you control enters with an additional +1/+1 counter
    // on it for each Angel you ALREADY control." A REPLACEMENT EFFECT (CR 614), not a trigger --
    // applied in FireEtbWatchers ABOVE the FireCreatureEnterWatchers call, so the counters are on
    // the body before any enter trigger reads it (Righteous Valkyrie gains the entrant's
    // TOUGHNESS). `_subtype` both gates the entrant and is what gets counted on the battlefield;
    // `_per_each` is the counters per already-controlled match (1 for Giada). 0/empty = off.
    // "ALREADY control" excludes the entrant and INCLUDES the watcher itself (Scryfall ruling
    // 2024-11-08), so it is >= 1 whenever the effect applies.
    std::string other_subtype_enters_counters_subtype;
    int         other_subtype_enters_counters_per_each = 0;
    // own_creature_enters_lifegain_toughness: the gain is the ENTERING creature's live effective
    // toughness (base + counters + lords + anthems) rather than the flat
    // own_creature_enters_lifegain amount. Righteous Valkyrie. This is deliberately the LIVE
    // toughness, not the printed one, because in this deck the entrant is routinely bigger than
    // its card: Giada, Font of Hope applies +1/+1 counters AS the Angel enters (a CR 614
    // replacement, so the counters are already on it when this trigger resolves) and Lyra
    // Dawnbringer's lord adds +1/+1 on top.
    bool own_creature_enters_lifegain_toughness = false;
    // own_creature_enters_self_counters: put N +1/+1 counters on THIS permanent when a matching
    // creature enters (Youthful Valkyrie: "Whenever another Angel you control enters, put a
    // +1/+1 counter on this creature"). Added through the AddPlusCounters chokepoint so the
    // counters MERGE into one entry -- BuildSimKey folds each Counter entry separately, so
    // un-merged entries would split the transposition key for boards that are actually identical.
    int  own_creature_enters_self_counters = 0;
    // Mausoleum Wanderer: "Whenever another <enters_watch_subtypes> you control enters, this creature
    // gets +P/+T until end of turn." The until-EOT twin of own_creature_enters_self_counters: the payload
    // goes to temp_power_bonus / temp_tough_bonus (cleared by both cleanup sites), NOT a counter. Fired
    // from FireCreatureEnterWatchers; a DefHasCreatureEnterWatcher term. 0 = inert.
    int  own_creature_enters_self_temp_power = 0;
    int  own_creature_enters_self_temp_tough = 0;
    // Surrak and Goreclaw: the trigger puts counters on another nontoken
    // creature entering under this permanent's controller and grants haste.
    int  other_nontoken_enters_counter_haste = 0;
    // Hamletback Goliath: "Whenever another creature enters, you may put X +1/+1 counters on this
    // creature, where X is that creature's power." Distinct from own_creature_enters_self_counters
    // directly above in BOTH respects: the scope is ANY controller (the oracle has no "you
    // control" qualifier -- this is the any_creature_enters_lifegain lane, not the own_* lane),
    // and the amount is the ENTRANT's live effective power via entered_power_now() (printed +
    // counters + temp + ComputeLordBonus), which is the rules-correct "power as it exists on the
    // battlefield" (CR 608.2). A SEPARATE param deliberately: setting own_creature_enters_self_
    // counters instead would silently trip the ANGELS archetype signature in
    // DetectDecisionProvider and route the whole deck to AngelsProvider. false = inert.
    bool any_creature_enters_self_counters_power = false;
    // Risen Reef: "Whenever this creature or another Elemental you control enters, look at the top
    // card of your library. If it's a land card, you may put it onto the battlefield tapped. If you
    // don't put the card onto the battlefield, put it into your hand." A creature-ENTERS watcher in
    // the own-controller lane, filtered by enters_watch_subtypes on the ENTRANT's LIVE battlefield
    // subtypes (so a Metallic Mimic that chose Elemental counts), and self-inclusive when
    // creature_enters_includes_self is also set ("this creature or another"). RECORDED by
    // FireCreatureEnterWatchers and RESOLVED at the end of the outermost FireOwnEtbTriggers
    // (core/SpellEffects.h, "LOOK-TOP WATCHERS"): the land put appends a permanent and a put Karoo's
    // bounce erases one, so resolving inside the watcher walk would move the slots the cascade's
    // callers hold. The land-vs-hand choice is SEARCHED (Plan::look_top_pins), the provider's
    // LookTopLandToBattlefield is only its default. false = inert.
    bool enters_look_top_land_or_hand = false;

    // Vaultborn Tyrant: "When this creature dies, if it's not a token, create a token that's a
    // copy of it ..." -> a token copy of the card (same name -> the copy's own params stay live:
    // its enter fires the watcher above; being is_token it never re-copies itself).
    // "except it's an artifact in addition" is cosmetic here (nothing reads artifact-ness of a
    // creature token in this deck) -- disclosed.
    bool dies_trigger_copy_self_token = false;

    // Natural Order: tutor target must ALSO have this color ("G" = green creature card).
    // Applied on top of tutor_types in every tutor path. Empty = no color filter.
    std::string tutor_color;
    // Natural Order: "As an additional cost to cast this spell, sacrifice a creature" of this
    // color ("G"). The searched victim rides Action/StackEntry::sac_victim_id (one cast variant
    // per own matching creature); the sacrifice is paid at cast time (before resolution) and
    // fires the death cascade (dies-watchers, shuffle-back). Empty = no such cost.
    std::string sac_additional_creature_color;
    // Diabolic Intent / Culling the Weak: "As an additional cost to cast this spell, sacrifice a
    // creature" -- ANY creature (no colour filter). The GENERIC form of the cost above; read ONLY
    // through HasSacCreatureAdditionalCost / SacCreatureCostFoldsByReadiness (below), never directly.
    // Unlike the legacy colour route (Natural Order, whose victim fold and rollout position are
    // left byte-identical pending their own A/B), this route:
    //   * pays the sacrifice at the GENERIC cast site in BOTH worlds (the executor's
    //     CastSpellFromHand already did; the rollout used to pay it only inside the
    //     tutor_to_battlefield_single branch -- the lockstep hole a to-hand tutor or a ritual
    //     with the cost fell into);
    //   * folds victims by IDENTITY + READINESS (SacReadinessVictimReps), not by name alone;
    //   * offers same-plan HAND creatures as victims at collection time (Action::
    //     trick_hand_target carries the co-cast requirement), so "cast a creature, then sacrifice
    //     it" is enumerable on an empty board too;
    //   * is uncastable with no legal victim.
    bool sac_additional_creature = false;
    // ---- SHADOWBORN INT-2 (2026-11-03) ----------------------------------------------------------
    // Shadowborn Apostle: "{B}, Sacrifice six creatures named Shadowborn Apostle: Search your library
    // for a Demon creature card, put it onto the battlefield, then shuffle." PermAbilityMode::
    // SacNamedTutorPut. sac_named_count = how many creatures NAMED LIKE THIS CARD the cost sacrifices
    // (0 = no such ability); sac_named_activation_cost = the mana half. NO {T}: summoning-sick and
    // tapped copies are legal victims and the source may be one of them. The search reads the card's
    // own tutor_types / tutor_required_subtype / tutor_shuffle_after (the Birthing Pod precedent:
    // no tutor_to_hand / _top / _battlefield_single flag, so no cast-time tutor site fires).
    int                     sac_named_count = 0;
    std::optional<ManaCost> sac_named_activation_cost;
    // "...a Demon creature card": a SUBTYPE conjunct on top of tutor_types (which is an OR-list of
    // type names) -- applied in TutorNumericFilterOk and PerformTutorToBattlefield's type match, so
    // every tutor filter site honours it. Empty = no subtype restriction (byte-identical).
    std::string             tutor_required_subtype;
    // Abhorrent Overlord: "When this creature enters, create a number of 1/1 black Harpy creature
    // tokens with flying equal to your devotion to black." The colour whose devotion (DevotionTo, read
    // at resolution with the creature already on the battlefield) is the token count; the token is the
    // shared etb_created_token_* spec. Empty = no such trigger.
    std::string             etb_tokens_per_devotion_color;
    // Abhorrent Overlord: "At the beginning of your upkeep, sacrifice a creature." MANDATORY; the victim
    // (any creature we control, this one included) is SEARCHED: the previous turn's plan pins its rank
    // (Plan::demon_trigger_choice -> GameState::scripted_demon_trigger). 0 = no such trigger.
    int                     upkeep_sacrifice_creature = 0;
    // Reaper from the Abyss: "Morbid -- At the beginning of each end step, if a creature died this
    // turn, destroy target non-<excluded subtype> creature." MANDATORY targeted destroy over BOTH
    // sides' creatures; the target is SEARCHED (Plan::demon_trigger_choice, low field). false = none.
    bool                    endstep_morbid_destroy_target_creature = false;
    std::string             endstep_destroy_excluded_subtype;
    // Sire of Insanity: "At the beginning of each end step, each player discards their hand." No choice.
    bool                    endstep_each_player_discards_hand = false;
    // Jetmir, Nexus of Revels: a TIERED creature-count anthem. "Creatures you control get +P/+0 [and
    // have <kw_i>] as long as you control <tiers[i]> or more creatures", cumulative over the tiers
    // met. Self-inclusive (every creature we control counts, tokens and sick bodies included).
    // Empty tiers = no such anthem.
    std::vector<int>         creature_count_anthem_tiers;
    int                      creature_count_anthem_power = 0;
    std::vector<std::string> creature_count_anthem_keywords;
    // Lake of the Dead: "If this land would enter, sacrifice a <subtype> instead. If you do, put
    // this land onto the battlefield. If you don't, put it into its owner's graveyard." Resolved in
    // the shared land drop (PlayLandCore) BEFORE the land enters. Empty = no such replacement.
    std::string etb_replace_sacrifice_land_subtype;
    // Lotus Vale / Scorched Ruins: "If this land would enter, sacrifice two untapped lands instead. If you do,
    // put this land onto the battlefield. If you don't, put it into its owner's graveyard." The count of
    // UNTAPPED lands the entry REPLACEMENT eats (CR 614.1c: applied before the land exists, so no tap-first
    // float -- a tapped land is not a legal victim). 0 = no such replacement. Which ones = the land-entry pin
    // (LotusSacrificePicks, SpellEffects.h).
    int etb_replace_sacrifice_untapped_lands = 0;
    // Lotus Field: "When this land enters, sacrifice two lands." A TRIGGER (ResolveLandEnterEtbExtras / the land
    // drop's trigger step): any lands, itself included, tapped or not -- an untapped victim is tapped for its
    // mana in response first (FloatLandBeforeSacrifice); with fewer than N lands, every land. 0 = none.
    int etb_sacrifice_lands = 0;
    // Blood Sun: "All lands lose all abilities except mana abilities." (CR 613.1f, layer 6; both controllers' lands).
    // Read ONLY through LandNonManaAbilitiesSuppressed (core/LandAbilityLoss.h), which every land-entry and tap-trigger
    // chokepoint consults; gated per game by GameState::deck_has_land_ability_loss, so every deck without a Blood Sun
    // is byte-identical. docs/design/blood-sun-pipeline.md section 2.
    bool lands_lose_nonmana_abilities = false;
    // City of Brass: its tap_self_damage is a TRIGGERED ability ("Whenever this land becomes tapped, it deals 1 damage
    // to you"), NOT part of its mana ability (a painland's / Ancient Tomb's damage is). Read ONLY under Blood Sun's
    // suppression (the land's mana-only projection drops the damage), so it is byte-identical everywhere else.
    bool tap_self_damage_is_trigger = false;
    // Lake of the Dead's crack: "{T}, Sacrifice a <subtype>: Add ..." -- with this set, the
    // sac_for_mana ability TAPS the source (it stays) and sacrifices ANOTHER land with this subtype
    // instead of the source itself (ApplySacForMana). Empty = the Lotus / Dwarven Ruins self-sac.
    std::string sac_for_mana_victim_land_subtype;
    // Natural Order / Turntimber front: tutor_to_battlefield puts exactly ONE card (the searched
    // tutor_target). Distinguishes the single-target shape from Dragonstorm's storm-count put.
    bool tutor_to_battlefield_single = false;

    // Call of the Wild: "{cost}: Reveal the top card of your library. If it's a creature card,
    // put it onto the battlefield. Otherwise, put it into your graveyard." Repeatable; the
    // search chooses how many activations (clairvoyant top). nullopt = no such ability.
    std::optional<ManaCost> activated_reveal_top_cost;

    // Wirewood Lodge: "{cost}, {T}: Untap target <subtype>." An activated ability action; the
    // untap target is auto-resolved to the highest-yield tapped matching creature (weakly
    // dominant for mana purposes -- disclosed). nullopt/empty = no such ability.
    std::optional<ManaCost> untap_creature_cost;
    std::string             untap_creature_subtype;

    // ---- ACTIVATED UNTAPPERS (AccomplishedAlchemist chunk C2a, 2026-10-18) -----------------------
    // Four printed shapes, one Action kind (Action::Kind::ActivateUntap, shape in gy_exile_mode) and
    // ONE shared resolver (ApplyActivatedUntap, SpellEffects.h) used by the rollout AND the executor.
    // Every field is nullopt / 0 inert, so every deck without one of these cards is byte-identical.
    //   untap_enchanted_cost        -- Crab Umbra: "{2}{U}: Untap enchanted creature." On an AURA;
    //                                  no {T}, so repeatable (searched count K). Shape 1.
    //   soulbond_grants_untap_self_cost
    //                               -- Galvanic Alchemist: "As long as this creature is paired with
    //                                  another creature, each of those creatures has '{2}{U}: Untap
    //                                  this creature.'" On the SOULBOND card; the granted ability
    //                                  lives on BOTH halves of a live pair (CreatureUntapAbilityCost
    //                                  is the one oracle). Shape 2.
    //   untap_target_creature_cost  -- Staff of Domination: "{3}, {T}: Untap target creature." The
    //                                  TARGET is a searched axis (one variant per legal creature).
    //                                  Shape 3. Unlike Wirewood Lodge's untap_creature_cost there is
    //                                  no subtype and no auto-target.
    //   self_untap_cost             -- Staff of Domination: "{1}: Untap this artifact." Never an
    //                                  action of its own: untapping an untapped Staff does nothing, so
    //                                  it is only ever worth paying to re-enable one of the Staff's {T}
    //                                  abilities, and that is exactly how it is modelled -- the
    //                                  resolver pays it ahead of each repeat of a {T} ability (shape 3's
    //                                  K, and the K of the Staff's {T} PermAbility modes) whenever the
    //                                  Staff is tapped. See ApplyActivatedUntap.
    //   untap_pump_cost / _power / _tough
    //                               -- Seedcradle Witch: "{2}{G}{W}: Target creature gets +3/+3 until
    //                                  end of turn. Untap that creature." Searched target, repeatable
    //                                  (no {T}). Shape 4.
    std::optional<ManaCost> untap_enchanted_cost;
    std::optional<ManaCost> soulbond_grants_untap_self_cost;
    std::optional<ManaCost> untap_target_creature_cost;
    std::optional<ManaCost> self_untap_cost;
    std::optional<ManaCost> untap_pump_cost;
    int                     untap_pump_power = 0;
    int                     untap_pump_tough = 0;

    // Terastodon ETB: "destroy up to three target noncreature permanents; for each, its
    // controller creates a 3/3 green Elephant token." The passive opponent controls no
    // noncreature permanents, so the live mode is destroying OUR OWN -- candidates narrowed to
    // own Forests (tapped first; provider-style narrowing, disclosed). K = 0..this rides
    // Action/StackEntry::chosen_x; the 3/3 Elephant spec reuses etb_created_token_*. 0 = off.
    int etb_destroy_own_noncreature_max = 0;

    // Turntimber Symbiosis back face ("Turntimber, Serpentine Wood"): "As this land enters, you
    // may pay 3 life. If you don't, it enters tapped." Placed on the SYNTHESIZED back face as
    // etb_pay_life_to_untap (shock-land semantics). Also marks the FRONT (a nonland) as having
    // a playable MDFC land back -> land enumeration offers it. 0 = no life-or-tapped choice.
    int mdfc_back_pay_life = 0;
    // Legion Leadership // Legion Stronghold: "This land enters tapped." The synthesized nonland-front
    // back face ALWAYS enters tapped (no life alternative). false = untapped unless mdfc_back_pay_life.
    bool mdfc_back_enters_tapped = false;

    // Turntimber Symbiosis front: "Look at the top N cards of your library. You may put a
    // creature card from among them onto the battlefield. If that card has mana value
    // <= look_put_counter_bonus_max_mv, it enters with look_put_counter_bonus additional +1/+1
    // counters. Put the rest on the bottom in a random order" (deterministic order --
    // unobservable in goldfish, Muxus precedent). WHICH creature (or none) is the searched
    // tutor_target axis. 0 = not this mechanic.
    int look_top_put_creature_count = 0;
    int look_put_counter_bonus        = 0;
    int look_put_counter_bonus_max_mv = 0;

    // Colour of the creature tokens this card creates ("G" for Hornet Queen's Insects /
    // Worldspine's Wurms / Terastodon's Elephants). Read by the etb_self / dies_trigger /
    // Terastodon token sites so a green token is legal "sacrifice a green creature" fodder
    // (Natural Order). Empty = colourless token (the historical default; byte-identical).
    std::string created_token_color;

    // Creature tokens this card creates enter with HASTE (Frontline Heroism's "1/1 red Soldier
    // creature token with haste"). Read by the same etb_self / cast-trigger / frontline sites that
    // read created_token_color, so the token is attack-eligible the turn it is made (CanAttackFull
    // reads Keyword::Haste). false = the historical summoning-sick token -> byte-identical.
    bool created_token_haste = false;

    // --- Frontline Heroism ({2}{R} enchantment) --------------------------------------------------
    // "Whenever you cast a spell that targets only a single creature you control, create a 1/1 red
    // Soldier creature token with haste, then copy that spell. The copy targets that token."
    // > 0 = this permanent makes that many token+copy pairs per qualifying cast. The qualifying
    // cast is exactly a solo_target_trick resolving against ONE own creature, so the hook lives in
    // ResolveSoloTargetTrick (shared executor/rollout): the token is created, then appended to the
    // recipient list so the shared payload applier gives it the copy. Uses the cast_token_* spec
    // plus created_token_color / created_token_haste. 0 = off -> byte-identical for every other deck.
    int frontline_copy_tokens = 0;

    // ================= Minotaur tribal (Rakdos aggro) =================
    // Every field below is gated (0/false/empty/-1 = inert) so decks that don't run Minotaurs
    // stay byte-identical. See docs/design/analysis-Minotaur.md for the per-card mapping.

    // Fanatic of Mogis: "When this creature enters, it deals damage to each opponent equal to your
    // devotion to red." Non-empty colour ("R") gates it: on ETB, count that colour's mana symbols
    // across the mana costs of every permanent the controller controls (CR 700.5 devotion --
    // INCLUDING this creature, which is already on the battlefield when its own ETB resolves) and
    // deal that much to the opponent's face through the life-loss sink the win projection reads.
    // A HYBRID pip counts for BOTH its colours (CR 202.2b); the engine's flat representation bakes
    // a hybrid into its FIRST colour, so Boros Reckoner's {R/W}{R/W}{R/W} already reads as red 3 --
    // exact here, and DevotionTo() adds the SECOND colour of each hybrid pip explicitly so a
    // future devotion-to-white card is right too. Empty = no ETB devotion damage.
    std::string etb_damage_devotion_color;

    // Gray Merchant of Asphodel: life loss (not damage) for each opponent, then
    // one life-gain event equal to the total life actually lost this way.
    std::string etb_drain_devotion_color;
    // Thassa's Oracle: "When this creature enters, look at the top X cards of your library, where X is your
    // devotion to <colour>. Put up to <keep_top_max> of them on top of your library and the rest on the bottom of
    // your library in a random order. If X is greater than or equal to the number of cards in your library, you win
    // the game." Resolved per trigger instance in the own-ETB cascade (ResolveEtbDevotionLook). Empty colour = none.
    std::string etb_devotion_look_color;
    int         etb_devotion_look_keep_top_max   = 0;
    bool        etb_devotion_look_win_if_ge_library = false;
    // Naban, Dean of Iteration: "If a Wizard you control entering causes a triggered ability of a permanent you
    // control to trigger, that ability triggers an additional time." The subtype the entrant must have ("Wizard").
    // EtbTriggerReps (SpellEffects.h) = 1 + our permanents carrying this whose subtype the entrant has, read at the
    // entry: the entrant's own enter TRIGGERS repeat (FireOwnEtbTriggers' audited repeat, PerformEtbDig), and so do our
    // creature-enter WATCHERS (FireCreatureEnterWatchers, FireOtherSubtypeEnterDraws); as-enters replacements and
    // statics never repeat. Gated per game by GameState::deck_has_etb_doubler. Empty = none.
    std::string etb_trigger_doubler_subtype;
    bool empty_hand_draw_two_lose_one = false; // Blood Scrivener replacement

    // Ragemonger: "Minotaur spells you cast cost {B}{R} less to cast. This effect reduces only the
    // amount of COLORED mana you pay." The coloured twin of reduces_spell_subtype (which reduces
    // GENERIC). Each permanent you control whose reduces_subtype_colored_subtype matches a subtype
    // of the spell being cast subtracts reduces_subtype_colored_cost's coloured pips from that
    // spell's cost (each colour floored at 0, stacking per copy); the generic is untouched. A
    // reduction that lands on a colour with HYBRID pips consumes a PLAIN pip first and only then a
    // hybrid one (keeping the hybrid the more flexible symbol -- {R}{R/W} minus {R} leaves {R/W},
    // not {R}). Empty subtype / unset cost = not a reducer.
    std::string             reduces_subtype_colored_subtype;
    std::optional<ManaCost> reduces_subtype_colored_cost;

    // Kragma Warcaller: "Whenever a Minotaur you control attacks, it gets +2/+0 until end of turn."
    // A TEAM attack trigger from a lord-like source, unlike attack_pump_power_per_other_matching
    // (Piledriver, which pumps only ITSELF). > 0 gates it: at declare-attackers every declared
    // attacker whose subtype is in this permanent's subtypes_affected gets +this/+0, once per
    // source (the source pumps itself too when it attacks -- "a Minotaur you control" is not
    // "another"). Applied in ApplyAttackSelfPumps, i.e. in BOTH worlds.
    int attack_pump_matching_power = 0;

    // Deathbellow Raider: "This creature attacks each combat if able." A RESTRICTION, not a
    // benefit: DecisionProvider::AttackWith returns true unconditionally for such a permanent, so
    // no provider hold (e.g. the mana-dork hold) can keep it home. Vs the passive opponent the
    // goldfish default already attacks with everything, so this is faithful and today inert --
    // but it is the correct model and it binds the moment any provider declines an attack.
    bool must_attack = false;

    // Neheb, the Worthy: "As long as you have one or fewer cards in hand, Minotaurs you control
    // get +2/+0." A CONDITIONAL anthem: hand_size_anthem_max >= 0 gates it, and the bonus applies
    // to creatures matching subtypes_affected (SELF-INCLUSIVE -- "Minotaurs you control", not
    // "other Minotaurs") only while the controller's hand size is <= hand_size_anthem_max.
    // Evaluated inside ComputeLordBonus, which is why that function takes the whole GameState.
    // -1 = not a conditional anthem.
    int hand_size_anthem_max   = -1;
    // Righteous Valkyrie: "As long as you have at least 7 life MORE THAN YOUR STARTING LIFE
    // TOTAL, creatures you control get +2/+2." A conditional TEAM anthem, the life-keyed twin of
    // hand_size_anthem_max above and evaluated in the same ComputeLordBonus pass.
    // life_above_start_anthem_life > 0 arms it; the match scope reuses affects_all_creatures /
    // subtypes_affected and is SELF-INCLUSIVE ("creatures you control", not "other").
    // THE THRESHOLD IS RELATIVE: gamesetup::StartingLife() + N, never a literal 27 -- a 2HG job
    // starts at 30 and the correct threshold there is 37. Same reading as Ajani, Strength of the
    // Pride's 0. The card must NOT use template "lord_effect": its unconditional power_bonus is
    // 0, so IsLordPermanent is false and it is deliberately absent from the caller's pre-filtered
    // lord list; the conditional pass below scans it separately.
    int life_above_start_anthem_life  = 0;
    int life_above_start_anthem_power = 0;
    int life_above_start_anthem_tough = 0;
    int hand_size_anthem_power = 0;
    int hand_size_anthem_tough = 0;

    // Serra Ascendant: "As long as you have 30 or more life, this creature gets +5/+5 and has
    // flying." A CONDITIONAL STATIC self-buff (CR 611.3, continuously checked) keyed on the
    // controller's LIFE TOTAL, evaluated inside ComputeLordBonus beside domain_self_pump (the
    // battlefield alone cannot see a life total) -- so every combat/eval/SBA read site picks it up,
    // and it switches off again if life falls below the threshold. Deliberately NOT the until-EOT
    // temp_power_bonus lane. 0 = not a life-threshold pump. Flying is inert (no blockers).
    int life_threshold_pump_life  = 0;
    int life_threshold_pump_power = 0;
    int life_threshold_pump_tough = 0;

    // Neheb, the Worthy: "Whenever Neheb deals combat damage to a player, each player discards a
    // card." > 0 gates it: after this creature's combat damage connects, its controller discards
    // that many cards (chosen by the provider's cleanup-discard ranking, so the deck's own doctrine
    // picks the card). The OPPONENT's half is inert and not modelled -- the passive opponent never
    // casts and no decision reads their hand (disclosed deferral D10). Note the SYNERGY this
    // creates with hand_size_anthem_max above: the discard is what turns the anthem on.
    int combat_damage_each_discards = 0;

    // Burning-Fist Minotaur: "{1}{R}, Discard a card: This creature gets +2/+0 until end of turn."
    // Rides the existing firebreathing_cost/_power machinery with this extra non-mana cost: each
    // activation also discards one card from the controller's hand, so ApplyFirebreathing stops
    // when the hand is empty. The discarded card is chosen by the provider's cleanup-discard
    // ranking (same doctrine as a cleanup shed). false = a plain mana-only firebreather.
    bool firebreathing_discard = false;

    // Migloz, Maze Crusher (Beasts E): "{2}, Remove two oil counters from Migloz: It gets +2/+2 until end of turn."
    // Rides firebreathing_cost/_power/_tough with this many OIL counters (Permanent::oil_counters) as an extra cost per
    // activation. Like firebreathing_discard it is routed OUT of the greedy combat converter (ApplyFirebreathing
    // cannot price the oil, which also pays Migloz's other two abilities) and INTO a searched main-phase ActivatePump
    // (MODE 7): K activations, K <= oil / this, in main 1 and any searched main 2. 0 = not oil-costed.
    int firebreathing_remove_oil_counters = 0;

    // Sethron, Hurloon General: "Whenever Sethron OR another nontoken Minotaur you control enters,
    // create a 2/3 red Minotaur creature token." The Lathliss shape
    // (etb_other_subtype_creates_tokens) fires only for ANOTHER matching permanent; this flag
    // widens it to include the source's OWN enter. false = "another ..." (Lathliss, unchanged).
    bool etb_token_includes_self = false;

    // Sethron, Hurloon General: "{2}{B/R}: Minotaurs you control get +1/+0 and gain menace and
    // haste until end of turn." The +1/+0 rides team_pump_cost/_power/_subtypes (spent as combat
    // firebreathing). This flag adds the HASTE half, which cannot be a combat-time conversion --
    // haste has to be granted BEFORE attackers are declared -- so it is enumerated as a main-phase
    // Action::Kind::TeamPumpActivate that sets Permanent::temp_haste (and the same +1/+0) on every
    // matching creature. Menace is inert (no blockers; disclosed deferral D7). false = no haste.
    bool team_pump_grants_haste = false;

    // Valiant Knight: "{3}{W}{W}: Knights you control gain double strike until end of turn."
    // Structurally the SAME card shape as Sethron above -- a mana-costed, subtype-filtered,
    // until-EOT TEAM keyword grant -- so it rides the same team_pump_cost/_subtypes fields and the
    // same Action::Kind::ActivatePump mode 2, with team_pump_power left at 0 (the grant adds no
    // power). Sets Permanent::temp_double_strike on every matching creature, read by the single
    // CreatureHasDoubleStrike oracle.
    //
    // WHY NOT the combat-time firebreathing converter (ApplyFirebreathing), which is where a team
    // +1/+0 goes: that converter picks activations by a damage-per-MANA ratio, and this repo's rule
    // at that exact site is that an activation whose value the ratio cannot price must be enumerated
    // as a searched main-phase ActivatePump instead (the standing exclusions are
    // firebreathing_discard, which cannot price a CARD, and firebreathing_grants_lifelink, which
    // cannot price LIFE). Double strike cannot be priced there either: its value is a MULTIPLIER on
    // whatever the team's power ends up being after every other pump in the same window, not a flat
    // increment. team_pump_power = 0 also keeps it out of that converter by construction, since the
    // converter requires team_pump_power > 0.
    //
    // WHY NOT a new PermAbilityMode (the Heliod lifelink_grant_cost pipeline, the other obvious
    // precedent): that enum's ordinal is a PERSISTED BIT INDEX (`1u << int(mode)`), and its
    // mode->cost chain, PermAbilityTaps, the projection read and PermAbilityLabel are four sites
    // that each compile clean and fail INVISIBLY if a new mode is missed. Riding mode 2 needs none
    // of them. Heliod's grant is also single-TARGET, where this one is team-wide and idempotent.
    //
    // K IS CAPPED AT 1 for a keyword-only grant (team_pump_power == 0): a second activation is
    // provably a no-op (the flag is already set and no power accrues), so enumerating K>1 would both
    // waste search branches and put a guaranteed-no-op option in the human-play plan menu -- the
    // Wirewood Lodge phantom-option rule. false = no double strike grant -> byte-identical.
    bool team_pump_grants_double_strike = false;

    // SOULBOND (CR 702.46b) -- Silverblade Paladin. "You may pair this creature with another
    // unpaired creature when either enters. They remain paired for as long as you control both of
    // them." The PAIRING is `soulbond`; the PAYLOAD is a separate flag because soulbond itself
    // grants nothing (other soulbond creatures give flying, lifelink, vigilance, ...).
    //
    // State lives in Permanent::paired_with on the SOULBOND side only -- the partner's m_number,
    // 0 = unpaired -- which is the `equipped_to` pattern (one side holds the link, the other side is
    // found by a gated scan). It is READ-TIME VERIFIED: every read re-checks that the partner is
    // still on the battlefield under the same controller, so a partner leaving needs NO detach site
    // at all (contrast equipped_to, which is maintained at 8 death sites and is where that class of
    // bug lives). m_number is unique per copy and never reused, so a stale number can never
    // accidentally re-resolve onto a different creature.
    //
    // That read-time rule also gets the rules right for free: CR says the pair breaks when you stop
    // controlling either one and does NOT re-form, and soulbond only triggers "when either enters".
    // A verified-false read makes the source unpaired again, so it legitimately pairs with the NEXT
    // creature to enter -- which is exactly the printed behaviour.
    bool soulbond = false;
    bool soulbond_grants_double_strike = false;
    // DAUNTLESS BODYGUARD (WK-D1, docs/design/duel-idea-wk-engine.md): "As this creature enters, choose another creature
    // you control. Sacrifice this creature: The chosen creature gains indestructible until end of turn." The as-enters
    // choice is a REPLACEMENT (CR 614.12), resolved at the universal enter cascade (EtbChooseGuardedCreature) and
    // carried per OBJECT in Permanent::guard_chosen (the chosen creature's m_number, read through GuardChosenIndex: still
    // ours, still a creature; a re-entering Bodyguard is a new Permanent and chooses afresh. DISCLOSED GAP: card numbers
    // persist across zone changes, so a chosen creature that left and was recast reads as chosen again, although CR 400.7
    // makes it a new object -- soulbond's pair has the same gap). The choice is a SEARCHED ETB CHOICE AXIS pin
    // (CastCarriesEtbChoice; no decline: the choice is mandatory when a candidate exists), made only in a duel
    // (GuardChoiceLive, MTG_DUEL_BODYGUARD). The sacrifice is an instant-speed activation (no {T}, usable the turn it
    // enters) offered only in a duel's response menus (opresp GuardOptions / GuardAnswerOptions / the active side's
    // after-blockers priority) -- in goldfish nothing threatens the chosen creature, so it is never correct.
    bool as_enters_choose_guarded_creature = false;

    // Slaughter-Priest of Mogis: "Whenever you sacrifice a permanent, this creature gets +2/+0
    // until end of turn." > 0 gates a SACRIFICE WATCHER on this permanent, fired from the shared
    // sacrifice sites (fetchland self-sacrifice, sac outlets, sac-as-an-additional-cost) for every
    // permanent its controller sacrifices. Note a fetchland cracking is a sacrifice, so this fires
    // on a Bloodstained Mire the same turn it fixes mana.
    int sacrifice_watch_pump_power = 0;

    // Slaughter-Priest of Mogis: "{2}, Sacrifice another creature or an enchantment: ...". Widens
    // the sac_creature_outlet victim filter: an ENCHANTMENT you control is also legal fodder
    // (sac_outlet_allows_enchantment), and the source itself is excluded ("another" --
    // sac_outlet_excludes_self). The outlet's own payload here is first strike, which is inert
    // (disclosed deferral D9); the LIVE effect of activating it is the sacrifice_watch_pump_power
    // trigger above, so an outlet with no payload is legal and is NOT a no-op.
    bool sac_outlet_allows_enchantment = false;
    bool sac_outlet_excludes_self      = false;
    // Ranger-Captain of Eos: "Sacrifice THIS creature: ..." -- the SOURCE is the only legal victim
    // (the opposite of sac_outlet_excludes_self). With no payload params the activation's whole
    // effect is the death event (its printed effect is inert vs the passive opponent), so the
    // autonomous enumerator emits it only while a controller-side death payoff is live
    // (SelfSacHasDeathPayoff: Daxos's own_creature_dies_lifegain) -- a lossless dominated-action
    // removal; human play always sees it. false = ordinary any-victim outlet (byte-identical).
    bool sac_outlet_self_only          = false;
    // Brindle Boar: "Sacrifice this creature: You gain 4 life." The outlet's payload is a LIFE GAIN
    // (one GainLife event, so it bumps life_gained_this_turn -- Accomplished Alchemist's X -- and fires
    // the lifegain watchers). Applied in ApplySacCreatureOutlet (both worlds). With
    // sac_outlet_self_only, the enumerator's dominated-no-op gate admits it only while something
    // READS the gain (SacOutletLifegainRead): against a passive opponent unread life changes nothing.
    // 0 = no lifegain payload (byte-identical).
    int  sac_outlet_lifegain           = 0;
    // Martyr of Sands: "{1}, Reveal X white cards from your hand, Sacrifice this creature: You gain
    // three times X life." When set, sac_outlet_lifegain is the life PER revealed card of this colour
    // and X is the count of hand cards of that colour (SacOutletLifegainAmount, SpellEffects.h), read
    // at activation (CR 601.2b via 602.2b). The autonomous engine reveals the maximum -- a SOUND
    // dominance, not a pick: revealing is free against the passive opponent, the gain is ONE event
    // whatever X is (CR 119.10), and every life reader in the pool is monotone in life. Human play is
    // asked for X (the x_value decision). Empty = the flat Brindle Boar amount (byte-identical).
    std::string sac_outlet_lifegain_per_revealed_color;
    // Fulminator Mage: "Sacrifice this creature: Destroy target nonbasic land." A self-only outlet
    // (sac_creature_outlet + sac_outlet_self_only) whose payload destroys a NONBASIC land, either side
    // (the goldfish opponent has none, so the legal set is our own nonbasics). The activation needs a
    // legal target to exist (CR 602.2b), and the target is DecisionProvider::EtbDestroyTargetPick's
    // reviewed ranking (the human picks from the full legal set). Rides the self-only gate: offered
    // to the search only while a death payoff is live (SelfSacHasDeathPayoff); humans always see it.
    bool sac_outlet_destroy_nonbasic_land = false;
    // Curious Farm Animals: "{2}, Sacrifice this creature: Destroy UP TO ONE target artifact or
    // enchantment." A self-only outlet whose payload is the OPTIONAL artifact/enchantment destroy
    // Foundation Breaker's ETB uses (ResolveOptionalDestroyArtifactEnchantment: legal set = every
    // artifact or enchantment on BOTH sides; autonomous pick = EtbOptionalDestroyTargetPick, a
    // dominance fold -- an opponent's target, else none; human play = the dig "(may destroy)" modal,
    // -1 = none). "Up to one" means the activation needs NO legal target (unlike Fulminator's). The
    // destroy resolves AFTER the source's own dies trigger (CR 603.3: the trigger goes on the stack
    // above the ability). false = no such payload (byte-identical).
    bool sac_outlet_destroy_artifact_enchantment_optional = false;
    // Kami of False Hope: "Sacrifice this creature: Prevent all combat damage that would be dealt this
    // turn." Stamps GameState::combat_damage_prevented_this_turn in ApplySacCreatureOutlet (both
    // worlds); ResolveCombatDamage and the search's attack projections then deal / project 0 combat
    // damage this turn. The passive opponent never attacks, so it only ever prevents OUR damage: a
    // pure cost, offered to the search only with a death payoff live (the self-only gate).
    bool sac_outlet_prevent_combat_damage = false;

    // Gnarled Scarhide: "Bestow {3}{B}". An ALTERNATE cast mode (CR 702.103): the same card may be
    // cast for its printed cost as a creature, or for this cost as an AURA that enters attached to
    // a creature and grants aura_power_bonus/aura_tough_bonus. Set alongside the aura_* fields; the
    // card itself stays a creature card (is_aura stays FALSE -- it is an aura only when cast this
    // way, carried on Action/StackEntry::bestow). Both modes are emitted as distinct plan variants
    // so the SEARCH chooses; neither dominates (the body is cheaper and is itself a Minotaur that
    // lords buff, the aura mode dodges summoning sickness by pumping a creature that can attack
    // now). "It becomes a creature again if it's not attached" is inert -- nothing removes our
    // creatures. nullopt = no bestow.
    std::optional<ManaCost> bestow_cost;

    // KICKER (CR 702.33 -- Saproling Migration "Kicker {4}"): an OPTIONAL ADDITIONAL cost, which is
    // what separates it from bestow_cost and evoke_cost sitting beside it. Those two are
    // ALTERNATIVE costs and REPLACE the printed cost; a kicker is ADDED INTO it (CR 601.2b), so the
    // kicked total is printed + this ({1}{G} + {4} = {5}{G}), never just this. Getting that
    // backwards would make the kicked mode CHEAPER than the unkicked one.
    //
    // THE VALUE HERE IS THE KICKER ALONE, exactly as printed on the card -- do NOT pre-add the
    // printed cost in cards.json. CardDatabase does the addition once, when it synthesizes the
    // "<name> (Kicked)" face (the bestow-face trick), so every downstream reader sees an ordinary
    // card with an ordinary cost and needs no kicker awareness at all. Must be a FLAT cost
    // (generic + plain colours); asserted at synthesis. nullopt = no kicker.
    std::optional<ManaCost> kicker_cost;
    bool kicked_etb_target_land_island = false;

    // ---- MULTIKICKER / SQUAD (Elves, 2026-11-26; CR 702.33c / 702.157) ----------------------------------
    // "You may pay an additional <cost> any number of times as you cast this spell." The SAME face trick
    // as kicker_cost above, once per kick count: CardDatabase synthesizes "<name> (Kicked xK)" for
    // K = 1..kMaxMultikick, each costing printed + K x <cost> (ADDED, CR 601.2b) and carrying
    // kick_times = K, so every cost reader (enumeration, prepay, both cast sites) sees an ordinary flat
    // cost. The cast carries Action::kicked + Action::kick_count = K (CastRiders::kick_count), and the
    // two cast sites swap in the face (KickedFaceFor). The payload differs per card:
    //   multikick_enter_counters (Joraga Warcaller): the face enters with K +1/+1 counters (an as-enters
    //     replacement in the pre-push window of BOTH creature-enter sites, through PutPlusCounters);
    //   squad_cost (Galadhrim Brigade): the face's enter trigger creates K token copies of the PRINTED
    //     card (CreateTokenCopyOfCard), after the face became the printed card (UnkickedSpellCard).
    // A card carries at most one of kicker_cost / multikicker_cost / squad_cost (THROWN at load). Must
    // be FLAT. nullopt = none -> byte-identical for every other card.
    std::optional<ManaCost> multikicker_cost;
    std::optional<ManaCost> squad_cost;
    bool multikick_enter_counters = false;
    // INTERNAL -- set ONLY on a synthesized "(Kicked xK)" face (never read from JSON): K. 0 elsewhere.
    int  kick_times = 0;
    // "Other Elf creatures you control get +1/+1 for each +1/+1 counter on this creature" (Joraga
    // Warcaller): the lord's power_bonus/tough_bonus are multiplied by the +1/+1 counters on the LORD
    // permanent, read live in ComputeLordBonus. false -> every other lord byte-identical.
    bool lord_per_own_plus_counter = false;
    // Immaculate Magistrate: "{T}: Put a +1/+1 counter on target creature for each Elf you control." A
    // TapTargetPump (tap_target_pump_cost) whose payload is N +1/+1 COUNTERS on the target instead of an
    // until-EOT pump, N = permanents of this subtype the controller controls at resolution. Empty = off.
    std::string tap_target_counters_per_subtype;
    // Allosaurus Shepherd: "{cost}: Until end of turn, each <subtype> creature you control has base power
    // and toughness P/T" (PermAbilityMode::TeamBasePT; layer 7b, CR 613.4b; affected set locked at
    // resolution, CR 611.2c). No {T}, repeatable. nullopt = off.
    std::optional<ManaCost> team_base_pt_cost;
    int         team_base_pt_power = 0;
    int         team_base_pt_tough = 0;
    std::string team_base_pt_subtype;
    // Leaf-Crowned Visionary: "Whenever you cast a <cast_trigger_subtype> spell, you may pay {cost}. If you
    // do, draw a card." The Emperor Mihail II optional-payment trigger (cast_subtype_pay_token_cost) with a
    // DRAW payload; the pay decision is the same searched pin (Plan::mihail_pay_choice). nullopt = off.
    std::optional<ManaCost> cast_subtype_pay_draw_cost;
    // Marwyn, the Nurturer: "{T}: Add an amount of {G} equal to Marwyn's power." A scaled mana dork whose
    // one-tap yield is THIS permanent's live effective power (printed + counters + lords + temp pumps),
    // read in ScaledDorkCount. false -> byte-identical.
    bool mana_per_own_power = false;

    // Set ONLY on a synthesized "<name> (Kicked)" face, naming the printed card it came from. The
    // face exists so the cost and payload resolve without any kicker awareness downstream, but it
    // must not leak into a ZONE: the card put into the graveyard is the spell card itself, ONE card
    // named "Saproling Migration" (CR 608.2m -- "kicked" is a property of the spell on the stack,
    // not a different card). UnkickedSpellCard maps the face back at the two graveyard sites.
    // Empty on every printed card, which is what makes it the "am I a kicked face?" test.
    std::string             kicked_base_name;

    // ---- Morph / megamorph (CR 702.37; Blistering Firecat, Hystrodon, Den Protector) ----
    //   morph_cost / megamorph_cost -- "Morph {R}{R}" / "Megamorph {1}{G}": the card may be CAST FACE
    //     DOWN for {3} (an ALTERNATIVE cost, CR 702.37a / 118.9) as a 2/2 creature with no name, text,
    //     subtypes or mana cost, and turned face up any time we have priority by paying this cost (a
    //     SPECIAL ACTION, CR 702.37e / 116.2b -- no stack, no response). Megamorph (CR 702.37b) also puts
    //     a +1/+1 counter on it as it turns face up. A card carries at most one (THROWN at load); must be
    //     FLAT (no {X}/hybrid/non-mana morph cost is modelled). The FACE-DOWN FORM is the DB-synthesized
    //     "<name> (Face-down)" entry (a vanilla colourless 2/2 -- the kicker/bestow face trick), so every
    //     downstream reader sees a plain 2/2 with no abilities, with no morph awareness.
    std::optional<ManaCost> morph_cost;
    std::optional<ManaCost> megamorph_cost;
    // INTERNAL -- set ONLY on a synthesized "<name> (Face-down)" face (never read from JSON), naming the
    // real card. Empty on every printed card, which makes it the "am I face down?" test. RevealedCard
    // maps the face back to the real card wherever a face-down permanent leaves the battlefield (CR 708.9).
    std::string             face_down_real_name;
    // Blistering Firecat: "At the beginning of the end step, sacrifice this creature." Every end step
    // (ours and the opponent's), only while the ability EXISTS -- a face-down Firecat has none (CR 603.2).
    bool endstep_sacrifice_self = false;
    // W1-7: END-STEP SELF-BOUNCE CORE (S4; control batch 5). "At the beginning of [the|your] end step, return this
    // creature to its owner's hand." 0 = none; 1 = "each" (Glitterfang: EVERY end step, whoever controls it);
    // 2 = "controller" (Fleeting Effigy, Reinforced Ronin: "your end step" = the end step of the player who CONTROLS
    // it when that step begins). The card goes to its OWNER's hand (ReturnPermanentToOwnersHand reads owner_index),
    // so a copy exchanged away (Confusion in the Ranks, P27) comes home. Swept by PerformEndStepSelfBounces at all
    // four end-step sites. Only while the ability exists (a face-down copy has none, CR 603.2). JSON: the strings
    // "each" / "controller". Deck stamp: widens GameState::deck_has_endstep_self_sac (GoldFishRunner).
    std::uint8_t endstep_return_self_to_hand = 0;
    // W1-7 S5: NORIN THE WARY -- "When a player casts a spell or a creature attacks, exile Norin. Return it to the
    // battlefield under its owner's control at the beginning of the next end step." Two ANY-player trigger events: any
    // spell cast (FireOnCastTriggers, top) and any creature attack declaration (FireNorinAttackWatchers, both combats).
    // Each exiles every such permanent on the battlefield (any controller) and arms ONE delayed return
    // (GameState::delayed_bf_returns); a later trigger finds it gone and does nothing. The return is a NEW object under
    // its OWNER's control through PutCardOntoBattlefield (enter watchers, summoning sickness, the legend rule). Deck
    // stamp: GameState::kCtlNorinWatch. False on every existing card.
    bool exile_self_on_any_cast_or_attack_return_next_end_step = false;
    // Hystrodon: "Whenever this creature deals combat damage to a player, you may draw a card." N cards
    // per combat-damage event (two events under double strike). "May" is folded to "draw iff the library
    // is non-empty" (the Curiosity fold -- PROVISIONAL, USER sign-off owed).
    int  combat_damage_self_may_draw = 0;
    // GARRUK'S HARBINGER (Beasts D, 2026-11-21): "Whenever this creature deals combat damage to a player or
    // planeswalker, look at that many cards from the top of your library. You may reveal a creature card or Garruk
    // planeswalker card from among them and put it into your hand. Put the rest on the bottom of your library in a
    // random order." Fired by the shared FireCombatDamageDig (SpellEffects.cpp) from BOTH damage-step shapes of
    // the shared combat core (Combat.cpp), so the executor and the rollout resolve it identically.
    //   combat_damage_dig_per_damage -- cards looked at PER POINT of combat damage this creature dealt in that
    //     damage event (the post-lord / post-anthem / post-counter `power` the damage loop subtracted). 0 = no dig.
    //   combat_damage_dig_types -- the take filter, each name through CardMatchesTypeName on the PRINTED card
    //     ("Creature" tests the type; "Garruk" falls back to the subtype scan = a Garruk planeswalker card).
    // The PICK is SEARCHED (Plan::combat_dig_choice -> GameState::scripted_combat_dig, a per-trigger-ordinal rank
    // into the provider's EtbDigCandidates); the rest go to the bottom via BottomInRandomOrder.
    int                      combat_damage_dig_per_damage = 0;
    std::vector<std::string> combat_damage_dig_types;
    // BLOATED CONTAMINATOR (Beasts G, 2026-11-22).
    //   toxic -- "Toxic N" (CR 702.164): combat damage this creature deals to a PLAYER also gives that player N
    //     poison counters, as part of the damage result (CR 120.3g), so the poison is on before any combat-damage
    //     trigger resolves and the loss check (CR 704.5c: ten, or fifteen for a 2HG team, CR 704.6b) sees it. Applied
    //     by the shared ApplyToxicPoison (SpellEffects.h) at the `power > 0` connector point of BOTH damage-step
    //     shapes of the shared combat core (Combat.cpp), so the executor and the rollout give it identically. Not
    //     scaled by gamesetup::OpponentHeads(): the hit is on one head and the poison is the TEAM's (CR 810.10).
    //     Printed value only (the total toxic value of CR 702.164b; nothing grants toxic). 0 = none.
    //   combat_damage_self_proliferate -- "Whenever this creature deals combat damage to a player, proliferate"
    //     (CR 701.34). One trigger per connecting damage event (FireCombatDamageProliferate, SpellEffects.h), after
    //     every other combat-damage trigger of that step. WHICH permanents / players is a real choice: searched
    //     through the combat-time trigger pin (GameState::scripted_combat_dig, the proliferate half), collapsed to
    //     the dominant set by the ROOT DecisionProvider (ProliferateCollapse, MTG_UNPRUNE=proliferate).
    int                      toxic                          = 0;
    bool                     combat_damage_self_proliferate = false;
    // Den Protector: "When this creature is turned face up, return target card from your graveyard to your
    // hand." The target is SEARCHED (named variants; a human gets the dig chooser).
    bool turned_face_up_return_gy_to_hand = false;

    // ---- Flicker combo (EldraziDisplacerFlicker; see docs/design/flicker-combo.md) ----

    // Peregrine Drake: "When this creature enters, untap up to five lands." Cloud of Faeries: "up
    // to two lands." A REAL untap of tapped lands you control (the Reality Spasm literal-untap
    // precedent, RitualUntapSources), highest per-tap yield first -- NOT a floating-mana fake, and
    // that distinction is the whole deck: the untapped lands must be re-tappable so a blink loop
    // nets mana. 0 = no such trigger.
    int etb_untap_lands = 0;
    // P22 (control-decks batch 5, shared core C1): "Untap up to N lands." as an instant's own RESOLUTION clause --
    // Rewind 4, Unwind 3, Snap 2, Frantic Search 3. Resolved in both worlds by ResolveUntapLandsOnResolve
    // (SpellEffects.h) ONLY when the spell resolves: the goldfish counter rider (CastAndResolveRemand), the
    // single-target bounce resolution (Snap: inside the CR 608.2b legality branch) and the draw-spell resolution
    // (Frantic Search, after its discard). A countered or fizzled spell untaps nothing. WHICH lands come back is a
    // SEARCHED axis (Action::untap_pin), folded by land identity class. Every MANA-REFUND reader reads the one
    // predicate LandUntapRefund below (or the action-level CastLandUntapRefund), never this field directly; the
    // ETB-trigger readers stay on etb_untap_lands. The loader refuses it on any other template (fail closed: a
    // template with no resolution site would silently never untap). 0 = none (every card before P22).
    int untap_lands_on_resolve = 0;

    // Land Auras (Wild Growth / Fertile Ground / Overgrowth / Trace of Abundance): "Enchant land.
    // Whenever enchanted land is tapped for mana, its controller adds an additional <X>."
    // is_land_aura routes the aura to a LAND host (is_aura's LegalEnchantTargets is creature-only);
    // the bonus is credited at the SAME two places a land's own yield is -- PermanentManaYield /
    // AddSourceToPool for the projection and ManaPayment's tap_source for the real tap.
    // land_aura_produces is the bonus's colour, in the same "produces" string form ({"G"});
    // EMPTY means "one mana of any colour" (Fertile Ground / Trace of Abundance), credited as
    // wild -- and NOT as wild_c, because "any colour" cannot pay a {C} pip (ManaPool::wild_c).
    bool               is_land_aura         = false;
    bool               land_aura_can_target_opponent = false;
    bool               land_aura_sets_island = false;
    // Harbinger of the Seas: "Nonbasic lands are Islands." While a permanent with this is on the battlefield (either
    // controller), every land WITHOUT the Basic supertype, both players', is an Island: LandTypeChangedToIsland
    // returns true for it (so every islandize reader -- mana {U} only, islandwalk -- sees it). Stamps
    // deck_has_islandize. false = none.
    bool               nonbasic_lands_are_islands = false;
    int                land_aura_extra_mana = 0;
    std::vector<Color> land_aura_produces;
    // "Enchanted land has shroud" (Trace of Abundance). NOT cosmetic, and not inert just because the
    // opponent is passive: an Aura SPELL targets its host as it is cast (CR 303.4a, 702.18a), so a
    // land already carrying a shroud-granting aura cannot legally receive ANOTHER aura -- including a
    // second copy of the same card. That makes this a legality filter on the deck's OWN plays, which
    // is the case a "does anything target a land?" reading misses. It matters here because
    // concentrating auras on one host is a real line (it raises the top-N yield the blink loop
    // untaps), so the host ranking actively steers INTO the illegal play unless this is enforced.
    bool               land_aura_grants_shroud = false;
    // "Enchant Forest" (Utopia Sprawl): the host must be a land with THIS subtype (read off the land's
    // DEFINITION -- a zone Card is a light handle). Empty = "Enchant land" (every land). Enforced at
    // every host-selection site through LandAuraHostOk (SpellEffects.h): LegalEnchantTargets (the
    // enumerator's legal set, which a provider's narrowed host list is intersected with),
    // ResolveEnchantTarget (searched target AND fallback), AuraCouldEnchant (non-targeting attach),
    // and the in-loop land-Aura deploy. A land Aura with etb_choose_color (Utopia Sprawl's "As this
    // Aura enters, choose a color") reads land_aura_produces as its colour MENU and credits ONLY the
    // locked Permanent::chosen_color afterwards (LandAuraProducesFor).
    std::string        land_aura_host_subtype;

    // GLOBAL TRIGGERED MANA ABILITY ON A LAND TAP (Vernal Bloom, Gauntlet of Power, Nissa, Who Shakes
    // the World's static; Hydras 2026-11-10): "Whenever a <qualifying> land is tapped for mana, its
    // controller adds an additional <c>." CR 605.1b makes it a MANA ability (no target, triggers from a
    // mana ability, could add mana) and CR 605.4a resolves it inside the tap with no stack, so it is
    // credited exactly where a land Aura's bonus is: inside LandAuraBonusOfLandUncached /
    // LandAuraAddToPoolOfLand / LandAuraColorMaskOfLand (SpellEffects.h, LandTapBonus* helpers), the
    // land-Aura fold and the payability-cache key. Every one of the ~60 land-mana readers therefore
    // sees it with no per-site edit, executor and rollout alike. Stacks additively per tap.
    //   land_tap_bonus            extra mana per qualifying tap (0 = no such ability)
    //   land_tap_bonus_subtype    the land must have this subtype NOW ("Forest"; LandHasSubtypeNow)
    //   land_tap_bonus_basic      the land's definition must carry the Basic supertype (Gauntlet)
    //   land_tap_bonus_produces   the bonus colour; with etb_choose_color it is the colour MENU and only
    //                             the LOCKED Permanent::chosen_color is credited (an unlocked one: none)
    //   land_tap_bonus_same_color only a tap FOR the bonus colour fires it (Gauntlet: the land must
    //                             produce that colour -- basics produce exactly one)
    //   land_tap_bonus_you_only   "whenever YOU tap" (Nissa): the land's controller must be the source's
    //                             controller. False = "its controller adds" (Bloom / Gauntlet: symmetric).
    int                land_tap_bonus = 0;
    std::string        land_tap_bonus_subtype;
    bool               land_tap_bonus_basic = false;
    std::vector<Color> land_tap_bonus_produces;
    bool               land_tap_bonus_same_color = false;
    bool               land_tap_bonus_you_only = false;
    // Gauntlet of Power: "Creatures of the chosen color get +1/+1." A static P/T anthem (layer 7c,
    // CR 613.4c) on every creature of the source's LOCKED Permanent::chosen_color (etb_choose_color).
    // Applied by ComputeLordBonus to its controller's creatures (PROVISIONAL collapse: the opponent's
    // creatures are colourless spawns, so the "any controller" half has no reachable application).
    // Colour is read off the creature's DEFINITION (tokens: their own mask). Lands are colourless.
    int                chosen_color_pump_power = 0;
    int                chosen_color_pump_tough = 0;

    // Eldrazi Displacer "{2}{C}: Exile another target creature, then return it to the battlefield
    // tapped under its owner's control" / Emiel the Blessed "{3}: Exile another target creature you
    // control, then return it". A repeatable, NON-tap activated ability: no {T} in the cost, so a
    // summoning-sick outlet can blink the turn it lands. The returned permanent is a NEW OBJECT --
    // it re-enters (both ETB cascades fire, which is what makes the loop) and is summoning sick
    // again. blink_returns_tapped is Displacer's drawback; blink_own_only is Emiel's "you control"
    // restriction (Displacer may target ANY creature). nullopt = no such ability.
    std::optional<ManaCost> blink_cost;
    bool                    blink_returns_tapped = false;
    bool                    blink_own_only       = false;
    // Felidar Guardian: "When this creature enters, you may exile ANOTHER target PERMANENT you
    // control, then return that card to the battlefield under its owner's control." A ONE-SHOT
    // ETB flicker (structurally unlike the repeatable activated blink_cost above); re-usable only
    // by re-entering Felidar itself (Pod / Chord / a Reveillark return). Reuses the ApplyBlink
    // primitive WIDENED past creatures (permanents_ok): the deck's best targets are non-creatures
    // -- a tapped Birthing Pod returns untapped and can be activated a second time that turn, a
    // tapped land returns untapped as +1 mana. Returns UNTAPPED. The return is a NEW OBJECT (CR
    // 400.7): a persisted Kitchen Finks comes back with no -1/-1 counter, a flickered Reveillark
    // fires its LTB on the exile half. "You may" is a REAL decline (flickering Orzhov Basilica
    // re-fires its land-bounce, a downside) -- a decline variant is emitted alongside the
    // per-target ones. Cast-time target rides the plan variant; put-into-play entries resolve via
    // DecisionProvider::FlickerTarget + the `flicker` viewer decision.
    bool                    etb_blink_permanent  = false;
    // Kitesail Larcenist: "When this creature enters, for each player, choose up to one other target
    // artifact or creature that player controls. For as long as this creature remains on the
    // battlefield, the chosen permanents become Treasure artifacts with '{T}, Sacrifice this artifact:
    // Add one mana of any color' and lose all other abilities." Fired from FireOwnEtbTriggers (cast
    // and Vial put, both worlds); the chosen permanent is rewritten IN PLACE by TreasurifyPermanent.
    // OWN side on a cast = the searched chosen_x axis (target m_number, 0 = none); a PUT and the
    // OPPONENT side resolve via DecisionProvider::TreasurifyTarget (default none), human-overridable
    // via the `treasurify` decision.
    bool                    etb_treasurify_each_player = false;
    // Fleshbag Marauder: each player chooses and sacrifices a creature on entry.
    bool                    etb_each_player_sacrifice_creature = false;

    // Training Grounds: "Activated abilities of creatures you control cost {2} less to activate.
    // This effect can't reduce the mana in that cost to less than one mana." A STATIC cost reducer
    // for ACTIVATION costs -- a different axis from every reducer in EffectiveSpellCost, which are
    // all keyed on the card being CAST. Applied by EffectiveActivationCost (ManaPayment.h) at all
    // four sites an activation cost is read (enumeration + both pay paths + the human trial-pay).
    // The one-mana FLOOR is the card's own wording and is unlike every spell reducer, which floors
    // at zero: {3} -> {1}, and {2}{C} -> {C} (the generic half goes, the colourless pip stays).
    int reduces_creature_activation = 0;

    // Fluctuator: "Cycling abilities you activate cost {2} less to activate." A STATIC reducer on a
    // battlefield permanent, on the CYCLING axis -- a third axis, distinct from both
    // EffectiveSpellCost (keyed on CASTING a card) and reduces_creature_activation (keyed on an
    // activated ability of a battlefield CREATURE). Cycling is activated from HAND, so the
    // "is the source a creature on the battlefield" guard of EffectiveActivationCost cannot apply.
    // Applied by EffectiveCyclingCost at ALL SIX sites a cycling cost is read (three payments, two
    // affordability filters, one human-play offer probe) -- the affordability sites MUST move in
    // lockstep with the payment sites, or a loop filters in a cycle it then cannot buy and silently
    // breaks. (Street Wraith's LIFE half, cycling_life_cost, rides the same sites: CyclingPayable /
    // CyclingLifePayable / PayCyclingLife.) UNLIKE Training Grounds the floor is ZERO, not one mana: Fluctuator's wording carries
    // no "can't reduce below one mana" clause, so a {2} cycler goes to {0} -- which is the whole
    // point of this deck. Generic half only (CR 601.2f); a coloured cycling pip survives.
    int reduces_cycling_activation = 0;
    // W1-7: Reinforced Ronin's "Channel -- {1}{R}, Discard this card: Draw a card." rides the CYCLING machinery
    // (cycling_cost: the hand activation, discard as a cost, the draw breakpoint / re-solve, the duel's end-step
    // window) but is NOT cycling: no cycle watcher (Drannith Stinger: OnCardCycled), no cycling cost reducer
    // (EffectiveCyclingCostOf), no Unpredictable Cyclone replacement (CycleDrawReplacer). It IS a discard (Hollow One's
    // counter, Curator of Mysteries). Requires cycling_cost (load check). False on every existing card.
    bool cycling_is_channel = false;

    // Drannith Stinger: "Whenever you cycle another card, this creature deals 1 damage to each
    // opponent." A player-ACTION watcher on a battlefield permanent (the FireSacrificeWatchers
    // shape), fired by FireCycleWatchers at all three cycle sites (executor / rollout / human-play).
    // "another" is structurally always satisfied: the watcher is on the battlefield and cycling
    // happens from HAND, so a card can never cycle-trigger itself. 0 = not a cycle watcher.
    int cycle_trigger_damage_each_opponent = 0;

    // ---- Unpredictable Cyclone deck (onboarding 2026-10-26) --------------------------------------------
    // Added in phase 1 of the onboarding so CycloneProvider's routing signature (DetectDecisionProvider's
    // `cyclone` flag) can key on them before the cards exist. Phase 2 wired the extra turn (below); the
    // Cyclone replacement and the Curator watcher are still PARSED, NOT YET WIRED (phase 3).
    //
    // Unpredictable Cyclone: "If a cycling ability of another nonland card would cause you to draw a
    // card, instead exile cards from the top of your library until you exile a card that shares a card
    // type with the cycled card. You may cast that card without paying its mana cost. Then put the
    // exiled cards that weren't cast this way on the bottom of your library in a random order."
    // A REPLACEMENT of the cycling draw (phase 3).
    bool cycle_draw_exile_shared_type_freecast = false;
    // Emrakul, the Aeons Torn: "When you cast this spell, take an extra turn after this one." The
    // number of extra turns the CAST trigger grants. WIRED (phase 2): pushed above the spell at EVERY cast
    // (EffectHandler::PushCastTriggers -- hand casts and PushFreeCast's free casts -- and the rollout
    // apply_one cast block, lockstep); resolving it does ++GameState::pending_extra_turns, which the
    // next turn transition consumes (GameState::AdvanceTurnCounter). Extra turns do NOT advance
    // turn_number (USER 2026-10-26: they do not count toward the turn count). 0 = none.
    int cast_trigger_extra_turns = 0;
    // Extra turns granted when an instant or sorcery RESOLVES, rather than by a cast trigger.
    // The target-player variant also needs a player target carried through the stack.
    int extra_turns_on_resolve = 0;
    // Wanderwine Prophets: champion another Merfolk on entry; a combat-damage
    // trigger may sacrifice a Merfolk to grant an extra turn.
    bool champion_merfolk = false;
    bool combat_damage_sac_merfolk_extra_turn = false;
    std::optional<ManaCost> awaken_cost;
    int awaken_counters = 0;
    bool expropriate_vote = false;
    int buyback_sacrifice_islands = 0;
    std::optional<ManaCost> miracle_cost;
    bool lens_imprint_land = false;
    // P13: IMPRINT FROM HAND -- "When this artifact enters, you may exile [a card] from your hand." The optional ETB
    // choice is a SEARCHED cast variant per distinct legal hand-card name plus the decline (the Extraplanar Lens
    // precedent: the card's m_number rides chosen_x -> etb_kx into FireOwnEtbTriggers, 0 = decline). The exiled
    // card's NAME is stored on the entering permanent in Permanent::lens_imprinted_land (the shared per-permanent
    // imprint slot, already folded into every state key / dominance / DuelWire / the viewer JSON). Two filters:
    //   etb_imprint_hand_nonland    -- any nonland card (Semblance Anvil);
    //   etb_imprint_instant_max_mv  -- an instant with printed mana value <= N, X counted as 0 (Isochron Scepter:
    //                                  2); -1 = none.
    // Both default off -> byte-identical for every other card. See HasHandImprint / ImprintFromHandLegal.
    bool etb_imprint_hand_nonland = false;
    int  etb_imprint_instant_max_mv = -1;
    // P13: Isochron Scepter: "{2}, {T}: You may copy the exiled card. If you do, you may cast the copy without
    // paying its mana cost." The activation's mana cost; PermAbilityMode::ImprintCopyCast. The copy is CAST
    // (cast triggers, the cast count) and ceases to exist instead of reaching a graveyard (StackEntry::cast_copy,
    // CR 707.12 / 704.5e). nullopt = no such ability.
    std::optional<ManaCost> imprint_copy_cast_cost;
    bool horn_draw_on_land_play = false;
    bool mine_extra_draw = false;
    // Ulamog, the Ceaseless Hunger: "When you cast this spell, exile N target permanents." A MANDATORY
    // cast trigger with N DISTINCT targets (CR 115.3) chosen as it is put on the stack (CR 603.3d) from
    // every permanent on the battlefield, either side (the spell itself is on the stack, not a target).
    // Fewer than N legal targets -> the trigger is removed from the stack (603.3d). Re-checked on
    // resolution (608.2b): a target that left is skipped. Exile ignores indestructible and is not a
    // graveyard. The target CHOICE is searched (Plan::cast_trigger_target_choice). 0 = none.
    int cast_trigger_exile_target_permanents = 0;
    // "Whenever this creature attacks, defending player exiles the top N cards of their library."
    // Ulamog, the Ceaseless Hunger. A mandatory trigger before combat damage; 0 = none.
    int attack_exile_defender_top = 0;
    // Ulamog, the Infinite Gyre: "When you cast this spell, destroy N target permanent(s)." Same trigger
    // shape and target axis as above, DESTROY semantics: an indestructible target is a legal no-op; a
    // destroyed creature dies through OnCreatureDies. 0 = none.
    int cast_trigger_destroy_target_permanents = 0;
    // W1-7: CITYSCAPE LEVELER -- "When you cast this spell and whenever this creature attacks, destroy up to one target
    // nonland permanent. Its controller creates a tapped Powerstone token."
    //   cast_trigger_destroy_nonland_up_to_one   -- the CAST half: a SELF cast trigger fired from FireOnCastTriggers (both
    //       worlds) after the Hullbreaker / Brinelin bounces, one per-instance digit of Plan::cast_trigger_target_choice
    //       (the Raggadragga / Hullbreaker machinery): DECLINE + one option per identity class of targetable nonland
    //       permanents, either side (FireLevelerTriggerInstance). Not on unearth (an activation, not a cast).
    //   attack_trigger_destroy_nonland_up_to_one -- the ATTACK half: FireLevelerAttackTriggers at declare-attackers in
    //       both worlds, its own searched pin (Plan::attack_destroy_choice -> GameState::scripted_attack_destroy), the
    //       same option list and resolution as the cast half. Fires for an unearthed Leveler too.
    //   destroyed_controller_creates_powerstone  -- the rider: the TARGET's controller creates a TAPPED Powerstone when
    //       the trigger resolves with its target still legal, destroyed or not (indestructible, a regeneration shield).
    bool cast_trigger_destroy_nonland_up_to_one   = false;
    bool attack_trigger_destroy_nonland_up_to_one = false;
    bool destroyed_controller_creates_powerstone  = false;
    // ANNIHILATOR N (CR 702.86): "Whenever this creature attacks, defending player sacrifices N
    // permanents." Applied at declare attackers in both worlds (ApplyAnnihilator, beside battle cry). The
    // sacrifice choice is the OPPONENT's, not ours, so a fixed deterministic rule is legitimate under the
    // no-greedy rule (DecisionProvider never sees it; nothing for the viewer): the passive opponent's
    // permanents are its scheduled vanilla spawns, each an equally good future target. 0 = none.
    // (Modelled as a param, not a Keyword: the audit lists "annihilator" in MODELED_ELSEWHERE_KEYWORDS.)
    int annihilator = 0;
    // "When <this> is put into a graveyard from anywhere, its owner shuffles their graveyard into their
    // library." (Emrakul, the Aeons Torn; Ulamog, the Infinite Gyre). A TRIGGER (CR 603.6a, a zone-change
    // trigger), NOT Progenitus's replacement (graveyard_replace_shuffle_library): the card reaches the
    // graveyard, then its owner shuffles the WHOLE graveyard, the card included, into the library
    // (FireGraveyardEntryTriggers, called after the move at the graveyard-entry sites; the shuffle is
    // ShuffleAfterSearch so the search cannot foresee it). Gated per game on GameState::deck_has_gy_shuffle.
    bool put_into_graveyard_shuffles_graveyard = false;
    // Curator of Mysteries: "Whenever you cycle or discard another card, scry N." A battlefield watcher
    // on every discard from hand, cycling included (phase 3). 0 = not a watcher.
    int cycle_or_discard_trigger_scry = 0;

    // Hollow One: "This spell costs {2} less to cast for each card you've cycled or discarded this
    // turn." A cost reduction scaled by a PER-TURN COUNTER (Player::cards_cycled_or_discarded_this_
    // turn), i.e. the amount deducted per event -- {2} here. Applied in EffectiveSpellCost with the
    // usual generic-only + floor-0 rules.
    // WARNING: this discount GROWS WITHIN A TURN, so it is the anti-monotonic class -- ManaPruneBound
    // must bail (INT_MAX) for it exactly as it does for affinity, or the mana prune drops lines that
    // become affordable after a few cycles. 0 = no such reduction.
    int cost_less_per_cycle_or_discard = 0;

    // Unearth: "Return target creature card with mana value N or less from your graveyard to the
    // battlefield." Reanimation -- graveyard to BATTLEFIELD, which nothing else in this engine did
    // before. Distinct from return_target_from_graveyard (graveyard to HAND). The value is the MV
    // ceiling (3 for Unearth); 0 = not a reanimation spell.
    int reanimate_creature_max_mv = 0;

    // P7: THE SHARED GRAVEYARD-REANIMATE ROUTE (control-deck package P7; SpellEffects.h "P7 REANIMATION"). A SEARCHED
    // single target: "put / return target creature card from a graveyard (or your graveyard) onto the battlefield".
    // The target is a RANK pin ("RA<r>") into ReanimateTargetOptions evaluated on the LIVE state at the cast (so a
    // card put there earlier in the same plan is a target), converted to the exact card ("RN<owner>.<num>") as the
    // spell goes on the stack (CR 601.2c) and rechecked at resolution (CR 608.2b). Every field defaults off, so every
    // existing card is byte-identical.
    //  * reanimate_target_creature -- a reanimation SPELL (Reanimate, Unburial Rites): resolves by ResolveReanimateSpell.
    //  * reanimate_any_graveyard   -- "from A graveyard": the opponent's graveyard too (false = "from your graveyard").
    //  * reanimate_lose_life_mv    -- Reanimate: "You lose life equal to that card's mana value" (LOSS, not damage).
    //  * reanimate_tapped          -- the creature enters tapped (Dance of the Dead).
    //  * aura_reanimate            -- a REANIMATION AURA (Animate Dead, Dance of the Dead; requires is_aura): "Enchant
    //    creature card in a graveyard" -- the cast targets a graveyard card (never the battlefield enchant fan), the
    //    Aura enters, its ETB returns the card under our control and attaches to it (ResolveReanimationAuraEntered).
    //  * aura_ltb_sacrifice_host   -- "When this Aura leaves the battlefield, that creature's controller sacrifices it"
    //    (GameState::aura_host_links + SweepReanimationAuraLinks).
    //  * aura_host_doesnt_untap    -- "Enchanted creature ... doesn't untap during its controller's untap step"
    //    (SkipsUntapStep, both untap loops).
    //  * aura_upkeep_untap_cost    -- "At the beginning of the upkeep of enchanted creature's controller, that player may
    //    pay {1}{B}. If the player does, untap that creature." A SEARCHED pay / decline riding the upkeep reanimate pin
    //    (PerformUpkeepGyReanimate's Dance ordinals).
    bool reanimate_target_creature = false;
    bool reanimate_any_graveyard   = false;
    bool reanimate_lose_life_mv    = false;
    bool reanimate_tapped          = false;
    bool aura_reanimate            = false;
    bool aura_ltb_sacrifice_host   = false;
    bool aura_host_doesnt_untap    = false;
    std::optional<ManaCost> aura_upkeep_untap_cost;

    // Emiel the Blessed's second ability: "Whenever ANOTHER creature you control enters, you may
    // pay {G/W}. If you do, put a +1/+1 counter on it. If it's a Unicorn, put two instead." An
    // optional-cost ETB WATCHER (fires from FireEtbWatchers, so a blinked creature re-triggers it
    // every iteration -- the deck's second kill). The payment is optional and taken whenever it is
    // affordable from mana that is otherwise spare. Empty cost = no such watcher.
    std::optional<ManaCost> other_creature_etb_counter_cost;
    int         other_creature_etb_counters         = 0;
    std::string other_creature_etb_counter_subtype;   // "Unicorn"
    int         other_creature_etb_counters_subtype = 0;

    // Shivan Gorge: "{2}{R}, {T}: Shivan Gorge deals 1 damage to each opponent." A {cost}+{T}
    // activated ability on a LAND. This is the deck's same-turn kill: the blink loop untaps the
    // Gorge every iteration, so N iterations are N activations. nullopt = no such ability.
    std::optional<ManaCost> tap_damage_cost;
    int                     tap_damage_each_opponent = 0;

    // Essence Depleter: "{1}{C}: Target opponent loses 1 life and you gain 1 life." nullopt = no
    // such ability.
    //
    // STRUCTURALLY DIFFERENT FROM tap_damage_cost ABOVE, and the difference is the whole reason this
    // deck wants it: there is **no {T} in the cost**, so it is not once-per-untap. It is a pure mana
    // sink -- N activations cost N x the price and nothing else -- which makes it the ONLY win
    // condition in the deck that converts unbounded mana into a kill without the blink loop having
    // to untap anything. Shivan Gorge needs a fresh untap per activation and therefore rides the
    // loop's untap priority; this just needs mana. Under Training Grounds the generic half is
    // reduced and the {C} pip survives ({1}{C} -> {C}), the same arithmetic as Displacer's cost.
    //
    // Consequences that any consumer must respect: the activation COUNT is unbounded (so it needs a
    // count axis, like ActivateBlink, not a single emission), and the lifegain half is real but
    // inert for the clock against a passive opponent.
    std::optional<ManaCost> drain_cost;
    int                     drain_amount    = 0;   // life the opponent loses per activation
    int                     drain_self_gain = 0;   // life we gain per activation
    // Scholar of Athreos: "{2}{B}: EACH opponent loses 1 life. You gain life equal to the life lost
    // this way." true = the loss is per opposing HEAD (x gamesetup::OpponentHeads(): 2HG = x2 into
    // the shared team pool) and so is the gain, since the gain is "equal to the life lost". false =
    // Essence Depleter's "TARGET opponent" (x1 regardless of heads). Every reader goes through
    // DrainLossPerActivation / DrainGainPerActivation (SpellEffects.h) -- never drain_amount raw --
    // so the executor, the rollout's eval and every finisher sizer agree on one number.
    bool                    drain_each_opponent = false;

    // "{cost}: Target opponent exiles the top card of their library." (Dimensional Infiltrator's
    // "{1}{C}: ... If it's a land card, you may return this creature to its owner's hand.")
    // nullopt = no such ability. Like drain_cost there is NO {T}, so it is repeatable within a turn
    // and bounded only by mana -- which is what makes it a real deck-out clock off an infinite loop.
    //
    // This param is ALSO the deck trait that gives the opponent a library at all
    // (GoldFishRunner::DeckTouchesOpponentZones -> GameState::opponent_library_dealt). Any future
    // mill / forced-draw / discard param must be added to that detector too, or the effect will
    // resolve against an EMPTY zone and silently do nothing.
    std::optional<ManaCost> exile_opponent_top_cost;
    // "If it's a land card, you may return this creature to its owner's hand." A MAY, and declining
    // is provably dominant here (bouncing costs us the permanent and re-casting it, buying nothing
    // a goldfish can use), so it is modelled as always-declined rather than as a searched choice --
    // recorded as a bracket note on the card, not silently dropped.
    bool                    exile_opponent_top_may_bounce_on_land = false;

    // "TARGET PLAYER draws X cards" (Stroke of Genius, a draw_x spell). true = the target player is a
    // SEARCHED axis: CollectActions emits a self variant and an opponent variant (Action::draw_target,
    // 0 = self, 1 = opponent), and the opponent variant resolves through opponentdeck::ForcedDraw --
    // drawing them out of cards is a deck-out kill (CR 704.5b). false = the draw is always ours.
    //
    // ALSO a deck trait: it is one of the params GoldFishRunner::DeckTouchesOpponentZones keys on, so
    // a deck holding such a card is dealt the opponent's library (GameState::opponent_library_dealt).
    // Without that the opponent variant would draw from an EMPTY zone and silently do nothing.
    // NOT set on Braingeyser / Unite the Coalition: their opponent target is modelled by their own
    // routes (ApplyGarthActivate's braingeyser_target; Unite's per-pick Action::draw_target count),
    // enumerated by the engine and pruned to a lethal count by DecisionProvider::OpponentDrawCandidates
    // (USER 2026-11-17). Every deck's opponent is dealt a library now, so neither needs this trait.
    bool                    draw_target_player = false;

    // AETHER HUB. "When this land enters, you get {E} (an energy counter). / {T}: Add {C}. /
    // {T}, Pay {E}: Add one mana of any color."
    //
    // ENERGY IS A PLAYER RESOURCE (Player::energy_counters), not a permanent's -- three Hubs pool
    // three {E} and any ONE of them may spend all three. That distinction is reachable here rather
    // than academic: Peregrine Drake and Cloud of Faeries untap lands on every blink iteration, so
    // correct play is to tap ONE Hub three times spending the whole pool through it, which a
    // per-permanent counter cannot express.
    //
    // AND THE METERING IS THE WHOLE POINT. Under that same untap loop a Hub is re-tapped an
    // unbounded number of times per turn, so modelled as a plain 6-colour land it becomes an
    // INFINITE any-colour source -- which switches on the {2}{R} Shivan Gorge kill for free and
    // makes the deck look far faster than it is. That is the over-acceptance class the rad-mode
    // comment warns about, at a much larger magnitude.
    //
    // Modelled as produces = [C,W,U,B,R,G] + this cost: the coloured half is STRIPPED while the
    // controller holds less than energy_per_colored_tap, so a spent-out Hub degrades to a plain
    // {C} source rather than vanishing. "One mana of any COLOR" is the five colours only ({C} is
    // not a colour, CR 105.1), and the free "{T}: Add {C}" mode covers colourless -- so a {C} pip
    // (Eldrazi Displacer's {2}{C}) is NEVER energy-gated. 0 = every other source -> byte-identical.
    int  etb_energy             = 0;   // energy gained when this permanent enters
    int  energy_per_colored_tap = 0;   // energy ONE coloured tap of this source costs

    // Mariposa Military Base: "{5}, {T}: Draw a card. This ability costs {1} less to activate for
    // each rad counter you have", plus "You may have this land enter tapped. If you do, you get two
    // rad counters." Rad counters are a PLAYER resource (Player::rad_counters), not a permanent's.
    // nullopt = no such ability; 0 = no rad option.
    std::optional<ManaCost> tap_draw_cost;
    bool                    tap_draw_cost_less_per_rad = false;
    // Triskaidekaphile: "{3}{U}: Draw a card." NO {T} -- repeatable, legal while summoning-sick
    // (PermAbilityMode::PayDraw; one activation per plan, repeats through the draw's site-10 re-solve).
    // nullopt = no such ability -> byte-identical.
    std::optional<ManaCost> pay_draw_cost;
    // Azami, Lady of Scrolls: "Tap an untapped Wizard you control: Draw a card." The subtype whose untapped
    // permanent the cost taps (PermAbilityMode::TapSubtypeDraw; one body per activation, the source itself and
    // summoning-sick bodies included -- no {T} symbol, CR 302.6). Empty = no such ability -> byte-identical.
    std::string             tap_subtype_draw_subtype;
    // ---- W1-4 (control-deck write-ahead): artifact activations + their counter / cast triggers. All default
    // off / empty / 0 -> byte-identical for every card that does not set them.
    // Shrine of Burning Rage: "At the beginning of your upkeep ... put a charge counter on this artifact" (MANDATORY,
    // our upkeep, both worlds: PerformUpkeepDrawLossAndSelfReturn) ...
    bool                    upkeep_charge_counter = false;
    // ... "and whenever you cast a <colour> spell" (FireOnCastTriggers; our own casts; copies are not cast).
    std::optional<Color>    cast_color_charge_counter;
    // ... "{3}, {T}, Sacrifice this artifact: It deals damage equal to the number of charge counters on it to any
    // target" (PermAbilityMode::SacCounterDamage). nullopt = no such ability.
    std::optional<ManaCost> sac_counter_damage_cost;
    // Ratchet Bomb: "{T}: Put a charge counter on this" (PermAbilityMode::TapChargeSelf) and "{T}, Sacrifice: Destroy
    // each nonland permanent with mana value equal to the number of charge counters" (SacDestroyNonlandMvCharge).
    bool                    tap_add_charge_self = false;
    bool                    tap_sac_destroy_nonland_mv_eq_charge = false;
    // Tormod's Crypt: "{T}, Sacrifice: Exile all cards from target player's graveyard" (SacExileGraveyard).
    bool                    tap_sac_exile_target_player_graveyard = false;
    // Aetherflux Reservoir: "Whenever you cast a spell, you gain 1 life for each spell you've cast this turn" (the
    // per-spell gain; 0 = none) and "Pay 50 life: This artifact deals 50 damage to any target" (PermAbilityMode::
    // PayLifeDamage: pay_life_damage = the damage, pay_life_damage_cost = the life paid; 0 = no such ability).
    int                     cast_lifegain_per_spell_this_turn = 0;
    int                     pay_life_damage = 0;
    int                     pay_life_damage_cost = 0;
    int                     etb_optional_tapped_rad    = 0;
    // Scrying Sheets "{1}{S}, {T}: Look at the top card of your library. If that card is snow,
    // you may reveal it and put it into your hand" / Frost Augur "{S}, {T}: <same>". Rides
    // tap_draw_cost (Sheets "{2}", Augur "{1}" -- {S} written as generic, see the snow block)
    // with this supertype gate on the TOP LIBRARY CARD: the shared TapDraw resolution looks the
    // top card's DEFINITION up via LookupCached (DeckLoader placeholders have EMPTY masks -- a
    // raw HasSupertype read is always false) and draws only on a match; a non-match leaves the
    // card ON TOP (no draw, mana/tap still spent -- the clairvoyant search simply declines the
    // whiff, which is the real card's decision too). Empty = Mariposa's ungated draw,
    // byte-identical. Augur is the first {T} activation on a non-mana-dork CREATURE, so the
    // enumeration gates on CanTapNow (summoning sickness), not just !tapped.
    std::string             tap_draw_requires_top_supertype;
    // Troyan, Gutsy Explorer: "{U}, {T}: Draw a card, then discard a card." Rides tap_draw_cost
    // ("{U}") with this rider: after the draw, ONE card is discarded -- the provider's
    // non-cleanup discard pick (ChooseNonCleanupDiscardIndex: the deck's own bucketed discard
    // doctrine, the Neheb / Burning-Fist precedent), surfaced to a human as a `discard` decision.
    // Shared resolution (ApplyPermAbility) -> executor and rollout identical. false = a plain draw.
    bool                    tap_draw_then_discard = false;
    // Magus of the Bazaar draws two, then discards three. Zero preserves the
    // original one-card TapDraw ability; the discard count uses the shared
    // post-draw selection and discard hook.
    int                     tap_draw_count = 1;
    int                     tap_post_draw_discard = 0;
    std::optional<ManaCost> threshold_loot_cost;

    // Conservatory / Kitchen: "{4}, {T}: Investigate." Creates one Clue artifact token, whose own
    // "{2}, Sacrifice this token: Draw a card" lives on the "Clue Token" NAMED TOKEN DEF in
    // cards.json (the Treasure Token precedent) via sac_draw_cost below. nullopt = no such ability.
    std::optional<ManaCost> tap_investigate_cost;

    // "{cost}, Sacrifice this: Draw a card" on a PERMANENT (the Clue Token). Distinct from
    // sacrifice_draw_cost, which is a LAND ability that also requires {T} (Fiery Islet) -- a Clue
    // has no tap symbol, so a Clue made this turn can be cracked this turn. nullopt = no such
    // ability.
    std::optional<ManaCost> sac_draw_cost;

    // ---- SelesnyaLifegain (2026-09-30): two more PermAbilityMode activations --------------------
    // Blighted Steppe: "{3}{W}, {T}, Sacrifice this land: You gain 2 life for each creature you
    // control." -> PermAbilityMode::SacLifePerCreature. The cost is the ARMING term (nullopt on
    // every other card, so every other deck is byte-identical); the rate is the printed 2.
    //
    // "EACH CREATURE YOU CONTROL" IS OUR SIDE ONLY (CountOwnCreatures, which also counts an
    // animated permanent -- CR 205.3b), deliberately NOT the both-sides count Priest of Titania
    // uses (mana_per_creature_count_all, whose oracle says "each Elf on the battlefield"). The
    // goldfish opponent can hold scheduled spawns, so the distinction is live.
    std::optional<ManaCost> sac_lifegain_per_creature_cost;
    int  sac_lifegain_per_creature = 0;

    // Wellwisher: "{T}: You gain 1 life for each Elf on the battlefield." ->
    // PermAbilityMode::TapLifegain. The SUBTYPE string is what arms the mode; the loader then
    // derives tap_lifegain_cost from the (normally absent) "tap_lifegain_cost" key, so a missing key
    // becomes an ALL-ZERO ManaCost -- "{T}" with no mana half -- rather than nullopt. That is
    // deliberate: the three ModeSpec tables are keyed on an optional<ManaCost>, so a {T}-only
    // ability has to present a cost object to be enumerated at all, and PaymentManaCovers already
    // returns true at need <= 0 (the FadeSaproling / Kaldring {0} precedent).
    //
    // DO NOT express this as mana_per_creature_subtype to reuse ScaledDorkCount: IsScaledManaDork
    // needs only `IsCreature() && !subtype.empty() && feeder == 0`, so that would register a card
    // producing NO MANA as a live mana SOURCE in PermanentManaYield, AvailableManaPool, the
    // backtracker, the greedy tap and the untap-burst net. Hence CountCreaturesWithSubtype and
    // `template: custom` (never mana_dork).
    //
    // count_all = "on the battlefield" (BOTH players, Priest of Titania's reading); false would be
    // own-side only (Elvish Archdruid's "Elves you control").
    std::optional<ManaCost> tap_lifegain_cost;
    std::string tap_lifegain_per_subtype;
    bool tap_lifegain_count_all = false;
    // Staff of Domination: "{2}, {T}: You gain 1 life." A FLAT amount on the same TapLifegain mode
    // (TapLifegainAmount returns it when no subtype is set). Like the subtype it ARMS the mode, so
    // the loader derives tap_lifegain_cost (here "{2}") whenever either is present. 0 = inert.
    int  tap_lifegain_flat = 0;

    // ---- Soldiers (2026-10-04) -------------------------------------------------------------------
    // Every field below is new and gated (0 / false / empty / nullopt inert), so every deck that does
    // not carry one is byte-identical. See docs/design/analysis-soldiers.md for the per-card notes.
    //
    // Thalia's Lieutenant clause 1: "When this creature enters, put a +1/+1 counter on each other
    // Human you control." N counters on each OTHER creature the controller controls whose subtypes
    // hit etb_counters_subtypes (RECIPIENT OR-filter; empty = every other creature). Resolved in
    // FireOwnEtbTriggers, the shared own-ETB site (cast, Vial put, every rollout). Distinct from
    // enters_watch_subtypes, which filters the ENTERING creature of a watcher.
    int                      etb_each_other_own_creature_counters = 0;
    std::vector<std::string> etb_counters_subtypes;
    // Vampire Socialite (Vampires, 2026-10-18). Clause 2, an INTERVENING-IF ETB (CR 603.4): "When this
    // creature enters, if an opponent lost life this turn, put a +1/+1 counter on each other Vampire
    // you control" -- the Lieutenant block above, with its count added only while
    // GameState::opponent_lost_life_this_turn holds (recipients filtered by etb_counters_subtypes).
    // The flag only ever goes false at the turn-start reset, so one check at entry is exact for both
    // the trigger and the resolution test. A SEPARATE param on purpose: etb_each_other_own_creature
    // _counters is in the Soldiers provider-routing signature.
    int                      etb_each_other_own_creature_counters_if_opp_lost_life = 0;
    // Clause 3, a CR 614 as-enters replacement: "As long as an opponent lost life this turn, each
    // other <subtype> you control enters with an additional +1/+1 counter on it." Resolved in
    // FireEtbWatchers' as-enters counter block (the Giada / Metallic Mimic slot), so every enter route
    // -- casts, tokens, Aether Vial puts, madness casts, graveyard returns -- gets it. Not Giada's
    // other_subtype_enters_counters_* (an Angels routing signature). 0 = none -> byte-identical.
    int                      opp_lost_life_other_enters_counters = 0;
    std::string              opp_lost_life_other_enters_subtype;
    // Thalia, Guardian of Thraben: "Noncreature spells cost {1} more to cast." SYMMETRIC static: each
    // permanent carrying it, controlled by ANY player, adds {N} generic to every noncreature spell's
    // cost. Applied to the RAW cost in EffectiveSpellCost before every reduction (CR 601.2f).
    // Activated abilities and Vial PUTS are not casts and are never taxed.
    int                      noncreature_spell_tax = 0;
    // Fortified Beachhead: "... enters tapped unless you revealed a Soldier card this way or YOU
    // CONTROL A SOLDIER." A disjunct of the reveal-land predicate: a battlefield permanent we control
    // with one of these subtypes forces the land untapped (no reveal choice exists then).
    std::vector<std::string> etb_untap_control_subtypes;
    // Fortified Beachhead: "{5}, {T}: Soldiers you control get +1/+1 until end of turn." The {T} half
    // of a team pump's cost (the source taps, so it cannot pay for itself and fires once per untapped
    // copy per turn) and the toughness half of the pump (inert in a goldfish, applied for fidelity).
    bool                     team_pump_taps_source = false;
    int                      team_pump_tough = 0;
    // Harbin, Vanguard Aviator: "Whenever you attack with five or more Soldiers, creatures you control
    // get +1/+1 and gain flying until end of turn." A controller-level attack trigger: the source
    // need not attack; DECLARED attackers matching the subtype are counted (CR 508.1/508.4 -- tokens
    // put onto the battlefield attacking do not count but are pumped). Flying grant inert (disclosed).
    int                      attack_with_n_threshold = 0;
    std::string              attack_with_n_subtype;
    int                      attack_with_n_team_pump_power = 0;
    int                      attack_with_n_team_pump_tough = 0;
    // King Darien XLVIII: "{3}{G}{W}: Put a +1/+1 counter on King Darien and create a 1/1 white
    // Soldier creature token." The counter rider on the PayToken mode (Slimefoot shape).
    int                      pay_token_self_counters = 0;
    // Recruitment Officer: "{3}{W}: Look at the top four cards of your library. You may reveal a
    // creature card with mana value 3 or less from among them and put it into your hand. Put the rest
    // on the bottom of your library in a random order." PermAbilityMode::ActivatedDig -- no {T}, so
    // repeatable and legal while summoning-sick. max_mv < 0 = no mana-value filter.
    std::optional<ManaCost>  activated_dig_cost;
    int                      activated_dig_count = 0;
    std::vector<std::string> activated_dig_types;
    int                      activated_dig_max_mv = -1;
    // Rick, Steadfast Leader (Greymond, Avacyn's Stalwart): "As this enters, choose two abilities from
    // among first strike, vigilance, and lifelink. Humans you control have each of the chosen
    // abilities. As long as you control four or more Humans, Humans you control get +2/+2."
    //   lord_min_controlled_matching -- the lord's P/T bonus applies only while its controller
    //                                   controls >= N permanents matching subtypes_affected (the lord
    //                                   itself counts). 0 = unconditional lord (every other lord).
    //   etb_choose_keyword_count/_menu -- the as-enters choice (CR 614.12), locked per OBJECT in
    //                                   Permanent::chosen_keyword_mask (bits: kChosenKw* below).
    //   keyword_grant_subtypes       -- who receives the chosen keywords (self-inclusive).
    int                      lord_min_controlled_matching = 0;
    int                      etb_choose_keyword_count = 0;
    std::vector<std::string> etb_choose_keyword_menu;
    std::vector<std::string> keyword_grant_subtypes;
    // Brutal Cathar // Moonrage Brute (daybound / nightbound transforming DFC, CR 726 + 702.145).
    //   daybound_back_name  -- on the FRONT entry: the back face's DB entry (it is night -> that face)
    //   nightbound_front_name -- on the BACK entry: the front face's DB entry (day -> that face; also
    //                            the card that goes to any other zone, CR 712.8)
    //   etb_or_transform_exile_opp_creature_until_leaves -- "Whenever this creature enters or
    //                            transforms into <front>, exile target creature an opponent controls
    //                            until this creature leaves the battlefield."
    std::string              daybound_back_name;
    std::string              nightbound_front_name;
    bool                     etb_or_transform_exile_opp_creature_until_leaves = false;
    // Skyclave Apparition: "When this creature enters, exile up to one target nonland, nontoken
    // permanent you don't control with mana value 4 or less." -1 = off (MV 0 is a real bound, so 0
    // cannot be the sentinel); N = the MV cap. ResolveEtbExileUpToOne (SpellEffects.h): the exile is
    // PERMANENT (not "until"), linked to the source by kSkyclaveExileBase (disjoint from Brutal Cathar's
    // kLinkedExileBase, so ReturnOrphanedLinkedExiles never returns it) + Permanent::linked_exile_number.
    // WHICH target = DecisionProvider::EtbOptionalExileTargetPick (a stated identity fold); the human
    // picks via the `dig` "(may exile)" modal (-1 = none).
    int                      etb_exile_opp_nonland_nontoken_max_mv = -1;
    // Oblivion Ring: "When this enchantment enters, exile another target nonland permanent. When this
    // enchantment leaves the battlefield, return the exiled card to the battlefield under its owner's
    // control." TWO linked triggers (CR 607.2a). The ETB is MANDATORY and its legal set is BOTH sides
    // (CR 603.3d): any nonland permanent except the source itself that we can target (shroud -- Sterling
    // Grove's grant, Lightning Greaves -- binds our own targeting, CR 702.18a; an opponent's hexproof).
    // Resolver: ResolveEtbExileNonlandUntilLeaves (SpellEffects.h). The card is parked in exile with
    // m_staged_expiry = kExileUntilLeavesBase - (2 * source_number + owner) (a range disjoint from every
    // other linked-exile marker) and the source records it in Permanent::linked_exile_number (already
    // folded into both state keys and dominance). The LEAVES half returns it through
    // FireLeavesBattlefieldTriggers (ReturnExiledUntilLeaves) at the moment the source leaves, as a new
    // object (CR 400.7) under its OWNER. An exiled TOKEN ceases to exist (CR 111.8) and never returns.
    // WHICH target is SEARCHED (TurnSolver's Oblivion Ring post-pass: one cast variant per legal target,
    // pinned "OR<n>"); the unpinned base / put paths take DecisionProvider::EtbExileNonlandTargetPick; human
    // play board-clicks it (`target`).
    bool                     etb_exile_nonland_until_leaves = false;
    // Sterling Grove: "Other enchantments you control have shroud." A static ability of the source,
    // read by every shroud predicate (CreatureHasShroud / LandHasShroud / PermanentHasShroud) through
    // EnchantmentShroudFromGrant, behind the per-game deck stamp GameState::deck_has_enchantment_shroud
    // (so no other deck pays a board walk). Shroud binds OUR OWN targeting too (CR 702.18a): with a
    // Grove out, Oblivion Ring cannot exile one of our other enchantments and an Aura SPELL cannot
    // target one of our enchantment permanents (relevant once Enchanted Evening makes every permanent
    // an enchantment -- e.g. a land can no longer take Utopia Sprawl / Wild Growth).
    bool                     grants_other_enchantments_shroud = false;
    // TYPE STATICS (Enchanted Evening lock cluster, step 1; RefreshTypeStatics in SpellEffects.h). Both are static
    // abilities of a permanent, applied to every battlefield permanent's own Card copy (the Heliod precedent) by one
    // shared refresh at the battlefield-membership chokepoints and the SBA checkpoints, behind the per-game deck stamp
    // GameState::deck_has_type_statics (stamped from either param), so every other deck pays one bool test.
    //   Enchanted Evening: "All permanents are enchantments in addition to their other types." Layer 4, both sides,
    //     lands and tokens included. Applied FIRST (CR 613.8: Opalescence depends on it).
    //   Opalescence: "Each other non-Aura enchantment is a creature in addition to its other types and has base power
    //     and base toughness each equal to its mana value." Layer 4 (Creature) then 7b (base P/T = the copy's MV,
    //     X = 0, tokens and lands 0). Never itself; two Opalescences animate each other (Scryfall 2004-10-04). With
    //     Enchanted Evening every land is a 0/0 creature and dies to the toughness SBA (CR 704.5f), which runs at the
    //     shared SBA checkpoint (TypeStaticsSbaCheckpoint) in both worlds.
    bool                     static_all_permanents_enchantments = false;
    bool                     static_animate_other_nonaura_enchantments_mv = false;
    // P15: LAYERS 4 / 6 / 7b (control decks; the same RefreshTypeStatics apparatus, SpellEffects.h). Every key is false /
    // empty for every pre-P15 card, so every existing deck takes none of the new branches (byte-identical); the per-game
    // stamp GameState::deck_ctl_layers says which of them a game can meet at all.
    //   Humility: "All creatures lose all abilities and have base power and toughness 1/1." Layer 6 on every creature
    //     (both sides) after every layer-4 type change (Card::kTsAbilitiesLost: its keywords read as absent and its
    //     definition reads through CardDefinition::ability_loss_twin), then layer 7b base 1/1, ordered against the
    //     other 7b sets (Opalescence's mana value, Living Plane's 1/1) by TIMESTAMP (Permanent::ts_stamp; CR 613.7).
    bool                     static_all_creatures_lose_abilities_base_1_1 = false;
    //   Living Plane: "All lands are 1/1 creatures that are still lands." Layer 4 (Creature) + 7b (base 1/1), both
    //     sides. A land creature is summoning sick for its {T} abilities, mana included (CR 302.6; LandTapSick).
    bool                     static_all_lands_creatures_1_1 = false;
    //   Mycosynth Lattice: "All permanents are artifacts in addition to their other types." Layer 4 (Artifact,
    //     Card::kTsAddedArtifact), both sides. "All cards that aren't on the battlefield, spells, and permanents are
    //     colorless." (AllCardsColorless; read at the colour chokepoints listed there.) "Players may spend mana as
    //     though it were mana of any color." (EffectiveProducesFor: every source may pay any coloured pip.)
    bool                     static_all_permanents_artifacts = false;
    bool                     static_all_cards_colorless = false;
    bool                     static_spend_mana_any_color = false;
    //   Liquimetal Coating ("any") / Liquimetal Torque ("nonland"): "{T}: Target [nonland] permanent becomes an artifact
    //     in addition to its other types until end of turn." A {T}-only activated ability
    //     (PermAbilityMode::TapGrantArtifact), target SEARCHED (one variant per identity class of legal target, either
    //     side); the grant is Permanent::coated_artifact_eot, applied as layer 4 by the refresh and cleared at cleanup.
    //     "" = none.
    std::string              tap_grant_artifact_type_target;
    //   Urborg, Tomb of Yawgmoth ("Swamp") / Yavimaya, Cradle of Growth ("Forest"): "Each land is a <type> in addition to
    //     its other land types." Layer 4 on every land on the battlefield, both sides: LandHasSubtypeNow sees the type
    //     and EffectiveProducesFor adds the intrinsic one-mana colour (CR 305.6). Library / hand cards are unaffected.
    //     "" = none. Validated at load (one of the five basic land types).
    std::string              all_lands_gain_basic_land_type;
    // P16 ACTIVATION PROHIBITIONS (control decks 2026-12-24; ONE predicate, ActivationBlocked in SpellEffects.h, read at
    // every activation site of both worlds and of the duel response menus -- the site list is the comment above it):
    //   as_enters_choose_card_name (Pithing Needle): "As this artifact enters, choose a card name." The name is stored
    //     per OBJECT in Permanent::lens_imprinted_land (the shared per-permanent card-name slot: Extraplanar Lens's and
    //     Isochron Scepter's imprint, P13; no card is two of them) and is SEARCHED -- one CastFromHand variant per
    //     candidate name (Action::tutor_target "NAME:<name>"; NeedleNameMenu + DecisionProvider::NeedleNameCandidates),
    //     read at the universal enter cascade (FireOwnEtbTriggers) in both worlds.
    //   static_named_activations_blocked (Pithing Needle): "Activated abilities of sources with the chosen name can't be
    //     activated unless they're mana abilities." Any zone (a card in hand cannot cycle), both players' sources.
    //   static_opp_artifact_abilities_cant_activate (Karn, the Great Creator): "Activated abilities of artifacts your
    //     opponents control can't be activated." Battlefield sources only, read against the CURRENT artifact type
    //     (Mycosynth Lattice / Liquimetal grants count); MANA ABILITIES INCLUDED (Karn ruling: anything with a colon), so it
    //     is also read by the mana chokepoints (ManaDefOf, the payer's usable(), the rollback / ledger source tests).
    // All three default off; every reader is behind the per-game stamp GameState::deck_act_statics -> byte-identical
    // for every list without such a card.
    bool                     as_enters_choose_card_name                 = false;
    bool                     static_named_activations_blocked           = false;
    bool                     static_opp_artifact_abilities_cant_activate = false;
    // Calming Verse (lock cluster step 3; ResolveCalmingVerse in SpellEffects.h): "Destroy all enchantments you don't
    // control. Then if you control an untapped land, destroy all enchantments you control." Its OWN param, never
    // destroy_all_enchantments (ManaPayment's ApplyEnablerWipeRecheck and Reverent Silence's readers key on that one).
    // The tap-all-lands-first choice is a searched two-variant cast axis (KEEP "VK" / SWEEP-SELF "VS" on tutor_target).
    bool                     destroy_opp_enchantments_then_own_if_untapped_land = false;
    // Force of Vigor clause 2 (lock cluster step 5; ResolveDestroyUpToArtEnch): "Destroy up to N target artifacts
    // and/or enchantments." N = this value (2). The target SET (0..N distinct permanents, either side, shroud and an
    // opponent's hexproof honoured) is a searched cast axis pinned on tutor_target "FV<n>[,<m>]". The off-turn pitch
    // (clause 1) is a separate later param.
    int                      destroy_up_to_artifacts_enchantments = 0;
    // P1a: THE TYPED DESTROY-TARGET ROUTE (control decks P1, spells half; SpellEffects.h "DestroyTargetSpec").
    // "Destroy target <types>": exactly ONE target, required (CR 601.2c: no legal target -> the spell cannot be cast),
    // either side, read off the permanent's CURRENT types; re-checked on resolution (CR 608.2b): an illegal target ->
    // the whole spell does nothing (no rider, no buyback, no adventure staging). The target is a SEARCHED cast axis
    // pinned "FV<n>" on tutor_target (Force of Vigor's pin format). One family with Force of Vigor's "up to N"
    // (DestroyTargetSpecOf maps both).
    //   destroy_target_types ["Artifact" / "Enchantment" / "Land", ...] -> destroy_target_type_mask (kDestroyType*):
    //     Ancient Grudge / Smash / Shattering Pulse / Battle Display [Artifact], Stone Rain / Molten Rain / Roiling
    //     Terrain [Land], Pillage [Artifact, Land].
    //   destroy_target_nonland_permanent: "target nonland permanent" (Maelstrom Pulse, Abrupt Decay).
    //   destroy_target_max_mv: "... with mana value N or less" (Abrupt Decay 3; -1 = no cap; 0 is a real cap).
    //   destroy_same_name_as_target: "... and all other permanents with the same name as that permanent" (Pulse).
    // Riders, applied only when the spell RESOLVES (its target was legal):
    //   destroy_then_draw N: "Draw a card." (Smash).
    //   destroy_target_nonbasic_damage_controller N: "If that land was nonbasic, ~ deals N damage to the land's
    //     controller" (Molten Rain; LKI of the target).
    //   destroy_target_damage_controller_gy_lands: "then ~ deals damage to that land's controller equal to the number
    //     of land cards in that player's graveyard" (Roiling Terrain; counted after the destroy).
    //   destroy_target_no_regenerate: "It can't be regenerated." (Pillage). Read by ResolveDestroyTargetSpec as
    //     DestroyRemoveTogether's may_regenerate = false (P9 wired, CR 701.15c).
    //   destroy_target_threshold_damage_each N: "Threshold -- If there are seven or more cards in your graveyard,
    //     instead destroy that land and ~ deals N damage to each creature and each player." (Rancid Earth, N = 1). The
    //     CASTER's graveyard is counted as the spell resolves, before the destroy (the card itself is on the stack);
    //     the damage is one PerformDamageEachCreatureAndPlayer event, only when the spell resolved. Decks carrying it
    //     fold the graveyard SIZE into the search keys (GyR_SelfSize).
    std::uint8_t             destroy_target_type_mask = 0;
    bool                     destroy_target_nonland_permanent = false;
    int                      destroy_target_max_mv = -1;
    bool                     destroy_same_name_as_target = false;
    int                      destroy_then_draw = 0;
    int                      destroy_target_nonbasic_damage_controller = 0;
    bool                     destroy_target_damage_controller_gy_lands = false;
    bool                     destroy_target_no_regenerate = false;
    int                      destroy_target_threshold_damage_each = 0;
    // W1-9 (S-DESTROY-N): "Destroy TWO target creatures" (Curtains' Call) -- the EXACT target count of a
    // destroy_target_types spec (DestroyTargetSpecOf's n_max; 1 = every P1a spell). Exactly N DISTINCT targets, all
    // required (CR 601.2c / 115.3: fewer legal targets -> not castable). The target SET is a searched cast axis
    // (DestroyTargetSetOptions, pinned "FV<a>,<b>"), each target re-checked on resolution (CR 608.2b). The loader
    // admits 1..2 (the set options enumerate pairs) and refuses it with the same-name sweep.
    int                      destroy_target_count = 1;
    // W1-9 (S-UNDAUNTED, CR 702.125a): "This spell costs {1} less to cast for EACH opponent" (Curtains' Call) -- one more
    // generic self-reduction in EffectiveSpellCostImpl, gamesetup::OpponentHeads() (1 in goldfish and the duel, 2 in
    // 2HG), floored once with every other reducer (CR 601.2f).
    bool                     undaunted = false;
    // P1a: MANA BUYBACK (CR 702.27; Shattering Pulse "Buyback {3}"). Modelled on the KICKER face trick: the card sets
    // kicker_cost = the buyback cost (an OPTIONAL ADDITIONAL cost, exactly kicker's cost shape, CR 601.2b) plus this
    // flag; the synthesized "<name> (Kicked)" face is the bought-back cast. Only a RESOLVING bought-back spell goes to
    // its owner's hand (IsBuybackResolved, SpellEffects.h); countered, Remanded or fizzled it goes where it would have.
    // Walk the Aeons' sacrifice buyback (buyback_sacrifice_islands) is the other, non-mana, form.
    bool                     kicker_is_buyback = false;
    // P1b: THE TYPED DESTROY-TARGET ROUTE, ABILITIES AND TRIGGERS HALF (control decks P1; SpellEffects.h "P1b"). Each
    // builds a DestroyTargetSpec in code (ActivatedDestroySpecOf / CombatDestroySpecOf) and resolves through P1a's
    // ResolveDestroyTargetSpec; the target is a SEARCHED axis in both worlds (activations: one ActivatePermAbility
    // variant per admitted identity class, the target on Action::sac_victim_id; triggers: the combat-time trigger pin).
    //   tap_sac_destroy_land: "{T}, Sacrifice this land: Destroy target land." (Strip Mine; PermAbilityMode::
    //     SacDestroyLand). With tap_sac_destroy_land_nonbasic_only: "... target nonbasic land." (Wasteland). The target
    //     is chosen BEFORE the costs (CR 602.2b / 601.2c), so the land may target itself (then the ability fizzles).
    //   sac_self_destroy_art_ench_cost: "{cost}, Sacrifice this creature: Destroy target artifact or enchantment."
    //     (Sylvok Replica "{G}"; PermAbilityMode::SacDestroyTarget). No {T}.
    //   destroy_noncreature_artifact_mv_x_cost: "{X}{X}{base}: Destroy target noncreature artifact with mana value X."
    //     (Gorilla Shaman, base "{1}"; PermAbilityMode::DestroyArtifactMvX). X is not a free choice: X = the target's
    //     mana value, so each target variant is priced base + 2X generic (GorillaShamanCostFor). No {T}: repeatable.
    //   combat_damage_self_destroy_art_ench_of_player: "Whenever this creature deals combat damage to a player, you
    //     may destroy target artifact or enchantment that player controls." (Trygon Predator).
    //   damage_to_opponent_min_destroy_land N: "Whenever this creature deals N or more damage to an opponent, destroy
    //     target land that player controls." (Deus of Calamity, N = 6). Only combat damage reaches it in the pool (no
    //     noncombat damage source carries it), so it fires from the combat core.
    //   equip_combat_damage_player_destroy_pw_artifact: "Whenever equipped creature deals combat damage to a player,
    //     destroy up to one target planeswalker and up to one target artifact." (Sword of Sinew and Steel; either side).
    //   tap_destroy_land_cost: "{cost}, {T}: Destroy target land." (Helldozer "{B}{B}{B}"; PermAbilityMode::
    //     TapDestroyLand). A {T} mode (summoning sickness applies), no sacrifice. With tap_destroy_land_untap_if_nonbasic:
    //     "If that land was nonbasic, untap this creature." (the target's LKI; only when the ability resolved).
    bool                     tap_sac_destroy_land = false;
    bool                     tap_sac_destroy_land_nonbasic_only = false;
    std::optional<ManaCost>  sac_self_destroy_art_ench_cost;
    std::optional<ManaCost>  destroy_noncreature_artifact_mv_x_cost;
    bool                     combat_damage_self_destroy_art_ench_of_player = false;
    int                      damage_to_opponent_min_destroy_land = 0;
    bool                     equip_combat_damage_player_destroy_pw_artifact = false;
    std::optional<ManaCost>  tap_destroy_land_cost;
    bool                     tap_destroy_land_untap_if_nonbasic = false;
    // P2: DESTROY ALL (control-deck package P2, 2026-12-24; ResolveDestroyAll / DestroyAllTogether in SpellEffects.h).
    // Wrath of God / Day of Judgment ("Destroy all creatures"), Jokulhaups ("... artifacts, creatures, and lands"),
    // Ruination ("Destroy all nonbasic lands"). cards.json "destroy_all_types": a list of Artifact / Creature /
    // Enchantment / Land / NonbasicLand / Planeswalker (an unknown name is a load error), parsed into this mask. Matched
    // on each permanent's LIVE type as the spell resolves, both controllers (DestroyAllMatches). Its own key, never
    // destroy_all_enchantments (ManaPayment's wipe recheck and Reverent Silence's readers key on that one). 0 = none.
    static constexpr std::uint8_t kDestroyAllArtifact = 1, kDestroyAllCreature = 2, kDestroyAllEnchantment = 4,
                                  kDestroyAllLand = 8, kDestroyAllNonbasicLand = 16, kDestroyAllPlaneswalker = 32;
    std::uint8_t             destroy_all_type_mask = 0;
    // "They / It can't be regenerated" (Wrath, Jokulhaups, Porphyry Nodes). Carried for P9's out-of-combat regeneration
    // shield (the hook in DestroyAllTogether); INERT until then -- no non-combat destroy consults a shield.
    bool                     destroy_all_cant_regenerate = false;
    // Porphyry Nodes: "At the beginning of your upkeep, destroy the creature with the least power. It can't be
    // regenerated. If two or more creatures are tied for least power, you choose one of them." P2 builds the DESTROY
    // (LeastPowerDestroyClasses / ResolveLeastPowerDestroy, the tie a searched class pick); the upkeep fire site and
    // its pin are P17's, the "no creatures: sacrifice" state trigger is not built. Until then the param is read by
    // nothing at upkeep (the card is a blank enchantment; its oracle bracket says so).
    bool                     upkeep_destroy_least_power_creature = false;
    // Parallax Wave (lock cluster step 4; PermAbilityMode::FadeExileCreature, ResolveFadeExileCreature in SpellEffects.h):
    // "Remove a fade counter from this enchantment: Exile target creature. When this enchantment leaves the battlefield,
    // each player returns to the battlefield all cards they own exiled with it." The fade counters are fading_counters'
    // (Fading 5); the counter is the COST, no {T} and no mana. Target = any creature either side (the Wave itself
    // under Opalescence), shroud and an opponent's hexproof honoured; SEARCHED (one activation per target class). A
    // card exiled is LINKED to this object through the exile-until-leaves marker (kExileUntilLeavesBase), so the shared
    // leave hook returns every linked card (FireLeavesBattlefieldTriggers -> ReturnExiledUntilLeaves) on any route.
    // The deck default (USER ruling 7, PerformWaveOpalSweep) loops it at the opponent's end step under Opalescence.
    bool                     fade_exile_target_creature = false;
    // Sterling Grove: "{1}, Sacrifice this enchantment: Search your library for an enchantment card,
    // reveal it, then shuffle and put that card on top." The mana half of an activated tutor-to-top
    // whose other cost is SACRIFICING THE SOURCE (no {T}: legal the turn it enters). The search spec is
    // sac_tutor_top_types (CardParams::tutor_types' vocabulary). The source deliberately does NOT carry
    // tutor_to_top / tutor_types itself: those keys mean "this card's resolution / ETB tutors", and a
    // Grove entering must not search. Resolution runs PerformTutor on CardDefinition::activated_tutor
    // (a derived CardParams built at load: tutor_to_top + these types). Two timings, both searched:
    //   * PermAbilityMode::SacTutorTop -- a main-phase activation, one Action per tutor candidate
    //     (Action::tutor_target, installed as the SacNamedPin target in both trailing passes);
    //   * the UPKEEP priority window before the draw (GameEngine::UpkeepTutorOptions, the Enlightened
    //     Tutor window both worlds already search): activating there puts the card on top for THIS
    //     turn's draw.
    std::optional<ManaCost>  sac_tutor_top_cost;
    std::vector<std::string> sac_tutor_top_types;
    // "When this creature leaves the battlefield, the exiled card's owner creates an X/X blue Illusion
    // creature token, where X is the mana value of the exiled card." FireLeavesBattlefieldTriggers;
    // nothing exiled -> no token. false = inert.
    bool                     ltb_exiled_owner_illusion_token = false;

    // ---- Vampires A2 (2026-10-18): discard / sacrifice outlets + graveyard recursion ------------
    // Every field below is new and gated (0 / false / empty / nullopt inert), so every deck that does
    // not carry one is byte-identical. Design: docs/design/vampires/design_A2_outlets.md.
    //
    // Falkenrath Pit Fighter: "{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards. Activate
    // only if an opponent lost life this turn." Rides the creature-sac VALUE outlet
    // (sac_creature_outlet / sac_creature_cost / sac_creature_requires_subtype / sac_outlet_draw):
    //   sac_outlet_discard_cost        -- N cards discarded as an ADDITIONAL COST (CR 601.2h/602.2b).
    //                                     Arms the searched shape: one variant per distinct hand-card
    //                                     name x per identity-folded victim class (ApplyDiscardSacOutlet).
    //   activate_only_if_opp_lost_life -- the activation restriction (CR 602.5b), read off
    //                                     GameState::opponent_lost_life_this_turn (the spectacle flag;
    //                                     any loss counts, even with a gain -- the 2021 ruling).
    int                      sac_outlet_discard_cost        = 0;
    bool                     activate_only_if_opp_lost_life = false;
    // Stromkirk Condemned: "Discard a card: Vampires you control get +1/+1 until end of turn. Activate
    // only once each turn." Action::Kind::ActivatePump MODE 4 (ApplyActivatePump): no mana, no {T}.
    // The +P/+T lands on every creature we control with one of discard_team_pump_subtypes (empty =
    // every creature) AS THE ABILITY RESOLVES. Deliberately NOT team_pump_cost, so the combat
    // firebreathing converter (keyed on team_pump_cost) can never spend it.
    int                      discard_team_pump_power     = 0;
    int                      discard_team_pump_toughness = 0;
    std::vector<std::string> discard_team_pump_subtypes;
    // "Activate only once each turn" (CR 602.5b), PER OBJECT -- Permanent::once_per_turn_used, reset at
    // our untap in both worlds. Read by the activations that carry it (Stromkirk Condemned's mode 4; Usher of
    // the Fallen's boast, PermAbilityMode::PayToken -- PermAbilitySourceLive, set by ApplyPermAbility).
    bool                     activate_once_each_turn = false;
    // BOAST (CR 702.142; Usher of the Fallen, 2026-11-13): "Activate only if this creature attacked this turn"
    // -- an activation RESTRICTION (CR 602.5b) on the source's PayToken ability, read off
    // Permanent::AttacksThisTurn() (declared as an attacker, CR 508.1) by PermAbilitySourceLive, which the
    // enumeration and both apply worlds consult. The attack count is bumped only for a deck stamped
    // GameState::deck_has_attack_count (StampDeckTraits) and only on an attacker carrying this param.
    bool                     activate_only_if_attacked_this_turn = false;
    // Voldaren Estate: "{5}, {T}: Create a Blood token. This ability costs {1} less to activate for
    // each Vampire you control." PermAbilityMode::TapBlood. The reduction is GENERIC only, floor {0},
    // counted AT ACTIVATION (TapBloodCostNow); the {T} remains. Empty subtype = no reduction.
    std::optional<ManaCost>  tap_blood_cost;
    std::string              tap_blood_cost_less_per_subtype;
    // The Blood token (named token def "Blood Token"): "{1}, {T}, Discard a card, Sacrifice this
    // token: Draw a card." PermAbilityMode::BloodDraw -- a {T} mode (artifacts are never summoning
    // sick, so a Blood made this turn cracks now); the discard is a searched pin (Action::discard_name).
    std::optional<ManaCost>  blood_draw_cost;
    // Kessig Wolf Run: "{X}{R}{G}, {T}: Target creature gets +X/+0 and gains trample until end of turn."
    // PermAbilityMode::TapTargetPump -- a {T} mode (the land taps as part of the cost, so it can never
    // pay toward its own activation: the {T} is paid first, SetPermTapped, and the enumerator debits
    // its own mana, PermAbilityTapDebitOf). tap_target_pump_cost is the PRINTED cost; an {X} in it
    // (has_x) makes the pump scale: the target gets +X*power/+X*tough. Without an {X} the pump is the
    // flat +power/+tough. TARGET and X are SEARCHED (Action::sac_victim_id / Action::chosen_x, see
    // TurnSolver's TapTargetPump emission and DecisionProvider::TapTargetPumpTargets / _XCandidates).
    // tap_target_pump_grants_trample records the keyword rider: structurally INERT in this engine --
    // Combat.cpp has no blocker path and Keyword::Trample has no reader (the Craterhoof / Rageblood
    // Shaman disclosure class) -- so it is parsed and labelled, never applied. Empty cost = inert.
    std::optional<ManaCost>  tap_target_pump_cost;
    // Nylea: no {T}, repeatable; reuses tap_target_pump_power/_tough.
    std::optional<ManaCost>  target_pump_cost;
    int                      tap_target_pump_power = 0;
    int                      tap_target_pump_tough = 0;
    bool                     tap_target_pump_grants_trample = false;
    // Merfolk Turns' targeted tap abilities reuse the searched target action.
    std::string              tap_target_pump_requires_subtype;
    std::string              tap_target_pump_power_per_subtype;
    bool                     tap_target_pump_grants_unblockable = false;
    bool                     tap_target_pump_targets_land = false;
    bool                     tap_target_pump_taps_target_land = false;
    bool                     tap_target_pump_sets_island = false;
    // Contested Cliffs (Beasts B, 2026-11-21): "{R}{G}, {T}: Choose target Beast creature you control and
    // target creature an opponent controls. Those creatures fight each other." PermAbilityMode::TapFight --
    // a {T} mode on a LAND (the Kessig Wolf Run shape: the {T} is paid first, SetPermTapped, so the land's
    // own {C} never pays toward it). BOTH targets are SEARCHED: our creature on Action::sac_victim_id, the
    // opponent's on Action::enchant_target (TapFightPinScope; TurnSolver's TapFight emission and
    // DecisionProvider::TapFightTargets). tap_fight_requires_subtype = the own target's creature subtype
    // ("Beast"; empty = any creature). Resolution: ResolveFight (CR 701.14, deathtouch honoured). Empty = inert.
    std::optional<ManaCost>  tap_fight_cost;
    std::string              tap_fight_requires_subtype;
    std::optional<ManaCost>  tap_tutor_put_cost;
    // ---- Maze's End deck (2026-11-17, docs/design/analysis-Maze's End.md) ----
    // Maze's End: "{3}, {T}, Return this land to its owner's hand: Search your library for a Gate
    // card, put it onto the battlefield, then shuffle." The return is part of the COST of the
    // TapTutorPut activation (paid at resolution here -- nothing can respond in a goldfish).
    bool                     tap_tutor_put_return_self = false;
    // "If you control ten or more Gates with different names, you win the game." Checked after the
    // activation's put (and on a fail-to-find). Sets GameState::won_by_effect. Empty / 0 = none.
    std::string              alt_win_distinct_named_subtype;
    int                      alt_win_distinct_named_count = 0;
    // Atemsis, All-Seeing (W1-4): "Whenever this creature deals damage to an opponent, you may reveal your hand. If
    // cards with at least N different mana values are revealed this way, that player loses the game." N (6); 0 = none.
    // Combat damage only today (Combat.cpp FireCombatDamageHandMvAltWin, both worlds); the "may" is the USER-settled
    // sound fold (reveal iff the count is met). See SpellEffects.h ResolveHandMvAltWin.
    int                      damage_to_opp_hand_distinct_mv_lose = 0;
    // Planar Nexus: "This land is every nonbasic land type." Copied onto Card::m_subtypes at load
    // (SubtypeSet::SetAllNonbasicLandTypes), which is where every reader sees it.
    bool                     all_nonbasic_land_types = false;
    // Guild Summit's ETB: "you may tap any number of untapped <subtype>s you control. Draw a card for
    // each <subtype> tapped this way." The count is the searched ETB-choice axis.
    std::string              etb_tap_subtype_draw;
    // Gates Ablaze: "deals X damage to each creature, where X is the number of <subtype>s you control."
    std::string              damage_all_creatures_x_per_subtype;
    // Mutilate (W1-3): "All creatures get -1/-1 until end of turn for each <subtype> you control" -- X = the caster's
    // lands with this subtype AT RESOLUTION, resolved by the Toxic Deluge sweep (ResolveAllCreaturesMinusX). No choice.
    std::string              all_creatures_minus_x_per_land_subtype;
    // Archdruid's Charm mode 1 on the Crop Rotation route (tutor_land_to_battlefield): the land enters
    // TAPPED (the effect's own "tapped"), and a NONLAND find goes to hand instead of whiffing.
    bool                     tutor_land_enters_tapped = false;
    bool                     tutor_nonland_to_hand = false;
    // Archdruid's Charm mode 3: "Exile target artifact or enchantment." A cast variant pinned to a
    // target (Action::tutor_target "AX<n>"), offered to a human; the deck provider withholds it.
    bool                     modal_exile_target_artifact_enchantment = false;

    // ---- Maze's End I2 (2026-11-17): the land-entry pipeline. Every field is new and gated (false /
    // empty / nullopt / -1 inert), so every deck without one is byte-identical. Ledger:
    // docs/design/analysis-Maze's End.md ("I2 cards").
    // Gond Gate: "Gates you control enter untapped." A replacement judged for the ENTERING land's
    // controller inside LandWouldEnterTapped (every route); it also overrides a "put onto the battlefield
    // tapped" effect (EnterLand ForcedTapped; the controller orders the replacements, CR 616.1).
    bool                     gates_enter_untapped = false;
    // Gond Gate: "{T}: Add one mana of any color that a Gate you control could produce." The colours are
    // the runtime union over the controller's Gates (ControlledSubtypeColors), on top of `produces` ({C}).
    std::string              mana_colors_of_controlled_subtype;
    // Amulet of Vigor: "Whenever a permanent you control enters tapped, untap it." One trigger per copy,
    // resolved by ResolveEnteredTappedUntaps at every entry route (land drop, EnterLand, FireEtbWatchers).
    bool                     untap_own_permanent_entering_tapped = false;
    // Maze's End I3 -- the land-drop engines.
    // Exploration: "You may play an additional land on each of your turns." Static, one extra drop per copy
    // (copies stack, CR 305.2). Folded into Player::bonus_land_drops_this_turn: both untap resets set it to the
    // controlled-copy total (StaticExtraLandDrops), and a copy entering mid-turn adds its count that turn.
    int                      static_extra_land_drops = 0;
    // BLOOD SUN step 4 -- Fastbond: "You may play any number of lands on each of your turns." A static, like
    // Exploration's, represented EXACTLY as kUnlimitedDrops extra drops per copy: the load folds it into
    // static_extra_land_drops above (so the untap seed, the mid-turn entry, the leave recompute, the deck stamp
    // and all 86 LandDropsAvailable() readers see it unchanged). Not a cap -- no decklist holds 64 lands.
    bool                     unlimited_land_plays = false;
    // ...and "Whenever you play a land, if it wasn't the first land you played this turn, this enchantment deals
    // 1 damage to you." A TRIGGER on the land-PLAY special action only (CR 305.1; ruling 1: every play, whatever
    // permission it used; ruling 2: never a land PUT onto the battlefield): ResolveLandPlayDamage, called by every
    // land-play body (PlayLandFromHand / PlayLandFromLibraryTop / the graveyard-play ability). One event per copy.
    int                      land_play_damage_after_first = 0;
    // BLOOD SUN step 4 -- the CODE SHAPE of an own-death term (design §7). Grim Tutor: "You lose 3 life" on
    // resolution (0 = none). (Worldfire's "each player's life total becomes N" is each_player_life_becomes, the
    // Worldfire deck's param: the Blood Sun step-5 twin set_all_life_totals was folded into it at integration.)
    int                      lose_life_on_resolve = 0;
    // BLOOD SUN step 5 -- Dimir Machinations: "Look at the top N cards of target player's library. Exile any number
    // of those cards, then put the rest back in any order." (0 = none). LookTopExileReorder (SpellEffects.h) on the
    // TARGET player's library (Action::player_target: 0 = us, 1 = the opponent), LookKind::ExileThenReorder; the
    // disposition is the searched reorder pin (Plan::ponder_choice, the Ponder shape) over every disposition.
    int                      look_top_target_player_exile_reorder = 0;
    // Burgeoning: "Whenever an opponent plays a land, you may put a land card from your hand onto the
    // battlefield." One trigger per copy per opponent land PLAYED (ResolvePassiveOpponentLandTurn); which land
    // (or none) is the searched crossing-land pin (GameState::scripted_crossing_lands).
    bool                     opponent_land_play_put_land_from_hand = false;
    // Manabond: "At the beginning of your end step, you may reveal your hand and put all land cards from it
    // onto the battlefield. If you do, discard your hand." Yes/no per trigger ordinal is the searched
    // crossing-land pin (PerformEndStepManabond, both worlds' end step).
    bool                     endstep_may_dump_hand_lands_discard_hand = false;
    // P20: OPPONENT DISCARD (control decks, docs/design/control-decks-integration-plan.md section 5; one resolver
    // family, core/OpponentDiscard.h, called by BOTH worlds -- EffectHandler and TurnSolver's apply_one). Every key
    // defaults off and no pre-P20 card sets one, so every existing deck is byte-identical.
    //   discard_target_player      -- "Target player ...": the target is a SEARCHED axis (Action::player_target,
    //                                 0 = the caster, 1 = the opponent); the provider may only restrict it
    //                                 (DecisionProvider::OffersDiscardSelfTarget, default: the opponent only).
    //   opp_discard_random         -- "discards N cards at random" (Hymn to Tourach: 2). A seeded, canonical-order
    //                                 random event (oppdiscard::RandomDiscardIndices; the Haunted Fengraf rule).
    //   opp_discard_random_x       -- ...with N = X (Mind Twist). X is searched (CollectActions' X branch).
    //   reveal_hand_choose_discard -- "reveals their hand. You choose a ... card from it. That player discards that
    //                                 card." (Thoughtseize, Inquisition of Kozilek). The pick is SEARCHED: one cast
    //                                 variant per distinct eligible name (Action::tutor_target = oppdiscard::PickPin).
    //   reveal_hand_choose_nonland -- ...the pick must be a NONLAND card (front face, CR 712.8a).
    //   reveal_hand_choose_max_mv  -- ...with mana value N or less (Inquisition: 3; -1 = no cap; X counts 0).
    //   each_other_player_discards -- "Each other player discards a card" (Syphon Mind: 1). The OWNER chooses (the
    //                                 passive opponent through its own cleanup policy, opponentdeck::CleanupShedIndex).
    //   draw_per_card_discarded    -- "You draw a card for each card discarded this way": the DrawSpell draw count
    //                                 becomes the number actually discarded (both draw resolutions).
    bool                     discard_target_player      = false;
    int                      opp_discard_random         = 0;
    bool                     opp_discard_random_x       = false;
    bool                     reveal_hand_choose_discard = false;
    bool                     reveal_hand_choose_nonland = false;
    int                      reveal_hand_choose_max_mv  = -1;
    int                      each_other_player_discards = 0;
    bool                     draw_per_card_discarded    = false;
    // 8 Rack R8-B: OWNER-CHOICE targeted discard ("Target player discards N cards": Raven's Crime N = 1, Wrench Mind
    // N = 2). The TARGET chooses (CR 701.8): the passive goldfish opponent through its cleanup policy, a duel side's
    // model of the opponent through the generic non-cleanup ranking (the hidden-hand H6 shape), ourselves (the self
    // target) through a SEARCHED pin (one cast variant per distinct name multiset, oppdiscard::OwnerPickPin).
    //   target_player_discards_owner_choice  -- N (0 = off).
    //   discard_owner_choice_unless_artifact -- Wrench Mind: "... unless they discard an artifact card": the target may
    //                                           discard ONE artifact card instead (front face, CR 712.8a).
    int                      target_player_discards_owner_choice  = 0;
    bool                     discard_owner_choice_unless_artifact = false;
    // Hypnotic Specter: "Whenever this creature deals damage to an opponent, that player discards N card(s) at random."
    // Once per combat damage event in which this creature dealt damage to the defending player (Combat.cpp
    // FireCombatDamageOppDiscardRandom -> oppdiscard::FireDamageTriggerRandomDiscard -> ResolveTriggeredRandomDiscard).
    int                      damage_to_opp_discard_random = 0;
    // Tourach, Dread Cantor: "Whenever an opponent discards a card, put N +1/+1 counter(s) on this." One trigger per
    // card any OPPONENT of the controller discards (FireOpponentDiscardWatchers, SpellEffects.h: DiscardCardFromHand,
    // the passive opponent's cleanup, the 2HG second head's discards). Its controller's own discards never count.
    int                      opp_discard_self_plus_counter = 0;
    // Gateway Plaza: "When this land enters, sacrifice it unless you pay {1}." Pay vs sacrifice is a
    // land-entry pin (searched); unaffordable = forced sacrifice. ResolveEtbSacUnlessPay.
    std::optional<ManaCost>  etb_sacrifice_unless_pay;
    // The CLB Gates (Sea Gate: "choose a color other than blue ... {T}: Add {U} or one mana of the chosen
    // color"): the printed colour (Color ordinal) that the etb_choose_color choice may NOT pick, and that the
    // locked permanent keeps producing beside the chosen one. -1 = none (Coldsteel Heart).
    int                      etb_choose_color_fixed = -1;
    // DERIVED at load (never in JSON): `produces` minus etb_choose_color_fixed -- the colour MENU
    // (EtbColorMenu). Empty when etb_choose_color_fixed is -1.
    std::vector<Color>       etb_choose_color_menu;
    // Thran Portal: "This land is the chosen type in addition to its other types." The basic land type
    // whose mana ability makes the locked colour (LandHasSubtypeNow reads it off Permanent::chosen_color).
    bool                     chosen_color_adds_basic_land_type = false;
    // Bloodghast: "This creature has haste as long as an opponent has 10 or less life." A DERIVED
    // Permanent::cond_haste bit, refreshed at entry and at the beginning of combat in both worlds
    // (RefreshOppLifeHaste). 0 = no such clause.
    int                      haste_if_opp_life_at_most = 0;
    // Bloodghast: "Landfall -- Whenever a land you control enters, you may return this card from your
    // graveyard to the battlefield." A GRAVEYARD watcher (CardDefinition::gy_landfall_watcher), fired by
    // the one landfall chokepoint (FireLandfallTriggers) for every copy ALREADY in the graveyard when
    // the land enters (the 2009 ruling; CR 113.6k: the ability functions only there).
    bool                     landfall_return_self_from_gy = false;

    // ---- Maze's End I4 (2026-11-17): the utility Gates. Every field is new and gated (nullopt / empty
    // inert), so every deck without one is byte-identical. Ledger: docs/design/analysis-Maze's End.md.
    // Heap Gate: "{1}, {T}, Tap an untapped Gate you control: Create a Treasure token." PermAbilityMode::
    // TapTreasure -- a {T} mode on a LAND whose cost also taps ANOTHER untapped permanent of
    // tap_treasure_tap_other_subtype (the source's own {T} is paid first, so it can never be that Gate).
    std::optional<ManaCost>  tap_treasure_cost;
    std::string              tap_treasure_tap_other_subtype;
    // W1-5 (Academy Ruins): "{1}{U}, {T}: Put target artifact card from your graveyard on top of your library."
    // PermAbilityMode::TapGyToTop -- a {T} mode on a LAND (the {T} is paid first, so it never pays for itself). The
    // card types (CardMatchesTypeName names, read off the graveyard card's DEFINITION) a target may have; the target
    // is SEARCHED (one Action per distinct eligible name, Action::tutor_target). nullopt = no such ability.
    std::optional<ManaCost>  gy_to_top_activation_cost;
    std::vector<std::string> gy_to_top_types;
    // ---- W1-8 (Confusion sideboard artifacts; every key defaults off, so every other card is untouched) ----
    // Treasure Vault: "{X}{X}, {T}, Sacrifice this land: Create X Treasure tokens." PermAbilityMode::TapSacXTreasures --
    // a {T} mode on an artifact LAND (its own {T} is paid first, so it never pays its own X); X SEARCHED (chosen_x).
    bool                     tap_sac_create_x_treasures = false;
    // Relic of Progenitus (a): "{T}: Target player exiles a card from their graveyard." PermAbilityMode::
    // TapPlayerExileGyCard -- the target player searched; the TARGET PLAYER picks the card (ours: searched by name).
    bool                     tap_target_player_exiles_gy_card = false;
    // Relic of Progenitus (b): "{1}, Exile this artifact: Exile all graveyards. Draw a card." PermAbilityMode::
    // ExileSelfExileAllGyDraw -- no {T}; the source is EXILED as part of the cost (ExileSourceAsCost).
    std::optional<ManaCost>  exile_self_exile_all_graveyards_draw_cost;
    // The Stone Brain: "{2}, {T}, Exile The Stone Brain: Choose a card name. Search target opponent's graveyard, hand,
    // and library for up to four cards with that name and exile them. That player shuffles, then draws a card for each
    // card exiled from their hand this way. Activate only as a sorcery." PermAbilityMode::StoneBrainExtirpate -- the
    // cost (the {T} and the exile are implied by the mode) and the "up to N" cap (4).
    std::optional<ManaCost>  stone_brain_extirpate_cost;
    int                      stone_brain_extirpate_max = 0;
    // Portal to Phyrexia: "When this artifact enters, each opponent sacrifices three creatures of their choice." N; the
    // OPPONENT chooses (a fixed in-state rule here, the Fleshbag doctrine: not our decision).
    int                      etb_each_opponent_sacrifices_creatures = 0;
    // Consuming Vapors (Discard Land Destruction) / Liliana of the Veil -2 (8 Rack, the same name): "Target player
    // sacrifices N creature(s) of their choice." N (0 = off). The TARGET is a searched axis (Action::player_target:
    // 1 = the opponent = the base cast; 0 = the caster, only when DecisionProvider::OffersEdictSelfTarget admits it,
    // one variant per own victim identity class on Action::enchant_target). The VICTIM is the target player's choice
    // (SacrificeCreaturesChosenBy, Portal's body: the opponent by its in-state rule / its own duel pick).
    int                      target_player_sacrifices_creature = 0;
    // ...and "You gain life equal to that creature's toughness" (last-known information: LethalToughness read before
    // the sacrifice; nothing sacrificed -> no life). ResolveTargetPlayerSacrificesCreatures.
    bool                     gain_life_sacrificed_toughness = false;
    // ...and "At the beginning of your upkeep, put target creature card from A graveyard onto the battlefield under your
    // control. It's a Phyrexian in addition to its other types." The Emeria route (upkeep_gy_reanimate, NOT may) with the
    // options widened to the opponent's graveyard, and the subtype the returned creature gains.
    bool                     upkeep_gy_reanimate_any_graveyard = false;
    std::string              upkeep_gy_reanimate_add_subtype;
    // Baldur's Gate: "{2}, {T}: Add X mana of any one color, where X is the number of other Gates you
    // control." The Three Tree City scaled-mana-land shape (feeder = mana_per_creature_feeder_generic),
    // with N = OTHER permanents the controller controls with this subtype (tapped or not) instead of
    // creatures of a chosen type. IsScaledManaLand / ScaledManaCreatureCount read it.
    std::string              mana_per_other_controlled_subtype;
    // Nykthos, Shrine to Nyx (Beasts F, 2026-11-22): "{2}, {T}: Choose a color. Add an amount of mana of that color
    // equal to your devotion to that color." The same scaled-mana-land shape (feeder =
    // mana_per_creature_feeder_generic), with N = DevotionTo(controller, chosen colour) read PER COLOUR at activation:
    // the colour is a payment choice, so the payer branches over every colour with N >= 1 and each colour adds its
    // own N (ScaledManaYieldFor). Colour-blind bounds read the max over WUBRG (a sound over-count). false = inert.
    bool                     mana_per_devotion = false;
    // Basilisk Gate: "Target creature gets +X/+X ..., where X is the number of Gates you control." The
    // TapTargetPump's flat +power/+tough is multiplied by the controller's permanents of this subtype,
    // counted at resolution (the source included).
    std::string              tap_target_pump_per_subtype_both;
    // Talon Gates of Madara: "{4}: Put this card from your hand onto the battlefield." A from-HAND
    // activation riding Action::Kind::Channel (the Transmute precedent): pay the cost, the card leaves the
    // hand and enters through EnterLand (NOT a land play). Offered in our main phases only (ledger I4).
    std::optional<ManaCost>  hand_put_self_cost;

    // ---- Vampires A1 (2026-10-18): MADNESS + Asylum Visitor ------------------------------------
    // Every field below is new and gated (nullopt / empty / 0 / false inert), so every deck that does
    // not carry one is byte-identical. Design: docs/design/vampires/design_A1_madness.md.
    //
    // Madness (CR 702.35): this card's OWN madness cost (Markov Baron {2}{B}, Asylum Visitor {1}{B}).
    // nullopt = no own madness. Read at every discard by MadnessCostsFor (SpellEffects.h).
    std::optional<ManaCost>  madness_cost;
    // Falkenrath Gorger: "Each Vampire creature card you own that isn't on the battlefield has
    // madness. The madness cost is equal to its mana cost." While a permanent with this param is on
    // the battlefield under the discarding player's control, every discarded CREATURE card carrying
    // this subtype has madness for its own printed mana cost (front face). A STATIC grant, read AT THE
    // DISCARD and snapshotted into the pending madness record (a Gorger that leaves before the trigger
    // resolves does not revoke it -- the 2016-04-08 ruling). Empty = no grant.
    std::string              grants_madness_creature_subtype;
    // Asylum Visitor: "At the beginning of each player's upkeep, if that player has no cards in hand,
    // you draw a card and you lose 1 life." hellbent_upkeep_draw = cards drawn (0 = off),
    // hellbent_upkeep_life_loss = life LOST (not damage), hellbent_upkeep_each_player = the trigger
    // also watches the OPPONENT's upkeep (false = "your upkeep" only). PerformUpkeepHellbentDraw /
    // PerformOpponentUpkeepHellbentDraw, lockstep in both worlds.
    int                      hellbent_upkeep_draw        = 0;
    int                      hellbent_upkeep_life_loss   = 0;
    bool                     hellbent_upkeep_each_player = false;
    bool                     keranos_first_draw = false;
    bool                     mogis_opponent_upkeep = false;
    bool                     klothys_first_main = false;
    bool                     ephara_upkeep_draw = false;

    // ---- Vampires B (2026-10-18): Captivating Vampire + Bloodline Keeper // Lord of Lineage --------
    // Every field below is new and gated (0 / empty / nullopt inert), so every deck that does not carry
    // one is byte-identical. Design: docs/design/vampires/design_B_lords.md §3-§4.
    //
    // Captivating Vampire: "Tap five untapped Vampires you control: Gain control of target creature. It
    // becomes a Vampire in addition to its other types." PermAbilityMode::TapSubtypeSteal -- NO {T} on
    // the source (it may be one of the five, sick or not: the 2010-08-15 ruling, CR 302.6 restricts only
    // {T}/{Q}). steal_tap_count = how many untapped `steal_tap_subtype` permanents the cost taps (0 = no
    // such ability); steal_adds_subtype = the subtype the stolen creature gains (layer 4, permanent;
    // empty = none). Named generically so a future "tap N untapped X: gain control" card reuses them.
    int                      steal_tap_count = 0;
    std::string              steal_tap_subtype;
    std::string              steal_adds_subtype;
    // Bloodline Keeper // Lord of Lineage: "{B}: Transform this creature. Activate only if you control
    // five or more Vampires." PermAbilityMode::TransformSelf -- NO {T} (legal while sick or tapped).
    //   transform_back_name  -- on the FRONT entry: the back face's DB entry (the permanent swaps to it
    //                           IN PLACE: same object, counters / tapped / summoning-sick status kept,
    //                           not an entering -- CR 701.28, 712.8). Its presence arms the ability.
    //   transform_front_name -- on the BACK entry: the front face's DB entry (the card that goes to any
    //                           other zone, CR 712.8a) -- NormalizeLeftDayboundFace's second key.
    //   transform_cost       -- the activation's mana ({B}); a creature-source ability (Secluded
    //                           Courtyard's coloured mana may pay it, CreatureAbilityPayScope).
    //   transform_min_controlled_subtype / _count -- the activation restriction (CR 602.5b), counted
    //                           over PERMANENTS you control (this one, tokens and a stolen creature
    //                           included) when the ability is activated.
    // Deliberately NOT daybound_back_name / nightbound_front_name: ApplyDayboundOnEnter would set
    // day/night and could make a Keeper enter as its back face.
    std::string              transform_back_name;
    std::string              transform_front_name;
    std::optional<ManaCost>  transform_cost;
    std::string              transform_min_controlled_subtype;
    int                      transform_min_controlled_count = 0;

    // ---- EVASION, read ONLY by control-mode BLOCKING (ai/Blocking.cpp; design 5.6.1, branch control-mode) ----
    // The goldfish opponent never blocks, so none of these is read by goldfish play: the static grants below are
    // read only by ctrlblock::EvasionOf, and every until-end-of-turn grant writes Permanent::temp_evasion only
    // while GameState::ctrl_block != 0 (GrantTempEvasion), so it is 0 in every goldfish / 2HG / viewer game.
    // Each list holds evasion NAMES, parsed to a kEv* bitmask at load (an unknown name throws):
    //   "Trample", "Flying", "Menace", "Unblockable" ("can't be blocked"), "Islandwalk", "Mountainwalk",
    //   "ProtectionFromCreatures" (Spirit Mantle: no creature can block it, CR 702.16b),
    //   "MaxOneBlocker" (Alpha Authority: "can't be blocked by more than one creature"),
    //   "NoBlockPowerLE2" (Questing Beast / Brushfire Elemental: "can't be blocked by creatures with power 2 or
    //   less"), "NoBlockLesserPower" (Den Protector: "creatures with power less than this creature's power can't
    //   block it"), "OnlyBlockedByLordSubtypes" (Serpent of Yawning Depths: "can't be blocked except by" a
    //   creature of one of lord_evasion_types).
    // They are BLOCKING-ONLY keys (IsBlockingOnlyParamKey, CardDatabase.cpp): the loader's fail-toward-reader
    // whitelists skip them, exactly as they treat a printed combat keyword (nothing blocks in goldfish).
    static constexpr std::uint16_t kEvTrample = 1, kEvFlying = 2, kEvMenace = 4, kEvUnblockable = 8,
        kEvIslandwalk = 16, kEvMountainwalk = 32, kEvProtCreatures = 64, kEvMaxOneBlocker = 128,
        kEvNoBlockPowerLE2 = 256, kEvNoBlockLesserPower = 512, kEvOnlyLordSubtypes = 1024;
    std::uint16_t aura_grants_evasion  = 0;   // Rancor, Armadillo Cloak, Spirit Mantle, Arcanum Wings, ...
    std::uint16_t equip_grants_evasion = 0;   // Chariot of Victory, Loxodon Warhammer, Shadowspear
    // A static LORD grant to creatures its controller controls: lord_evasion_types (empty = every creature;
    // an all-creature-types animation matches any, the lord rule), lord_evasion_excludes_self ("other").
    std::uint16_t lord_grants_evasion  = 0;
    std::vector<std::string> lord_evasion_types;
    bool          lord_evasion_excludes_self = false;
    // The creature's own static evasion ("This creature can't be blocked"), optionally only while it has at
    // least self_evasion_min_plus_counters +1/+1 counters (Primordial Hydra: trample at ten or more).
    std::uint16_t self_evasion = 0;
    int           self_evasion_min_plus_counters = 0;
    // Serra Ascendant: the evasion half of life_threshold_pump ("as long as you have 30 or more life ... has
    // flying"), on the same threshold (life_threshold_pump_life).
    std::uint16_t life_threshold_pump_evasion = 0;
    // UNTIL-END-OF-TURN grants (Permanent::temp_evasion, ctrl_block only), each on the effect it rides:
    std::uint16_t trick_grants_evasion = 0;             // the pump trick's target (Fists of Flame, Berserk)
    std::uint16_t trick_grants_evasion_ferocious = 0;   // ... only if you control a power >= 4 creature (TBR)
    std::uint16_t team_pump_grants_evasion = 0;         // the team_pump_* activation (Sethron, Ezuri)
    std::uint16_t etb_other_creatures_grant_evasion = 0;   // End-Raze Forerunners' ETB (other creatures)
    std::uint16_t etb_team_pump_grants_evasion = 0;     // Craterhoof Behemoth's ETB (creatures you control)
    std::uint16_t attack_team_pump_grants_evasion = 0;  // Blossoming Bogbeast's attack trigger
    std::uint16_t attack_with_n_team_pump_evasion = 0;  // Harbin's five-Soldier attack trigger
    std::uint16_t saga_ch3_grants_evasion = 0;          // World War Hulk chapter III's target
    // ---- COMBAT TEXT read ONLY by control-mode BLOCKING (the keyword audit, 2026-12-04; ctrlblock, Blocking.cpp) ----
    // Inert in every goldfish game (nothing blocks, so no creature of ours is ever dealt combat damage by a blocker),
    // and BLOCKING-ONLY keys (IsBlockingOnlyParamKey) like the evasion lists above.
    //   lure / aura_grants_lure: "All creatures able to block this creature do so" (Taunting Elf) / the enchanted
    //     creature's (Indrik Umbra) -- a blocking REQUIREMENT on the defender's declaration (CR 509.1c).
    //   equip_removes_flying: "Equipped creature ... loses flying" (Colossus Hammer).
    //   lord_grants_indestructible: "Other <subtypes_affected> creatures you control ... have indestructible"
    //     (Knight Exemplar; lord_excludes_self). NOT blocking-only in effect: every destroy and lethal-damage death reads
    //     it too (PermanentIndestructible, SpellEffects.h; a live twin carries it onto a duel projection). It stays in
    //     IsBlockingOnlyParamKey because it reads no land, mana, hand or library, and in goldfish nothing destroys or
    //     deals damage to our Knights, so the premises that whitelist such keys are unaffected.
    //   combat_damage_destroys_creature: "Whenever this creature deals combat damage to a creature, destroy that
    //     creature" (Stinkweed Imp) -- a destroy, so indestructible / regeneration / umbra armor still apply.
    //   regenerate_self_cost (+ regenerate_remove_counter: the cost also removes a +1/+1 counter): "{cost}:
    //     Regenerate this creature" (Deathbellow Raider, Golgari Grave-Troll).
    //   regenerate_other_cost + regenerate_other_subtype (+ regenerate_other_excludes_self): "{cost}: Regenerate
    //     [another] target <subtype>" (Ezuri, Renegade Leader: another Elf; Krosan Warchief: a Beast).
    //   deathtouch_min_other_snow: "has deathtouch as long as you control at least N other snow permanents"
    //     (Ice-Fang Coatl).
    //   cant_block: "This creature can't block" (Gravecrawler, Bloodghast, Carrion Feeder, Gnarled Scarhide's creature
    //     face) -- a blocking RESTRICTION (CR 509.1b), honoured by ctrlblock::CanBlock in control mode and in a duel
    //     (duel-deck-onboarding.md X4, WP22). Goldfish never blocks, so it is inert there.
    //   aura_grants_cant_block: "Enchanted creature ... can't block" (Gnarled Scarhide bestowed; copied onto the
    //     synthesized "(Bestowed)" aura face) -- the same restriction on the enchanted creature.
    bool lure = false;
    bool aura_grants_lure = false;
    bool equip_removes_flying = false;
    bool lord_grants_indestructible = false;
    bool combat_damage_destroys_creature = false;
    std::optional<ManaCost> regenerate_self_cost;
    bool regenerate_remove_counter = false;
    std::optional<ManaCost> regenerate_other_cost;
    std::string regenerate_other_subtype;
    bool regenerate_other_excludes_self = false;
    int deathtouch_min_other_snow = 0;
    bool cant_block = false;
    bool aura_grants_cant_block = false;
    // ---- W1-6 (control batch 5: Braid of Fire's resolvers) ----
    //   x_damage_all_creatures: "deals X damage to each creature" (Starstorm) -- the symmetric Pyroclasm sweep
    //     (PerformDamageAllCreatures) with the amount = the cast's chosen X. X is searched (XCandidates: every
    //     X 1..max; X = 0 only in unpruned / human play).
    //   cast_dig_mandatory: the CAST look-take dig must take one card (Impulse) -- Sea Gate Oracle's mandatory take,
    //     same fallback and same-name fold, on the cast_dig route.
    //   draw_x_gain_life_x: a draw_x spell that also gains X life before drawing (Sphinx's Revelation).
    //   multikick_extra_targets: a multikicked {X} DirectDamage that names one more DISTINCT target per kick (Comet
    //     Storm). The target set is a searched cast axis (pin "CS<t0>,<t1>,..." in Action::tutor_target).
    //   tap_proliferate_cost: "{cost}, {T}: Proliferate" (Karn's Bastion) -- PermAbilityMode::TapProliferate.
    //   modal_mill_x_multiplier: the "mills N*X cards" multiplier of a ModalMode::TargetPlayerMillsX mode (Drown in
    //     Dreams: 2).
    //   split_face_name / split_parent_name: a SPLIT card's second half (CR 709) cast from hand as its own entry
    //     (Expansion // Explosion: the physical card is the Explosion half; "Expansion" is the other). Two-way link,
    //     thrown at load like the aftermath link.
    //   copy_target_spell_max_mv: "Copy target instant or sorcery spell with mana value N or less" (Expansion) -- a
    //     P12 copy producer, modelled on our own turn as a searched copy RIDER on our instant / sorcery cast
    //     (Action::expansion_copies).
    //   cast_draw_equals_x: after its other effects the spell makes a player draw X (Explosion: "Target player draws
    //     X cards"); the player is draw_target_player's searched self/opponent axis (Action::draw_target).
    //   cumulative_upkeep_add_mana: Braid of Fire's "Cumulative upkeep -- Add {R}" (P21 consumes it for the upkeep
    //     window). W1-6 reads it in ONE place: ProliferateCandBeneficial admits that permanent's "age" counters as a
    //     proven-beneficial kind (E50). Declared once by P21 (beside cumulative_upkeep_opp_token); W1-6 reads it.
    bool x_damage_all_creatures = false;
    bool cast_dig_mandatory = false;
    // CARDS4 (Dig Through Time: "Look at the top seven cards of your library. Put TWO of them into your hand and the
    // rest on the bottom of your library in any order."): how many cards the CAST look-take dig puts into hand. 1 =
    // every cast dig before it (Impulse, Silundi Vision, Peer Through Depths: PerformLookTakeDig, byte-identical).
    // >1 requires cast_dig_mandatory and routes to PerformLookTakeDigMulti: the pick is ONE searched choice over every
    // distinct NAME-multiset of min(take, looked) cards (LookTakeMultiCandidates; the rank pin Plan::etbdig_choice /
    // g_scripted_etbdig_choice indexes that list), never a provider front pick inside the window.
    int  cast_dig_take = 1;
    bool draw_x_gain_life_x = false;
    bool multikick_extra_targets = false;
    std::optional<ManaCost> tap_proliferate_cost;
    int  modal_mill_x_multiplier = 1;
    std::string split_face_name;
    std::string split_parent_name;
    int  copy_target_spell_max_mv = -1;
    bool cast_draw_equals_x = false;
    // cumulative_upkeep_add_mana: declared ONCE, by P21, beside cumulative_upkeep_opp_token above (integration: W1-6's
    // duplicate member removed; W1-6's E50 reads the same field).
    // ---- Gorgons: Keepsake Gorgon / Hythonia the Cruel -- MONSTROSITY (PermAbilityMode::Monstrosity) ----
    //   monstrosity_cost: "{cost}: Monstrosity N." -- no {T}, instant speed; absent = no monstrosity.
    //   monstrosity_counters: N, the +1/+1 counters it puts (CR 701.37a). > 0 iff monstrosity_cost (checked at load).
    //   monstrous_destroy_target_opp_non_subtype: "When this creature becomes monstrous, destroy target non-<sub>
    //     creature an opponent controls." (Keepsake Gorgon: "Gorgon"). The target is SEARCHED (MonstrositySpecOf).
    //   monstrous_destroy_all_non_subtype: "When <this> becomes monstrous, destroy all non-<sub> creatures." (Hythonia:
    //     "Gorgon"), both sides, simultaneous (DestroyAllTogether). Every key defaults off -> every other card untouched.
    std::optional<ManaCost> monstrosity_cost;
    int  monstrosity_counters = 0;
    std::string monstrous_destroy_target_opp_non_subtype;
    std::string monstrous_destroy_all_non_subtype;
    // ---- Gorgons: Vraska the Unseen -- the -7's Assassin token (its DEFINITION "1/1 Assassin Token") ----
    //   combat_damage_to_player_loses_game: "Whenever this token deals combat damage to a player, that player loses the
    //     game." Fired by Combat.cpp FireCombatDamageLoseGame (both damage shapes, both worlds) for a connector the ACTIVE
    //     player controls: GameState::won_by_effect (the engine's "the opponent lost"). Damage redirected to a
    //     planeswalker is not damage to a player (never a connector). Vraska's three loyalty effects are free strings
    //     (LoyaltyAbilityParam::effect): walker_deterrent_until_next_turn / destroy_target_nonland_permanent /
    //     assassin_tokens_lose_game.
    bool combat_damage_to_player_loses_game = false;
    // ---- Gorgons: Gaze of Granite ----
    //   destroy_each_nonland_mv_le_x: "Destroy each nonland permanent with mana value X or less." (an {X} sorcery). X is a
    //     SEARCHED cast axis (Action::chosen_x); resolution ResolveDestroyEachNonlandMvLeX (both worlds, both sides,
    //     simultaneous through DestroyAllTogether). Never a mana reader (kSafe: it destroys our mana sources).
    bool destroy_each_nonland_mv_le_x = false;
    // ---- Gorgons: Xathrid Gorgon -- PETRIFY (PermAbilityMode::TapPetrify; implementer i4) ----
    //   tap_petrify_target_cost: "{cost}, {T}: Put a petrification counter on target creature. It gains defender and
    //     becomes a colorless artifact in addition to its other types. Its activated abilities can't be activated."
    //     The target is any creature (either side), SEARCHED (TapPetrifyTargetLegal). Absent = no such ability.
    std::optional<ManaCost> tap_petrify_target_cost;
    // ---- Gorgons: Sisters of Stone Death -- three activated abilities, no {T} (implementer i4) ----
    //   target_must_block_self_cost: "{cost}: Target creature blocks <this> this turn if able." A BLOCKING REQUIREMENT
    //     on the target (Permanent::must_block_source = this object, until end of turn; CR 509.1c, ctrlblock::
    //     RequirementsObeyed). PermAbilityMode::TargetMustBlockSelf; the target is SEARCHED.
    //   exile_combat_partner_cost: "{cost}: Exile target creature blocking or blocked by <this>." Only in a combat after
    //     blockers (the duel's after-blockers windows: OpponentResponses.cpp ActiveCombatPartnerExiles / the responder
    //     menu); the card is LINKED to this object (kExiledWithBase, CR 607.2a; it never returns by itself).
    //   return_exiled_with_self_cost: "{cost}: Put a creature card exiled with <this> onto the battlefield under your
    //     control." PermAbilityMode::ReturnExiledWithSelf; WHICH linked card is SEARCHED. Absent = no such ability.
    std::optional<ManaCost> target_must_block_self_cost;
    std::optional<ManaCost> exile_combat_partner_cost;
    std::optional<ManaCost> return_exiled_with_self_cost;
};

// P22 THE LAND-UNTAP REFUND PREDICATE (control-decks batch 5, shared core C1): how many lands a card's own arrival or
// resolution untaps -- Cloud of Faeries / Peregrine Drake's ETB trigger (etb_untap_lands) or an instant's resolution
// clause (untap_lands_on_resolve: Rewind, Unwind, Snap, Frantic Search). A card never carries both (the loader
// refuses it), so this is whichever one it has. EVERY site that reads the untap as a MANA REFUND -- the enumerator's
// supply bounds, the sequential payability walks, the cast-site tap-ahead, the rider eligibility -- reads THIS, so
// the two halves cannot drift. Sites that read etb_untap_lands as an ETB TRIGGER (the flicker-loop recognisers, a
// blink payload's re-fire, FireOwnEtbTriggers, EldraziFlickerProvider's routing) stay on the field. With
// untap_lands_on_resolve == 0 (every card before P22) this IS etb_untap_lands, so every existing deck is byte-identical
// at every site that moved onto it.
inline int LandUntapRefund(const CardParams& p)
{
    return p.etb_untap_lands > p.untap_lands_on_resolve ? p.etb_untap_lands : p.untap_lands_on_resolve;
}

// A BLOCKING-ONLY param key (CardParams::kEv* block; defined in CardDatabase.cpp).
bool IsBlockingOnlyParamKey(const std::string& k);

// A BOARD-COUNTED cost reducer: the spell's price falls as permanents enter the battlefield THIS turn
// (affinity for a subtype -- Thrumming Hivepool; "{1} less for each creature on the battlefield" --
// Blasphemous Act). Every search site that bails out of a scalar mana bound, or credits a same-turn
// discount, because such a price is invisible at enumeration time reads this ONE predicate, so the
// two reducers can never be treated differently by accident. Identical to the bare affinity test for
// every card without the Act's param.
inline bool CostFallsAsCreaturesEnter(const CardParams& p)
{ return p.affinity_for_subtype || p.cost_less_per_creature_on_battlefield || p.cost_less_greatest_power_own; }

// ---- P13: THE SPELL-COST REDUCER PREDICATES ---------------------------------------------------------------------
// "Spells you cast [that X] cost {N} less": the permanents EffectiveSpellCostImpl's reducer walk (ManaPayment.cpp)
// reads, by clause. Before P13 the class was open-coded at ~25 search sites (bails, gates, same-turn credits, the
// deck stamp), each with its own subset of the clauses, so a new reducer meant another hunt (and the dragons gi431
// leak was exactly one missed site). Every site now names its clauses through these; the clause SUBSET each site
// reads is unchanged (a byte-identity hold), and the sites that read a narrower subset than the full class say so.
//   (1) colour   -- Ruby Medallion: a spell with a pip of the colour, {1} generic per copy.
//   (2) subtype  -- Goblin Warchief / Dragonspeaker (printed) or Urza's Incubator / Herald's Horn (chosen as it
//                   enters, chooses_creature_type): a spell with the subtype, reduces_spell_subtype_amount generic.
//   (3) pips     -- Ragemonger: coloured pips off a spell with the subtype (never generic).
//   (4) imprint  -- Semblance Anvil: a spell sharing a card type with the imprinted card, N generic.
inline bool ReducesSpellByColor(const CardParams& p)          { return !p.reduces_spell_color.empty(); }
inline bool ReducesSpellByPrintedSubtype(const CardParams& p) { return !p.reduces_spell_subtype.empty(); }
inline bool ReducesSpellBySubtype(const CardParams& p)
{ return ReducesSpellByPrintedSubtype(p) || p.chooses_creature_type; }
inline bool ReducesSpellColoredPips(const CardParams& p)
{ return !p.reduces_subtype_colored_subtype.empty() && p.reduces_subtype_colored_cost.has_value(); }
inline bool ReducesSpellByImprint(const CardParams& p)        { return p.imprint_reduces_shared_type > 0; }
//   (5) type     -- Baral, Chief of Compliance: a spell with one of the reducer's CARD TYPES (reduces_spell_type_mask:
//                   instants and sorceries), max(1, reduces_spell_type_amount) generic per copy.
inline bool ReducesSpellByCardType(const CardParams& p)       { return p.reduces_spell_type_mask != 0; }
// The GENERIC reducers (clauses 1, 2, 4 and 5): what every same-turn generic credit, bail and gate keys on.
inline bool IsGenericSpellCostReducer(const CardParams& p)
{ return ReducesSpellByColor(p) || ReducesSpellBySubtype(p) || ReducesSpellByImprint(p) || ReducesSpellByCardType(p); }
// The whole class (all five clauses): the deck stamp (GameState::deck_has_cost_reducer) MUST read this one --
// a stamp narrower than the walk silently undercharges a spell.
inline bool IsSpellCostReducer(const CardParams& p)
{ return IsGenericSpellCostReducer(p) || ReducesSpellColoredPips(p); }
// The most generic ONE such permanent can take off ONE later spell (the walk's own per-clause steps): colour 1,
// subtype max(1, amount), imprint N. An upper bound -- each clause still needs its match.
inline int GenericSpellReductionCeiling(const CardParams& p)
{
    return (ReducesSpellByColor(p) ? 1 : 0)
         + (ReducesSpellBySubtype(p) ? std::max(1, p.reduces_spell_subtype_amount) : 0)
         + std::max(0, p.imprint_reduces_shared_type)
         + (ReducesSpellByCardType(p) ? std::max(1, p.reduces_spell_type_amount) : 0);
}
// Clause (4)'s match: the imprinted card's CARD TYPES (Land excluded: "nonland card", and a land is never cast)
// intersect the spell's. `imprinted_types` is that card's Card::m_type_mask.
inline bool ImprintSharesCardType(std::uint32_t imprinted_types, const Card& spell)
{ return (imprinted_types & spell.m_type_mask & ~Card::Bit(CardType::Land)) != 0; }
// Clause (5)'s match (Baral): the spell's printed card types intersect the reducer's mask -- the same intersection.
inline bool SpellMatchesTypeMask(std::uint32_t mask, const Card& spell) { return ImprintSharesCardType(mask, spell); }
// Clause (5)'s per-copy step.
inline int CardTypeReductionAmount(const CardParams& p) { return std::max(1, p.reduces_spell_type_amount); }

// Rick's chosen-keyword bits (Permanent::chosen_keyword_mask).
constexpr std::uint8_t kChosenKwFirstStrike = 1u << 0;
constexpr std::uint8_t kChosenKwVigilance   = 1u << 1;
constexpr std::uint8_t kChosenKwLifelink    = 1u << 2;
inline std::uint8_t ChosenKeywordBit(const std::string& s)
{
    if (s == "First strike" || s == "First Strike" || s == "first strike") { return kChosenKwFirstStrike; }
    if (s == "Vigilance" || s == "vigilance") { return kChosenKwVigilance; }
    if (s == "Lifelink" || s == "lifelink")   { return kChosenKwLifelink; }
    return 0;
}

// A MANA CONVERSION source: one whose `produces` colours are NOT unconditionally available,
// because reaching them costs a mana FEED from another source (is_filter / ramp_filter /
// any_color_filter). Every guard that means "this is not a plain colour source" must ask this
// rather than naming the flags: an unguarded `produces` read turns Cascade Bluffs into a dual
// and Capital City into a five-colour rainbow land. Introduced with any_color_filter so that
// adding a fourth shape can never again silently miss a guard.
inline bool IsManaConversionSource(const CardParams& p)
{ return p.is_filter || p.ramp_filter || p.any_color_filter; }

// A sac-creature outlet whose payload is MANA (as opposed to a VALUE payload: damage, tokens,
// counters, pump, draw). THE single source of truth, for the same reason IsManaConversionSource
// exists: four sites used to spell this as `!sac_outlet_add_mana_color.empty()`, which silently
// assumes every mana outlet pins a colour letter. Utopia Mycon ("Sacrifice a Saproling: Add one
// mana of any color") deliberately leaves that string empty, so each of those sites would have
// routed it into the VALUE branch -- emitting an action that sacrifices a Saproling for NOTHING.
inline bool IsSacManaOutlet(const CardParams& p)
{ return p.sac_creature_outlet
      && (!p.sac_outlet_add_mana_color.empty() || p.sac_outlet_add_mana_any_color); }

// A LIBRARY TUTOR: a spell that searches the library for a card and puts it in hand
// (tutor_to_hand), on top (tutor_to_top) or N-th from the top (tutor_library_position, Long-Term
// Plans). THE single predicate for every generic site that must emit, resolve, size the target axis
// of, or classify a tutor -- so the position tutor cannot silently miss one (IsManaConversionSource's
// reason). Provider sites that mean "the found card is the next draw" keep reading tutor_to_top.
// "As an additional cost to cast this spell, sacrifice a [<colour>] creature" -- either route.
inline bool HasSacCreatureAdditionalCost(const CardParams& p)
{
    return p.sac_additional_creature || !p.sac_additional_creature_color.empty();
}
// The GENERIC route (CardParams::sac_additional_creature): generic-site payment, readiness victim
// fold, same-plan hand victims. False for the legacy colour route (Natural Order), which keeps its
// historical shape byte-for-byte.
inline bool SacCreatureCostFoldsByReadiness(const CardParams& p)
{
    return p.sac_additional_creature;
}
// The ACTION-aware form: does THIS cast sacrifice a creature as a cost? The additional-cost routes always do;
// an EMERGE cast (Action::emerge / CastRiders::emerge, Decimator of the Provinces) does too, while the HARD cast
// of the same card does not. Every cast-site question "is a victim paid here" reads this, never
// HasSacCreatureAdditionalCost, whenever the emerge flag is in scope.
inline bool CastSacsCreature(const CardParams& p, bool emerge)
{
    return HasSacCreatureAdditionalCost(p) || (emerge && p.emerge_cost.has_value());
}
// The LEGACY colour route only (Natural Order): name-folded victims, the rollout's in-branch
// payment, the post-dedup same-plan victim axis (MTG_SAC_CREATURE_AXIS).
inline bool SacCreatureCostLegacyRoute(const CardParams& p)
{
    return !p.sac_additional_creature_color.empty() && !p.sac_additional_creature;
}

inline bool IsLibraryTutor(const CardParams& p)
{ return p.tutor_to_hand || p.tutor_to_top || p.tutor_library_position > 1; }

// W1-9: does a FLASHBACK (graveyard) cast of this card take the resolution tutor INDEX axis (TurnSolver's
// Plan::tutor_choice fan)? An own-flashback LIBRARY tutor (Mystical Teachings) does. Excluded, each with an axis or a
// route of its own: a regrowth (tutor_from_graveyard: Mystic Retrieval), a wish (the sideboard), Increasing Ambition's
// package (tutor_count_if_cast_from_graveyard) and Diabolic Revelation's (tutor_up_to_x). false for every card before
// W1-9, so the fan is byte-identical for them.
inline bool GyCastTutorIndexFans(const CardParams& p)
{
    return p.flashback_cost.has_value() && IsLibraryTutor(p) && !p.tutor_from_graveyard && !p.wish_from_sideboard
        && p.tutor_count_if_cast_from_graveyard == 0 && !p.tutor_up_to_x;
}

// P14: is this definition an AURA in the rules sense (CR 303.4) -- a creature / land Aura (is_aura) OR an "Enchant
// player" Aura (enchant_player, which is deliberately not is_aura: see CardParams::enchant_player)? For the
// rules-level readers only (Opalescence's "each other non-Aura enchantment", the control lock's Aura exemption);
// every HOST reader keeps reading is_aura.
inline bool IsAuraDef(const CardParams& p) { return p.is_aura || p.enchant_player; }

// "As this permanent enters, choose a color" on a permanent that is NOT a mana source of its own: the
// colour rides OTHER sources' taps (Utopia Sprawl: its host's; Gauntlet of Power: every basic land's).
// Such a choice is SEARCHED on the ETB CHOICE AXIS (etb_kx = colour + 1), its menu is not `produces`,
// and the locked colour must NEVER be reported as what the permanent itself produces (that is Coldsteel
// Heart's shape -- the one etb_choose_color card that IS a source). One predicate for every site.
inline bool EtbColorChoiceIsNonSource(const CardParams& p)
{ return p.etb_choose_color && (p.is_land_aura || p.land_tap_bonus > 0); }
// The colour MENU an etb_choose_color permanent picks from.
inline const std::vector<Color>& EtbColorMenu(const CardParams& p)
{
    if (p.is_land_aura) { return p.land_aura_produces; }
    if (p.land_tap_bonus > 0) { return p.land_tap_bonus_produces; }
    // A CLB Gate ("choose a color other than blue"): the printed colour is not on the menu.
    if (p.etb_choose_color_fixed >= 0) { return p.etb_choose_color_menu; }
    return p.produces;
}

// The fetchland hand hint's basic-land-type bit (CardDefinition::fh_*): Plains 0, Island 1, Swamp 2, Mountain 3,
// Forest 4; -1 for any other subtype.
inline int FetchHintBasicTypeBit(const std::string& t)
{
    if (t == "Plains")   { return 0; }
    if (t == "Island")   { return 1; }
    if (t == "Swamp")    { return 2; }
    if (t == "Mountain") { return 3; }
    if (t == "Forest")   { return 4; }
    return -1;
}

// A fully resolved card definition: base Card data plus template + parameters.
// MULTIKICKER / SQUAD faces (CardParams::multikicker_cost / squad_cost): the DB synthesizes one face per kick
// count 1..kMaxMultikick. ONE naming function, used by the synthesis and by every lookup.
// 20 = a lethal count in a 20-life goldfish (USER 2026-11-27: "I think Kick counts should be capped at lethal size of
// 20"); a flat bound in both formats (2HG's 30 team life is not separately bounded). Was 16. Every reader is sized off
// this constant (Action::kick_count is int8_t; the plan walk's squad token numbers stride by it).
inline constexpr int kMaxMultikick = 20;
inline std::string MultikickFaceName(const std::string& base, int k)
{ return base + " (Kicked x" + std::to_string(k) + ")"; }
inline bool HasRepeatKicker(const CardParams& p)
{ return p.multikicker_cost.has_value() || p.squad_cost.has_value(); }
inline const std::optional<ManaCost>& RepeatKickerCost(const CardParams& p)
{ return p.multikicker_cost.has_value() ? p.multikicker_cost : p.squad_cost; }

struct CardDefinition
{
    Card card;
    CardTier tier        = CardTier::Data;
    CardTemplate tmpl    = CardTemplate::None;
    // "This definition has at least one CREATURE-ENTER watcher clause" -- i.e. at least one of the
    // six payload params FireCreatureEnterWatchers can actually fire. A DERIVED CONSTANT of the
    // loaded card data (RebuildInternedIndex computes it; immutable during play), exactly like
    // MaxHandSizeAnthemMax / HasTokenDoubler below, and the disjunction is kept in lockstep with
    // that function's five `if` blocks by DefHasCreatureEnterWatcher().
    //
    // WHY IT IS ITS OWN FIELD RATHER THAN A params READ: the watcher loop is O(board width) per
    // enter and every one of its non-token iterations used to probe SIX separate CardParams fields
    // to conclude "not a watcher". CardParams is a very large struct and those six live hundreds of
    // bytes apart (any_creature_enters_lifegain, own_creature_enters_lifegain,
    // own_creature_enters_lifegain_toughness, own_creature_enters_self_counters,
    // any_creature_enters_self_counters_power, opp_creature_enters_life_loss), so the common
    // negative answer cost ~5 cache lines. Hoisting the disjunction up here makes it ONE byte on a
    // line the loop has already pulled in to reach `params` at all. It sits ABOVE `params` on
    // purpose, for that adjacency.
    //
    // BYTE-IDENTICAL BY CONSTRUCTION, not by measurement: a definition with none of the six set
    // took every `if` in that loop's false branch already, so skipping straight to the next
    // permanent reproduces the old behaviour exactly. The DEFAULT IS FALSE, but unlike
    // Permanent::def_absent that is safe here rather than merely conservative, because this field
    // is never left at its default in a live DB -- RebuildInternedIndex runs at the end of every
    // LoadFromJson AND every Register, so every reachable definition has been visited.
    bool enter_watcher   = false;
    // "This definition has at least one LANDFALL trigger" (DefHasLandfallTrigger below). The
    // enter_watcher shape for the landfall dispatch (FireLandfallTriggers, SpellEffects.h): one byte
    // beside `enter_watcher` instead of six scattered CardParams probes per permanent walked. Same
    // derivation contract -- computed by RebuildInternedIndex for every reachable definition.
    bool landfall_watcher = false;
    // "This definition MAY READ a land we put onto the battlefield, or move a library card to a zone it can act from
    // without opening a breakpoint" -- the reader byte of the site-10 INERT-LAND FOLD (TurnSolver.cpp,
    // TurnSolver::PutLandIsInert; docs/design/bpput-inert-land-fold.md). Derived at load from the card's JSON
    // `parameters` KEYS against a reviewed whitelist (BpPutLandReaderFromJson, CardDatabase.cpp): a definition is a
    // non-reader only when EVERY key it holds is on that list. It FAILS TOWARD READER -- the default is true, an
    // unknown key (a param invented tomorrow) makes a reader, and a definition registered without JSON stays a
    // reader -- because a false "non-reader" licenses a collapse while a false "reader" only declines one.
    bool bpput_land_reader = true;
    // ...and its MANA half: a definition whose only reads are a non-cast MANA SINK outside the cast funding order (a
    // suspend from hand, a mana-cost activation). It reads an UNTAPPED put land's mana -- the land-put credit funds
    // later CASTS only -- and nothing of a tapped one. Same derivation, same fail-toward-reader default.
    bool bpput_mana_reader = true;
    // DUEL CROSS-SIDE CARD (WP6, docs/design/duel-audit-round2.md G7; duel::CrossSideCard): every ability this card has
    // is either a watcher of the OTHER player's events (an enter / death / end-step / cast / land-tap watcher) or one
    // that can never run on a duel projection (an enter trigger: a projection never enters the other state; an
    // activated ability: its controller never acts there; protection: correct there too). Such a projection keeps its
    // definition in the other side's state. Derived at load from the JSON `parameters` KEYS against a reviewed list
    // (DuelCrossSideFromJson, CardDatabase.cpp); it FAILS TOWARD FALSE (an unknown key, a non-custom template, a
    // definition registered without JSON), which only keeps a projection vanilla.
    bool duel_cross_side = false;
    // DUEL ADDITION-INERT CARD (addcf-bound, logs/duel/addcf-bound.md; duel::FcAddInert): a duel projection of this card on
    // the OTHER side's board can be read there only through its printed characteristics -- every parameter key it holds
    // is on a reviewed list of abilities that act only for the card's controller (who never acts in the other state) and
    // that no other-state reader looks up off a projection's printed name (DuelDefenderModel ProjectionBaseDef, LifeFloor
    // FloorDefOf, ...). Derived at load from the JSON `parameters` KEYS (DuelAddInertFromJson, CardDatabase.cpp); FAILS
    // TOWARD FALSE (an unknown key, a non-custom template, a definition registered without JSON), which only keeps the
    // addition counterfactual's replay for that card.
    bool duel_add_inert = false;
    // DUEL LIVE-CONDITION TWIN (WP9, docs/design/duel-audit-round2.md R2-23; duel::Snapshot). A card whose characteristics
    // carry a CONDITIONAL STATIC the other side's actions can change -- Serra Ascendant's 30-life +5/+5 and flying, Heliod's
    // devotion creature-ness, Daxos's devotion toughness (CR 611.3: re-evaluated continuously) -- is projected with this
    // twin as its definition instead of none: the original's card, ONLY those statics' params, nothing else (no trigger,
    // no activation). The projection bakes its P/T without the live part, so the other state re-derives it from its own
    // view (the projected life, the projected white pips). Null for every other card. The twin's name is
    // "<name> (opp)", the vanilla projection's name; it is indexed by interned name only (never in m_cards).
    const CardDefinition* duel_live_twin = nullptr;
    // "This definition returns ITSELF FROM THE GRAVEYARD on a landfall" (Bloodghast;
    // CardParams::landfall_return_self_from_gy). Deliberately NOT part of DefHasLandfallTrigger /
    // landfall_watcher: a Bloodghast ON THE BATTLEFIELD watches nothing (CR 113.6k), and folding it in
    // would make every Bloodghast CAST a landfall-watcher cast (PutsLandfallWatcher) and spawn useless
    // land-position clones. FireLandfallTriggers walks the GRAVEYARD for this byte instead.
    bool gy_landfall_watcher = false;
    // THE FETCHLAND HAND HINT's per-definition bytes (FetchReachColourMask, SpellEffects.h). Derived at load by
    // RebuildInternedIndex, the enter_watcher contract. The hint scans the controller's LIBRARY on every in-hand
    // read of a fetchland, and the string subtype match plus three CardParams probes per library card cost Worldfire
    // d0 +21% and Stuffy Doll d0 +12% CPU (r4 A/B 2026-11-22). These bytes make the scan one load per card.
    // Byte-identical by construction: the scan's predicate is unchanged (FetchReachColourMask's comment).
    //   fh_land_types -- a non-fetch LAND: bit t set when it has basic land type t (FetchHintBasicTypeBit); else 0.
    //   fh_colours    -- that land's non-colourless `produces`, bit 1 << Color.
    //   fh_tapped     -- that land's params.enters_tapped.
    //   fh_seek_types -- a FETCH (fetch_land_types non-empty): the basic types it fetches, same bits.
    //   fh_seek_exotic -- a fetch type outside the five basics: the scan falls back to the string match.
    uint8_t fh_land_types  = 0;
    uint8_t fh_colours     = 0;
    bool    fh_tapped      = false;
    uint8_t fh_seek_types  = 0;
    bool    fh_seek_exotic = false;
    // THE OVERLORD VICTIM FOLD's card-data premises (Shadowborn INT-5; the proof is at SpellEffects.h
    // UpkeepSacFoldReps). Derived at load from the RAW JSON, so a param added tomorrow is NOT audited until
    // someone audits it (fails toward "no fold"):
    //   upkeep_fold_audited -- every `parameters` key, the template and every keyword are in the audited
    //     set: none of this card's readers can tell a vanilla token creature from a "clean" creature
    //     except through the channels the proof covers (power / toughness / keywords, the creature COUNT,
    //     a NAME count, mana-symbol devotion, an excluded-subtype target test).
    //   upkeep_fold_keeper -- an audited CREATURE with no self-binding drawback (no upkeep sacrifice, no
    //     end-step destroy / discard) and only benign keywords: keeping it is at least as good as keeping
    //     a weaker vanilla token.
    // false for a Register-built definition (no JSON to audit).
    bool upkeep_fold_audited = false;
    // HERALD'S HORN TAKE FOLD's premise (Boars I1; the proof is at SpellEffects.h HornTakeFoldHolds): every raw
    // `parameters` key, the template and every keyword are on an audited list of things that can NOT put a card
    // into its controller's hand during a turn (net of the card's own play). A WHITELIST, like the Overlord
    // fold's: a param invented tomorrow is NOT audited, and an unaudited card where the fold looks disables it.
    bool hand_gain_audited = false;
    bool upkeep_fold_keeper  = false;
    // EVERY MANA COST THIS CARD'S `parameters` CARRY, read MECHANICALLY off the raw JSON at load: each string
    // value made only of mana symbols ({1}{W}, {X}{R}{G}, {B/G}, {S}) under any key -- an activated ability's
    // (boast's pay_token_cost, a Clue's sac_draw_cost, Kessig Wolf Run's tap_target_pump_cost), a hand
    // activation's (cycling_cost, channel_cost), a graveyard cast's (flashback_cost, unearth_cost) or an
    // alternative cost's (evoke_cost, morph_cost) -- plus the integer equip_cost_generic as {N}. Keys naming a
    // REDUCTION ("reduc...") are skipped. A superset by construction: a param added tomorrow is covered with no
    // edit here, and a cost string that is not an activation (a kicker, an echo) only makes the one reader see a
    // POSSIBLE use where there is none. The one reader: TurnSolver::HumanLandManaMayBeUsed (human play's
    // shock-land default, "could anything still spend this land's mana this turn?"), where a false "yes" costs
    // 2 life in a goldfish and a false "no" strands a line. Empty for a Register-built definition (no JSON).
    // Each entry keeps its KEY, so a reader can tell a graveyard-zone cost (flashback_cost, unearth_cost ...)
    // from one usable in hand or on the battlefield.
    std::vector<std::pair<std::string, ManaCost>> param_mana_costs;
    // THE SEQUENTIAL-WALK SUPPLY BOUND's card-data premise (TurnSolver.cpp SeqWalkProvablyShort): template,
    // every `parameters` key and every keyword are in the audited set (CardDatabase.cpp, beside the upkeep
    // fold's list), so the bound prices everything this card can do to a payment walk. false for a
    // Register-built definition (no JSON to audit) -- such a card sends the subset to the real walk.
    bool walk_bound_audited = false;
    // THE INERT-FODDER DOMINANCE PRUNE's card-data premises (MTG_SAC_FODDER_INERT_PRUNE; the prune and its proof
    // are at TurnSolver.cpp BuildSacFodderMenuCtx). Three audited WHITELISTS of raw keys (CardDatabase.cpp), so a
    // param invented tomorrow is NOT audited and an unaudited card where the prune looks disables it:
    //   fodder_inert         -- a CREATURE that does nothing in a main phase: its every key is combat-only, a
    //                           static P/T lord or an echo (Goblin Lackey, Goblin Piledriver, Goblin King,
    //                           Stingscourger). Cast and eaten in the same main, it is worth exactly its body.
    //   fodder_inert_outlet  -- the same, but it may also BE the sac-for-mana outlet (Skirk Prospector).
    //   fodder_board_audited -- watches no other creature's cast, entry, death or count and makes no restricted
    //                           mana (a permanent, or a card the plan may cast, while the inert body is out).
    //   fodder_deck_audited  -- the same for a card anywhere else in the game: a presence-only watcher (a death
    //                           trigger, Krenko's count, Three Tree City, Cavern of Souls) is fine OFF the
    //                           battlefield; anything that reads this turn's history or the graveyard is not.
    // false for a Register-built definition (no JSON to audit).
    bool fodder_inert         = false;
    bool fodder_inert_outlet  = false;
    bool fodder_board_audited = false;
    bool fodder_deck_audited  = false;
    // BEHAVIOURAL IDENTITY -- a digest of everything the engine can READ about this card, used to
    // decide when two DIFFERENTLY-NAMED cards are interchangeable. Equal digests mean the engine
    // cannot tell the two apart; 0 means "unknown, never matches anything" (see below).
    //
    // WHY A RAW-JSON DIGEST AND NOT A HAND-WRITTEN FIELD LIST. The only consumer today is
    // BuildFungibleEquipClasses (TurnSolver.cpp), whose own comment states the rule: "this list is
    // 'every field that can differentiate two copies' and an incomplete one is the documented
    // failure mode". A hand-written list of equip-relevant params is exactly that failure waiting to
    // happen -- CardParams has hundreds of fields and an Equipment may also be a mana rock, carry an
    // activated ability, or draw on ETB, any one of which breaks interchangeability. So this digests
    // the SOURCE OF TRUTH: the canonicalised `parameters` object plus the card's own printed
    // characteristics. A param that does not exist yet is covered the day it is added, with no edit
    // here. This is the same "read straight off the RAW JSON, mechanical and complete" discipline
    // LoadFromJson's subtype pre-interning adopted after a hand-written list covered 4 of ~15 params.
    //
    // DELIBERATELY EXCLUDED: `name` (the whole point -- Cathar's Shield and Accorder's Shield carry
    // byte-identical parameters and differ only here) and `oracle_text` (prose, and it holds the
    // [bracket note] modelling commentary, which has no bearing on play).
    //
    // 0 FOR A PROGRAMMATICALLY REGISTERED DEFINITION (CardDatabase::Register, used by unit tests and
    // scenario fixtures), because there is no JSON to digest. Consumers MUST treat 0 as "no identity"
    // and fall back to name equality, which is the pre-existing behaviour -- never as a match, or
    // every Register-built card would fold into every other.
    std::uint64_t behaviour_identity = 0;
    // WP10e (duel EtbTrigger window, core/DuelResponseHooks.h): the card has a triggered ability of its OWN that fires
    // when it enters ("When this creature enters", "Whenever this or another <type> enters"), so a player gets priority
    // while that trigger waits on the stack (CR 603.3, 117.3). DERIVED at load from the raw `parameters` keys
    // (ClassifySelfEtbKey in CardDatabase.cpp): the engine never reads oracle text. Read ONLY by the duel window; false
    // for a replacement ("enters tapped", "enters with counters", "as it enters, choose": CR 614.1c / 614.12 -- no
    // trigger, no priority) and for a watcher of OTHER permanents' enters.
    bool self_etb_trigger = false;
    // DUEL PRIORITY CENSUS (WP-S0, src/duel/DuelCensus.h; docs/design/duel-stack-priority.md section 4). LOGGING ONLY:
    // read by nothing but the census, which counts the priority points a duel WOULD open and whether their holder may
    // act there. DERIVED at load from the card's ORACLE TEXT (ClassifyCensusOracle in CardDatabase.cpp) -- the one
    // reader of oracle text in the engine, and deliberately outside play: no decision ever reads these bits, so a
    // classification error moves a census count, never a game. A Register-built definition has none (all zero).
    struct CensusTraits
    {
        enum Bit : std::uint32_t
        {
            Flash        = 1u << 0,    // castable at instant speed (an Instant is read off its type)
            AltCost      = 1u << 1,    // "... rather than pay this spell's mana cost" (Force of Vigor, Fireblast, Daze)
            HandAbility  = 1u << 2,    // an ability activated from the hand (cycling, landcycling, channel, ninjutsu)
            Ability      = 1u << 3,    // a non-mana activated ability not limited to sorcery speed / its own turn
            EtbWatch     = 1u << 4,    // "Whenever another / a / one or more <...> enters"
            DiesSelf     = 1u << 5,    // "When this creature dies"
            DiesWatch    = 1u << 6,    // "Whenever another / a <...> dies"
            UpkeepOwn    = 1u << 7,    // "At the beginning of your upkeep" (fading, vanishing, echo, cumulative upkeep)
            UpkeepEach   = 1u << 8,    // "At the beginning of each [player's / opponent's] upkeep"
            AttackSelf   = 1u << 9,    // "Whenever this creature attacks" (annihilator, battle cry, melee, ...)
            AttackWatch  = 1u << 10,   // "Whenever you attack" / "Whenever a creature you control attacks" / exalted
            CastWatch    = 1u << 11,   // "Whenever you cast" / prowess / magecraft / "Whenever a player casts"
            CastWatchOpp = 1u << 12,   // "Whenever an opponent casts" (a trigger of the NON-active side)
            CastSelf     = 1u << 13,   // "When you cast this spell" / cascade / storm / ripple / demonstrate
        };
        std::uint32_t mask = 0;
        ManaCost ability_cost;        // the cheapest Ability's mana part ({T} / {Q} / {E} and non-mana costs dropped)
        bool ability_taps = false;    // ...and whether that ability has {T} in its cost
        ManaCost hand_cost;           // the cheapest HandAbility's mana part
        bool Has(std::uint32_t b) const { return (mask & b) != 0; }
    };
    CensusTraits census;
    // P16 (Pithing Needle's name menu; NeedleNameMenu in SpellEffects.h): this card has at least one NON-MANA ACTIVATED
    // ability -- a loyalty ability, a cycling / channel / other hand ability, an equip / unearth / eternalize keyword,
    // or any "<cost>: <effect>" line whose effect is not "Add ..." (CR 602.1 / 605.1a). DERIVED at load from the oracle
    // text (bracketed notes and reminder text stripped) OR'd with the params that create such an ability, by
    // ClassifyNonManaActivation. Read ONLY by the Needle's candidate menu: a FALSE here drops the name from the menu
    // (the name then behaves like the inert class, which is exactly right for a card with no such ability), so the
    // classifier fails toward TRUE where the text is ambiguous (an extra candidate costs one branch, never a line).
    bool nonmana_activation = false;
    // BLOOD SUN (core/LandAbilityLoss.h; docs/design/blood-sun-pipeline.md 2.3-2.4), all three DERIVED at load from
    // the raw `parameters` keys through the classification of cards/LandAbilityClasses.h:
    //   land_ability_loss_twin -- the MANA-ONLY PROJECTION of a land: a copy of this definition whose params drop
    //     every GATED key (enters tapped, Karoo bounce, scry, lifegain, the Lotus sacrifices, City of Brass's
    //     triggered ping, ...). nullptr when the land has no gated key (the projection IS this definition) and for
    //     every non-land. EffectiveLandDef(state, def) hands it out while a Blood Sun is on the battlefield.
    //   mana_only_identity -- behaviour_identity of that projection (keywords dropped too: a land's keyword
    //     abilities are lost as well). Equal to behaviour_identity for a land with nothing to drop; 0 = none.
    //   land_ungated_ability -- the first raw key of a LAND that is neither a mana ability nor gated (a fetch, a
    //     manland, a storage land, an unclassified key...): Blood Sun would remove it and nothing gates it, so
    //     StampDeckTraits refuses a Blood Sun list holding such a land (the section 2.4 self-guard). Empty = none.
    const CardDefinition* land_ability_loss_twin = nullptr;
    // P15 HUMILITY (layer 6, "loses all abilities"; SpellEffects.h RefreshTypeStatics): ability_loss_twin is the same
    // card (name, types, subtypes, colour, cost, printed P/T) with EVERY param at its default and no keyword, template
    // VanillaCreature for a creature card and None otherwise -- so no mana ability, trigger, static or activation. Built
    // at load for every PERMANENT definition (anything can become a creature: Living Plane's lands, Opalescence's
    // enchantments, Karn's artifacts). The refresh points a battlefield copy's Card::m_def at it while Card::
    // kTsAbilitiesLost is set, so every LookupCached reader sees the vanilla card with no per-site edit.
    // ability_loss_original points back from a twin (the source-counting walks read the REAL definition: an
    // Opalescence or Humility that is itself a creature keeps applying, CR 613.6). Both null elsewhere.
    const CardDefinition* ability_loss_twin = nullptr;
    const CardDefinition* ability_loss_original = nullptr;
    std::uint64_t mana_only_identity = 0;
    std::string land_ungated_ability;
    // Sterling Grove (CardParams::sac_tutor_top_cost): the DERIVED search spec its activation resolves
    // through PerformTutor -- a copy of nothing but tutor_to_top = true + tutor_types =
    // sac_tutor_top_types. Built by RebuildInternedIndex (single-threaded load), immutable during play,
    // null for every card without the ability. Kept off `params` because tutor_to_top on the SOURCE
    // would make the Grove's own entry search (FireOwnEtbTriggers' tutor ETB).
    std::shared_ptr<const CardParams> activated_tutor;
    CardParams params;
};

// THE DUEL CENSUS's oracle classifier (CardDefinition::census; WP-S0). `name` is the card's name (an older template
// says "Ragavan" for "this creature"), `oracle` its oracle_text as cards.json stores it (bracketed modelling notes and
// parenthesised reminder text are stripped here), `keywords` its keywords array. Public for the unit tests.
CardDefinition::CensusTraits ClassifyCensusOracle(const std::string& name, const std::string& oracle,
                                                  const std::vector<std::string>& keywords);
// The params-first overlay (cards.json `parameters` / parsed keywords win over the oracle text where they encode the
// trait: flash, cycling_cost / channel_cost, firebreathing_cost / team_pump_cost). Applied right after the classifier.
void ApplyCensusParams(CardDefinition::CensusTraits& t, const CardDefinition& def);
// P16: CardDefinition::nonmana_activation (see there). Public for the unit tests.
bool ClassifyNonManaActivation(const std::string& name, const std::string& oracle,
                               const std::vector<std::string>& keywords, const CardDefinition& def);

// The lockstep disjunction for CardDefinition::enter_watcher: TRUE iff FireCreatureEnterWatchers
// (core/SpellEffects.h) has a clause that could fire for this definition. Six terms, one per `if`
// in that loop -- ADD A TERM HERE WHENEVER A NEW WATCHER CLAUSE IS ADDED THERE, or the new card's
// trigger is silently skipped on every board. (The filter-only params -- creature_enters_min_power,
// own_creature_enters_draw, enters_watch_subtypes -- are deliberately NOT terms: they narrow a
// payload, they are never a payload, so a definition carrying only those fires nothing.)
// "As this permanent enters, choose a creature type": the Incubator reducer form OR the Mimic /
// Automaton "is the chosen type" form. Gates the choice at FireEtbWatchers only -- every PRICING site
// keeps reading chooses_creature_type alone, so the Mimic family never becomes a cost reducer.
// P13: the imprint-from-hand filters (CardParams::etb_imprint_hand_nonland / etb_imprint_instant_max_mv). `hd` is the
// hand card's DEFINITION (printed types and cost; X counts as 0 in hand, CR 202.3). A land is never legal.
inline bool HasHandImprint(const CardParams& p)
{ return p.etb_imprint_hand_nonland || p.etb_imprint_instant_max_mv >= 0; }
inline bool ImprintFromHandLegal(const CardParams& src, const CardDefinition& hd)
{
    if (hd.card.IsLand()) { return false; }
    if (src.etb_imprint_hand_nonland) { return true; }
    return src.etb_imprint_instant_max_mv >= 0 && hd.card.IsInstant()
        && hd.card.m_mana_cost.ManaValue() <= src.etb_imprint_instant_max_mv;
}

inline bool ChoosesCreatureTypeOnEnter(const CardParams& p)
{
    return p.chooses_creature_type || p.choose_type_on_enter || p.chosen_type_added_to_self
        || p.lord_affects_chosen_subtype || p.other_chosen_subtype_enters_counters > 0;
}

inline bool DefHasCreatureEnterWatcher(const CardParams& p)
{
    return p.any_creature_enters_lifegain > 0
        || p.own_creature_enters_lifegain > 0
        || p.own_creature_enters_lifegain_toughness
        || p.own_creature_enters_self_counters > 0
        || p.own_creature_enters_self_temp_power > 0     // Mausoleum Wanderer (2026-11-13)
        || p.own_creature_enters_self_temp_tough > 0
        || p.other_nontoken_enters_counter_haste > 0
        || p.any_creature_enters_self_counters_power
        || p.opp_creature_enters_life_loss > 0
        || p.own_creature_enters_opp_life_loss > 0    // Forerunner of the Coalition (2026-09-26)
        || p.own_creature_enters_opp_damage > 0
        || p.enters_look_top_land_or_hand             // Risen Reef (2026-10-18)
        || p.nontoken_creature_enters_token_for_its_controller   // W1-7: Genesis Chamber
        || p.own_nontoken_creature_enters_counter > 0           // W1-7: The Great Henge's counter
        || p.own_creature_enters_draw > 0;            // Enduring Innocence's draw-only watcher (2026-11-10);
                                                      // Vaultborn Tyrant, the only other carrier, is
                                                      // already a term (lifegain) -> byte-identical
}

// The lockstep disjunction for CardDefinition::landfall_watcher: TRUE iff FireLandfallTriggers
// (core/SpellEffects.h) has a payload that could fire for this definition. ONE TERM PER PAYLOAD
// BLOCK THERE -- add a term here whenever a payload is added there, or the new card's trigger is
// silently skipped on every board (the per-definition byte short-circuits the walk) AND the
// per-game presence stamp (GameState::deck_has_landfall) stays clear for a deck that needs it.
// `landfall_damage` (Searing Blaze) is deliberately NOT a term: it is a resolution-time CONDITION
// on a spell, never a trigger.
// A TARGETED landfall counters payload: "put N +1/+1 counters on target <subtype> you control" (Phylath)
// or "...on target creature you control" (Scythecat Cub). The one predicate for the dispatch, the
// presence stamp and the solver's target-rank axes.
inline bool DefHasTargetedLandfall(const CardParams& p)
{
    return p.landfall_target_counters > 0
        && (!p.landfall_target_subtype.empty() || p.landfall_target_any_creature);
}

inline bool DefHasLandfallTrigger(const CardParams& p)
{
    return p.landfall_creates_tokens > 0
        || p.landfall_mill_opponent > 0
        || p.landfall_mill_self > 0          // P6: Icetill Explorer
        || (p.landfall_counters_each > 0 && !p.landfall_counters_each_subtype.empty())
        || DefHasTargetedLandfall(p)   // Phylath; Scythecat Cub (any creature, 2026-10-23)
        || p.landfall_lifegain > 0
        || p.landfall_quest_counters > 0
        || p.landfall_self_pump_power > 0 || p.landfall_self_pump_toughness > 0
        || p.landfall_double_self_counters    // Mossborn Hydra (2026-10-22)
        || p.landfall_additional_combat;      // Moraug, Fury of Akoum (2026-10-23)
}

// Codegen hints for CardDatabase::LookupCached (the hottest call in the search; see its comment).
#if defined(_MSC_VER)
#define MTG_DB_ALWAYS_INLINE __forceinline
#define MTG_DB_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define MTG_DB_ALWAYS_INLINE inline __attribute__((always_inline))
#define MTG_DB_NOINLINE __attribute__((noinline))
#else
#define MTG_DB_ALWAYS_INLINE inline
#define MTG_DB_NOINLINE
#endif

// Singleton registry of all known card definitions.
// Populated from:
//   - JSON files in src/cards/data/   (Tiers 1 & 2)
//   - Registration calls in custom card files (Tier 3)
class CardDatabase
{
public:
    // Eagerly-constructed static singleton (s_instance, defined in the .cpp). Inline +
    // non-function-local so each call is a plain address load with NO per-call
    // thread-safe-init guard -- the Meyers function-local-static form cost ~6% of a
    // search game in guard-acquire loads on the hot Lookup/LookupCached path (callgrind).
    // Safe to init eagerly: nothing constructs or uses the DB during static init (Register
    // is unused; LoadFromJson runs from main), so there is no static-init-order hazard.
    static CardDatabase& Instance() { return s_instance; }

    // Load all card definitions from a JSON file.
    // Can be called multiple times to load multiple files.
    void LoadFromJson(const std::filesystem::path& path);

    // Register a Tier 3 custom card. Called from generated registration functions.
    using CardFactory = std::function<CardDefinition()>;
    void Register(const std::string& name, CardFactory factory);

    // Look up a card by name (case-sensitive, matches Scryfall name).
    const CardDefinition* Lookup(const std::string& name) const;
    // Same answer as Lookup(name.str()) -- m_by_name_ptr maps the interned pointer of EVERY m_cards key
    // (RebuildInternedIndex), and an absent name is absent from both -- but a pointer hash instead of a
    // string hash + compare. An exact match for every `Lookup(action.card_name)` call site, which had
    // been converting the InternedName to const std::string& and hashing the bytes (P2 2026-10-19:
    // the string-keyed find was ~4% of the AccomplishedAlchemist seed-90061 repro).
    const CardDefinition* Lookup(const InternedName& name) const { return LookupInterned(name); }

    // Names of every modal double-faced (MDFC) BACK face known to the DB (e.g. "Boulderloft
    // Pathway"). The play viewer uses this to request the correct Scryfall face image -- a back
    // face's default image is its FRONT, so it must ask for face=back. Empty without MDFC lands.
    std::vector<std::string> MdfcBackFaceNames() const;

    // Alternate-printing names. CanonicalName maps an alias (an entry's `scryfall_name`, e.g.
    // "Greymond, Avacyn's Stalwart") to the cards.json entry name ("Rick, Steadfast Leader"), and
    // returns any other name unchanged -- so a decklist may list the card by either name.
    // ImageRefs: entry name -> "<set>/<collector number>" (`scryfall_image`), the printing the play
    // viewer requests art for when Scryfall has no card under the printed name.
    std::string CanonicalName(const std::string& name) const;
    const std::unordered_map<std::string, std::string>& ImageRefs() const { return m_image_refs; }

    // Look up a card's definition via its memoized pointer (Card::m_def), falling
    // back to a by-name Lookup (and caching the result) the first time. Prefer this
    // over Lookup(c.m_name) on the hot path: a card resolved once carries its def
    // through every GameState deep-copy, so the repeated name-hash + hashtable find
    // is paid at most once per distinct card object rather than per search node.
    // (callgrind 2026-06-19: name hashing was ~39% of a search game after the
    // by-value-Lookup fix.) Behaviour is identical to Lookup(c.m_name) -- same result,
    // and m_def never escapes into any key/output (see Card::m_def).
    //
    // MISS caching (2026-07-31): a TOKEN (or any card not in the DB) has no def, so
    // Lookup(name) returns nullptr -- and the old code stored that nullptr in m_def, which
    // is indistinguishable from "not yet resolved", so EVERY LookupCached on a token re-hashed
    // its name AND paid a failed full-table probe (the most expensive find). On a token-heavy
    // board (Krenko / Siege-Gang / Mogg spawn many "N/N Goblin Token"s) this was the dominant
    // hot-path cost -- ~13% of a deep-search game (perf on the seed-8021 60s Goblin outlier).
    // Cache the MISS with a non-null sentinel (NotInDb, a stable address never dereferenced):
    // a token now hashes ONCE, then returns nullptr from the cached sentinel forever. The
    // return value is IDENTICAL (nullptr for a token every time) -- purely a speed fix. The
    // m_def=nullptr invalidation sites (name change: CardDatabase.cpp / SpellEffects.cpp) still
    // force a re-lookup, because only the sentinel (not nullptr) means "resolved-and-absent".
    static const CardDefinition* NotInDb() noexcept
    {
        static const char sentinel = 0;   // stable address, distinct from every real def; never dereferenced
        return reinterpret_cast<const CardDefinition*>(&sentinel);
    }
    // RACE-FREE lazy fill (2026-08-30). `c` is sometimes a process-wide SHARED Card -- EvalCard
    // hands ComputeLordBonus the CardDatabase's own `def.card` prototype -- so every worker thread
    // fills the same m_def concurrently. The value stored is always identical (one definition per
    // name), so no result was ever at stake, but the plain read/write pair is still a data race and
    // ThreadSanitizer reports it. std::atomic_ref makes it well-defined while leaving Card
    // trivially copyable (std::atomic would not); relaxed ordering suffices because the pointee is
    // immutable and published before any thread starts. See Card::m_def.
    //
    // FORCE-INLINED FAST PATH (2026-10-06, docs/design/selesnya-keepgen-bulk-cost.md). GCC emitted this
    // as an out-of-line `.constprop` clone, so each of the ~2.8M calls per Selesnya keep-gen rollout
    // paid a call/return around a load and two compares: 5.2% of all instructions (callgrind). The
    // cold first-touch fill is split into LookupCachedFill so the inlined body stays two compares.
    // Same result on every path -- purely a codegen change.
    MTG_DB_ALWAYS_INLINE const CardDefinition* LookupCached(const Card& c) const
    {
        std::atomic_ref<const CardDefinition*> slot(c.m_def);
        const CardDefinition* cached = slot.load(std::memory_order_relaxed);
        if (cached == NotInDb()) { return nullptr; }    // cached miss (token / unknown card)
        if (cached)              { return cached; }     // cached hit
        return LookupCachedFill(c);
    }
    MTG_DB_NOINLINE const CardDefinition* LookupCachedFill(const Card& c) const
    {
        std::atomic_ref<const CardDefinition*> slot(c.m_def);
        const CardDefinition* d = LookupInterned(c.m_name);
        slot.store(d ? d : NotInDb(), std::memory_order_relaxed);
        return d;
    }

    // By-INTERNED-NAME lookup: hash + compare the InternedName's canonical POINTER instead of the
    // name string. Byte-identical to Lookup(n.str()) -- m_by_name_ptr indexes exactly m_cards, keyed
    // by each name's canonical interned address (unique per name, global registry) -- so a miss here
    // IS "not in the DB". Motivation (gdb sampling, Mirrorwing phase-A heavy game 2026-08-12): the
    // per-object m_def memo above pays one STRING-map probe per fresh Card object, and a fan-out
    // apply (Twinflame / Gold Rush copies) creates its tokens anew on EVERY speculative
    // ApplyPlanDirect (114M applies in a 60-game batch) -- string hash+equals on the CardDefinition
    // map was ~25% of the heavy game's samples. A pointer probe removes the string work entirely.
    const CardDefinition* LookupInterned(const InternedName& n) const
    {
        auto it = m_by_name_ptr.find(&n.str());
        return it == m_by_name_ptr.end() ? nullptr : it->second;
    }

    // Largest CardParams::hand_size_anthem_max over every loaded definition (-1 = no card has a
    // conditional hand-size anthem at all). A pure DERIVED CONSTANT of the loaded card data,
    // refreshed by RebuildInternedIndex at the end of every LoadFromJson/Register and immutable
    // during play.
    //
    // It exists for ComputeLordBonus (core/SpellEffects.h), whose conditional-anthem pass walked
    // the WHOLE battlefield -- LookupCached per permanent -- on every call, for a clause exactly
    // one card in cards.json carries (Neheb, the Worthy, threshold 1). Every iteration of that
    // walk ends in `if (hand_size > sd->params.hand_size_anthem_max) continue;`, so when the
    // controller's hand is larger than this maximum, NO permanent can pass and the walk is
    // provably a no-op. Measured (callgrind 2026-09-11) at ~1.8% of a KittyEquipment in-game run.
    int MaxHandSizeAnthemMax() const { return m_max_hand_anthem; }

    // The SMALLEST CardParams::life_above_start_anthem_life over every loaded definition
    // (INT_MAX = no card has a conditional life-above-starting anthem at all). The exact mirror
    // of MaxHandSizeAnthemMax above, with the inequality the other way round: every iteration of
    // that pass ends in `if (life < StartingLife() + life_above_start_anthem_life) continue;`, so
    // when the controller's life is BELOW StartingLife() + this minimum, no permanent can pass
    // and the walk is provably a no-op. On every deck that carries no such card -- which is all
    // 20 shipped decks other than Angels -- the guard is one integer compare against INT_MAX and
    // the pass never runs, so this is byte-identical by construction rather than by measurement.
    int MinLifeAboveStartAnthem() const { return m_min_life_above_start_anthem; }

    // True iff ANY loaded definition carries CardParams::mana_only_subtype (Giada, Font of Hope).
    // A derived constant of the card data, refreshed by RebuildInternedIndex and immutable during
    // play. It gates the payment cache's subtype fold: no such card loaded -> the fold is skipped
    // entirely and every other deck's mana-cache keys are bit-for-bit unchanged.
    bool HasSubtypeRestrictedMana() const { return m_has_subtype_restricted_mana; }

    // Does ANY loaded card carry a quest-counter anthem (Beastmaster Ascension)? Same purpose and
    // same measured rationale as MaxHandSizeAnthemMax above: ComputeLordBonus's quest pass would
    // otherwise walk the whole battlefield on every call for a clause one card carries. False for
    // every deck but Fungus, so the scan is provably skipped and those decks stay byte-identical.
    bool HasQuestAnthem() const { return m_has_quest_anthem; }

    // Does ANY loaded card double tokens / counters (Doubling Season)? The doubling chokepoints
    // (CreateToken, PutCounters) consult these before the O(battlefield) controller scan that
    // computes 2^N, so a deck with no doubler pays one bool test per token/counter event.
    bool HasTokenDoubler() const { return m_has_token_doubler; }
    bool HasCounterDoubler() const { return m_has_counter_doubler; }

    // The LARGEST CardParams::etb_life_floor over every loaded definition (0 = no card has a damage life floor). The
    // exact bound of core/LifeFloor.h: damage that leaves a player at or above it can never meet a floor, so every such
    // hit skips the board scan (set8 fix group `floor`).
    int MaxDamageLifeFloor() const { return m_max_damage_life_floor; }

    bool IsImplemented(const std::string& name) const;

    // Returns all registered card names — used by the analyzer to check coverage.
    std::vector<std::string> AllNames() const;

    // Behaviorally-relevant definition hash for a card, used by the mulligan re-run
    // carry (execution-trace Phase B) to auto-detect which cards' DATA changed between
    // two commits. It is an FNV-1a over the card's canonical cards.json entry with the
    // COSMETIC fields ("name", "oracle_text") removed -- i.e. every field the engine
    // actually reads (mana_cost, types, keywords, P/T, parameters, ...). We hash the raw
    // JSON (canonically re-serialized so key order / whitespace don't matter) rather than
    // walking CardParams by hand, so a newly-added parameter can never be silently missed.
    // Deterministic across machines (unlike std::hash). Returns 0 for an unknown card or
    // one registered in C++ (Tier 3, no JSON) -- such a card's behaviour lives in the
    // engine, so it is covered by the engine fingerprint instead.
    uint64_t DefHash(const std::string& name) const
    {
        auto it = m_def_hash.find(name);
        return it == m_def_hash.end() ? 0ULL : it->second;
    }

private:
    CardDatabase() = default;

    Card BuildCardFromJson(const nlohmann::json& entry) const;
    CardParams BuildParamsFromJson(const nlohmann::json& params) const;

    std::unordered_map<std::string, CardDefinition> m_cards;
    // Blood Sun's mana-only land projections (CardDefinition::land_ability_loss_twin points into these nodes).
    std::unordered_map<std::string, CardDefinition> m_land_twins;
    // P15 Humility's ability-loss twins (CardDefinition::ability_loss_twin points into these nodes; stable).
    std::unordered_map<std::string, CardDefinition> m_ability_twins;
    // WP9 duel live-condition twins (CardDefinition::duel_live_twin), keyed by the twin's "<name> (opp)" name.
    std::unordered_map<std::string, CardDefinition> m_duel_twins;
    std::unordered_map<std::string, std::string>    m_alias_to_name;   // see CanonicalName()
    std::unordered_map<std::string, std::string>    m_image_refs;      // see ImageRefs()
    std::unordered_map<std::string, uint64_t>       m_def_hash;   // see DefHash()
    // Canonical-interned-name-pointer -> definition index over m_cards (see LookupInterned).
    // Rebuilt at the end of every LoadFromJson/Register, so it is complete and IMMUTABLE during
    // play (values point into m_cards nodes, which never move). Lock-free reads are safe.
    std::unordered_map<const std::string*, const CardDefinition*> m_by_name_ptr;
    int m_max_hand_anthem = -1;   // see MaxHandSizeAnthemMax(); maintained by RebuildInternedIndex
    // see MinLifeAboveStartAnthem(); maintained by RebuildInternedIndex. INT_MAX = no such card.
    int m_min_life_above_start_anthem = std::numeric_limits<int>::max();
    bool m_has_subtype_restricted_mana = false;   // see HasSubtypeRestrictedMana()
    bool m_has_quest_anthem = false;    // see HasQuestAnthem();     ditto
    bool m_has_token_doubler = false;   // see HasTokenDoubler();    ditto
    bool m_has_counter_doubler = false; // see HasCounterDoubler();  ditto
    int m_max_damage_life_floor = 0;    // see MaxDamageLifeFloor(); ditto
    void RebuildInternedIndex();

    static CardDatabase s_instance;   // eager singleton storage (see Instance())
};
