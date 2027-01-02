#!/usr/bin/env python3
"""Mechanical gate for analyze-deck Stage 5h: does the play viewer surface EVERY
interactive decision the deck's cards create?

This is the viewer analogue of `audit_card_costs.py`. A prose "classify each card's
decisions" reminder repeatedly let a card's choice ship silently heuristic-resolved;
this script removes the judgment call. It:

  1. Reads the decklist -> each card's `cards.json` params.
  2. Computes the EXPECTED set of decision `type`s from the param->type MANIFEST below
     (the machine half of tools/play/DECISIONS.md).
  3. SELF-GUARD: every choice-bearing param key present on any deck card must appear in
     the manifest -- a new interactive param added to cards.json without a manifest entry
     (and thus without viewer wiring) is a hard failure.
  4. Drives a bounded --claude-play seed sweep (the stateless-replay protocol, same as
     probe_decisions.py) and records which decision types actually SURFACED.
  5. Diffs expected vs observed and exits non-zero if any expected type never surfaced,
     or if a card carries a choice-bearing param not in the manifest.

Cards whose expected decision never got a chance to fire (the card was never cast in the
sweep) are reported as UNVERIFIED (soft) rather than failing -- forcing a rare card is the
tail 5h covers with a targeted repro. Only an expected type that the manifest predicts for
a card the sweep DID cast, yet never surfaced, is a hard MISS.

ORACLE-TEXT CROSS-CHECK (advisory, always run -- static & instant). The param manifest can
only see choices that were IMPLEMENTED as params; if the card modeling dropped a Tier 1-3
clause, a param-only audit is blind to it. So this also reads each card's real oracle text
for choice phrases ("any target", "sacrifice a creature", "search your library", "choose
one", "divided as you choose", ...) and reports any the params do NOT model -- a prompt to
read the card and wire/model or disclose it. Advisory only (regex on prose is fuzzy); it
never changes the exit code.

The <deck> may be a plain-text decklist (.txt) or a Cockatrice deck (.cod).

Usage:
  audit_viewer_decisions.py <deck> [profile] [base_seed] [n_games] [max_turns] [--no-sweep]
  audit_viewer_decisions.py <deck> <profile> [base_seed] [budget] [max_turns] --verify-card "<name>"

  profile = -    : explicitly use the engine's default policy before a profile exists.
                   Applies to both the sweep and its targeted seed-search retries.
  --sideboard     : also audit the .cod "side" zone (a Living Wish deck plays its sideboard).
  --no-sweep      : static analysis only (param expectations + oracle cross-check, no binary).
                    Fast pre-check usable at implementation time, before a profile exists.
  --verify-card N : seed-search up to `budget` deterministic games biased toward casting card
                    N, then confirm its expected decision type surfaces (VERIFIED), fires-not
                    (HARD_MISS), or the card could not be forced into play (NOT_FORCED). This
                    is the automated form of 5h's targeted repro -- it closes a normal run's
                    UNVERIFIED tail for any card whose cast is forward-reachable. A decision
                    that needs a manufactured state the forward driver can't reach (e.g.
                    retrace, which needs the card already in the graveyard) reports NOT_FORCED.

Exit codes: 0 = clean (or only soft/unverified/advisory), 1 = a decision type is missing or
an unmapped choice-param was found (hard fail), 2 = usage / build error.
"""
import subprocess, sys, json, re, collections, os

BIN = os.environ.get("MTG_BIN", "./build/Release/mtg")   # override to audit a non-Release build

# ---------------------------------------------------------------------------
# MANIFEST: cards.json parameter (+ how to read it) -> decision `type` it MUST produce
# in the human-play path. Keep in lockstep with tools/play/DECISIONS.md.
#
# Each entry: json_key -> (decision_type, predicate). predicate(value) decides whether the
# param value actually creates a choice (e.g. targeting=="player" in a goldfish is not a
# choice; a scry of 0 is not a scry). A `None` predicate means "present and truthy".
# ---------------------------------------------------------------------------
def truthy(v):        return bool(v)
def present(v):       return v is not None  # An empty mana cost still defines a real activation.
def positive(v):      return isinstance(v, (int, float)) and v > 0
def real_target(v):   return isinstance(v, str) and v not in ("none", "player", "")

MANIFEST = {
    # Triple Triad grants physical native-exile plays; its upkeep priority window
    # offers repeated responses before the mandatory top-card exile resolves.
    "upkeep_triad_exile_free_play": ("upkeep_priority", truthy),
    # Braid of Fire's upkeep mana expires before the draw. The player chooses
    # whether to spend it on an instant through the same owned priority menu.
    "cumulative_upkeep_add_red": ("upkeep_priority", positive),
    "multikick_extra_damage_targets": ("target", truthy),
    # Coin Flip: physical-card flip tapes; modal stack sizes/stops and victims are
    # main-phase variants, attack/Thumb picks use the shared dig chooser.
    "coin_flip_double": ("dig", truthy),
    "attack_coin_flips_max": ("dig", positive),
    "fiery_gambit": ("main_phase", truthy),
    "frenetic_coin_ability": ("main_phase", truthy),
    "tavern_flip_cost": ("main_phase", present),
    # Mill: cast modes, player targets, and Oboro activation are plan choices.
    "archive_trap_free_if_opponent_searched": ("main_phase", truthy),
    "landfall_mill_target_player": ("main_phase", truthy),
    "spell_mill_target_player": ("main_phase", truthy),
    # Black Drain (2026-12-04): "target player" discard spells -- the player is the `target` board click at resolution
    # (HumanDiscardTargetPlayer); a self-targeted Thoughtseize's own nonland card is the `discard` pick.
    "discard_target_player_random": ("target", positive),
    "discard_target_player_chosen_nonland": ("target", positive),
    # Curses (2026-12-24): an "Enchant player" Aura asks WHICH player at resolution (players-only board click).
    "enchant_player": ("target", truthy),
    "modal_counter_or_destroy_by_controller_graveyard": ("main_phase", truthy),
    # Black Drain (2026-12-04): a TARGETED DESTROY's creature/planeswalker target is the board-click `target`
    # decision (main.cpp's mill_removal click lists every MillRemovalTargetLegal permanent on both sides); the
    # kicked Bloodchief's Thirst is a main_phase plan variant (kicker_cost). Consuming Vapors: the target player is
    # the players-only `target` click and our victim the `sacrifice` click (ResolveTargetPlayerSacrificeCreature);
    # its rebound recast at the next upkeep is the `free_cast` prompt "(rebound)" (CastOffSuspend).
    "destroy_target": ("target", truthy),
    "cast_target_player_sacrifices_creature": ("sacrifice", truthy),
    "rebound": ("free_cast", truthy),
    # Donate cluster (2026-12-09): Donate's target player is the players-only `target` click at apply_one's
    # resolution and its permanent the `target` (g_play_loyalty_chooser) pick inside ResolveDonate; Illusions'
    # cumulative upkeep rides the `echo` pay/decline prompt (asked only when paying is affordable); Innocent Blood's
    # own victim is the `sacrifice` click (the Fleshbag resolver); Puca's Mischief's upkeep exchange is the
    # `free_cast` "exchange?" prompt then two `target` picks (PerformUpkeepExchange).
    "donate_own_permanent": ("target", truthy),
    "cumulative_upkeep_cost": ("echo", present),
    "spell_each_player_sacrifice_creature": ("sacrifice", truthy),
    "upkeep_exchange_control_nonland": ("free_cast", truthy),
    "counters_target_spell_to_graveyard": ("main_phase", truthy),
    "self_bounce_cost": ("main_phase", present),
    "surgical_extraction": ("main_phase", truthy),
    "champion_merfolk": ("champion", truthy),
    "combat_damage_sac_merfolk_extra_turn": ("sacrifice", truthy),
    # Temporal Mastery: the first drawn card each turn can be revealed and
    # cast immediately for its miracle cost. The hand-zone paid-cast prompt
    # uses the shared optional-cast protocol at the draw event.
    "miracle_cost":         ("free_cast",            present),
    "xenagos_combat_pump": ("target", truthy),
    "karametra_cast_land_search": ("tutor_etb", truthy),
    "cycling_search_subtype": ("tutor_etb", truthy),  # Generous Ent: live Forest pick at cycling resolution
    "athreos_shroud": ("target", truthy),
    "keranos_first_draw":   ("target",             truthy),
    "klothys_first_main":   ("tutor_etb",          truthy),
    # Wild Pair B3 (2026-12-25). Wild Pair's "may search" is the tutor dialog at each trigger's resolution
    # (g_play_tutor_chooser in ResolveWildPairTriggers: the distinct same-total names plus fail-to-find; the Garruk
    # emblem shape). Phyrexian Dreadnought's "sacrifice it unless ..." is the `sacrifice` board click once per victim
    # (ResolveSacUnlessTotalPowerEtb; clicking the Dreadnought itself sacrifices it; the devour shape, USER board-pick
    # rule). Provisional classification; collect the Stage-6 user sign-off without blocking.
    "cast_creature_enter_tutor_same_total_pt": ("tutor_etb", truthy),
    "etb_sacrifice_unless_sac_total_power": ("sacrifice", positive),
    # Shrines (2026-12-27): Infinite Rage's target per trigger copy; Sanctum of All's put (zone / name / decline) per
    # upkeep; Calm Waters' "may draw X" (its discard is added below).
    "upkeep_shrine_damage":   ("target",    truthy),
    "upkeep_shrine_tutor":    ("tutor_etb", truthy),
    "first_main_shrine_loot": ("dig",       truthy),
    # Sanctum of Shattered Heights: one activation on the menu; the target (`target`) and the discard are asked as it resolves.
    "discard_damage_cost":    ("target",    truthy),
    "targeting":             ("target",               real_target),
    "aura_can_target_opponent_creature": ("target", truthy),  # Keen Sense: choose either player's creature as Aura host.
    "spectacle_cost":        ("target",               truthy),   # cast post-combat, still targets
    # Needle Drop (2026-11-17): "any target that was dealt damage this turn" -- the `target` decision over
    # the FILTERED cast-time list (FixedBurnCandidates); cast post-combat like spectacle.
    "target_dealt_damage_this_turn": ("target",       truthy),
    "damage_divided":        ("divide",               truthy),
    # Fury (LandfallElementals, 2026-10-18): "4 damage divided as you choose among any number of target
    # creatures and/or planeswalkers" -- the `divide` decision with a creatures-only legal set and
    # allow_none (an all-zero reply = no targets), asked from the shared ETB resolver.
    "etb_damage_divided_creatures": ("divide",        positive),
    # Forgotten Ancient (Green Stompy, 2026-12-20): the upkeep "move any number of +1/+1 counters from this creature
    # onto other creatures" -- the `divide` decision (the Ancient first = kept), asked from the shared upkeep resolver.
    "upkeep_move_self_plus_counters": ("divide",      truthy),
    "etb_scry":              ("scry",                 positive),
    "cast_scry":             ("scry",                 positive),
    "ring_tempt_other_bearer_scry": ("scry",           positive),
    "etb_ring_tempts":       ("sacrifice",             positive),
    "cast_reorder_target_player": ("target",          truthy),
    "ritual_float_any_combination": ("choose_color",  truthy),
    "etb_surveil":           ("surveil",              positive),
    # Galadriel of Lothlorien (2026-10-17): "you may reveal the top card ... if a land, put it onto the
    # battlefield tapped" -- asked as `dig` "(galadriel reveal)" when the top is a land (FireScryWatchers).
    "scry_reveal_land_to_battlefield": ("dig",        truthy),
    # Risen Reef (2026-10-18): "If it's a land card, you may put it onto the battlefield tapped. If you
    # don't ..., put it into your hand" -- asked as `dig` "(look-top land)" when the top is a land
    # (ResolveOneLookTop), and, with an entering top-tutor (Flamekin Harbinger), the CR 603.3b order
    # as `dig` "(trigger order)" (ResolveLookTopGroup).
    "enters_look_top_land_or_hand": ("dig",           truthy),
    "attack_nontoken_pay_token_cost": ("dig",       truthy),   # Militia's Pride: pay or decline for each nontoken attacker
    "cast_subtype_pay_token_cost": ("dig",          truthy),   # Emperor Mihail II: pay {1} or decline on each Merfolk cast trigger
    # Ilharg, the Raze-Boar (Boars I5b): "When Ilharg dies ..., you may put it into its owner's library third from
    # the top" -- asked as a `dig` yes/no "(dies to library)" (ResolveDiesToLibraryPosition).
    "dies_to_library_position": ("dig",             positive),
    # Guilty Conscience (Stuffy Doll step 9e, 2026-11-18): its trigger has no choice ('that creature'; the host is
    # is_aura's enchant-target variant), but a creature it enchants may stay home -- the `dig` yes/no
    # "(may attack)" at the attack declaration (Combat.cpp AskHumanAttackHolds), asked for the creatures the deck's
    # provider names under DecisionProvider::MayDeclineAttack (Stuffy: GC'd and not indestructible).
    # Step 9f (2026-11-18): the ORDER of one damage event's simultaneous triggers is the same `dig` chooser,
    # "(reflection order)" (dmgrx::OrderSimultaneousTriggers), asked only where the order can change the outcome --
    # in practice a GC-enchanted reflector in the event (no GC: the F2 folds make every trigger face-only or the
    # canonical order provably inert; see design 4.7). Mapped here, on the card whose presence makes it reachable.
    "aura_host_damage_back": ("dig",                truthy),
    "cast_reorder":          ("reorder",              positive),
    # Dimir Machinations (Blood Sun step 5): "Look at the top three cards of target player's library. Exile any number
    # of those cards, then put the rest back in any order." -- the `exile_reorder` look decision (LookTopExileReorder,
    # LookKind::ExileThenReorder, the `surveil` shape with destination exile); its target player is the board-click
    # `target` (players only) at cast time.
    "look_top_target_player_exile_reorder": ("exile_reorder", positive),
    # Brainstorm (2026-10-17): "then put two cards from your hand on top of your library in any order"
    # -- reuses the `dig` chooser, asked twice at resolution ("(put back: top)", "(put back: second)")
    # by the shared ResolvePutBackFromHand (SpellEffects.h); the autonomous engine searches it
    # (Plan::putback_choice).
    "put_back_from_hand":    ("dig",                  positive),
    # Dig Through Time (Donate 2026-12-09): "Look at the top seven ... Put two of them into your hand" -- the shared
    # `dig` chooser asked once per card taken ("(take 1 of 2)", "(take 2 of 2)"; ResolveLookTakeN).
    "dig_take":              ("dig",                  positive),
    # Myojin's free divinity-counter activation is a main-phase board action; the shared
    # dragon multi-pick asks WHICH hand creatures to put (including an empty set).
    "divinity_counter_cost_put_creature_cards_from_hand": ("dragon", truthy),
    # Grozoth's {4} unlock is chosen as a board activation in the main-phase plan list.
    "self_lose_defender_cost": ("main_phase", present),
    "post_draw_discard":     ("discard",              positive),
    # Last Stand (2026-12-24): the creature target (either side, the board click at resolution -- the Path shape) and
    # the "draw N, then discard that many" set (the shared `discard` chooser, one card at a time).
    "per_land_type_damage_target_creature_subtype": ("target", truthy),
    "per_land_type_loot_subtype": ("discard", truthy),
    # Mind Sludge (Last Stand, 2026-12-24): the "target player" board click (the Hymn / Thoughtseize shape); at
    # ourselves the N cards are the shared `discard` chooser, one card at a time.
    "discard_target_player_per_land_subtype": ("target", truthy),
    # Global Ruin (Last Stand, 2026-12-24): one `keep_land` board click per basic type with 2+ candidate lands.
    "each_player_keeps_one_land_per_basic_type": ("keep_land", truthy),
    # Bring to Light (Last Stand group C, 2026-12-24): the search is the `tutor` dialog (added in expected_for_card),
    # then the "you may cast it" is the `free_cast` dialog (source "Bring to Light"), both asked at apply_one's
    # resolution (PerformTutorExileForFreeCast + the free-cast chooser).
    "tutor_exile_may_cast_free": ("free_cast", truthy),
    "tap_post_draw_discard": ("discard",            positive),
    "threshold_loot_cost":   ("main_phase",           truthy),
    # Flinthoof Boar (Boars I1): "{R}: This creature gains haste until end of turn" is a searched main-phase plan
    # action (Action::Kind::ActivatePump mode 6, `act=Flinthoof Boar`), surfaced in the main_phase plan list
    # (DECISIONS.md row). Its BOARD_ACTIVATIONS row covers the board verb; this is the decision-manifest row.
    "self_haste_cost":       ("main_phase",           truthy),
    "etb_dig_count":         ("dig",                  positive),
    "upkeep_adds_charge":    ("vial_charge",          truthy),
    "retrace":               ("retrace_discard",      truthy),
    # Lurrus of the Dream-Den (2026-11-10): WHICH graveyard permanent to cast under the once-each-turn
    # permission is a main_phase plan choice -- one CastFromGraveyard action per legal graveyard name
    # (the state JSON's `gycast_gy`, clickable graveyard thumbnails, the `gycast=` verb). No
    # resolution-time prompt: the cast's own choices (Hawk's search, a Jitte equip) are the card's.
    "gy_cast_permanent_max_mv": ("main_phase",        positive),
    "flashback_cost":         ("main_phase",           truthy),
    "dredge":                 ("dredge",               positive),
    "return_up_to_gy_lands": ("main_phase",           positive),
    # ---- Giants (2026-09-22) ----
    # Tectonic Giant's "choose one" attack trigger -> the NEW `attack_mode` decision type
    # (chooser g_play_attack_mode_chooser in ApplyAttackModalTriggers, emitter
    # WriteAttackModeDecisionJson, GUI attackModePanelHtml). The MODE is also a searched plan
    # axis (Plan::tectonic_mode_choice) for the autonomous engine.
    "attack_trigger_modal":  ("attack_mode",          truthy),
    # ---- AccomplishedAlchemist (2026-10-18) ----
    # Trufflesnout's modal ENTER trigger ("choose one -- +1/+1 counter; or gain 4 life") REUSES the
    # attack_mode type (generalised: the emitter adds "trigger":"etb" and the card's own option texts;
    # Tectonic Giant's payload is byte-identical). Chooser g_play_attack_mode_chooser, called from
    # FireOwnEtbTriggers (shared). The mode is ALSO a searched cast axis (the ETB CHOICE AXIS) for the
    # autonomous engine; human play gets no mode variants, so the unpinned cast asks.
    "etb_modal_self_counters": ("attack_mode",        positive),
    # ---- Hydras (2026-11-11) ----
    # Voracious Hydra's modal ENTER trigger ("double its +1/+1 counters" or "fight target creature you don't
    # control") REUSES attack_mode with "trigger":"etb" (WriteAttackModeDecisionJson's Voracious branch),
    # asked from FireOwnEtbTriggers only when a fight target exists; the fight TARGET then rides the shared
    # `target` board click (g_play_loyalty_chooser). Autonomous play searches both (one cast variant per
    # admitted target, pinned on tutor_target); HydrasProvider admits none (proof at EtbFightTargets).
    "etb_modal_double_self_counters": ("attack_mode", truthy),
    # ---- Beasts C (2026-11-21) ----
    # Elder Gargaroth's "whenever this creature attacks or blocks, choose one -- 3/3 Beast token / gain 3 life /
    # draw a card" REUSES attack_mode, widened to THREE options (WriteAttackModeDecisionJson's Gargaroth branch;
    # the chooser accepts 0..2 for an attack_choose_one source). Asked from ApplyAttackChooseOneTriggers (shared
    # executor + rollout combat) over the FULL legal menu; autonomous play searches the mode per trigger ordinal
    # (Plan::attack_choose_mode_choice), the provider folding the life mode away when nothing reads our life.
    "attack_choose_one":     ("attack_mode",          truthy),
    # ---- Beasts D (2026-11-21) ----
    # Garruk's Harbinger's "whenever this creature deals combat damage to a player ..., look at that many cards ...
    # you may reveal a creature card or Garruk planeswalker card ... put it into your hand" REUSES `dig`: the shared
    # PerformLookTakeDig asks g_play_dig_chooser (source "Garruk's Harbinger (combat damage dig)") with decline (-1)
    # = the printed "may". Fired by FireCombatDamageDig in both damage-step shapes of the shared combat core;
    # autonomous play searches the pick (Plan::combat_dig_choice, a rank pin; the axis is skipped in human play).
    "combat_damage_dig_per_damage": ("dig",               positive),
    # ---- Beasts G (2026-11-22) ----
    # Bloated Contaminator's "whenever this creature deals combat damage to a player, proliferate" REUSES the generic
    # `dragon` multi-pick (source "<name> (proliferate) -- choose any number of (k: name: counters; ...)"): every
    # counter-bearing permanent AND player (a player is a candidate card numbered < 0, rendered as a tile), the pinned
    # subset or the dominant default preselected, an EMPTY reply stands. Fired by FireCombatDamageProliferate in both
    # damage-step shapes of the shared combat core; autonomous play ranks the subset menu (the proliferate half of
    # Plan::combat_dig_choice), collapsed by the root provider when every kind is proven beneficial.
    "combat_damage_self_proliferate": ("dragon",            truthy),
    "etb_modal_fight_opp_creature":   ("target",      truthy),
    # ---- SelesnyaLifegain (2026-09-30) ----
    # Nykthos Paragon's "you MAY put that many +1/+1 counters on each creature you control. Do this
    # only once each turn" -> the NEW `lifegain_counters` decision type (chooser
    # g_play_lifegain_counters_chooser in the shared FireLifegainWatchers, emitter
    # WriteLifegainCountersDecisionJson, GUI lifegainCountersPanelHtml). It keys on the ONCE-EACH-TURN
    # param, not on the counter param, because that restriction is what makes the "may" a real
    # choice: declining does NOT consume the use, so banking the wave for a bigger gain later in the
    # same turn is a line. Reply = how many unused copies to spend (0 = decline).
    "lifegain_counters_once_each_turn": ("lifegain_counters", truthy),
    # Mode B's "choose one of them" reuses the existing dig chooser.
    "attack_trigger_impulse_exile": ("dig",           positive),
    # Surtland Flinger's "you may sacrifice another creature" reuses the existing `sacrifice`
    # board-click type (g_play_sacrifice_chooser), with a negative reply as the DECLINE.
    "attack_sac_fling":      ("sacrifice",            truthy),
    # ---- BreachingDragonstorm (real-stack cascade family, 2026-09-03) -----------------------
    # Cascade's "you may cast it" now SURFACES as a `free_cast` decision at the cascade
    # trigger's resolution (EffectHandler::ResolveCascadeTrigger -> g_play_free_cast_chooser,
    # source "<card> (cascade)"). The hit itself is rules-forced (first nonland with lesser MV),
    # so the may-cast is the only choice.
    "cascade_max_mv":        ("free_cast",            positive),
    # Breaching Dragonstorm's enter trigger: may free-cast the found nonland (mv <= cap) or
    # bank it to hand -- same `free_cast` decision shape at ResolveEtbExileFreeCast.
    "etb_exile_until_nonland": ("free_cast",          truthy),
    # Creative Technique's payload: may free-cast the revealed nonland (else it stays exiled).
    "shuffle_reveal_freecast": ("free_cast",          truthy),
    # Creative Technique's demonstrate: its own yes/no type (WriteDemonstrateDecisionJson /
    # demonstratePanelHtml).
    "demonstrate":           ("demonstrate",          truthy),
    # Sakashima's Protege: WHICH this-turn entrant to copy is a main_phase plan-variant
    # sub-decision (one variant per battlefield entrant + decline, enchant_target reused --
    # blink/trick precedent); a cascade-flipped Protege additionally asks via the board-click
    # `target` chooser at resolution (ChooseCopyEntrantIndex).
    "enter_as_copy_of_entrant": ("main_phase",        truthy),
    "enter_as_copy_of_creature": ("main_phase",       truthy),
    # CIPHER (2026-12-24): the encode host, Stolen Identity's copy target and Hands of Binding's creature are board-click
    # `target` prompts over the engine's own legal list (CipherPrompt, SpellEffects.h). Hidden Strings' two permanents
    # use the same prompt (its shared etb_untap_lands param is classified below for the ETB untappers).
    "cipher": ("target",                                truthy),
    "copy_token_target_artifact_creature": ("target",   truthy),
    "tap_freeze_opponent_creature": ("target",          truthy),
    "bounce_opponent_nonland_permanent": ("target",     truthy),
    "bounce_target_permanent":          ("target",     truthy),
    "bounce_target_spell":     ("target",               truthy),  # Sink: spell and permanent options share one target chooser
    "kicked_etb_target_land_island": ("main_phase",     truthy),
    "land_aura_can_target_opponent": ("main_phase",     truthy),
    "reveal_subtype_or_pay": ("main_phase",             truthy),
    "kicker_cost": ("main_phase",                        truthy),
    # ---- Elves (2026-11-26) ----
    # Joraga Warcaller's multikicker / Galadhrim Brigade's squad: the kick COUNT K is a main_phase plan VARIANT
    # (Action::kick_count, one per K = 0..kmax; human play is never pruned) and the GUI cycles K on the kicker
    # toggle (linebuild.js toggleKicker, the "[k/kmax kicks]" badge).
    "multikicker_cost": ("main_phase",                   truthy),
    "squad_cost": ("main_phase",                         truthy),
    # Immaculate Magistrate's "{T}: N +1/+1 counters on target creature": the TapTargetPump target, picked on the
    # live battlefield through the board-click `target` at activation (a creature cast earlier in the line included).
    "tap_target_counters_per_subtype": ("target",        truthy),
    # Leaf-Crowned Visionary's "you may pay {G}. If you do, draw a card" on each Elf cast: Mihail's yes/no -- the
    # `dig` chooser "(Elf cast: pay {G} to draw a card)", offered only when the {G} is payable.
    "cast_subtype_pay_draw_cost": ("dig",                truthy),
    # Allosaurus Shepherd's "{4}{G}{G}: Elves base 5/5 until end of turn": whether / when to activate is a
    # main_phase board activation (generic act_label `act=`), no target.
    "team_base_pt_cost": ("main_phase",                  present),
    # WALLS (2026-12-01). Assault Formation's "{G}: Target creature with defender can attack this turn as though it
    # didn't have defender": the activation COUNT is a main_phase plan line; WHICH creature is the loyalty-target
    # `target` prompt over every creature with defender and no shroud (the Heliod precedent, heuristic preselected).
    "defender_attack_grant_cost": ("target",            truthy),
    # Tree of Redemption's "{T}: Exchange your life total with this creature's toughness": whether / when is a
    # main_phase board activation (generic act_label `act=`), no target.
    "tap_exchange_life_toughness": ("main_phase",        truthy),
    # Spellskite (Morph INT-1): the redirect is a searched plan VARIANT of a solo-target trick cast
    # (Action::trick_redirect, verb "redirect"), and its {U/P} mana-vs-2-life choice is the phyrexian
    # twin -- both ride main_phase plan variants.
    "redirects_spell_target_to_self": ("main_phase",     truthy),
    # Morph INT-2: the face-down cast (Action::face_down 1, and 2 = turned face up at once) is a main_phase
    # plan VARIANT of the hand cast, and the main-phase turn-face-up is a plan verb ("face_up", position
    # "first" / "after casts"). The END-OF-TURN flip at the OPPONENT'S end step is the `face_up` decision
    # (g_play_face_up_chooser, PerformOpponentEndStepFaceUp) -- added for both keys in expected_for_card below,
    # since a param maps to one manifest type here.
    "morph_cost": ("main_phase",                         truthy),
    "megamorph_cost": ("main_phase",                     truthy),
    # Den Protector's "return target card from your graveyard to your hand": the searched pin in the
    # autonomous search; a human gets the dig chooser at resolution (ResolveEtbReturnGyToHand).
    "turned_face_up_return_gy_to_hand": ("dig",          truthy),
    "awaken_cost": ("main_phase",                        truthy),  # normal/awaken and each legal land are separate plans
    "expropriate_vote": ("main_phase",                   truthy),  # own vote and opponent-money permanent are separate plans
    "has_replicate":              ("replicate",       truthy),   # Hatchery Sliver's own replicate
    "grants_replicate_to_subtypes": ("replicate",     truthy),   # + grants it to Sliver spells
    "etb_bounce_land":       ("bounce",               truthy),
    "sacrifice_land":        ("sacrifice",            truthy),
    "sacrifice_mountains_alternative": ("sacrifice", truthy),
    "buyback_sacrifice_islands": ("sacrifice", truthy),
    "buyback_cost": ("main_phase", truthy),
    "chain_lightning_copy": ("free_cast", truthy),
    "incinerator_damage_trigger": ("target", truthy),
    # Damage reflection (Boros Reckoner "any target", Screaming Nemesis "any other target", Spiteful Sliver
    # "target player"): the trigger's target is a `target` decision at resolution (dmgrx::ResolveTrig ->
    # g_play_target_chooser). Mogg Maniac's "target opponent" is a forced singleton, never prompted.
    # Stuffy Doll's "chosen_player" is a FIXED recipient (never prompted at resolution); its as-enters
    # "choose a player" is the players-only `target` prompt keyed on etb_choose_player below.
    "reflect_dealt_damage": ("target", lambda v: bool(v) and v not in ("target_opponent", "chosen_player")),
    "etb_choose_player":    ("target", truthy),   # Stuffy Doll: dmgrx::EtbChoosePlayer -> choose_player prompt
    # Spiteful Sliver's GRANTED reflection ("Sliver creatures you control have 'whenever this creature is
    # dealt damage, it deals that much damage to target player'"): the same `target` prompt at the same
    # resolver, once per instance, for whichever Sliver was dealt damage (dmgrx::t_viewer_reflection).
    "grants_reflect_to_subtype": ("target", lambda v: bool(v) and v not in ("target_opponent", "chosen_player")),
    # Stuffy Doll's "{T}: deals 1 damage to itself" (PermAbilityMode::SelfPing): a main_phase plan line,
    # verb selfping= (two copies in the list -- the taplife= reason).
    "self_ping_damage":     ("main_phase", positive),
    # Nomads / Shaman en-Kor's {0} shields (dmgrx::AddShieldRider): the allocation of our sweeper's damage to
    # the en-Kor among it and our other creatures -- the `divide` prompt at the sweep (dmgrx::t_viewer_shield).
    "redirect_shield_cost": ("divide",     truthy),
    # Shaman en-Kor's {1}{W} source pull (dmgrx::AddPullRider): which creatures (either side) our sweeper's damage is
    # pulled from onto the Shaman, up to what the mana affords -- a `target` prompt at the sweep (dmgrx::t_viewer_pull).
    # Step 9f: asked ONCE per damage chain (a decline stands for the chain; the extra `pull_ask_again` option re-asks
    # at the chain's next event), so a Doll + Guilty Conscience loop no longer asks at every loop step.
    "redirect_pull_cost":   ("target",     truthy),
    "expressive_iteration":  ("expressive_iteration", truthy),
    # "pay a cost, or the land enters tapped" -- shock lands (pay life) + reveal lands (Frostboil
    # Snarl, reveal a matching land). One shared `land_entry` binary modal. SURFACED, but repetitive:
    # default-OFF in the viewer options menu (let-AI-decide), per the user 2026-07-17.
    "etb_pay_life_to_untap":      ("land_entry",       positive),  # shock land: pay N life to untap
    "etb_untap_reveal_subtypes":  ("land_entry",       truthy),    # reveal land (Frostboil Snarl)
    # plan-variant sub-decisions -- surfaced inside the main_phase plan list, not their own
    # type. Verified by "does the deck offer >1 plan variant", not a distinct decision type;
    # listed here so the self-guard treats them as MAPPED (not unknown choice params).
    # Stroke of Genius "TARGET PLAYER draws X" (2026-10-18): WHO draws is a searched plan-variant axis
    # (Action::draw_target, self / opponent) alongside X, labelled "-> you draw" / "-> opponent draws"
    # in the main_phase plan list. No resolution-time prompt for the TARGET: it decides the cast's
    # lethality, so it is chosen with the plan. X itself is the `x_value` decision at the cast since
    # 2026-10-19 (keyed on template draw_x in expected_for_card, below).
    "draw_target_player":    ("main_phase",           truthy),
    "tutor_to_hand":         ("main_phase",           truthy),
    "tutor_to_top":          ("main_phase",           truthy),
    # Long-Term Plans ("search your library for a card, then shuffle and put that card third from the
    # top"): the same searched tutor target (Plan::tutor_choice / tutor_target plan variants); in human
    # play an instant tutor re-asks at resolution (HumanPlayDefersTutorTarget -> the `tutor` chooser).
    "tutor_library_position": ("main_phase",          positive),
    # "You MAY search" (Giant Harbinger). This is a real decision, not inert: TurnSolver.cpp
    # emits an extra DECLINE plan variant (`v.tutor_choice = kTutorDeclineChoice`) alongside the
    # per-target variants, so it rides the same main_phase plan list as the tutor pick it
    # belongs to. The human path could already decline (TutorAskResult::Declined); this param is
    # what let the SEARCH decline too, so both sides now express the same choice.
    "tutor_optional":        ("main_phase",           truthy),
    # Zada/Mirrorwing solo-target trick: WHICH creature the trick targets is a plan-variant
    # sub-decision (an `enchant`-kind choose sub, one main_phase variant per legal target incl.
    # same-plan hand creatures; Action::enchant_target reused). Twinflame's strive extra-target
    # COUNT likewise (a `strive` sub on soulfire_own_targets). Not their own decision types.
    "solo_target_trick":     ("main_phase",           truthy),
    "strive_cost":           ("main_phase",           truthy),
    # Copy magnet (Zada / Mirrorwing Dragon): creates no interactive choice of its own -- the copy
    # fan-out and its resolution order are deterministic engine rules (disclosed 6a); the CHOICE
    # (whether the trick targets the magnet) lives on the trick's target sub above.
    "copies_solo_targeted_spells": ("main_phase",     truthy),
    # Dragonstorm: WHICH Dragons to put onto the battlefield -- a real multi-pick decision (the human
    # picks the subset; the engine keeps the rule's play order). Surfaces as its own `dragon` type
    # (WriteDragonDecisionJson / dragonPanelHtml). Was `main_phase` while the selection was search-only.
    "tutor_to_battlefield":  ("dragon",               truthy),
    # Genesis Wave: "you may put ANY NUMBER of permanent cards with mana value X or less from among
    # them onto the battlefield". Reuses the generic multi-pick `dragon` type (the Bilbo precedent)
    # from PerformGenesisWave; candidates = the already-legal revealed permanents, max_puts =
    # candidates.size() (no cap), ai_set = DecisionProvider::GenesisWavePutPicks, and an EMPTY reply
    # STANDS (put nothing). The value of X is a separate `main_phase` plan variant -- the {X}
    # enumeration branch emits every legal X 0..max under HumanPlayActive().
    "reveal_x_put_permanents": ("dragon",             truthy),
    # Diabolic Revelation (Blood Sun step 6): "Search your library for up to X cards, put those cards into your
    # hand". X is a `main_phase` plan variant (every legal X 0..max under HumanPlayActive(), the Genesis Wave shape);
    # the cards are the generic multi-pick `dragon` from PerformTutorPackageToHand (candidates = every library copy,
    # max_puts = X, the autonomous package preselected; fewer allowed).
    "tutor_up_to_x":         ("dragon",               truthy),
    # ---- Shades (2026-12-14) ----
    # Crypt Ghast's extort: "you may pay {W/B}" per trigger on each spell cast -- Mihail / Visionary's yes/no, the
    # `dig` chooser "(extort: pay {W/B} to drain 1)" (ResolveExtortTrigger), offered only when the {W/B} is payable.
    "extort":                ("dig",                  truthy),
    # Increasing Ambition cast from a graveyard: "search your library for two cards" -- the generic multi-pick
    # `dragon` (PerformTutorCountFromGraveyard; candidates = every library copy, max_puts = min(2, library), the
    # autonomous pair preselected, a short pick topped up from it). The hand cast is the ordinary tutor_to_hand row.
    "tutor_count_from_graveyard": ("dragon",          truthy),
    # Replenish is mandatory for every non-Aura enchantment. When an Aura is
    # present, choosing its legal host reuses the generic board-click target
    # chooser at the simultaneous-entry resolution site.
    "replenish_enchantments": ("target",               truthy),
    "team_pump_mainphase": ("main_phase",               truthy),
    "fetch_land_types":      ("main_phase",           truthy),
    # Resplendent Angel's "{3}{W}{W}{W}: +2/+2 and gains lifelink": routed OUT of the greedy combat
    # firebreathing converter and INTO a searched main-phase Action::Kind::ActivatePump (mode 3), so
    # whether/how many times to activate is a real plan choice the human picks among -- exactly like
    # Burning-Fist Minotaur's discard rider and Sethron's team pump.
    "firebreathing_grants_lifelink": ("main_phase",           truthy),
    # ---- EldraziDisplacerFlicker (flicker combo) --------------------------------------------
    # Blink ("{cost}: Exile another target creature, then return it"). TWO choices, both
    # plan-variant sub-decisions on main_phase exactly like tutor/X/soulfire-count: WHICH creature
    # (Action::sac_victim_id, one variant per legal target -- opened to EVERY creature under human
    # play, the provider narrows only the autonomous search) and HOW MANY times (Action::chosen_x,
    # rendered by the existing "activations" sub, "x2"). Not their own decision type.
    "blink_cost":            ("main_phase",           truthy),
    # ---- Melira Pod (2026-09-04) ------------------------------------------------------------
    # Birthing Pod: WHICH creature to sacrifice AND WHICH MV+1 creature to fetch are both
    # plan-variant sub-decisions (Action::ActivatePod, one main_phase variant per (victim, fetch)
    # pair + the "(no fetch)" decline; SummarizePlan labels both by name).
    "pod_mv_delta":          ("main_phase",           truthy),
    # Chord of Calling: X, the fetch target and the convoke tap counts all ride the CastFromHand
    # plan-variant axis (one variant per (target, X=MV) x convoke arm; #X#T#C signature keys).
    "convoke":               ("main_phase",           truthy),
    "counter_target_spell_mv_x": ("main_phase", truthy),
    # Scavenging Ooze: WHICH graveyard card to exile (and how many activations) are independent
    # main_phase plan actions, one per distinct graveyard name (Action::GraveyardExileGrow).
    "gy_exile_grow_cost":    ("main_phase",           truthy),
    "gy_exile_creature_zombie_cost": ("main_phase", truthy),  # Cemetery Reaper: target graveyard creature is a plan action
    "gy_self_cast_requires_control_subtype": ("main_phase", truthy),  # Gravecrawler: graveyard cast is a plan action
    "gy_self_return_battlefield_cost": ("main_phase", truthy),  # Dread Wanderer: graveyard activation is a plan action
    "grants_tap_mill_toughness": ("main_phase", truthy),
    "pharika_exile_cost":   ("main_phase",           truthy),
    "bronze_put_cost":      ("main_phase",           truthy),
    "kruphix_banks_mana":   ("main_phase",           truthy),
    "tap_graveyard_exile_damage": ("gy_return_one", positive),
    # Felidar Guardian: WHICH permanent to flicker (+ decline) rides the CastFromHand chosen_x
    # plan-variant axis on a cast; a PUT entry (Pod/Chord/Reveillark) surfaces its own `flicker`
    # board-pick chooser (g_play_flicker_chooser in FireOwnEtbTriggers' blink block, reply -1 =
    # decline) wired 2026-09-05. Default = the provider's FlickerTarget pick.
    "etb_blink_permanent":   ("flicker",              truthy),
    "lens_imprint_land":     ("flicker",              truthy),
    # Teleportation Circle / Soulherder / Thassa, Deep-Dwelling (Flicker 2026-12-18): the end-step blink target or
    # decline, asked by the SHARED resolver PerformEndStepBlinks (both end-step sites) through g_play_flicker_chooser
    # with every legal target, -1 = decline; the JSON carries optional:true so the GUI asks even with one target.
    # Since 2026-12-20 (Flicker items 13, 10/15) every target is asked UP FRONT, then -- when two or more different
    # beginning-of-end-step triggers will do something -- their ORDER as `dig` "(end-step trigger order)"
    # (core/EndStepHuman.h, every kind: ENDSTEP_TRIGGER_PARAMS). That second prompt is state-gated: it is attributed in
    # expected_for_card and soft-gated in STATE_GATED_TYPES; coverage is test/unit/test_endstep_human.cpp.
    "endstep_blink_target":  ("flicker",              truthy),
    "pyromancer_ascension": ("free_cast", truthy),  # quest counter and optional spell copy use the free-cast chooser
    "scepter_imprint_instant": ("free_cast", truthy),  # ETB imprint uses the free-cast chooser
    "anvil_imprint_nonland": ("free_cast", truthy),
    "scepter_cast_cost": ("main_phase", present),  # {2}, {T} activation appears in the plan menu
    # Mosswort Bridge: the hideaway pick is the `dig` frame (PerformHideaway, mandatory); the {G},{T} free play is a
    # main_phase plan activation (a free Aura's host then asks attach_host at resolution).
    "hideaway_count": ("dig", positive),
    "hideaway_play_cost": ("main_phase", present),
    # Kitesail Larcenist: the OWN-side Treasure target on a cast rides the CastFromHand chosen_x
    # plan-variant axis (+ "none", + the human-only choose-on-resolution variant); the OPPONENT
    # side (always) and the own side on an Aether Vial put surface the `treasurify` board-pick
    # chooser (g_play_treasurify_chooser in FireOwnEtbTriggers, reply -1 = none), wired 2026-09-26.
    "etb_treasurify_each_player": ("treasurify",      truthy),
    "etb_each_player_sacrifice_creature": ("sacrifice", truthy),  # Fleshbag: board-click victim choice
    # Ranger of Eos: the up-to-two pick surfaces through the existing sac_tutor multi-pick
    # chooser at resolution (PerformEtbTutorToHandMulti), on the cast and the put path alike.
    "etb_tutor_hand_count":  ("sac_tutor",            positive),
    "tutor_top_count":       ("sac_tutor",            lambda v: isinstance(v, int) and v > 1),
    "tooth_and_nail":        ("sac_tutor",            truthy),
    "finale_of_devastation": ("sac_tutor",            truthy),
    # Reveillark: WHICH up-to-two power<=2 creatures return -- its own `revive` multi-pick
    # chooser (g_play_revive_chooser in PerformReturnFromGraveyardToBattlefield, the sac_tutor
    # reply shape) wired 2026-09-05; fires on EVERY LTB path (sac costs, flickers, evoke).
    # Default = the provider's ReviveCandidates pick (missing combo pieces first).
    "ltb_return_creatures":  ("revive",               positive),
    # Abiding Grace (LifegainHeliodCombo, 2026-10-27): the end-step "choose one" -- gain 1 life OR
    # return an MV-1 creature card -- asked as ONE `gy_return_one` pick (a graveyard card image, or
    # the alt_text button) at the shared PerformEndStepAbidingGrace; only when a return is legal.
    # Emeria, the Sky Ruin shares the type (alt_text "Return nothing"). MV 0 is a real value here,
    # so the gate is ">= 0", not positive.
    "endstep_modal_reanimate_mv": ("gy_return_one",   lambda v: isinstance(v, int) and v >= 0),
    # Emeria, the Sky Ruin (LifegainHeliodCombo, 2026-10-27): the upkeep "you may return target creature
    # card" -- the same `gy_return_one` pick (a graveyard card image, or the "Return nothing" alt button)
    # at the shared PerformUpkeepGyReanimate; asked only when the intervening if holds and a target exists.
    "upkeep_gy_reanimate":   ("gy_return_one",        truthy),
    # Squee, Goblin Nabob / Master of Death (Recursion 2026-12-25): the upkeep "you may return this card" (Master: "you
    # may pay 1 life") -- the same `gy_return_one` pick at the shared PerformUpkeepSelfReturn (alt "Leave it" /
    # "Don't pay 1 life"). Krovikan Horror's end-step may uses the same pick at PerformEndStepHorrorReturns.
    "upkeep_return_self_gy_to_hand": ("gy_return_one", truthy),
    # Curse of Misfortunes (Curses 2026-12-24): the upkeep "you may search for a Curse ... put it onto the battlefield
    # attached to that player" -- the `tutor` pick at the shared PerformUpkeepCurseTutor (every legal name; -1 declines).
    # The shared TutorChooser emitter is WriteTutorDecisionJson -> tutor_etb, including an upkeep.
    "upkeep_curse_tutor":    ("tutor_etb",            truthy),
    # Celes: WHICH cards to rummage away -- its own `rummage` multi-pick chooser
    # (g_play_rummage_chooser at the etb_discard_any_number resolution, the sac_tutor reply
    # shape over the whole hand; zero picks legal) wired 2026-09-05. Default = excess lands.
    "etb_discard_any_number": ("rummage",             truthy),
    # "{cost}, {T}: <effect>" permanent abilities and the Clue's sacrifice-to-draw. Each is an
    # Action::ActivatePermAbility in the turn's plan list, so choosing to activate (and which
    # source) is a main_phase plan pick -- the same shape as Mutavault's animate and Sliver Hive's
    # token ability, which were surfaced this way in 1ccbe95/772ff62.
    "tap_damage_cost":       ("main_phase",           truthy),
    "tap_investigate_cost":  ("main_phase",           truthy),
    "tap_draw_cost":         ("main_phase",           truthy),
    # Repeatable DRAIN sink (Essence Depleter "{1}{C}: target opponent loses 1", Scholar of Athreos
    # "{2}{B}: each opponent loses 1"): an ActivatePermAbility whose activation COUNT is a plan
    # variant (the drain count axis) -- a main_phase pick. No target choice (the single passive
    # opponent / every opposing head), no X, no mode.
    "drain_cost":            ("main_phase",           truthy),
    # SelesnyaLifegain (2026-09-30). Two more of the same family, both ActivatePermAbility board
    # activations that ride the main-phase LINE. Neither has a target, an X, a mode or a "may", so
    # there is nothing to choose AT RESOLUTION -- WHETHER (and which copy) is the whole decision.
    #   Blighted Steppe "{3}{W},{T},Sacrifice this land: gain 2 life for each creature you control"
    #   Wellwisher     "{T}: gain 1 life for each Elf on the battlefield"  (the ARMING key is the
    #                  subtype: tap_lifegain_cost is DERIVED by the loader, so it never appears in
    #                  cards.json and this gate would never see it)
    "sac_lifegain_per_creature_cost": ("main_phase",  truthy),
    "tap_lifegain_per_subtype":       ("main_phase",  truthy),
    # Snow deck (2026-09-06). The gated look-at-top (Scrying Sheets / Frost Augur): the
    # take-vs-decline surfaces via the shared dig chooser at the TapDraw resolution.
    "tap_draw_requires_top_supertype": ("dig",        truthy),
    # Marit Lage's Slumber: scry 1 per snow permanent entering -- the shared scry chooser.
    "snow_enter_scry":       ("scry",                 positive),
    # Rimefeather Owl: WHICH permanent gets the ice counter -- shared dig chooser (central
    # dialog over candidate permanents) at the IceCounter resolution.
    "ice_counter_cost":      ("dig",                  truthy),
    # CritterLifegain (2026-09-08): Heliod, Sun-Crowned. Both of its choices ride the loyalty-target
    # chooser (g_play_loyalty_chooser -> WriteTargetDecisionJson with a `loyalty` prompt), i.e. the
    # `target` board-click decision -- no new type.
    "lifegain_target_own_counter": ("target",          truthy),   # "put a +1/+1 counter on target creature or enchantment you control"
    "lifelink_grant_cost":   ("target",               truthy),   # "{1}{W}: Another target creature gains lifelink" (which creature)
    # LifegainHeliodCombo (2026-10-27): Walking Ballista. "Remove a +1/+1 counter: 1 damage to ANY target"
    # -- the target is asked at the ping's resolution through the shared `target` decision
    # (ResolveCounterPing -> g_play_target_chooser, CollectDamageTargets); the X of its {X}{X} is a
    # `main_phase` plan variant (chosen_x, every X 0..max), and the {4} counter is a main-phase activation.
    "remove_counter_ping_damage": ("target",          positive),
    # Creature Burn batch 2 (2026-11-20): Goblin Fireslinger / Cinder Pyromancer ("{T}: 1 damage to target player or
    # planeswalker") and Vulshok Sorcerer ("... any target"). Every ping -- the end-step sweep, Pyromancer's
    # response ping -- asks the shared board-click `target` decision through DealPermanentAbilityDamage
    # (players only for "target player or planeswalker", the full legal set for Vulshok). The Browbeat
    # pre-ping is a `main_phase` plan variant (Action::browbeat_flip).
    "tap_ping_damage":       ("target",               positive),
    "enters_with_x_plus_counters": ("main_phase",     truthy),
    "self_counter_cost":     ("main_phase",           truthy),
    "figure_two_cost":      ("main_phase",           truthy),
    "figure_four_cost":     ("main_phase",           truthy),
    "figure_eight_cost":    ("main_phase",           truthy),
    # SelesnyaLifegain screen (2026-10-22): Heroes' Reunion / Rest for the Weary, "TARGET PLAYER gains N
    # life". WHICH player is a real choice: the autonomous search branches over Action::player_target
    # (the opponent variant pruned by DecisionProvider::OffersLifegainOpponentTarget by default); a human
    # is asked at resolution over BOTH players through the shared `target` decision (ApplyCastLifegain ->
    # g_play_target_chooser, a `lifegain` prompt) -- no new type, the Path to Exile shape.
    "cast_lifegain_target_player": ("target",          truthy),
    # Kaldring: WHICH graveyard snow permanent is played -- one main_phase plan variant per
    # legal name (GYP# in the plan signature, gyplay= verb), the Haven convention.
    "gy_play_cost":          ("main_phase",           truthy),
    # Coldsteel Heart (2026-09-08): "As this enters, choose a color." An as-enters REPLACEMENT
    # effect (CR 614, no stack), so it is not a main_phase plan variant but its own decision at
    # resolution -- g_play_etb_color_chooser, decision type `choose_color`. Genuinely
    # consequential and IRREVERSIBLE: the colour is locked for the permanent's whole life, which
    # is exactly why the human is asked rather than handed the provider's heuristic silently.
    # USER 2026-09-08: "Coldsteel heart is also not asking for a colour. That is kind of an issue."
    "etb_choose_color":      ("choose_color",         truthy),
    "choose_type_on_enter":  ("choose_creature_type", truthy),
    # Herald's Horn / Urza's Incubator ("as this enters, choose a creature type") and Metallic Mimic /
    # Adaptive Automaton (Boars I1, 2026-11-13). The same as-enters shape as Coldsteel Heart: asked at the
    # universal enter cascade (FireEtbWatchers -> g_play_creature_type_chooser), decision type
    # `creature_type` (WriteCreatureTypeDecisionJson / creatureTypePanelHtml), the menu = every creature
    # type the deck's creatures carry. Autonomous play keeps the provider's pick (ChosenCreatureSubtypeId).
    "chooses_creature_type": ("creature_type",        truthy),
    "chosen_type_added_to_self": ("creature_type",    truthy),
    # Cavern of Souls (Clerics, 2026-12-02): "As this land enters, choose a creature type" -- the same `creature_type`
    # menu (ResolveCcoChosenType, at the land drop / put path / enter cascade), asked when some deck type is not an
    # identity (a mono-tribal list has nothing to choose and is not asked).
    "colored_creature_chosen_type": ("creature_type", truthy),
    # Herald's Horn's upkeep "you may reveal it and put it into your hand" (Boars I1): the shared `dig`
    # chooser "(upkeep reveal)", asked at the REAL upkeep only when the top is a creature of the chosen
    # type (PerformUpkeepHornReveal); 0 = take, -1 = leave it on top.
    "upkeep_look_top_chosen_type_to_hand": ("dig",    truthy),
    # Leaf-Crowned Elder asks a hidden-top look (free_cast operation kinship_look), then a
    # reveal (dig), then a free cast (free_cast). The manifest asserts the first/last type;
    # the targeted viewer repro checks all three prompts in order.
    "upkeep_kinship_free_play": ("free_cast", truthy),
    # Rick, Steadfast Leader (Soldiers, 2026-10-04): "As this enters, choose two abilities from among
    # first strike, vigilance, and lifelink." The Coldsteel Heart shape exactly -- an as-enters
    # REPLACEMENT decided at resolution (g_play_etb_keywords_chooser in FireOwnEtbTriggers), its own
    # decision type `choose_abilities` (WriteEtbKeywordsDecisionJson / chooseAbilitiesPanelHtml),
    # reply = an index into the enumerated pairs. Locked for the permanent's life.
    "etb_choose_keyword_count": ("choose_abilities",   positive),
    # Recruitment Officer: "{3}{W}: look at the top four ... you MAY reveal a creature card with mana
    # value 3 or less ... put it into your hand". WHETHER to activate is a main_phase board
    # activation (ActivatePermAbility/ActivatedDig); WHICH card (or none) is the shared `dig` chooser
    # at resolution (PerformLookTakeDig, the ETB-dig body).
    "activated_dig_cost":    ("dig",                  truthy),
    # Brutal Cathar: "whenever this creature enters or transforms into Brutal Cathar, exile target
    # creature an opponent controls until this creature leaves" -- the board-click `target` (the
    # loyalty-chooser shape the mandatory ETB destroys use), on the enter AND the transform route.
    "etb_or_transform_exile_opp_creature_until_leaves": ("target", truthy),
    # Oblivion Ring (Enchanted Evening, 2026-11-25): the MANDATORY both-sides ETB exile -- the same board-click
    # `target` (loyalty-chooser shape) over the full legal set.
    "etb_exile_nonland_until_leaves": ("target", truthy),
    # Fiend Hunter / Leonin Relic-Warder (Clerics, 2026-12-02): the OPTIONAL form of the same machinery is the dig
    # "(may exile until leaves)" modal (every legal target, -1 = exile nothing) -- not the mandatory board-click.
    "etb_exile_until_leaves_optional": ("dig", truthy),
    "sac_draw_cost":         ("main_phase",           truthy),
    # "Enchant land": WHICH land carries the aura is a real decision and rides the existing
    # enchant_target plan-variant axis (one main_phase variant per legal land host), opened to
    # every land under human play.
    "is_land_aura":          ("main_phase",           truthy),
    # ---- Minotaur ----
    # BESTOW (Gnarled Scarhide): casting it as an AURA instead of a creature is a real decision,
    # and so is WHICH creature the aura enchants. Both are surfaced as main_phase plan VARIANTS
    # (one bestow variant per legal host, sharing the hand index with the creature cast), exactly
    # like is_aura's enchant-target sub. Not its own decision type.
    "bestow_cost":           ("main_phase",           truthy),
    # ---- Fungus list revision: ADVENTURE (Brightcap Badger // Fungus Frolic, CR 715) ----
    # Exactly the bestow case above, and a REAL decision rather than a classification: casting the
    # {2}{G} instant for two Saprolings and casting the {3}{G} 3/4 are different spells sharing one
    # hand slot, and they are not interchangeable -- the adventure leaves the creature castable from
    # exile later, the hard cast spends the adventure forever. Surfaced as a main_phase plan VARIANT
    # (Action::adventure, emitted alongside the hard cast and sharing the hand index), with an
    # "adventure" verb on the wire so the choose dialog can tell the two apart by more than name.
    "adventure_face_name":   ("main_phase",           truthy),
    # Burning-Fist Minotaur "{1}{R}, Discard a card: +2/+0". TWO decisions, both surfaced:
    # the activation COUNT rides main_phase (Action::Kind::ActivatePump variants, one per K), and
    # WHICH CARD each activation discards reuses the existing `discard` type
    # (ChooseNonCleanupDiscardIndex -> g_play_discard_chooser).
    "firebreathing_discard": ("discard",              truthy),
    # Neheb, the Worthy "whenever Neheb deals combat damage to a player, each player discards a
    # card": WHICH card WE shed is a real choice -> the same existing `discard` type.
    "combat_damage_each_discards": ("discard",        positive),
    # Sethron "{2}{B/R}: Minotaurs get +1/+0 and gain menace and haste": whether (and how many
    # times) to activate it BEFORE attacking is a main_phase plan variant (ActivatePump); the
    # ability itself takes no target.
    "team_pump_grants_haste": ("main_phase",          truthy),
    # Valiant Knight "{3}{W}{W}: Knights you control gain double strike until end of turn": the same
    # shape as Sethron's rider above and the same decision surface -- whether to activate it before
    # attacking is a main_phase plan variant (ActivatePump mode 2), and the ability takes no target,
    # no mode and no division ("Knights you control" is exhaustive). K is capped at 1 because the
    # grant is idempotent, so there is not even a count to choose.
    "team_pump_grants_double_strike": ("main_phase",  truthy),
    # Vito, Thorn of the Dusk Rose (Prevent Damage, 2026-09-27): "{3}{B}{B}: Creatures you control
    # gain lifelink until end of turn" -- the Valiant Knight shape (ActivatePump mode 2, K capped at
    # 1, no target): whether to activate it before attacking is a main_phase plan variant.
    "team_pump_grants_lifelink":     ("main_phase",  truthy),
    # Dina, Soul Steeper: "{1}, Sacrifice another creature: +X/+0" -- WHICH creature is a searched
    # plan variant per distinct victim AND the shared `sacrifice` board-pick at resolution (the
    # source excluded -- sac_outlet_excludes_self now reaches the human chooser too).
    "sac_outlet_self_pump_power_from_victim": ("sacrifice", truthy),
    # Shriekmaw / Acidic Slime: MANDATORY "destroy target ..." ETBs whose legal set includes OUR OWN
    # permanents -- the `target` board-click (g_play_loyalty_chooser shape, both sides) at
    # ResolveEtbDestroyMandatory; a forced single target is not prompted.
    "etb_destroy_nonartifact_nonblack":      ("target", truthy),
    "etb_destroy_artifact_enchantment_land": ("target", truthy),
    "etb_destroy_artifact_enchantment":      ("target", truthy),   # Indrik Stomphowler (Green Stompy)
    # Reflector Mage: "return target creature an opponent controls to its owner's hand" -- the same `target`
    # board-click (g_play_loyalty_chooser) at ResolveEtbBounceOppCreature, asked once per Panharmonicon instance.
    "etb_bounce_opp_creature": ("target", truthy),
    # Aether Channeler (Flicker int#4): "When this creature enters, choose one -- Bird / return another target nonland
    # permanent to its owner's hand / draw" -- the MODE through attack_mode ("trigger":"etb", WriteAttackModeDecisionJson's
    # etb_choose_one branch; 0 token / 1 bounce / 2 draw) and the bounce TARGET through the `target` board click
    # (g_play_loyalty_chooser), both asked by FireEtbChooseOneInstance once per trigger instance (Panharmonicon).
    "etb_choose_one":                  ("attack_mode", truthy),
    # Atsushi, the Blazing Sky: "When Atsushi dies, choose one -- exile the top two cards, you may play them until the
    # end of your next turn; or create three Treasure tokens" -- the MODE through attack_mode ("trigger":"dies",
    # WriteAttackModeDecisionJson's dies_choice branch; 0 exile / 1 Treasures), asked by ResolveDiesChoice.
    "dies_choice_treasures":           ("attack_mode", positive),
    "dies_choice_exile_play":          ("attack_mode", positive),
    "etb_choose_bounce_other_nonland": ("target", truthy),
    # Foundation Breaker: "you MAY destroy target artifact or enchantment" -- the OPTIONAL twin; the
    # board-click `target` has no decline, so it asks the `dig` modal "(may destroy)" over every legal
    # target's card (both sides; -1 declines) at ResolveEtbDestroyOptional.
    "etb_destroy_artifact_enchantment_optional": ("dig", truthy),
    # Fulminator Mage: "Sacrifice this creature: Destroy target nonbasic land" -- the activation rides
    # main_phase (sac_creature_outlet), WHICH land is the `target` board-click (loyalty shape) at
    # ResolveDestroyTargetNonbasicLand; a forced single target is not prompted.
    "sac_outlet_destroy_nonbasic_land": ("target",    truthy),
    # Qasali Pridemage (Last Stand sideboard, 2026-12-24): "{1}, Sacrifice this creature: Destroy target artifact or
    # enchantment" -- the activation rides main_phase (sac_creature_outlet; autonomous play searches one pinned
    # variant per target class), WHICH target is the `target` board-click (Indrik's ResolveEtbDestroyArtEnchMandatory
    # chooser, both sides) in human play; a forced single target is not prompted.
    "sac_outlet_destroy_artifact_enchantment": ("target", truthy),
    # Curious Farm Animals: "{2}, Sacrifice this creature: Destroy UP TO ONE target artifact or
    # enchantment" -- the activation rides main_phase (sac_creature_outlet); the target reuses
    # Foundation Breaker's `dig` "(may destroy)" modal (every legal target, both sides; -1 = none) at
    # ResolveOptionalDestroyArtifactEnchantment.
    "sac_outlet_destroy_artifact_enchantment_optional": ("dig", truthy),
    # Skyclave Apparition: "exile up to one target nonland, nontoken permanent you don't control with MV
    # <= N" -- the `dig` "(may exile)" modal over every legal target (-1 = none) at ResolveEtbExileUpToOne.
    "etb_exile_opp_nonland_nontoken_max_mv": ("dig", lambda v: v is not None and v >= 0),
    # CHAMPION (Nova Chaser): "sacrifice it unless you exile another <subtype> you control" -- the `dig`
    # "(champion)" modal over every candidate (-1 = exile nothing, the champion is sacrificed) at
    # ResolveChampionEtb (human play gets no champion cast variants).
    "champion_subtype": ("dig", truthy),
    # THUNDERKIN AWAKENER: "whenever this creature attacks, choose target Elemental creature card in your
    # graveyard ... return that card to the battlefield tapped and attacking" -- the mandatory
    # `gy_return_one` pick (no alt_text button) at FireAttackReanimate, once per attacking copy with a
    # legal target; a returned champion then asks through its own `dig` "(champion)".
    "attack_trigger_reanimate": ("gy_return_one", truthy),
    # White Orchid Phantom: "destroy up to one target nonbasic land" -- the `dig` "(may destroy nonbasic
    # land)" modal over every nonbasic land, both sides (-1 = none), then `tutor_etb` for our basic.
    "etb_destroy_nonbasic_land_optional": ("dig", truthy),
    # Timeless Witness: "return target card from your graveyard to your hand" -- human play asks the
    # shared `dig` chooser over the graveyard at resolution (no named plan variants under human play).
    "etb_return_gy_to_hand":         ("dig",         truthy),
    # Forge Anew: "return target Equipment card from your graveyard to the battlefield" -- the same
    # shared `dig` chooser at resolution, with ONLY the graveyard's Equipment cards legal (mandatory;
    # a single legal card is not prompted). No named plan variants under human play.
    "etb_return_equipment_from_gy":  ("dig",         truthy),
    # ---- Vampires A2 (2026-10-18; tools/play/DECISIONS.md "Vampires A2 outlets") ----
    # Falkenrath Pit Fighter "{1}{R}, Discard a card, Sacrifice a Vampire: Draw two cards": human play
    # gets ONE activation entry (no fan) and is asked WHICH card at resolution -- the existing
    # `discard` decision (ChooseActivationDiscardIndex -> ChooseNonCleanupDiscardIndex), then WHICH
    # Vampire through `sacrifice` (sac_creature_outlet's row). Stromkirk Condemned's "Discard a card:"
    # pump and the Blood token's crack ask the same `discard` decision.
    "sac_outlet_discard_cost":       ("discard",     positive),
    "discard_team_pump_power":       ("discard",     positive),
    "blood_draw_cost":               ("discard",     truthy),
    # Voldaren Estate "{5}, {T}: Create a Blood token": whether / when is a main_phase plan variant
    # (verbless `cast=Voldaren Estate`, the Conservatory precedent -- a land is never a hand cast).
    "tap_blood_cost":                ("main_phase",  truthy),
    # Targeted tap abilities (Wolf Run, Tidal Warrior, Dockhand, Douser): activation and Wolf Run's X
    # are main_phase choices. The target is picked on the live battlefield through `target` when the
    # activation occurs, so a land played earlier in the line is included.
    "tap_target_pump_cost":          ("target",      present),
    # Contested Cliffs (Beasts B): ONE main_phase entry under human play; BOTH fight targets (our Beast, then
    # theirs) are board clicks at activation through `target` (the loyalty-target chooser, Voracious precedent).
    "tap_fight_cost":                ("target",      present),
    "tap_tutor_put_cost":             ("main_phase",  present),
    # Sterling Grove (Enchanted Evening, 2026-11-25): "{1}, Sacrifice: search for an enchantment, put it on top" --
    # one main_phase plan variant per tutor candidate (every legal name + fail-to-find in human play); the upkeep
    # window before the draw asks through the shared tutor chooser (the Enlightened Tutor upkeep prompt).
    "sac_tutor_top_cost":             ("main_phase",  present),
    # ---- Maze's End (I1, 2026-11-17) ----
    # Maze's End's "{3}, {T}, Return this land to its owner's hand: Search ... for a Gate card": the same
    # TapTutorPut plan variants as Seahunter -- one per distinct Gate name + fail-to-find (human play gets
    # every name, never the provider's win fold); the return-to-hand is a fixed cost, not a choice.
    "tap_tutor_put_return_self":      ("main_phase",  truthy),
    # Eye of Ugin (Keep Mana, 2026-12-03): the same TapTutorPut plan variants, the find put into HAND -- one variant per
    # distinct legal colorless creature name + fail-to-find (human play gets every name).
    "tap_tutor_put_to_hand":          ("main_phase",  truthy),
    # Guild Summit's ETB "you may tap any number of untapped Gates ... draw a card for each": HOW MANY is
    # the `x_value` prompt (x_kind etb_tap_draw), WHICH Gates the `target` board picks that follow
    # (g_play_loyalty_chooser), both at FireOwnEtbTriggersBody (shared executor + rollout/viewer apply).
    "etb_tap_subtype_draw":           ("x_value",     truthy),
    # ---- Clerics D (2026-12-02) ----
    # Well of Lost Dreams' "you may pay {X} (X <= life gained), draw X": the `x_value` prompt (x_kind lifegain_draw,
    # target 6) at FireLifegainWatchers' Well settle (shared executor + rollout/viewer apply), once per Well per
    # life-gain event and only when {1} is payable; default = the searched pin's X, else 0.
    "lifegain_may_pay_draw":          ("x_value",     truthy),
    # Archdruid's Charm mode 3 "Exile target artifact or enchantment": the MODE and its TARGET are cast
    # variants (one per legal artifact/enchantment, Action::tutor_target "AX<n>") in HUMAN play; the deck
    # provider withholds the mode autonomously (OffersModalExileArtEnch -- every legal target is our own).
    "modal_exile_target_artifact_enchantment": ("main_phase", truthy),
    # ---- Enchanted Evening lock cluster steps 3 / 5 (2026-11-26) ----
    # Calming Verse: KEEP (tap every land first) vs SWEEP-SELF are two cast variants (tutor_target "VK" / "VS"),
    # listed in human play's main_phase menu. Force of Vigor's hard cast: one cast variant per target SET (0..2
    # identity-folded targets, tutor_target "FV<n>[,<m>]"), likewise in the main_phase menu. (The off-turn pitch,
    # lock step 7, will add its own end-step decision.)
    "destroy_opp_enchantments_then_own_if_untapped_land": ("main_phase", truthy),
    "destroy_up_to_artifacts_enchantments": ("main_phase", truthy),
    # Parallax Wave (lock step 4): "Remove a fade counter: exile target creature" -- one main_phase plan variant per
    # legal target under human play (`exile_target` on the action; the Steelbane shape). The opponent-end-step sweep
    # (USER ruling 7, the deck default) gets its decline entry in lock step 9's end-step decision.
    "fade_exile_target_creature": ("main_phase", truthy),
    # Griselbrand (Wild Pair B2): "Pay 7 life: Draw seven cards" -- PermAbilityMode::PayLifeDraw, one main_phase plan
    # action per main while the life is payable (labelled by PermAbilityLabelFor); a repeat is the next main_phase
    # menu after the draw's hand-entry re-solve.
    "pay_life_draw_life": ("main_phase", positive),
    # ---- Maze's End (I2, 2026-11-17) ----
    # Gateway Plaza "When this land enters, sacrifice it unless you pay {1}": pay or sacrifice is asked at
    # the entry (ResolveEtbSacUnlessPay, every land-entry route) on the `dig` chooser -- one examined card
    # (the Plaza), 0 = pay, -1 = sacrifice; the Mihail pay-{1} shape. Only when the {1} is affordable.
    "etb_sacrifice_unless_pay":       ("dig",         present),
    # ---- Maze's End (I3, 2026-11-17) ----
    # Burgeoning "you may put a land card from your hand onto the battlefield" on the opponent's land play: WHICH
    # land (or none) is asked on the `dig` chooser (ResolveBurgeoningTriggers, from ResolvePassiveOpponentLandTurn);
    # examined = one card per distinct land name in hand, -1 = put nothing. The land's own as-enters choice
    # (colour, Plaza pay) is then asked at the entry by its own chooser.
    "opponent_land_play_put_land_from_hand": ("dig", truthy),
    # Manabond's end-step "you may reveal your hand and put all land cards ...": yes/no on the `dig` chooser
    # (PerformEndStepManabond, both worlds' end step); one examined card (Manabond), legal {0}, -1 = decline.
    "endstep_may_dump_hand_lands_discard_hand": ("dig", truthy),
    # ---- Maze's End (I4, 2026-11-17) ----
    # Heap Gate "{1}, {T}, Tap an untapped Gate you control: Create a Treasure token": WHETHER to activate is a
    # main_phase plan action (ActivatePermAbility/TapTreasure); WHICH Gate pays the tap cost is asked on the
    # board (g_play_loyalty_chooser, PayActivationOtherTap -- both worlds' apply, so ApplyPlan / the viewer
    # asks) when more than one untapped Gate is eligible; default = the deck's Gate tap order.
    "tap_treasure_cost":              ("main_phase",  present),
    "tap_treasure_tap_other_subtype": ("target",      truthy),
    "target_pump_cost":              ("main_phase",  truthy),
    "untap_target_land":             ("main_phase",  truthy),
    # Steelbane Hydra "{2}{G}, Remove a +1/+1 counter: Destroy target artifact or enchantment" (Hydras
    # 2026-11-11): the TARGET is a main_phase plan VARIANT (one activation per legal target under human
    # play, `destroy_target` on the action; the Nylea/TargetPump shape).
    "remove_counter_destroy_art_ench_cost": ("main_phase", truthy),
    # ---- Beasts E (2026-11-21): Migloz, Maze Crusher ----
    # "{2}, Remove two oil counters: +2/+2" -- routed OUT of the combat converter and INTO a searched main-phase
    # ActivatePump (mode 7), one plan variant per activation count K (the Resplendent Angel shape). The human picks
    # among them in the main_phase menu.
    "firebreathing_remove_oil_counters": ("main_phase", truthy),
    # "{1}, Remove an oil counter: vigilance and menace" -- ActivatePump mode 8, a main_phase plan entry while it can
    # attack and is not already vigilant. The SEARCH is not offered it (USER-approved provider prune); human play is.
    "vigilance_menace_cost": ("main_phase", truthy),
    # Bloodghast "you MAY return this card from your graveyard to the battlefield" (landfall): the
    # existing `revive` decision from the landfall chokepoint, one 0/1 flag per graveyard copy, all
    # preselected (autonomous play resolves YES by a PROVISIONAL dominance).
    "landfall_return_self_from_gy":  ("revive",      truthy),
    # ---- Vampires A1 (2026-10-18; tools/play/DECISIONS.md `madness`) ----
    # Madness "cast it for its madness cost or put it into your graveyard": the NEW bucket-B `madness`
    # decision, asked from the shared ResolvePendingMadness at every unpinned madness trigger of a real
    # resolution (an outlet discard -- human play emits one unpinned entry -- the cleanup, any resolving
    # discard). Falkenrath Gorger's grant creates the same decision for every Vampire creature card.
    "madness_cost":                    ("madness",     truthy),
    "grants_madness_creature_subtype": ("madness",     truthy),
    # ---- Vampires B (2026-10-18; tools/play/DECISIONS.md `target` / `dig` reuse rows) ----
    # Captivating Vampire's "Tap five untapped Vampires you control: Gain control of TARGET creature":
    # the creature, then the five bodies (the cost), are board-click `target` prompts asked at
    # resolution (SpellEffects.h ApplyPermAbility TapSubtypeSteal -> PayTapSubtypeCost).
    "steal_tap_count":                 ("target",      positive),
    # Ancestor's Prophet's "Tap five untapped Clerics you control: You gain 10 life" (Clerics C): the five
    # bodies (the cost) are board-click `target` prompts at resolution (ApplyPermAbility TapSubtypeLifegain
    # -> PayTapSubtypeCost, the steal's payer). No target of its own.
    "tap_subtype_cost_count":          ("target",      positive),
    # Bloodline Keeper's {B} transform IN COMBAT (after Mavren Fein's attack token): the `dig` reuse
    # "(combat transform)" (ApplyCombatTransforms). The main-phase transform is the transform= verb.
    "transform_back_name":             ("dig",         truthy),
    # Slaughter-Priest's "Sacrifice another creature or an enchantment" widens the sac-outlet
    # victim filter; WHICH permanent dies is the existing `sacrifice` board-click decision.
    "sac_outlet_allows_enchantment": ("sacrifice",    truthy),
    "sac_outlet_excludes_self":      ("sacrifice",    truthy),
    # Mycoloth's devour (CR 702.81). The COUNT rides main_phase as a searched plan variant; WHICH
    # creatures are eaten is the same `sacrifice` board-click decision, asked once per victim over
    # the candidates not yet picked (ChooseDevourVictimIndices). Promoted out of the disclosed-gap
    # list 2026-09-18 on the user's instruction ("As usual it should use the targeting approach") --
    # the old disclosure said it "needs a multi-select sacrifice the registry has no shape for",
    # which was the wrong shape to look for: repeated single-select needs no new type at all.
    "devour":                        ("sacrifice",    positive),
    # MDFC (Pathway) land: playing it offers a "which face?" choice surfaced as main_phase plan
    # variants (a `face` choose sub, one variant per face) -- not its own decision type.
    "mdfc_back_name":        ("main_phase",           truthy),
    # Light-Paws, Emperor's Voice: on an Aura you CAST resolving, search your library for an Aura and
    # attach it to Light-Paws. WHICH Aura is now a real human choice -- its own `lightpaws` type
    # (WriteLightPawsDecisionJson / lightPawsPanelHtml), a resolution-time chooser (g_play_lightpaws_chooser).
    # Was a heuristic-picked known gap while the fetch was engine-only.
    "aura_cast_tutor_attach": ("lightpaws",            truthy),
    # Goblin Lackey: on combat damage to a player, MAY put a Goblin permanent card from HAND onto
    # the battlefield -- WHICH card (or decline) is a real human choice -> its own `lackey_put` type
    # (WriteLackeyDecisionJson / lackeyPanelHtml), a resolution-time chooser (g_play_lackey_chooser in
    # FireCombatDamageCheatIntoPlay). Heuristic default = highest-MV matching hand card.
    "combat_damage_puts_subtype_from_hand": ("lackey_put", truthy),
    # Ilharg, the Raze-Boar (Boars I5a): "whenever Ilharg attacks, you MAY put a creature card from your hand onto
    # the battlefield tapped and attacking" -- WHICH card (or decline) reuses `lackey_put` (g_play_lackey_chooser in
    # the shared FireAttackPutFromHand, both combats; the JSON carries "trigger": "attack" and generic wording).
    # The end-step return is mandatory -- no decision.
    "attack_put_creature_from_hand": ("lackey_put", truthy),
    # Maelstrom Archangel: "you MAY cast a spell from your hand without paying its mana cost" on
    # combat damage. Was modelled as #FREE plan variants inside the ordinary main-phase menu, which
    # made a one-time TRIGGER behave like a standing option (castable at any moment in the phase) and
    # silently lost the charge whenever the paid variant of the same card won CheckLine's dedup. Now
    # its own `free_cast` type (WriteFreeCastDecisionJson / freeCastPanelHtml + g_play_free_cast_chooser),
    # asked once at the top of the post-combat main -- same shape as the Lackey put above.
    "combat_damage_free_cast": ("free_cast", truthy),
    # --- StompySurprise (mono-green elf ramp) ---
    # Natural Order: fetch target + sacrifice victim are plan-variant sub-decisions (one
    # main_phase variant per victim x target; Action::soulfire_own_targets reused for the victim).
    "tutor_to_battlefield_single": ("main_phase",     truthy),
    "sac_additional_creature_color": ("main_phase",   truthy),
    # --- Shadowborn Apostle (INT-1, 2026-11-03) ---
    # Diabolic Intent / Culling the Weak: "sacrifice a creature" (any) additional cost. WHICH creature is
    # a searched cast variant (battlefield classes + same-plan hand creatures); the human picks at CAST
    # through the `sacrifice` board click (PerformSacrificeCreatureCost, g_play_sacrifice_chooser).
    "sac_additional_creature":       ("sacrifice",    truthy),
    # Decimator of the Provinces (Boars I4): EMERGE. The MODE (emerge vs hard cast) is a main_phase variant of the
    # hand slot (Action::emerge, #EM1/#EM0, the CheckLine `emerge` sub); WHICH creature dies is the `sacrifice`
    # board click, asked at the cast BEFORE payment (EmergeResolveVictim -- the victim's MV sets the bill).
    "emerge_cost":                   ("sacrifice",    truthy),
    # Lake of the Dead: WHICH Swamp its entry replacement / its crack eats -- the `sacrifice` board click
    # over every Swamp (ChooseSubtypeLandSacrifice); the autonomous side folds soundly (tap-first +
    # basic-subset dominance).
    "etb_replace_sacrifice_land_subtype": ("sacrifice", truthy),
    "sac_for_mana_victim_land_subtype":   ("sacrifice", truthy),
    # --- Blood Sun (step 2, 2026-11-20) ---
    # Lotus Vale / Scorched Ruins (entry replacement: two UNTAPPED lands) and Lotus Field (enter trigger: two
    # lands, itself included): WHICH lands = two `sacrifice` board clicks over every eligible land
    # (ChooseLotusVictims); the autonomous side searches the multiset menu through the land-entry pin.
    "etb_replace_sacrifice_untapped_lands": ("sacrifice", positive),
    "etb_sacrifice_lands":                  ("sacrifice", positive),
    # --- Curses land wipes (2026-12-24, int-b) ---
    # Wildfire: OUR four lands = four `sacrifice` board clicks over every remaining land of ours
    # (ChooseEachPlayerSacLandVictims); the autonomous side searches the multiset menu through chosen_x (#WF).
    # The opponent's four are its fixed oldest-first rule (no prompt).
    "each_player_sacrifices_lands":         ("sacrifice", positive),
    # --- Shadowborn Apostle (INT-2, 2026-11-03) ---
    # Shadowborn Apostle: "{B}, Sacrifice six creatures named ~: search for a Demon creature card, put it
    # onto the battlefield". WHICH Demon (or fail to find) = a main_phase plan variant (verb sacnamed=);
    # WHICH six = `sacrifice` board clicks at resolution (ApplyPermAbility's SacNamedTutorPut case).
    "sac_named_count":               ("sacrifice",    positive),
    # Westvale Abbey's "{5}, {T}, Sacrifice five creatures: Transform this land" (Clerics E): the five bodies (the
    # cost) are `sacrifice` board clicks at resolution (ApplyPermAbility TapSacTransform, SacBurstScope "pick k of 5").
    "tap_sac_transform_count":       ("sacrifice",    positive),
    # Abhorrent Overlord's upkeep "sacrifice a creature": the `sacrifice` board click at the upkeep
    # (PerformUpkeepSacrificeCreature); the search pins the victim the turn before (demon_trigger_choice).
    "upkeep_sacrifice_creature":     ("sacrifice",    positive),
    # --- Thrumming Stone (INT-3, 2026-11-03) ---
    # "Spells you cast have ripple 4": per trigger, reveal-or-not is the `dig` decision "(ripple reveal)"
    # (RippleRevealDecision, every ripple site -- the stack, the rollout/viewer apply, the upkeep twin);
    # WHICH revealed same-name cards to cast is `free_cast` "(ripple)", re-asked after each cast.
    "grants_ripple":                 ("dig",          positive),
    # Reaper from the Abyss's morbid "destroy target non-Demon creature": the `target` board click over
    # every legal target, both sides (PerformEndStepMorbidDestroy).
    "endstep_morbid_destroy_target_creature": ("target", truthy),
    # Drop of Honey's upkeep "destroy the creature with the least power ... you choose one of them" (Storage Lands,
    # 2026-11-28): among DISTINCT tied creatures, the `target`-style board click (g_play_loyalty_chooser, Reaper's);
    # identical tied spawns are folded (no choice). PerformUpkeepDestroyLeastPower.
    "upkeep_destroy_least_power_creature": ("target", truthy),
    # Fall of the Titans' "each of up to two targets": the `target` decision over CrackleTargetOrder (face, creatures,
    # self, 2HG head 2), up to two picks -- the Crackle path (TurnSolver apply_one, main.cpp's crackle legal set).
    "x_damage_max_targets": ("target", positive),
    # Surge: the surge-priced cast is its own main_phase plan VARIANT (Action::surge_pending) while no spell has
    # been cast; once one has, surge IS the cost (strictly cheaper, riderless -- no choice).
    "surge_cost": ("main_phase", present),
    # Turntimber Symbiosis front: WHICH creature to put (or decline) = named plan variants.
    "look_top_put_creature_count": ("main_phase",     positive),
    # Turntimber back face: pay-3-life-or-tapped rides the shared land_entry chooser.
    "mdfc_back_pay_life":     ("land_entry",          positive),
    # Call of the Wild: activation count K = plan variants (Action::Kind::ActivateRevealTop).
    "activated_reveal_top_cost": ("main_phase",       truthy),
    # Wirewood Lodge: the untap action is a plan variant (target auto-resolved -- disclosed).
    "untap_creature_cost":    ("main_phase",          truthy),
    # Mirri's Guile: upkeep arrange-top-3 fires the shared reorder decision (ReorderNoShuffle).
    "upkeep_reorder":         ("reorder",             positive),
    # Terastodon: destroy-count K = chosen_x plan variants (main_phase), and WHICH permanents is the
    # `target` board-pick at resolution (AskHumanEtbDestroyVictims, SpellEffects.h; one pick per target,
    # every noncreature permanent either side, default = the user's Forests-first rule). The old
    # "WHICH Forest is fungible" disclosure was wrong for a Myriad / Mountain / Gruul Turf board
    # (Landfall claude-play sweep gi12, 2026-10-16).
    "etb_destroy_own_noncreature_max": ("target", positive),
    # Echo (Mogg War Marshal {1}{R}, Stingscourger {3}{R}): at upkeep, pay the echo cost OR sacrifice --
    # a real human choice -> its own `echo` type (WriteEchoDecisionJson / echoPanelHtml), an upkeep
    # chooser (g_play_echo_chooser in AIEngine echo resolution, mirroring vial_charge). Default = pay
    # if affordable (the heuristic). Binary: 1 = pay, 0 = let it die.
    "echo_cost":              ("echo",                 truthy),
    # Defense of the Heart: at upkeep (opp >= 3 creatures), sacrifice + put up to two library
    # creature cards onto the battlefield -- WHICH creatures is a real multi-pick human choice ->
    # its own `sac_tutor` type (WriteSacTutorDecisionJson / sacTutorPanelHtml), an upkeep chooser
    # (g_play_sac_tutor_chooser in PerformUpkeepSacTutor, same reply shape as `dragon`). Default =
    # the provider's SacTutorPutList (closed-form immediate-drain maximisation).
    "upkeep_sac_tutor_creatures": ("sac_tutor",        positive),
    # Crop Rotation: search a land onto the battlefield -- the target is a searched tutor-axis
    # sub-decision surfaced inside the main_phase plan variants (like tutor_to_hand/fetch), plus
    # the sacrifice_land additional cost surfaces the shared `sacrifice` decision.
    "tutor_land_to_battlefield": ("main_phase",        truthy),
    # ---- KittyEquipment (2026-08-13) ----
    # Equipment: WHICH creature to equip is a main_phase plan-variant choice (one Equip action
    # per (equipment, host) pair; human play opens every legal host via UnprunedGate::EquipHost).
    "is_equipment":          ("main_phase",           truthy),
    # Armored Skyhunter attack-dig: WHICH revealed Aura/Equipment to put reuses the `dig`
    # decision (FireAttackDigAttach -> g_play_dig_chooser); WHICH creature it attaches to is the
    # new `attach_host` type (WriteAttachHostDecisionJson / attach_host board prompt).
    "attack_dig_attach_count": ("dig",                positive),
    # ---- WhiteKnights (2026-09-25) ----
    # Soulbond (CR 702.46b, Silverblade Paladin): "you MAY pair this creature with another unpaired
    # creature" is a real choice with a real decline arm, and it REUSES the existing `attach_host`
    # board-click above rather than inventing a type -- the shape is identical (pick one controlled
    # creature, or -1 to decline), so only a new call site was needed. The chooser receives the full
    # rules-legal partner set with the provider's SoulbondPartner pick preselected; that ranking is a
    # NARROWING of the autonomous search and is disclosed in Stage 6a.
    "soulbond":              ("attach_host",          truthy),
    # Sigarda's Aid: "whenever an Equipment you control enters, you may attach it to target
    # creature you control" -- REUSES the same attach_host board-click as soulbond and the
    # attack-dig attach (the -1 reply is the printed "may"). No new decision type.
    "attach_equipment_on_etb": ("attach_host",        truthy),
    # Ardenn, Intrepid Archaeologist: "at the beginning of combat on your turn, you may attach any
    # number of Auras and Equipment you control to target permanent or player" -- the TARGET reuses
    # the attach_host board-click (legal set = controlled non-shroud creatures, provider pick
    # preselected, -1 = the printed "may"). The "any number" SUBSET is not surfaced: for a chosen
    # host the provider's selection moves (disclosed 6a as a known gap). No new decision type.
    "begin_combat_attach_all": ("attach_host",        truthy),
    # Skateboard: "when this Equipment enters, tap target permanent" -- MANDATORY and targeted
    # over BOTH sides, so it reuses the `target` board-click the mandatory ETB destroys use.
    # Deliberately NOT in INERT_PARAMS: the payoff against this opponent is zero, but our OWN
    # untapped lands are legal targets, so there is a genuine choice to surface.
    "etb_tap_target_permanent": ("target",            truthy),
    # Umezawa's Jitte: counter-spend at combat is the turn-keyed `jitte` type (--jitte
    # side-channel, WriteJitteDecisionJson / jittePanelHtml); the -1/-1 and lifegain modes are
    # main_phase JitteModeAbility plan actions.
    "equip_combat_damage_charges": ("jitte",          positive),
    # Balan attach-all + Stoneforge put: battlefield activations surfaced as their own
    # main_phase plan lines (AttachAllEquipment / PutFromHandAbility; attachall=/sfput= verbs).
    "attach_all_equipment_cost": ("main_phase",       truthy),
    # Lizard Blades' reconfigure (2026-10-17): the ATTACH half is an Equip plan action (EQ#, the equip=
    # drag) and the UNATTACH half an ActivatePermAbility (ReconfigureUnattach) on the attached chip --
    # both main_phase plan variants. See BOARD_ACTIVATIONS for the board-affordance check.
    "reconfigure_cost":          ("main_phase",       truthy),
    "tap_put_from_hand_cost":    ("main_phase",       truthy),
    # ---- Bruna (2026-10-05) ----
    # Bruna, Light of Alabaster's attack trigger: WHICH Auras (any number, per zone) reuses the
    # generic `dragon` multi-pick at FireAttackGatherAuras (one ask per zone, provider subset
    # preselected). Arcanum Wings' aura swap: the MAIN-PHASE swap is an Action::Kind::AuraSwap plan
    # line (`auraswap=` verb); the IN-COMBAT swap asks via the reused `dig` shape at
    # ApplyCombatAuraSwap.
    "attack_gather_auras":       ("dragon",           truthy),
    "aura_swap_cost":            ("main_phase",       truthy),
    # ---- AccomplishedAlchemist (2026-10-18) ----
    # The four activated untappers are one Action::Kind::ActivateUntap main_phase plan line each
    # (`untapact=<source>#<num>@<target>` verb, target = a searched axis / a board click in the viewer).
    "untap_enchanted_cost":            ("main_phase", truthy),   # Crab Umbra
    "soulbond_grants_untap_self_cost": ("main_phase", truthy),   # Galvanic Alchemist's grant
    "untap_target_creature_cost":      ("main_phase", truthy),   # Staff of Domination
    "untap_pump_cost":                 ("main_phase", truthy),   # Seedcradle Witch
    # Staff of Domination's "{2}, {T}: You gain 1 life" carries tap_lifegain_cost EXPLICITLY (unlike
    # Wellwisher, where the loader derives it): the same TapLifegain main_phase line, verb taplife=.
    "tap_lifegain_cost":               ("main_phase", truthy),
    # ---- Bruna sideboard (2026-10-06) ----
    # Troyan, Gutsy Explorer's loot: the activation is the tap_draw_cost main_phase line; WHICH card
    # is discarded after the draw asks through ChooseNonCleanupDiscardIndex (the `discard` decision,
    # the Neheb / Burning-Fist shape), provider bucket pick preselected.
    "tap_draw_then_discard":     ("discard",          truthy),
    # Unexpectedly Absent: target rides the shared `target` decision (tuck branch consults
    # g_play_target_chooser); X rides the chosen_x plan-variant axis.
    "tuck_to_library":       ("target",               truthy),
    # ---- Landfall (2026-10-15) ----
    # Phylath, World Sculptor: "put four +1/+1 counters on target Plant you control" -- the target
    # rides the shared `target` board-click (g_play_loyalty_chooser, the Saga-chapter-II shape) at
    # ResolveLandfallTargetCounters, over EVERY legal Plant; the engine's searched pick
    # (Plan::landfall_target_choice) is preselected. A single legal Plant is forced (not prompted).
    "landfall_target_counters": ("target",            positive),
    # Teetering Peaks (Creature Burn batch 3, 2026-11-20): "When this land enters, target creature gets +2/+0
    # until end of turn" -- the target rides the shared `target` board-click (g_play_loyalty_chooser) at
    # ResolveLandEtbTargetPump over EVERY legal creature (either side); the engine's searched pick
    # (Plan::landfall_target_choice) is preselected. A single legal creature is forced (not prompted).
    "etb_target_creature_pump_power": ("target",      positive),
    # ---- Unpredictable Cyclone phase 2 (2026-10-27): the Ulamogs' targeted CAST triggers ----
    # "exile two target permanents" / "destroy target permanent": WHICH permanents (either side) is asked
    # through the shared `target` board-click (g_play_loyalty_chooser) at ChooseCastTriggerTargets -- the
    # shared push/inline chooser both apply paths call -- one pick per target over EVERY legal permanent;
    # the engine's searched option (Plan::cast_trigger_target_choice) is preselected; a forced pick is not
    # prompted.
    "cast_trigger_exile_target_permanents":   ("target", positive),
    "cast_trigger_destroy_target_permanents": ("target", positive),
    # Wild Pair B4 (2026-12-25): Ashen Rider's "When this creature enters or dies, exile target permanent." -- the same
    # shared `target` board-click at ChooseCastTriggerTargets (FireExileTargetPermanentTrigger, drained after the enter /
    # death event), over EVERY permanent this source may target (protection from black / a card type, shroud), the
    # engine's searched option (the champion pin stream) preselected; fires on cast, Wild Pair put and death alike.
    # Serra's Emissary's "As this creature enters, choose a card type" -- the NEW `choose_card_type` modal
    # (g_play_card_type_chooser in ChooseCardTypeProtection; all nine types, alphabetical). Provisional; collect the
    # Stage-6 user sign-off without blocking.
    "etb_exile_target_permanent":      ("target", positive),
    "dies_exile_target_permanent":     ("target", positive),
    "etb_choose_card_type_protection": ("choose_card_type", truthy),
    # Raggadragga, Goreguts Boss (Boars I3b): "untap target creature. It gets +7/+7 ..." -- the same shared `target`
    # board-click at ChooseCastTriggerTargets(untap_pump), creatures only, full legal set in human play.
    "cast_trigger_untap_pump_target_min_spent": ("target", positive),
    # Hullbreaker Horror / Brinelin, the Moon Kraken (Sea Creatures I4): the optional bounce trigger -- the shared
    # `target` board-click (g_play_target_chooser, min 0 = "(no target)" declines) at FireBounceTriggerInstance, either
    # side's nonland permanents (plus Hullbreaker's always-empty opponent-spell mode).
    "cast_trigger_bounce_nonland": ("target", truthy),
    "etb_bounce_nonland":          ("target", truthy),
    # Sin, Unending Cataclysm (Sea Creatures I5): "remove all counters from any number of artifacts, creatures, and
    # enchantments" -- the generic `dragon` multi-pick at ApplyCounterHarvestAsEnters (the enter cascade, shared
    # executor+rollout), one Card per counter-bearing candidate (either side), the pin / provider default
    # preselected, an EMPTY reply stands. Asked only when a candidate exists.
    "as_enters_harvest_counters":  ("dragon", positive),
    # Sin's death clause (2026-11-18): "put its counters on target creature you control" -- the shared `target`
    # board-click (g_play_loyalty_chooser, every creature we control, the provider's front preselected) at
    # ResolveDiesCountersToOwnCreature (OnCreatureDies, shared executor+rollout). Asked only with 2+ legal targets.
    "dies_put_counters_on_own_creature_shuffle_self": ("target", truthy),
    # Trench Gorger (Sea Creatures I6): "you may search your library for any number of land cards, exile them" -- a
    # `dig` yes/no ("(search lands?)", added in expected_for_card) then the generic `dragon` multi-pick ("(exile
    # lands)") over every library land card, at PerformExileLibraryLands (shared executor+rollout). An EMPTY reply
    # stands (exile 0 -> 0/0).
    "etb_exile_library_lands_set_base_pt": ("dragon", truthy),
    # ---- Unpredictable Cyclone phase 3 (2026-10-27) ----
    # Unpredictable Cyclone's replaced cycling draw: "You may cast that card without paying its mana cost"
    # -- the shared `free_cast` decision at the human-play dig (TurnSolver's cyclone_replaced_draw), source
    # "Unpredictable Cyclone", the walk's non-hits shown; with a Remand in hand that could answer the hit, a
    # SECOND free_cast prompt offers that Remand (zone "hand"; its cost is paid). The autonomous engine
    # searches it (the cycle seed's free-cast pin).
    "cycle_draw_exile_shared_type_freecast":  ("free_cast", truthy),
    # Curator of Mysteries' "whenever you cycle or discard another card, scry 1": the ordinary `scry`
    # decision (ScryTop's g_play_top_chooser), one prompt per trigger, at the cycle (before its draw) and at
    # every other discard (ResolveDiscardScryTriggers). The autonomous engine searches a cycle's j.
    "cycle_or_discard_trigger_scry":          ("scry", positive),
    # ---- the land-search cluster (2026-10-15; core/LandSearch.h) ----
    # WHICH land(s) every land search finds is asked at RESOLUTION through the shared `tutor_etb`
    # chooser, one sequential prompt per land (PerformLandSearch -- the shared resolution helper, so it
    # fires on ApplyPlan, at the upkeep and in combat). The three FIRE-SITE params arm it: a spell's
    # resolution (Rampant Growth / Search for Tomorrow / Cultivate), Primeval Titan's ETB + attack
    # trigger, and the activated searches (Evolving Wilds / Myriad Landscape / Khalni Heart Expedition,
    # whose activation itself is the landsearch= board verb -- BOARD_ACTIVATIONS).
    "land_search_on_resolve":          ("tutor_etb",  truthy),
    "land_search_on_enter_or_attack":  ("tutor_etb",  truthy),
    "land_search_activation_cost":     ("tutor_etb",  present),
    # Panglacial Wurm: during a land search of ours, one `dig` prompt per castable copy (examined = the Wurm, index 0 =
    # cast it, -1 = decline), before the land is picked and only while its cost can be paid (LibrarySearchCasts).
    "cast_from_library_while_searching": ("dig",      truthy),
    "damage_reveal_nonland_ordered": ("bottom_order", truthy),  # Kaboom!: human orders each revealed batch
    # Krovikan Horror (Recursion 2026-12-25): the graveyard-ORDER reader. Cards put into the graveyard at the same time are
    # arranged by their owner: the `gy_order` sequential pick at the close of every observable simultaneous graveyard event
    # (ArrangeGraveyardEvent, g_play_top_chooser / LookKind::GraveyardOrder).
    "endstep_return_self_gy_if_creature_above": ("gy_order", truthy),
    # ---- Recursion (2026-12-27, I21 Stage 5h): the cast-time discard axis and the whole-hand / entomb batches ----
    # Cathartic Reunion's additional cost (discard two), Firestorm's discard-X cost and Conflagrate's flashback discard-X:
    # for a HUMAN the discards are asked card by card at the cast through the shared `discard` chooser (core/CastDiscard.h,
    # unpinned human casts), the batch's order on `gy_order` (Krovikan's entry above), Firestorm's X targets on `target`
    # (one board-click per target at resolution); X itself is the main_phase plan variant.
    "spell_discard_cost":            ("discard",   positive),
    "cast_discard_x":                ("discard",   truthy),
    "flashback_discard_x":           ("discard",   truthy),
    # Buried Alive: the 0-3 creature cards are re-picked at resolution on the existing sac_tutor multi-pick
    # (castdiscard::ResolveEntomb -> g_play_sac_tutor_chooser), their order on `gy_order`.
    "search_creatures_to_graveyard": ("sac_tutor", positive),
    # Fateful Showdown (and Collective Defiance's refresh mode): the whole hand is discarded as ONE simultaneous graveyard
    # event, its order asked on `gy_order` (ResolveDiscardHandDrawThatMany -> ArrangeGraveyardEvent).
    "discard_hand_draw_that_many":   ("gy_order",  truthy),
    # Collective Defiance: WHICH modes (the escalate mask) and which creature for the 4-damage mode are one main_phase plan
    # variant per (mask, creature) -- the human picks the plan.
    "collective_defiance_modal":     ("main_phase", truthy),
    "damage_post_draw_discard_mv": ("discard", truthy),  # Blast of Genius: choose the post-draw discard
    "gy_self_return_hand_cost": ("main_phase", present),  # Earthquake Dragon: activate from graveyard
    # ---- Colossus Hammer (2026-10-17) ----
    # Magnetic Theft, "Attach target Equipment to target creature": WHICH (Equipment, creature) pair
    # is a searched main_phase plan variant for the engine, but for a HUMAN both targets are asked at
    # RESOLUTION -- two sequential `target` board-clicks through g_play_loyalty_chooser
    # (ResolveAttachTargetEquipment, shared executor + ApplyPlan), the searched pair preselected, a
    # forced pick not prompted. The plan JSON flags the cast `trick` (no queue-time enchant dialog).
    "attach_target_equipment":   ("target",           truthy),
    # Raubahn, Bull of Ala Mhigo, "whenever Raubahn attacks, attach up to one target Equipment you
    # control to target attacking creature": WHICH pair is a searched combat pin for the engine
    # (Plan::attack_attach_choice); a HUMAN is asked at declare-attackers through the REUSED attach_host
    # board-click, twice (FireAttackAttachEquipment): `pick: "equipment"` (-1 = attach nothing, never
    # auto-taken) then `pick: "attacker"`. No new decision type.
    "attack_attach_equipment":   ("attach_host",      truthy),
    # Path to Exile (2026-10-17): the EXILED creature's controller searches -- our own creature fetches
    # US a tapped basic through the same PerformLandSearch prompts (-1 on the first declines, no
    # shuffle). WHICH creature is exiled rides `targeting` -> target (both sides offered).
    "land_search_for_removal_controller": ("tutor_etb", truthy),
    # ---- Saga chapters (World War Hulk 2026-09-17; Sea Creatures I3 2026-11-17) ----
    # Every chapter target rides the shared `target` board-click (g_play_loyalty_chooser) through
    # ChooseSagaChapterTargetIndex / ChooseSagaChapterTargetFrom over the FULL rules-legal set, the
    # searched pick preselected, a forced pick not prompted. WWH I's free cast is the hand-zone
    # free_cast prompt (PerformSagaFreeCast). Kiora Bests the Sea God III: "gain control of target
    # permanent an opponent controls" (PerformSagaSteal -> ChooseSagaChapterTargetFrom, every
    # targetable opposing permanent, not the provider's folded steal list).
    "saga_ch1_free_cast_creature_colors": ("free_cast", truthy),
    "saga_ch2_counters_on_target":        ("target",    positive),
    "saga_ch3_double_pt_target":          ("target",    truthy),
    "saga_ch3_gain_control_opp_permanent": ("target",   truthy),
    # Soulfire own-target selection is name/logic-driven (no param); handled by NAME_CHOICES.
}

# Cards whose interactive choice is not param-driven (matched by name).
# NB Soulfire Eruption's board-click targeting REUSES the generic `target` decision at runtime
# (main.cpp soulfire_chooser -> EnumerateTargetSets, source="Soulfire Eruption"); the distinct
# `soulfire_targets` type / WriteSoulfireDecisionJson is dead code, never emitted. So expect
# `target`, not `soulfire_targets`. (Crackle with Power is the same pattern.) Verified by live
# trace: Soulfire cast -> `target` decision, source="Soulfire Eruption", 256 (=2^8) subset opts.
NAME_CHOICES = {
    # Kaheera's companion action is a starting-deck/sideboard rule rather than a
    # cards.json parameter. Both `companion` and `companioncast` are main-phase
    # plan actions; the viewer exposes each on its outside-game card thumb.
    "Kaheera, the Orphanguard": "main_phase",
    "Soulfire Eruption": "target",
    # Ezuri, Renegade Leader's "{2}{G}{G}{G}: Elf creatures you control get +3/+3" rides the combat
    # converter (ApplyFirebreathing), whose AMOUNT is the turn-keyed `firebreathe` decision
    # (--firebreathe-prompt; the sweep's step() passes it now, as the viewer always has). Keyed by
    # NAME rather than team_pump_cost so the Lathliss deferral below is not silently re-scoped.
    # AccomplishedAlchemist 2026-10-19 (sweep seeds 80003/80006/80008 read it as "silent").
    "Ezuri, Renegade Leader": "firebreathe",
    # Assault Formation's "{2}{G}: Creatures you control get +0/+1" rides the same combat converter (toughness-priced
    # for attackers that assign damage by toughness): the AMOUNT is the turn-keyed `firebreathe` decision.
    "Assault Formation": "firebreathe",
    "Purphoros, God of the Forge": "firebreathe",
}

# ---------------------------------------------------------------------------
# BOARD-ACTIVATION MANIFEST: cards.json parameter -> the marker its plan action MUST carry in the
# human-play decision JSON. This is the FIFTH wiring site tools/play/DECISIONS.md describes ("an
# ability of a permanent ALREADY IN PLAY"), and until 2026-08-25 nothing checked it: every one of
# these params was classified in NAME_CHOICES as "rides main_phase", a claim the audit asserted and
# never verified. Four abilities were unreachable by a human behind that unverified claim --
# Deathrite Shaman's graveyard exile (a plan action with no `activate` flag, so no board thumb),
# Mutavault's animate and Sliver Hive's token ability (no Action::Kind AT ALL -- greedy mana sinks),
# and Twinshot Sniper's Channel (a from-HAND ability serialised identically to casting the creature).
#
# Each entry: param -> (marker, predicate). `marker` is either "activate" (the flag alone is enough,
# because `cast=<name>` is unambiguous for that kind) or "verb:<v>" (the kind needs its own LineSpec
# verb because `cast=<name>` would collide with a hand cast of the same-named card).
#
# The check is: for every deck card carrying the param, did the sweep ever OFFER a plan action with
# that marker? Never offered while the source did reach play = HARD MISS (the ability is unusable).
# Source never reached play = UNVERIFIED (soft), same policy as the decision-type sweep.
def _activation_marker(a):
    """Every marker string a single plan-action JSON satisfies."""
    out = set()
    if a.get("activate"):        out.add("activate")
    if a.get("verb"):            out.add("verb:" + a["verb"])
    if a.get("channel"):         out.add("verb:channel")
    return out


# A sub-decision can live EITHER as its own resolution frame OR as a key on a plan action, and a
# decision that moves from the first form to the second must not read as "the type disappeared".
# Replicate did exactly that (2026-08-26): the count is now Action::replicate_count, priced into
# the cast, and the resolution dialog survives only as the fallback for a cast no plan variant
# covered -- so a short sweep can legitimately see the key many times and the frame never. Offering
# the choice at queue time IS surfacing it, so the key satisfies the type.
PLAN_KEY_SATISFIES = {
    "replicate_count": "replicate",
}

# The third field is where the ability's own COST lives: a param name holding a mana-cost string or
# a generic int, or None for a free ({T} / counter / loyalty) activation. It is what separates "the
# engine cannot wire this" (a HARD miss) from "the sweep never had the mana" (UNVERIFIED) -- without
# it a {5} ability like Sliver Hive's reads as broken in any short sweep.
def _board_activation_exempt(key, params):
    """A SELF-sac mana source (Lotus Bloom, Tinder Farm, Dwarven Ruins) carries NO `activate` chip by USER
    ruling 2026-09-04 ("Dwarven ruins doesn't need a dedicated activated ability in the viewer. You can just
    sacrifice it when we need to."): the human declares the spells and the engine cracks it as an implicit
    mana source (src/main.cpp `self_sac_mana`). Only the variants that keep the chip there -- a creature
    outlet, a haste rider, a crack that eats ANOTHER land -- are expected to surface `activate`. Mirror of
    main.cpp's predicate, so the gate cannot demand a chip the viewer deliberately omits (Storage Lands
    2026-11-29: Tinder Farm + Lotus Bloom read as a HARD MISS in a deck with no other activation)."""
    if key != "sac_for_mana_amount":
        return False
    return not (params.get("sac_creature_outlet") or params.get("sac_for_mana_grants_haste")
                or params.get("sac_for_mana_victim_land_subtype"))


BOARD_ACTIVATIONS = {
    "tap_creates_tokens_per_controlled_subtype": ("activate",       truthy,   None),  # Krenko's {T}
    "sac_creature_outlet":                       ("activate",       truthy,   "sac_creature_cost"),
    "sac_for_mana_amount":                       ("activate",       positive, None),  # Lotus crack
    "activated_reveal_top_cost":                 ("activate",       truthy,   "activated_reveal_top_cost"),
    "loyalty_abilities":                         ("activate",       truthy,   None),  # planeswalkers
    "garth_copy_ability":                        ("activate",       truthy,   None),  # Garth's tap
    "untap_creature_cost":                       ("activate",       truthy,   "untap_creature_cost"),
    "team_pump_cost":                            ("activate",       truthy,   "team_pump_cost"),
    # Flinthoof Boar (Boars I1): "{R}: This creature gains haste until end of turn" -- ActivatePump mode 6,
    # offered only while the creature is summoning-sick with combat ahead (SelfHasteActivationLive).
    "self_haste_cost":                           ("activate",       truthy,   "self_haste_cost"),
    "self_lose_defender_cost":                   ("activate",       present,  "self_lose_defender_cost"),
    "divinity_counter_cost_put_creature_cards_from_hand": ("activate", truthy, None),
    "firebreathing_discard":                     ("activate",       truthy,   "firebreathing_cost"),
    "attach_all_equipment_cost":                 ("verb:attachall", truthy,   "attach_all_equipment_cost"),
    "tap_put_from_hand_cost":                    ("verb:sfput",     truthy,   "tap_put_from_hand_cost"),
    "aura_swap_cost":                            ("verb:auraswap",  truthy,   "aura_swap_cost"),
    # AccomplishedAlchemist (2026-10-18): the activated untappers, `untapact=` (blink-shaped: the TARGET
    # is the decision; the source number pins one of two same-named Staffs / Umbras). The SOURCE that
    # carries the param is the activation's source for all but Galvanic, whose grant is activated FROM
    # its paired creature -- the marker still rides that plan action, so the sweep check holds.
    "untap_enchanted_cost":                      ("verb:untapact",  truthy,   "untap_enchanted_cost"),
    "soulbond_grants_untap_self_cost":           ("verb:untapact",  truthy,   "soulbond_grants_untap_self_cost"),
    "untap_target_creature_cost":                ("verb:untapact",  truthy,   "untap_target_creature_cost"),
    "untap_pump_cost":                           ("verb:untapact",  truthy,   "untap_pump_cost"),
    # (chunk C2b) The closed-form untap LOOP rides the SAME four params: the plan action is the same
    # ActivateUntap (verb "untapact" + "untap_loop": true in the plan JSON), written `untaploop=` on the
    # line by linebuild.js -- so no new manifest entry; DECISIONS.md carries its own row.
    "tap_lifegain_cost":                         ("verb:taplife",   truthy,   "tap_lifegain_cost"),  # Staff {2},{T}
    "self_ping_damage":                          ("verb:selfping",  positive, None),  # Stuffy Doll's {T}
    # Creature Burn (USER 2026-11-21: "add the option to manually tap"): a tap pinger's MANUAL {T} ping, a
    # standalone human-only plan (TurnSolver::AppendHumanManualPingPlans), verb tapping=. Its auto-taps stay
    # folds (the `target` row in the decision manifest above).
    "tap_ping_damage":                           ("verb:tapping",   positive, None),  # Fireslinger / Pyromancer / Vulshok {T}
    "equip_cost_generic":                        ("verb:equip",     truthy,   "equip_cost_generic"),
    # Lizard Blades: reconfigure's ATTACH half rides the Equip kind, so it is offered as verb:equip at
    # the reconfigure cost. (Its UNATTACH half is a verbless `activate` ActivatePermAbility on the
    # attached chip -- `cast=Lizard Blades` cannot collide with a hand copy on a one-copy list; a list
    # with 2+ reconfigure copies would need an `unattach=` verb, the taplife= shape. It is reachable
    # only once the piece is attached, so it is checked by test/unit/test_reconfigure.cpp, not here.)
    "reconfigure_cost":                          ("verb:equip",     truthy,   "reconfigure_cost"),
    "equip_combat_damage_charges":               ("verb:jittemode", truthy,   None),  # spends a counter
    "tap_graveyard_exile_damage":               ("verb:gyexile",   positive, 3),
    "gy_exile_instant_sorcery_drain":            ("verb:gyexile",   positive, 1),     # "{B}, {T}"
    "gy_return_cost":                            ("verb:gyreturn",  truthy,   "gy_return_cost"),
    "gy_play_cost":                              ("verb:gyplay",    truthy,   None),  # Kaldring {T}
    "ice_counter_cost":                          ("activate",       truthy,   "ice_counter_cost"),
    # Vampires A2: Stromkirk Condemned's "Discard a card:" pump -- FREE (no mana, no {T}), so cost None;
    # `cast=Stromkirk Condemned` is ambiguous when a copy is in hand, so a human names the board
    # activation with the generic act=<name> token (LineSpec::board_acts). Voldaren Estate's Blood
    # creation keeps the verbless land convention above (cost: its printed {5}, an upper bound -- the
    # real cost is {5} minus the Vampires we control).
    "discard_team_pump_power":                   ("activate",       positive, None),
    "tap_blood_cost":                            ("activate",       truthy,   "tap_blood_cost"),
    # Kessig Wolf Run's pump: the verbless land convention (`cast=Kessig Wolf Run`), cost {X}{R}{G}.
    "tap_target_pump_cost":                      ("activate",       present,  "tap_target_pump_cost"),
    # Contested Cliffs' fight: the verbless land convention (`cast=Contested Cliffs`), cost {R}{G}.
    "tap_fight_cost":                            ("activate",       present,  "tap_fight_cost"),
    "tap_tutor_put_cost":                         ("activate",       present,  "tap_tutor_put_cost"),
    "target_pump_cost":                          ("activate",       truthy,   "target_pump_cost"),
    "remove_counter_destroy_art_ench_cost":      ("activate",       truthy,   "remove_counter_destroy_art_ench_cost"),   # Steelbane Hydra
    # Migloz, Maze Crusher (Beasts E): the oil pump and the oil vigilance grant are ActivatePump board activations.
    "firebreathing_remove_oil_counters":         ("activate",       truthy,   "firebreathing_cost"),
    "vigilance_menace_cost":                     ("activate",       truthy,   "vigilance_menace_cost"),
    # SelesnyaLifegain (2026-09-30). The Steppe keeps the verbless `cast=<land>` convention every
    # other land-borne PermAbilityMode uses (Shivan Gorge, Botanical Conservatory, Mariposa) -- a land
    # is never in the cast multiset for a real hand cast, so the name is unambiguous. VERIFIABLE
    # rather than structurally-never-offered like Bilbo's: the deck is 20 GW lands and {3}{W} is
    # routinely affordable with a Steppe untapped.
    "sac_lifegain_per_creature_cost":            ("activate",       truthy,
                                                  "sac_lifegain_per_creature_cost"),
    # Wellwisher needs its OWN verb: the action names the SOURCE, the deck runs two copies, and the
    # cost is {T} alone -- so `cast=Wellwisher` cannot be told apart from hard-casting the copy in
    # hand (the Deathrite `gyexile=` case), and the board_acts affordability probe cannot separate
    # them either because it only picks up costs with a positive mana value. cost_from None = free.
    "tap_lifegain_per_subtype":                  ("verb:taplife",   truthy,   None),
    # Vampires B: Captivating Vampire's steal (no mana -- five untapped Vampires) and Bloodline
    # Keeper's {B} transform get their OWN verbs for the taplife reason: the list runs two copies of
    # each, so `cast=<name>` cannot be told apart from hard-casting the copy in hand.
    "steal_tap_count":                           ("verb:steal",     positive, None),
    # Ancestor's Prophet's no-mana tap-five activation: its own verb for the steal= reason (Clerics C).
    "tap_subtype_cost_count":                    ("verb:tapgain",   positive, None),
    "transform_cost":                            ("verb:transform", truthy,   "transform_cost"),
    # Evolving Wilds / Terramorphic Expanse ({T}, Sacrifice -- cost ""), Myriad Landscape ({2}, {T},
    # Sacrifice) and Khalni Heart Expedition (three quest counters + sacrifice): the landsearch= verb
    # (a land is never cast; a Khalni may also sit in hand).
    "land_search_activation_cost":               ("verb:landsearch", present, "land_search_activation_cost"),
    "lifelink_grant_cost":                       ("activate",       truthy,   "lifelink_grant_cost"),  # Heliod {1}{W}
    "self_counter_cost":                         ("activate",       truthy,   "self_counter_cost"),    # Walking Ballista {4}
    "figure_two_cost":                          ("activate",       truthy,   "figure_two_cost"),
    "team_base_pt_cost":                        ("activate",       present,  "team_base_pt_cost"),   # Allosaurus Shepherd
    "defender_attack_grant_cost":               ("activate",       truthy,   "defender_attack_grant_cost"),   # Assault Formation {G}
    "discard_damage_cost":                      ("activate",       truthy,   "discard_damage_cost"),   # Sanctum of Shattered Heights {1}
    "tap_exchange_life_toughness":              ("activate",       truthy,   None),   # Tree of Redemption {T}
    "figure_four_cost":                         ("activate",       truthy,   "figure_four_cost"),
    "figure_eight_cost":                        ("activate",       truthy,   "figure_eight_cost"),
    "remove_counter_ping_damage":                ("activate",       positive, None),                   # Walking Ballista ping (counter cost)
    "can_animate":                               ("verb:animate",   truthy,   "animate_cost"),
    "tap_token_cost":                            ("verb:taptoken",  truthy,   "tap_token_cost"),
    # Westvale Abbey's sacrifice-five transform (Clerics E): the main_phase board activation rides the
    # Bloodline Keeper verb (transform=<source>); the five bodies are `sacrifice` prompts.
    "tap_sac_transform_cost":                    ("verb:transform", truthy,   "tap_sac_transform_cost"),
    "channel_cost":                              ("verb:channel",   truthy,   "channel_cost"),
    # Dimir House Guard's Transmute rides the Channel kind and its verb (a from-HAND activation).
    "transmute_cost":                            ("verb:channel",   truthy,   "transmute_cost"),
    # Maze's End I4: Talon Gates of Madara's "{4}: Put this card from your hand onto the battlefield" rides
    # the Channel kind (channel= verb; the plan JSON flags it hand_put, the GUI badges it "put").
    "hand_put_self_cost":                        ("verb:channel",   truthy,   "hand_put_self_cost"),
    # Heap Gate's Treasure ({1}, {T}, tap another untapped Gate): a verbless board activation.
    "tap_treasure_cost":                         ("activate",       present,  "tap_treasure_cost"),
    # NOT listed (deliberately): unearth_cost, for the eternalize reason below (a graveyard activation:
    # "source reached play" is the wrong evidence). Timeless Witness's eternalize_cost (activated from the GRAVEYARD --
    # "source reached play" is the wrong evidence for it, so this check would read every sweep where
    # the Witness was cast but never died as a hard miss) and Bilbo's life_gated_put_creatures_cost
    # (gated on 111 life, not on mana, so "affordable but never offered" is the NORMAL case). Both are
    # pinned by scenario/unit tests instead; see MAINPHASE_PARAMS.
    # gy_exile_creature_lifegain is the DEFAULT-OFF goldfish cut (MTG_SKIP_INERT_LIFEGAIN): the
    # engine deliberately does not enumerate it, so requiring it to surface would fail by design.
}


def _cost_mv(card, cost_from):
    """Mana value of a board activation's own cost. `cost_from` is an int (a literal MV), a param
    name holding either a mana-cost STRING ("{1}{W}") or a plain generic int, or None (free)."""
    if cost_from is None:
        return 0
    if isinstance(cost_from, int):
        return cost_from
    v = (card.get("parameters") or {}).get(cost_from)
    if isinstance(v, int):
        return v
    if isinstance(v, str):
        mv = 0
        for sym in re.findall(r"\{([^}]*)\}", v):
            mv += int(sym) if sym.isdigit() else 1
        return mv
    return 0


# ---------------------------------------------------------------------------
# INERT param registry: cards.json params that create NO interactive player choice, each with
# the reason. Together with MANIFEST (decision params) + NAME_CHOICES, this must cover EVERY
# param key any deck card uses. The self-guard (below) hard-fails on a param in NEITHER set --
# so a NEW mechanic added to cards.json cannot pass until it is explicitly classified as a
# decision (mapped to a type + wired per DECISIONS.md) OR as inert (added here, with the user's
# OK). This INVERTS the old default: the previous `CHOICE_PARAM_KEYS = set(MANIFEST.keys())`
# made the guard's `elif` unreachable (any unmapped param fell through silently -- exactly how
# `has_replicate` slipped). Now every potential decision is mapped by default; an unclassified
# param stops the gate for the user's call.
#
# SAFETY BIAS: when unsure whether a param creates a choice, do NOT list it here -- leave it
# unclassified so the guard surfaces it. Over-listing (marking a real decision inert) is the
# one dangerous error; under-listing just yields a longer, safe review list.
# ---------------------------------------------------------------------------
INERT_PARAMS = {
    # Wild Pair B2 (2026-12-25) -- replacement effects and constants, no choice. Provisional classification; collect
    # the Stage-6 user sign-off without blocking.
    "damage_to_opponents_doubled": "Gisela's damage doubling -- a replacement effect (CR 614), applies itself; no choice (the affected player's order choice never arises: doubling and halving hit different players)",
    "damage_to_self_prevent_half": "Gisela's half prevention -- a prevention effect (CR 615), applies itself; no choice",
    "damage_life_floor": "Elderscale Wurm's ongoing life floor -- a replacement effect, applies itself; no choice",
    "pay_life_draw_count": "Griselbrand: the draw count of the pay-life activation (rides pay_life_draw_life -> main_phase)",
    # Wild Pair B3 (2026-12-25) -- B1's Rhonas params, classified here. Provisional; collect the Stage-6 user sign-off.
    "attack_requires_other_power": "Rhonas's attack restriction -- a legality predicate read inside CanAttackFull; whether to attack rides the attack decision, no choice of its own",
    "target_pump_excludes_self": "Rhonas's 'another target creature' -- a target-legality filter on the target_pump_cost activation (main_phase); no choice of its own",
    # Wild Pair B4 (2026-12-25) -- B1's Arbiter param, classified here. Provisional; collect the Stage-6 user sign-off.
    "etb_each_player_life_becomes_highest": "Arbiter of Knollridge's 'each player's life total becomes the highest life total among all players' -- automatic ETB life set, no choice",
    # Wild Pair (a) (2026-12-25) -- Iona. USER: "For Iona I don't think we need to search her colour. You can choose the best one against the opponent based on cards in their deck and call it a day."
    "opponents_cant_cast_chosen_color": "Iona's colour -- ONE deterministic pick from the opponent's DECKLIST (USER 2026-12-25: not searched, not asked); shown to the viewer as an information line; read only by the free-turn lock",
    # Curses (2026-12-24): automatic Curse effects -- the only Curse choice is enchant_player's `target`.
    "enchanted_upkeep_damage": "Curse of the Pierced Heart: fixed damage to the enchanted player at its upkeep, no choice ('or a planeswalker' inert in goldfish)",
    "enchanted_upkeep_damage_per_curse": "Curse of Thirst: damage = Curses attached to the enchanted player at its upkeep, no choice",
    "enchanted_upkeep_sac_creature_or_lose_life": "Cruel Reality: at the enchanted player's upkeep THAT player sacrifices a creature (the passive opponent: its oldest, a fixed rule) or loses 5 -- no choice of ours; on a self-curse our creatures are identical Birds at our upkeep (identity fold, no prompt)",
    "enchanted_draw_life_drain": "Curse of Fool's Wisdom: fixed life drain per card the enchanted opponent draws, no choice (its madness is madness_cost's `madness` decision)",
    "enchanted_creatures_power": "Curse of Death's Hold: static -1/-1 to the enchanted player's creatures, no choice",
    "enchanted_creatures_toughness": "Curse of Death's Hold: static -1/-1 to the enchanted player's creatures, no choice",
    "destroy_target_unenchanted": "Brainspoil: a LEGALITY filter (the target must not be enchanted) on the existing targeted-destroy `target` decision, no choice of its own",
    # Cantrips automatic effects/metadata; provisional Stage-6 classification.
    "cast_token_keywords": "fixed keywords of the mandatory cast-created token, no choice",
    "cast_token_name": "fixed token display name, no choice",
    "cast_trigger_instant_sorcery_tokens": "mandatory own instant/sorcery cast token creation; no target or may",
    "cast_trigger_instant_sorcery_damage_each_opponent": "mandatory damage to EACH opponent, no target or mode",
    "draw_next_turn_upkeep": "mandatory delayed caster draw; targeting and top-card disposition have their own mapped choices",
    # Grozoth (USER 2026-12-29 Stage 6a sign-off): automatic state and filters, no separate viewer prompts.
    "cast_from_hand_enters_with_divinity_counters": "Myojin gets its divinity counter automatically on a hand cast; spending it rides the mapped divinity activation",
    "indestructible_with_divinity_counter": "Myojin's mandatory counter-dependent static ability; no accept/decline choice",
    "counter_first_noncreature_spell_each_turn": "Nullstone Gargoyle's mandatory symmetric trigger; it also counters our own first noncreature spell each turn, with no player choice",
    "tap_mana_doubler": "Mana Reflection's mandatory mana replacement; which source to tap is the ordinary mana payment choice",
    "tutor_exact_mv": "Grozoth's exact mana-value search filter; the tutor target rides etb_tutor_hand_count or transmute_cost",
    "dig_take_colorless": "Ancient Stirrings' legal-take filter; the actual take rides dig_take's dig prompt",
    "dig_take_optional": "Ancient Stirrings' take-nothing option is already in dig_take's dig prompt",
    # Triple Triad cluster -- mandatory statics, display and target filters only.
    # Provisional classification; collect the Stage-6 user sign-off without blocking.
    "controller_life_cant_change": "Platinum Emperion's mandatory static life lock; life changes/payments obey the rule, with no accept/decline choice",
    "library_top_look": "One with the Multiverse privately displays the current own library top; casting and playing that card remain explicit source variants",
    "untap_target_land_subtype": "Arbor Elf's Forest eligibility filter; which legal land to untap remains the untap_target_land main_phase target variant",
    "reduces_buyback_generic": "Memory Crystal's mandatory static reduction of an optional buyback cost; whether to pay buyback rides the buyback_cost main_phase variant",
    "anvil_spell_discount": "Semblance Anvil's mandatory static reduction after imprint; which card to imprint rides anvil_imprint_nonland free_cast",
    "cost_less_controlled_dragon_mv": "Earthquake Dragon's automatic cast cost reduction from controlled Dragons; casting remains the main-phase choice",
    "cost_less_per_basic_land_type": "Draco's automatic domain cast cost reduction; casting remains the main-phase choice",
    "cost_less_per_life_below_start": "Shadow of Mortality's automatic life-based cast cost reduction; casting remains the main-phase choice",
    "damage_reveal_nonland_mv": "Calibrated Blast's mandatory reveal and random bottom order; target choice rides targeting",
    "land_search_pair_distinct_subtypes": "Krosan Verge's first and second land search roles are chosen through the tutor_etb prompts",
    "land_search_subtype_alt": "Krosan Verge's second land subtype filter; the choice rides land_search_activation_cost",
    # Last Stand (2026-12-24) -- layer-4 land-type grants and dig details. Provisional; collect the USER's Stage-6 sign-off.
    "lands_you_control_all_basic_types": "Prismatic Omen / Dryad of the Ilysian Grove / Leyline of the Guildpact static land-type grant, read on demand; no choice",
    "each_land_gains_basic_type": "Urborg / Yavimaya static 'each land is a <type>' grant, read on demand; no choice",
    "nonland_permanents_you_control_all_colors": "Leyline of the Guildpact's layer-5 colour static (not applied; deferred for the Last Stand list, which has no permanent-colour reader -- NOT inert in general, e.g. Coalition Victory); no choice",
    "begin_game_on_battlefield_from_opening_hand": "Leyline of the Guildpact's opening-hand clause; a mainboard copy is REFUSED at setup (sideboard-only, reached by Glittering Wish), so no pregame choice is offered",
    "land_search_subtypes_any": "Farseek's any-of basic-type filter; which land to fetch rides the land search's existing tutor/target decision",
    "etb_dig_put_land_tapped": "Ignis Scientia: the dig's taken land enters tapped instead of going to hand; which land rides etb_dig_count",
    "per_land_type_opp_loses_life": "Last Stand's life-loss clause (target opponent forced: one opponent); no choice",
    "per_land_type_opp_loses_life_subtype": "Last Stand clause detail", "per_land_type_tokens_subtype": "Last Stand's token clause; no choice",
    "per_land_type_token_name": "token detail", "per_land_type_token_power": "token detail",
    "per_land_type_token_toughness": "token detail", "per_land_type_token_color": "token detail",
    "per_land_type_gain_life": "Last Stand's life-gain clause; no choice", "per_land_type_gain_life_subtype": "Last Stand clause detail",
    "etb_dig_bottom_random": "dig detail (rest to the bottom in random order; rides etb_dig_count)",
    "upkeep_domain_repeat": "Draco's domain reduction and repetition of the upkeep cost; the pay choice rides echo_cost",
    # Donate cluster (2026-12-09) -- statics and automatic triggers, no choice.
    "cant_win_opponents_cant_lose": "Abyssal Persecutor's static lock folded into the win predicate -- no choice",
    "ltb_controller_loses_life": "Illusions of Grandeur's leave trigger -- mandatory life loss for its last controller, no choice",
    # Keep Mana (2026-12-03) -- mana retention statics and automatic untap triggers. The bank fold that rides them
    # is a SOUND dominance fold (ManaPayment.cpp BankFoldTapAll), not a choice; the human still hand-taps via `tap=`.
    "retains_unspent_green_mana": "Omnath, Locus of Mana's 'you don't lose unspent green mana' -- a static replacement of the boundary emptying, no choice",
    "pump_per_unspent_green_mana": "Omnath's +1/+1 per unspent green mana -- a characteristic-style static read off the pools, no choice",
    "end_step_untap_lands": "Wilderness Reclamation's 'untap all lands you control' at our end step -- mandatory, untargeted; the bank fold after it is a sound dominance fold",
    "each_upkeep_untap_all": "Awakening's 'untap all creatures and lands' at each upkeep -- mandatory, untargeted; the bank fold after it (opponent's upkeep) is a sound dominance fold",
    "coin_win_luck": "Chance Encounter automatically gets one luck counter on each won flip",
    "coin_win_treasure": "Tavern Scoundrel automatically makes two Treasures on each won flip",
    "counter_target_instant_sorcery_only": "Muddle's target-type restriction; the existing target chooser supplies legal spells",
    "extra_turn_requires_coin_win": "Stitch's mandatory flip and conditional result; the flip-retention choice belongs to Thumb",
    "krark_cast_flip": "Krark's mandatory cast trigger; changing a copy's target uses the target chooser",
    "tutor_max_power": "Imperial Recruiter's printed-power eligibility filter; the tutor picker supplies legal targets",
    "upkeep_win_luck": "Chance Encounter's mandatory upkeep win threshold",
    # Walls (2026-12-01) -- statics and filters, no choice.
    "own_creatures_toughness_damage": "Assault Formation's 'each creature you control assigns combat damage equal to its toughness' -- a static rule, no choice",
    "own_defenders_toughness_damage": "Arcades, the Strategist's toughness-damage static for defenders -- a static rule, no choice",
    "defenders_can_attack": "Arcades, the Strategist's 'can attack as though it didn't have defender' -- a static permission; WHICH creatures attack is the standing attack exemption",
    "enters_watch_keywords": "keyword FILTER on an automatic enter trigger (Arcades: a creature with defender) -- legality, not a choice",
    "mana_per_creature_keyword": "Overgrown Battlement -- its tap yields {G} x the creatures you control with defender (a fixed colour and amount); whether to tap is the mana-payment exemption",
    # Clerics (2026-12-02)
    "etb_exile_until_leaves_types": "Fiend Hunter / Leonin Relic-Warder -- the printed type filter of the exile target (creature; artifact or enchantment), the payload of the dig choice classified via etb_exile_until_leaves_optional",
    # Storage Lands (2026-11-28)
    "sacrifice_when_no_creatures": "Drop of Honey's 'when there are no creatures on the battlefield, sacrifice this enchantment' -- a forced state trigger on itself, no choice",
    # Treefolk (2026-11-28) -- mandatory effects, fixed values, or opponent-owned choices.
    "pt_equals_forests_you_control": "Dungrove Elder's characteristic-defining P/T is fixed by Forest count",
    "pt_equals_forests_plus_treefolk_you_control": "Dauntless Dourbark's characteristic-defining P/T is fixed by Forest and Treefolk counts",
    "enters_with_minus_counters": "Wickerbough Elder enters with a fixed -1/-1 counter; its activated target uses the existing target decision",
    "remove_counter_destroy_art_ench_minus": "Wickerbough Elder's fixed -1/-1-counter removal cost; its activated target uses the existing target decision",
    "noncreature_cast_opponent_may_draw": "Heartwood Storyteller's may-draw choice belongs to the passive opponent, which always accepts",
    "evolve": "Scurry Oak's evolve condition and counter placement are mandatory",
    # Wellwisher Elves (2026-12-06) -- mandatory effects.
    "own_creature_enters_greater_power_self_counters": "Pelt Collector's intervening-if counter on itself when a bigger creature of ours enters -- mandatory, untargeted, no decision",
    "attack_lifegain_per_attacking_subtype": "Dwynen, Gilt-Leaf Daen's attack trigger ('gain 1 life for each attacking Elf you control') -- mandatory, untargeted, the amount is a computed count; WHICH creatures attack is the already-wired `attackers` decision",
    "counter_put_creates_squirrel": "Scurry Oak's optional untargeted token creation is provisionally auto-yes against the passive opponent",
    "etb_team_pump_power": "Great Oak Guardian's fixed team power bonus; target-player choice is provisionally own side",
    "etb_team_pump_tough": "Great Oak Guardian's fixed team toughness bonus; target-player choice is provisionally own side",
    "etb_team_untap": "Great Oak Guardian's fixed untap effect; target-player choice is provisionally own side",
    "etb_food_tokens": "Generous Ent creates a fixed number of Food tokens on entering; using a Food is a separate board activation",
    # Elves (2026-11-26) -- payloads and magnitudes of choices classified in MANIFEST.
    "multikick_enter_counters": "Joraga Warcaller -- enters with K +1/+1 counters, K fixed by the kick count already chosen (multikicker_cost -> main_phase), no choice of its own",
    "lord_per_own_plus_counter": "Joraga Warcaller -- a static lord whose bonus scales with the counters on it, no choice",
    "mana_per_own_power": "Marwyn, the Nurturer -- its tap yields {G} x its live power (a fixed colour and amount); whether to tap is the mana-payment exemption",
    "team_base_pt_power": "Allosaurus Shepherd -- the printed 5 of 'base power and toughness 5/5' (rides team_base_pt_cost -> main_phase), no choice",
    "team_base_pt_tough": "Allosaurus Shepherd -- the printed 5 toughness (rides team_base_pt_cost), no choice",
    "team_base_pt_subtype": "Allosaurus Shepherd -- 'each Elf creature you control': every matching creature, fixed (rides team_base_pt_cost), no choice",
    "empty_hand_draw_two_lose_one": "Blood Scrivener's mandatory draw replacement has no player choice",
    "etb_drain_devotion_color": "Gray Merchant's mandatory devotion drain has no player choice",
    "grants_deathtouch": "Death Baron's static keyword grant has no player choice",
    "gy_self_return_hand_max": "Dread Wanderer's hand-size legality condition; the activation choice rides gy_self_return_battlefield_cost",
    # Maze's End (I1, 2026-11-17).
    "damage_all_creatures_x_per_subtype": "Gates Ablaze -- an untargeted symmetric sweep ('each creature'), X fixed by the Gates you control at resolution: no target, no mode, no division, no 'may'. The only decision is whether to cast it (main_phase)",
    "alt_win_distinct_named_subtype": "Maze's End's win condition subtype -- a mandatory rules check at resolution, no choice",
    "alt_win_distinct_named_count": "Maze's End's win threshold (ten) -- a mandatory rules check at resolution, no choice",
    "all_nonbasic_land_types": "Planar Nexus -- a characteristic-defining static ability (every nonbasic land type), no choice",
    "tutor_land_enters_tapped": "Archdruid's Charm -- the found land enters tapped (fixed by the effect), no choice; the find itself rides tutor_land_to_battlefield's main_phase variants",
    "tutor_nonland_to_hand": "Archdruid's Charm -- a found nonland goes to hand (fixed by the effect), no choice",
    # Maze's End (I2, 2026-11-17).
    "gates_enter_untapped": "Gond Gate -- 'Gates you control enter untapped': a static replacement, no choice (it also overrides a forced-tapped put; ledger decision 5)",
    "mana_colors_of_controlled_subtype": "Gond Gate -- its reflected mana colours (the Gates you control could produce); the colour per tap is the mana-payment exemption",
    # Maze's End (I3, 2026-11-17).
    "static_extra_land_drops": "Exploration -- a static extra land drop; WHICH lands are played is the main_phase land drop the viewer already offers while a drop remains, no choice of its own",
    "untap_own_permanent_entering_tapped": "Amulet of Vigor -- a mandatory untap trigger; its order (before the land's own triggers) and the multi-Amulet float are sound dominances, no choice",
    "etb_choose_color_fixed": "the CLB Gates' printed colour, excluded from the etb_choose_color menu (the choice itself rides etb_choose_color -> choose_color)",
    "chosen_color_adds_basic_land_type": "Thran Portal -- the chosen basic land type is the colour chosen by etb_choose_color -> choose_color; no second choice",
    "draw_on_other_subtype_enter": "Guild Summit / Kili -- 'whenever a(nother) <subtype> you control enters, draw a card': a mandatory trigger (no 'may', no target), resolved at OnLandEntered / FireEtbWatchers",
    # Maze's End (I4, 2026-11-17).
    "mana_per_other_controlled_subtype": "Baldur's Gate -- the scaled mana ability's X (the other Gates you control); colour and amount are the mana-payment exemption (the Three Tree City shape), no choice",
    # Beasts F (2026-11-22).
    "mana_per_devotion": "Nykthos, Shrine to Nyx -- the scaled mana ability's X is the devotion to the CHOSEN colour (the Three Tree City shape, per colour); the colour is the mana-payment exemption in autonomous play (the payer branches every colour with devotion) and the human picks it as a per-colour pre-tap fed face (tap_fed, each face's N in tap_note), no separate decision",
    "enters_with_oil_counters": "Migloz, Maze Crusher -- the as-enters oil count (five), automatic; the oil is spent by the three activations, each surfaced on its own",
    "vigilance_menace_remove_oil": "Migloz, Maze Crusher -- the vigilance grant's oil COST (one counter); the activation rides vigilance_menace_cost -> main_phase",
    "remove_counter_destroy_art_ench_oil": "Migloz, Maze Crusher -- the destroy's oil COST (three counters); the TARGET rides remove_counter_destroy_art_ench_cost -> target / main_phase",
    "attack_choose_token_power": "Elder Gargaroth's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides attack_choose_one -> attack_mode",
    "attack_choose_token_toughness": "Elder Gargaroth's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides attack_choose_one -> attack_mode",
    "attack_choose_token_subtypes": "Elder Gargaroth's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides attack_choose_one -> attack_mode",
    "attack_choose_token_color": "Elder Gargaroth's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides attack_choose_one -> attack_mode",
    "attack_choose_lifegain": "Elder Gargaroth's life-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides attack_choose_one -> attack_mode",
    "attack_choose_draw": "Elder Gargaroth's draw-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides attack_choose_one -> attack_mode",
    "etb_choose_token_power": "Aether Channeler's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_choose_one -> attack_mode",
    "etb_choose_token_toughness": "Aether Channeler's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_choose_one -> attack_mode",
    "etb_choose_token_subtypes": "Aether Channeler's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_choose_one -> attack_mode",
    "etb_choose_token_keywords": "Aether Channeler's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_choose_one -> attack_mode",
    "etb_choose_token_color": "Aether Channeler's token-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_choose_one -> attack_mode",
    "etb_choose_draw": "Aether Channeler's draw-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_choose_one -> attack_mode",
    "toxic": "Bloated Contaminator -- toxic N: combat damage to a player also gives N poison counters (CR 702.164c), automatic, no choice",
    "combat_damage_dig_types": "Garruk's Harbinger -- the dig's take FILTER (Creature / Garruk), a legality predicate; WHICH match is taken rides combat_damage_dig_per_damage -> dig",
    "tap_fight_requires_subtype": "Contested Cliffs -- the own target's legality filter (a Beast); the TARGETS ride tap_fight_cost (both chosen on the live battlefield)",
    "tap_target_pump_per_subtype_both": "Basilisk Gate -- the pump's X (the Gates you control at resolution), a computed magnitude; the TARGET rides tap_target_pump_cost (chosen on the live battlefield)",
    # Mill: printed magnitudes and legality thresholds. Their action/target choices
    # are classified above; resolving these riders is mandatory.
    "cycling_mill_opponent": "mandatory mill count on cycling Fractured Sanity; cycling timing is the existing main_phase action",
    "destroy_target_creature_max_mv": "Fatal Push's base target-legality threshold; creature target is the existing target decision",
    "destroy_target_nonartifact": "Go for the Throat's target-legality filter (nonartifact); the creature target is the existing target decision",
    "destroy_target_nonblack": "Doom Blade's target-legality filter (nonblack); the creature target is the existing target decision",
    "destroy_target_also_planeswalker": "Bloodchief's Thirst's target-legality widening (creature or planeswalker); the target is the existing target decision",
    "destroy_target_nonland_permanent": "Abrupt Decay / Maelstrom Pulse's target-legality widening (any nonland permanent, both sides); the target is the existing target decision (mill_removal board click)",
    "destroy_same_name_too": "Maelstrom Pulse's PAYLOAD -- every other permanent with the target's name is destroyed with it, automatic; the target is the existing target decision",
    "kicked_destroy_target_uncapped": "Bloodchief's Thirst's kicked-face PAYLOAD (no mana-value cap) -- automatic; the kicked/unkicked choice rides kicker_cost",
    "gain_life_sacrificed_toughness": "Consuming Vapors -- you gain life equal to the sacrificed creature's toughness, automatic; the victim rides cast_target_player_sacrifices_creature -> sacrifice",
    "draw_if_any_graveyard_at_least": "Visions of Beyond's mandatory graveyard threshold, with no player choice",
    "draw_instead_if_threshold": "Visions of Beyond's mandatory replacement draw count, with no player choice",
    "landfall_mill_opponent": "printed mill count of an automatic landfall trigger; Hedron's target choice is classified separately",
    "revolt_destroy_max_mv": "Fatal Push's conditional target-legality threshold; creature target is the existing target decision",
    "spell_exile_opponent_until_mv": "Tasha's mandatory top-library exile threshold, with no target or mode choice",
    "spell_mill_opponent": "printed mill count; cast timing and Glimpse's player target are classified separately",
    # Spirits (2026-11-13, integrator C2): Skyclave Apparition's LTB.
    "ltb_exiled_owner_illusion_token": "mandatory LTB: the exiled card's owner creates an X/X Illusion (X = its MV) -- no target, no 'may', no choice",
    # Beasts (2026-11-21, integrator A): Thragtusk's LTB token, Cragplate Baloth's kicked counters, Kaheera's vigilance lord.
    "ltb_self_creates_tokens": "Thragtusk -- mandatory LTB: create N tokens of the printed spec -- no target, no 'may', no choice",
    "ltb_token_power": "token spec constant (Thragtusk's 3/3) on a mandatory LTB token -- no choice",
    "ltb_token_toughness": "token spec constant (Thragtusk's 3/3) on a mandatory LTB token -- no choice",
    "ltb_token_subtypes": "token spec constant (Thragtusk's Beast) on a mandatory LTB token -- no choice",
    "kicked_enters_with_plus_counters": "Cragplate Baloth -- the kicked face's as-enters +1/+1 counters; WHETHER to kick is kicker_cost's main_phase variant, no choice of its own",
    "grants_vigilance": "static subtype keyword lord (Kaheera, the Orphanguard) -- continuous, no choice",
    # Spirits (2026-11-13): Geist of Saint Traft's Angel and Spirit of the Labyrinth's guard.
    "attack_token_keywords": "token spec constant (Geist of Saint Traft's Angel 'with flying') -- printed keywords on a mandatory attack-trigger token; no choice",
    "attack_token_exile_end_of_combat": "mandatory delayed exile of the attack-trigger token at end of combat (Geist of Saint Traft) -- no 'may', no target, no choice",
    "each_player_draw_cap_per_turn": "static per-turn draw cap (Spirit of the Labyrinth), MODELLED in both worlds (core/DrawCap.h): a draw past the cap is ignored -- a rule, not a choice",
    "extra_turns_on_resolve": "mandatory extra turn after successful resolution; target-player choice is separate",
    "awaken_counters": "printed number of +1/+1 counters put on the chosen land; land choice is awaken_cost",
    "athreos_passage": "mandatory trigger for another owned creature's death; with one passive opponent, its pay-three-life choice has no human decision",
    "iroas_combat_guard": "menace and combat damage prevention have no decision or observable effect against the passive nonblocking opponent; provisional scope",
    "mogis_opponent_upkeep": "mandatory opponent upkeep trigger; the passive opponent chooses its sacrifice, if available",
    "ephara_upkeep_draw": "mandatory draw at each upkeep when another own creature entered last turn",
    # Shrines (2026-12-27; docs/design/shrines/).
    "upkeep_shrine_discard": "Honden of Night's Reach: mandatory, and the opponent chooses the cards. Only a 2HG game with two non-empty opposing hands asks which opponent (tutor_etb prompt)",
    "discard_damage_types": "Sanctum of Shattered Heights: which cards may be discarded; the choice is discard_damage_cost's",
    "discard_damage_subtypes": "Sanctum of Shattered Heights: which cards may be discarded; the choice is discard_damage_cost's",
    "discard_damage_per_own_subtype": "Sanctum of Shattered Heights: X is counted as it resolves; no choice",
    "mana_per_own_enchantment": "Serra's Sanctum -- its tap yields {W} x the enchantments you control (a fixed colour and amount); whether to tap is the mana-payment exemption",
    "upkeep_shrine_tokens": "Honden of Life's Web: mandatory Spirit tokens, one per Shrine; no choice",
    "upkeep_shrine_life": "Honden of Cleansing Fire: mandatory life gain; no choice",
    "shrine_trigger_doubler_min": "Sanctum of All's additional trigger is mandatory; each copy asks its own prompt through the doubled ability",
    "extra_upkeep_after_first": "Paradox Haze's additional upkeep is mandatory; the enchanted player is always ourselves (PROVISIONAL)",
    "first_main_shrine_mana": "Sanctum of Fruitful Harvest: the mana is a tappable source whose five faces pick the colour when it is first spent (PROVISIONAL)",
    "first_main_shrine_drain": "Sanctum of Stone Fangs: mandatory life loss and gain; no target",
    "inert_abilities_reviewed": "a reviewed marker, not an ability: the card's unmodelled abilities change nothing in the goldfish (PROVISIONAL deferrals)",
    "enters_with_gy_creature_counters": "Grave-Troll's as-enters counter count is mandatory, read from its controller's graveyard; no player choice",
    "own_creature_enters_opp_damage": "Purphoros's other-creature entry trigger deals its printed damage to every opponent; no target or optional choice",
    "damage_each_opponent": "Boltwave hits each opponent automatically; no target choice",
    "players_cant_gain_life_this_turn": "Skullcrack turn-scoped rule effect; no player choice",
    "damage_cant_be_prevented_this_turn": "Skullcrack turn-scoped rule effect; no player choice",
    "attack_defending_player_reveal_land_to_hand": "Goblin Guide attack trigger is mandatory; no player choice",
    "attack_exile_defender_top": "Ulamog, the Ceaseless Hunger exiles the defending player's top N cards on attack; mandatory trigger, no player choice (trigger event only)",
    # Midrange Burn: fixed arithmetic/cost semantics; the existing cast/tap actions own timing.
    "damage_per_nonbasic_land": "Price of Progress deals its printed multiple to EACH player from the live nonbasic count; no targets or chosen amount",
    "etb_damage_each_player_per_nonbasic_land": "Sunspine Lynx's ETB: damage to EACH player from that player's live nonbasic-land count (Price of Progress's resolver); untargeted, no chosen amount",
    "static_players_cant_gain_life": "Sunspine Lynx's static rule effect while on the battlefield; no player choice",
    "static_damage_cant_be_prevented": "Sunspine Lynx's static rule effect while on the battlefield; no player choice",
    # ---- Red Elementals, Thunderkin Awakener (2026-11-14). Payload of the attack_trigger_reanimate
    #      `gy_return_one` decision; classified inert by the integrator, PENDING USER OK per the self-guard
    #      (recorded in "docs/design/analysis-Red Elementals.md" -- surfaced, not blocking).
    "attack_trigger_reanimate_subtype": "Thunderkin Awakener's target filter (Elemental creature cards) -- narrows WHICH graveyard cards the gy_return_one pick offers, adds no choice",
    "attack_trigger_reanimate_toughness_lt_self": "Thunderkin Awakener's target filter (printed toughness < its live toughness) -- narrows the gy_return_one candidates, adds no choice",
    "attack_trigger_reanimate_sac_end_step": "Thunderkin Awakener's mandatory delayed sacrifice of the returned object at the next end step -- untargeted, no 'may', no choice",
    "tap_is_life_payment": "Fiery Islet's printed life payment is a mandatory mana-ability cost, not preventable damage; the mana activation is the existing tap action",
    # ---- Keep Mana phase B (2026-12-03): Kozilek, Eye of Ugin ----
    "cast_trigger_draw": "Kozilek, Butcher of Truth's 'when you cast this spell, draw four cards' -- MANDATORY cast trigger, no choice (the drawn cards show through the draw sink)",
    "reduces_spell_subtype_colorless_only": "Eye of Ugin's 'COLORLESS Eldrazi spells' scope of the static cost reduction, no choice",
    # ---- Unpredictable Cyclone phase 2 (2026-10-27) -- PROVISIONAL, pending the user's OK ----
    "cast_trigger_extra_turns": "Emrakul's 'take an extra turn after this one' -- MANDATORY cast trigger, no choice (display only: the turn bar's 'Turn N (extra k)', an event line, extra_turn/turn_seq in the decision JSON)",
    "annihilator": "Annihilator N -- the DEFENDING player's sacrifice (the passive opponent sacrifices oldest first, a fixed rule); not our choice, nothing to surface (event line only)",
    "put_into_graveyard_shuffles_graveyard": "Emrakul / Ulamog the Infinite Gyre: the owner shuffles their graveyard into their library -- MANDATORY trigger, no choice (event line)",
    # ---- LandfallElementals (2026-10-18) -- PROVISIONAL, pending the user's OK ----
    "landfall_self_pump_power": "Akoum Hellhound / Brushfire Elemental: 'this creature gets +2/+2 until end of turn' on each landfall -- MANDATORY, untargeted SELF pump, no choice (the land drop's timing is the decision and rides main_phase via Plan::land_slot)",
    "landfall_self_pump_toughness": "toughness half of the landfall self pump (rides landfall_self_pump_power) -- no choice",
    # ---- LandfallElementals lfe-fury (2026-10-18) -- PROVISIONAL, pending the user's OK ----
    "produces_any_combination": "Smokebraider's mana-ability SHAPE (two units, each of any colour) -- which colours a tap makes is a payment allocation the payer settles for the cast being paid (the Somberwald Sage produces_one_color precedent), not a player decision; the viewer's pre-tap never offers a creature-only source",
    "mana_only_subtype_abilities": "Smokebraider's restricted-mana legality FILTER ('or activate abilities of Elementals') -- narrows which abilities its mana may pay; creates no choice (the mana_only_subtype precedent)",
    "tap_put_from_hand_creature_only": "Incandescent Soulstoke's put filter detail ('an Elemental CREATURE card'; rides tap_put_from_hand_cost -> verb:sfput)",
    "tap_put_grants_haste": "Incandescent Soulstoke's put rider -- the put creature gains haste until end of turn, automatic",
    "tap_put_sac_at_end_step": "Incandescent Soulstoke's delayed trigger -- the put creature is sacrificed at the beginning of the next end step, automatic (no choice)",
    # ---- NivMizzetCombo (2026-10-17) -- PROVISIONAL, pending the user's OK ----
    "sac_for_mana_requires_tap": "Generator Servant's {T}-in-cost: a LEGALITY restriction (summoning sickness, CR 302.6) on an already-mapped sac-for-mana activation; it removes an option, creates none",
    "sac_for_mana_grants_haste": "Generator Servant's haste rider: which {C} pays a creature spell is a payment attribution folded SOUNDLY (one tagged {C} first, identical mana -- TakeHasteFloatForCreatureSpell), not a player decision; whether to crack rides main_phase like sac_for_mana_amount",
    # ---- Vampires A2 (2026-10-18) ----
    "activate_only_if_opp_lost_life": "Falkenrath Pit Fighter's activation RESTRICTION (any opponent life loss this turn) -- a legality gate on the activation, not a choice",
    "discard_team_pump_toughness": "Stromkirk Condemned pump detail (rides discard_team_pump_power -> discard / activate)",
    "discard_team_pump_subtypes": "Stromkirk Condemned pump recipient filter ('Vampires you control' -- exhaustive, no target)",
    "activate_once_each_turn": "'Activate only once each turn' RESTRICTION (per object) -- a legality gate, not a choice",
    "activate_only_if_attacked_this_turn": "Boast's 'Activate only if this creature attacked this turn' RESTRICTION (Usher of the Fallen) -- a legality gate on the pay_token_cost activation (offered as a main_phase plan action in the human's main 2), not a choice",
    "tap_blood_cost_less_per_subtype": "Voldaren Estate's Blood cost reduction (per Vampire we control, counted at activation) -- a cost detail, not a choice",
    "haste_if_opp_life_at_most": "Bloodghast's conditional haste (opponent at 10 or less life) -- a static, no choice",
    # ---- Kessig Wolf Run (2026-10-22) -- the pump's magnitudes and its keyword rider ----
    "tap_target_pump_power": "Kessig Wolf Run's +N/+0 per X -- a printed magnitude (rides tap_target_pump_cost -> target)",
    "tap_target_pump_tough": "Kessig Wolf Run's +0 toughness -- a printed magnitude",
    "tap_target_pump_grants_trample": "Kessig Wolf Run's trample rider -- a printed grant, structurally inert (no blocker path); no choice",
    # ---- Vampires A1 (2026-10-18). Classified inert by the integrator; PENDING USER OK per the self-guard
    #      (recorded in docs/design/analysis-Vampires.md -- surfaced, not blocking).
    "hellbent_upkeep_draw": "Asylum Visitor's upkeep trigger -- MANDATORY (draw a card and lose 1 life), an intervening-if on the hand being empty; no choice",
    "hellbent_upkeep_life_loss": "Asylum Visitor's life-loss magnitude -- a printed constant",
    "hellbent_upkeep_each_player": "Asylum Visitor also watches the opponent's upkeep -- a printed scope, no choice",
    "upkeep_draw": "Phyrexian Arena's upkeep trigger -- MANDATORY and unconditional (draw a card and lose 1 life, once per Arena); no choice",
    "upkeep_life_loss": "Phyrexian Arena's life-loss magnitude -- a printed constant",
    "opponent_discard_plus_counters": "Tourach, Dread Cantor's watcher -- a MANDATORY +1/+1 counter per card an opponent discards; no choice",
    "kicked_etb_opponent_discards_random": "Tourach's kicked ETB -- the opponent discards two cards AT RANDOM (seeded; no choice), 'target opponent' forced to the addressed head; WHETHER to kick is kicker_cost's main_phase variant",
    # ---- AccomplishedAlchemist (2026-10-18) ----
    "self_untap_cost": "Staff of Domination's '{1}: Untap this artifact' -- paid AUTOMATICALLY ahead of a repeat of one of its {T} abilities while it is tapped (never an action of its own: untapping an untapped Staff does nothing), so never a choice",
    "untap_pump_power": "Seedcradle Witch's +3/+3 payload (rides untap_pump_cost -> verb:untapact)",
    "untap_pump_tough": "Seedcradle Witch's +3/+3 payload (rides untap_pump_cost -> verb:untapact)",
    "tap_lifegain_flat": "Staff of Domination's flat 'gain 1 life' amount -- the payload of the taplife= activation (the loader derives tap_lifegain_cost from it), not a choice",
    "tap_lifegain_sacrifice_self": "Food Token's sacrifice is a cost of the taplife= board activation; choosing that activation is the main_phase decision",
    # ---- Galadriel (2026-10-17) ----
    "mana_colors_of_graveyard_legends": "The Grey Havens' colour mode -- WHICH colour a tapped mana source makes is a payment question (the standing mana-payment exemption), not a player-facing decision",
    # ---- Landfall triggers (2026-10-15; OnLandEntered, core/SpellEffects.h) ----
    "landfall_creates_tokens": "automatic landfall token (Rampaging Baloths' 4/4 Beast, Omnath's 5/5 Elemental) -- MANDATORY in the current Oracle of both, no choice",
    "landfall_token_power": "landfall token spec constant", "landfall_token_toughness": "landfall token spec constant",
    "landfall_token_subtypes": "landfall token spec constant", "landfall_token_color": "landfall token spec constant (may hold several colour letters)",
    "landfall_token_keywords": "landfall token spec constant",
    "landfall_counters_each": "Avenger of Zendikar's 'you MAY put a +1/+1 counter on each Plant creature you control' -- all-or-nothing, resolved YES by a stated dominance (a +1/+1 counter on our own creature is never worse vs the passive opponent; the one mechanic it could hurt, undying, exists on no card) -- DISCLOSED 6a, PROVISIONAL",
    "landfall_counters_each_subtype": "landfall each-<subtype> counter filter (rides landfall_counters_each)",
    "landfall_target_subtype": "landfall target filter (rides landfall_target_counters, which IS surfaced)",
    # ---- Scute Swarm / Scythecat Cub (2026-10-23, Landfall screening candidates) -- PROVISIONAL, pending the user's OK ----
    "landfall_copy_self_at_lands": "Scute Swarm's 'if you control six or more lands, create a token that's a copy of this creature instead' -- a resolution-time CONDITION on the landfall token, MANDATORY, no target, no choice",
    "landfall_target_any_creature": "landfall target filter 'target creature you control' (Scythecat Cub; rides landfall_target_counters, which IS surfaced through the `target` board-click)",
    "landfall_additional_combat": "Moraug's 'if it's your main phase, there's an additional combat phase after this phase ... untap all creatures you control' -- MANDATORY, no target, no choice; each additional combat re-asks the existing per-combat pickers and is logged as its own COMBAT phase -- PROVISIONAL",
    "attack_count_team_power": "Moraug's static '+1/+0 for each time it has attacked this turn' -- automatic, no choice",
    "landfall_target_second_doubles": "Scythecat Cub's 'if this is the second time this ability has resolved this turn, double the counters instead' -- WHICH resolution doubles is fixed by the rules, not chosen; its target rides the same surfaced `target` board-click",
    "landfall_lifegain": "automatic landfall lifegain (Courser of Kruphix), through GainLife -- no target, no choice",
    "land_search_count": "how many lands the search may find ('up to N') -- the pick rides the land-search fire-site param -> tutor_etb; the human may stop early with -1",
    "land_search_allow_partial": "Myriad's autonomous searched pick retains zero, one and two basics; the human tutor_etb prompts already permit early stop",
    "horn_draw_on_land_play": "mandatory draw for each Horn when a land is played; no player choice",
    "mine_extra_draw": "mandatory additional draw at each player's draw step while untapped; no player choice",
    "land_search_basic_only": "search FILTER ('basic land card', the Basic supertype) -- legality, not a choice; the pick rides tutor_etb",
    "land_search_subtype": "search FILTER (Nature's Lore / Three Visits: 'a Forest card', the Forest land SUBTYPE, basic or not) -- legality, not a choice; the pick rides tutor_etb (Hydras I2b 2026-11-11; pending USER sign-off)",
    "land_search_share_land_type": "search FILTER (Myriad Landscape: the picks share a land type) -- legality, not a choice; the second tutor_etb prompt offers only matching basics",
    "land_search_to_hand": "DESTINATION split (Cultivate: one to the battlefield, one to hand) -- the human's prompt order IS the split (prompt 1 = battlefield, prompt 2 = hand); the search fans every ordered split",
    "land_search_tapped": "static entry state of the found land(s) ('onto the battlefield tapped') -- not a choice",
    "land_search_optional": "'you MAY search' (Primeval Titan) -- the human declines with -1 on the first tutor_etb prompt; the search collapses it to searching by dominance (PROVISIONAL, disclosed 6a)",
    "land_search_activation_taps": "COST detail ({T} in the activation cost) -- rides land_search_activation_cost -> verb:landsearch",
    "land_search_activation_remove_quest": "COST detail (Khalni: remove three quest counters) -- rides land_search_activation_cost -> verb:landsearch",
    "land_search_activation_sacrifice_self": "COST detail ('Sacrifice this') -- rides land_search_activation_cost -> verb:landsearch",
    "land_search_activation_life_cost": "COST detail ('Pay 1 life' on a fetchland) -- automatic payment on the surfaced landsearch activation",
    "gy_return_at_random": "Haunted Fengraf: WHICH creature returns is RANDOM (a seeded draw at resolution), never a player choice -- the viewer must not offer a pick; the activation itself is verb:gyreturn (value @random)",
    "landfall_quest_counters": "Khalni Heart Expedition's 'you MAY put a quest counter' -- resolved YES by dominance (a quest counter only feeds the optional activation; one more never removes an option), the quest_counter_per_attacker precedent -- DISCLOSED 6a, PROVISIONAL",
    "etb_tokens_per_land": "automatic ETB token count per land you control (Avenger of Zendikar / Phylath), no choice",
    "etb_tokens_per_land_basic_only": "ETB per-land count filter -- BASIC lands only (Phylath), via IsBasicLandCard",
    # ---- Mossborn Hydra (2026-10-22, a Landfall screening candidate) -- PROVISIONAL, pending the user's OK ----
    "landfall_double_self_counters": "Mossborn Hydra's 'double the number of +1/+1 counters on this creature' -- MANDATORY, no target, no choice (CR 701.10e put through DoublePlusCounters); the viewer shows the counter badge",
    "enters_with_plus_counters": "'This creature enters with N +1/+1 counters on it' -- an as-enters REPLACEMENT (CR 614.1c), MANDATORY, no choice; the viewer shows the counter badge",
    "enters_with_plus_counters_per_other_subtype": "Kinsbaile Borderguard's mandatory as-enters counter count, fixed by other Kithkin controlled; no player choice",
    # ---- Courser of Kruphix's static clauses (2026-10-15) ----
    "library_top_revealed": "Courser of Kruphix's 'Play with the top card of your library revealed' -- DISPLAY ONLY in goldfish (the search is clairvoyant; the passive opponent reads nothing). The viewer shows it as me.library_top while a revealer is ours; no choice",
    # ---- Giants (2026-09-22) ----
    "attack_trigger_damage_any": "Inferno Titan's attack half -- automatic 3 damage; 'divided among one, two, or three targets' collapses to the opponent's face in the goldfish (the opponent never blocks and its spawns are worth 0, so the face is strictly optimal). The etb_damage_any / dragon_ping_on_enter precedent. DISCLOSED in 6a",
    "attack_trigger_damage_each_opponent": "Tectonic Giant mode A payload -- automatic once the MODE is chosen; the mode itself is the decision and rides attack_trigger_modal -> attack_mode",
    "attack_trigger_impulse_playable": "how many of the exiled cards become playable (1) -- a constant of the card, not a choice; WHICH one rides attack_trigger_impulse_exile -> dig",
    "attack_trigger_impulse_expiry_next_turn": "staged-card duration ('until the end of your next turn') -- a constant, not a choice",
    "attack_sac_fling_double_subtype": "which subtype DOUBLES the fling damage ('was a Giant') -- a legality/payload rider, not a choice; the victim pick rides attack_sac_fling -> sacrifice",
    "damage_all_creatures": "Pyroclasm -- an untargeted symmetric sweep ('each creature'), so there is no target, no mode, no division and no optional 'may'. The only decision is whether to cast it, which is the always-wired main_phase plan",
    "damage_each_creature_and_player": "Flamebreak -- fixed damage to each eligible creature and each player, with no target, mode, division, or optional 'may'. The main_phase plan offers whether to cast it",
    "wheel_discard_hands_then_draw": "Wheel of Fortune -- each player discards their whole hand and draws a fixed seven; there is no discard choice, target, mode, or optional 'may'. The main_phase plan offers whether to cast it",
    "any_creature_enters_self_counters_power": "Hamletback Goliath -- the 'you may' is free and strictly dominated in the yes direction (bigger body, bigger fling, survives Pyroclasm), so it is auto-yes by DOMINANCE, not by heuristic; X is fixed by the entrant's power and the counters go on this creature, so there is nothing to pick",
    "static_self_pump_per_other_subtype": "Borderland Behemoth -- a static continuous self-buff; no choice",
    "static_self_pump_power": "Borderland Behemoth self-pump magnitude -- a constant",
    "static_self_pump_tough": "Borderland Behemoth self-pump magnitude -- a constant",
    # ---- Melira Pod (2026-09-04) ----
    "tutor_max_mv": "tutor target FILTER (Ranger of Eos 'mana value 1 or less') -- legality, not a choice; the pick rides tutor_to_hand -> sac_tutor/main_phase",
    "tutor_nonlegendary": "tutor target FILTER (Woodland Bellower 'nonlegendary') -- legality, not a choice; the pick rides tutor_to_battlefield_single -> main_phase tutor_target variants + '(decline search)'",
    "tutor_max_toughness": "tutor target FILTER (Recruiter 'toughness 2 or less') -- legality, not a choice; the pick rides tutor_to_hand -> main_phase/tutor_etb",
    "tutor_mv_max_is_x": "tutor MV cap = the chosen X (Chord of Calling) -- a legality filter; the X itself rides the chosen_x plan-variant axis -> main_phase",
    "pod_taps": "Birthing Pod {T} constant -- not a choice",
    "pod_activation_cost": "Birthing Pod activation mana cost -- a printed constant; the (victim, fetch) choices ride pod_mv_delta -> main_phase",
    "etb_destroy_opp_creature": "automatic ETB destroy (largest opponent creature -- heuristic pick, disclosed 6a); fires in the 8-of-10 spawn game indices (USER correction 2026-09-05 -- an earlier note here wrongly claimed no legal target ever exists), payoff ~0 since spawns never attack or block",
    "etb_tap_opp_creature": "automatic ETB tap (largest opponent creature -- heuristic pick, disclosed 6a); payoff provably unobservable: no engine path reads an OPPONENT permanent's tapped state, and the passive opponent has no untap step for the don't-untap rider to skip. PROVISIONAL",
    "pt_equals_snow_permanents_you_control": "characteristic-defining P/T (live snow count) -- automatic",
    "pt_equals_snow_permanents_on_battlefield": "characteristic-defining P/T (live global snow count) -- automatic",
    "damage_equals_snow_permanents": "computed damage (live snow count on resolution) -- the target pick rides targeting -> target",
    "ice_counters_are_snow": "static type-changing grant (layer 4) -- automatic",
    "ice_counters_dont_untap": "static untap gate -- automatic",
    "upkeep_snow_threshold": "mandatory intervening-if upkeep trigger (no 'may') -- nothing to choose",
    "upkeep_sac_creates_token": "token creation, mandatory -- no choice",
    "upkeep_sac_token_power": "token spec constant", "upkeep_sac_token_toughness": "token spec constant",
    "upkeep_sac_token_subtypes": "token spec constant", "upkeep_sac_token_keywords": "token spec constant",
    "upkeep_sac_token_legendary": "token spec constant (legend rule is a state-based action)",
    "etb_self_draw": "mandatory untargeted ETB draw (Ice-Fang Coatl / Arcum's Astrolabe)",
    "filter_no_free_colorless": "mana-mode constant (no free {C} mode); color auto-resolved in payment",
    "gy_play_requires_supertype": "gy-play legality FILTER -- the pick rides gy_play_cost -> main_phase (GYP#)",
    "gy_play_permanent_only": "gy-play legality FILTER -- as above",
    "gy_play_enters_tapped": "enters-tapped rider, forced -- no choice",
    "any_color_filter": "mana filter (color auto-resolved in payment) -- pre-existing gap, added with the Snow pass",
    "etb_discard_any_draw_bonus": "draw count constant (Celes '+1')",
    "other_creature_gy_enter_team_counters": "mandatory untargeted trigger (counter on EACH creature) -- nothing to choose",
    "prevents_minus_counters": "static replacement (Melira) -- automatic",
    "reduces_minus_counters_by_one": "static replacement (Vizier) -- automatic",
    "persist": "triggered return, mandatory, no choice (the -1/-1 counter routes through the statics)",
    "undying": "Geralf's Messenger: triggered return with a +1/+1 counter, mandatory, no choice",
    "etb_target_opp_loses_life": "Geralf's Messenger: 'target opponent loses 2 life' -- the only legal target is the one opponent (2HG: one head's worth off the shared pool), so the target is a forced non-choice",
    # ---- Fungus (2026-09-17) ----
    "spore_upkeep_self": "mandatory untargeted upkeep trigger (put a spore counter on this creature) -- nothing to choose",
    "spore_upkeep_each_fungus": "mandatory untargeted upkeep sweep (a spore counter on EACH Fungus you control) -- not a target, exhaustive; trigger ORDER among the several spore triggers is a CR 603.3b choice but provably inert (every one only ADDS counters and none reads a count, so every ordering gives an identical board)",
    "spore_creates_tokens": "token count constant", "spore_token_power": "token spec constant",
    "spore_token_toughness": "token spec constant", "spore_token_subtypes": "token spec constant",
    "spore_token_color": "token spec constant",
    "quest_counter_per_attacker": "automatic attack trigger, one counter per DECLARED attacker; the printed 'you may' is modelled as always-take and is STRICTLY DOMINATED (no counter cap, no sacrifice-at-N clause, no cost, and the passive goldfish opponent creates no state in which fewer counters is better) -- disclosed 6a, provably inert",
    "quest_anthem_threshold": "conditional static anthem keyed on a live counter total -- automatic, no choice",
    "quest_anthem_power": "anthem spec constant", "quest_anthem_tough": "anthem spec constant",
    "doubles_tokens": "static replacement effect (CR 614) -- never on the stack, no choice. Ordering multiple copies is technically a CR 616.1 choice but provably inert: every copy applies the same x2 to the same event, so all orderings give 2^N",
    "doubles_counters": "static replacement effect (CR 614) -- as above",
    "endstep_blink_other": "the end-step blink's 'another' / 'other' self-exclusion -- a constant of the trigger whose choice endstep_blink_target surfaces",
    "creature_exiled_self_counters": "Soulherder's 'whenever a creature is exiled from the battlefield' watcher -- a mandatory untargeted counter on itself, nothing to choose",
    "enter_trigger_doubler_types": "Panharmonicon: a static trigger multiplier -- never on the stack, no choice of its own. The doubled triggers' choices are surfaced by THEIR params (a targeted ETB is asked once per instance)",
    "upkeep_tokens_per_plus_one_counter": "mandatory untargeted upkeep trigger (a Saproling per +1/+1 counter) -- count is read from board state, nothing to choose",
    "upkeep_token_color": "token spec constant",
    "sac_outlet_add_mana_any_color": "mana-outlet payload; WHICH Saproling is sacrificed rides the existing `sacrifice` decision and the COLOUR is resolved by the shared ChosenFloatColorCandidates fan as a main_phase plan variant (singleton {G} in this mono-green deck)",
    # ---- Fungus list revision (2026-09-24) ----
    "combat_damage_tokens_per_damage": "automatic combat-damage trigger (Shroofus Sproutsire), mandatory and untargeted -- no target, no mode, no 'may', no division. The COUNT is read from board state (the damage the creature actually dealt), the same shape as upkeep_tokens_per_plus_one_counter above. Trigger ORDER among the several simultaneous copies is a CR 603.3b choice but provably inert: each only ADDS tokens and none reads a count, so every ordering gives an identical board",
    "combat_damage_watch_subtypes": "trigger gating detail (which attackers' damage is counted) -- not a choice",
    "combat_damage_token_power": "token spec constant", "combat_damage_token_toughness": "token spec constant",
    "combat_damage_token_subtypes": "token spec constant", "combat_damage_token_color": "token spec constant",
    # ---- Brightcap Badger // Fungus Frolic (adventure, 2026-09-24) ----
    # NOT INERT, and deliberately not listed here: adventure_face_name. Casting the {3}{G} 3/4 and
    # casting the {2}{G} instant are two different spells sharing one card, which is exactly the
    # "a hand card with more than ONE way to be played needs a route in the palette for each" case
    # main.cpp states. It is wired as a cast route, not classified away.
    "adventure_parent_name": "the BACK-link on the adventure half, naming the creature to stage on resolution. Pure plumbing: the player never chooses it, and the adventure face is never in a decklist or a hand -- it is reachable only by taking the adventure route on the parent, which IS surfaced",
    "cast_creates_tokens": "fixed untargeted resolution payload (Fungus Frolic: 'create two 1/1 green Saproling creature tokens'). No target, no mode, no 'may', no division -- the count is printed on the card. The CHOICE that matters (adventure vs. hard cast) lives on the parent's cast route",
    "cast_created_token_power": "token spec constant", "cast_created_token_toughness": "token spec constant",
    "cast_created_token_subtypes": "token spec constant", "cast_created_token_color": "token spec constant",
    "cast_created_token_keywords": "token spec constant",
    "endstep_tokens_unconditional": "REMOVES the family's intervening-if ('if you gained life this turn') so the end-step token trigger is unconditional (Brightcap Badger). Dropping a condition cannot create a choice -- the trigger was already mandatory and untargeted when it fired at all",
    "granted_tap_mana_subtypes": "a static layer-6 ability grant (CR 611) that makes each Fungus/Saproling you control an additional mana source. It creates NO new decision TYPE: 'which source do I tap' is already a surfaced decision, resolved for the human through HumanPreTapFaces, and the granted bodies simply become more faces in that same list. The grant itself is never activated, targeted or ordered",
    "granted_tap_mana_color": "the colour the granted ability adds ({G}) -- a constant, not a 'mana of any color' fan",
    "dies_trigger_damage_each_opponent": "scales the death-watcher's face damage by OpponentHeads() (Slimefoot). Mandatory and untargeted -- 'each opponent' is not a choice at any head count",
    "dies_trigger_self_gain": "mandatory lifegain rider on the same death trigger, through the shared GainLife hook -- no target, no choice",
    "pay_token_count": "token count constant", "pay_token_power": "token spec constant",
    "pay_token_toughness": "token spec constant", "pay_token_subtypes": "token spec constant",
    "pay_token_color": "token spec constant",
    # Vitaspore / Deathspore Thallid -- TARGETED sac-outlet payloads. WHICH Saproling is
    # sacrificed already rides the existing `sacrifice` decision. The EFFECT target is resolved at
    # apply time from a ranked candidate list with the human chooser offered the full rules-legal
    # set (the PermAbilityMode::GrantLifelink shape), deliberately NOT one plan variant per target:
    # this archetype holds thirty-plus interchangeable Saprolings, so a per-target fan would be a
    # ~30-way branch per activation on the deck whose cost centre is exactly that powerset.
    "sac_outlet_grants_haste": "outlet payload (target creature gains haste UEOT); the victim rides the `sacrifice` type and the haste target is a ranked resolution pick with a human chooser over the full legal set",
    "sac_outlet_minus_power": "outlet payload constant (signed -N/-N UEOT, the Jitte convention); target as above",
    "sac_outlet_minus_tough": "outlet payload constant (signed -N/-N UEOT); target as above",
    "fading_counters": "Fading N (CR 702.32): the enters-with count, then a MANDATORY untargeted upkeep trigger -- remove one, or sacrifice if you cannot. No choice at either step (pay-or-sac is echo's shape, not fading's: fading has no cost to decline)",
    "fade_creates_tokens": "token count constant", "fade_token_power": "token spec constant",
    "vanishing_counters": "Vanishing N (CR 702.63, Keldon Marauders): the enters-with time-counter count, then a MANDATORY untargeted upkeep trigger -- remove one; sacrifice when the last comes off. No choice at either step",
    "ltb_damage_any": "Keldon Marauders' leave trigger -- automatic 1 damage; 'target player or planeswalker' collapses to the opponent's face in the goldfish (no planeswalker; self-damage never helps) -- the etb_damage_any precedent, no decision",
    "fade_token_toughness": "token spec constant", "fade_token_subtypes": "token spec constant",
    "fade_token_color": "token spec constant",
    "fade_ltb_destroys_created_tokens": "mandatory untargeted leaves-the-battlefield trigger (destroy all tokens created with this permanent) -- untargeted and exhaustive, nothing to choose",
    "combat_damage_token_keywords": "printed keywords on the combat-damage-created token, no choice",
    "etb_self_lifegain": "mandatory lifegain amount",
    "etb_damage_equals_power": "computed damage (live power substitution on etb_damage_any)",
    "sac_outlet_add_counter_to_self": "outlet payload constant (Carrion Feeder +1/+1) -- the victim choice rides the sacrifice type",
    "sac_outlet_self_pump_power": "outlet payload constant (Bloodthrone +2/+2 UEOT)",
    "sac_outlet_self_pump_toughness": "outlet payload constant (Bloodthrone +2/+2 UEOT)",
    "gy_exile_grow_counters": "Ooze payload constant", "gy_exile_grow_lifegain": "Ooze payload constant",
    "ltb_return_max_power": "LTB target filter (rides ltb_return_creatures -> revive)",
    "toughness_equals_creature_count": "computed P/T (CDA twin of power_equals_creature_count)",
    # ---- BreachingDragonstorm (2026-09-03) ----
    "cascade_count": "cascade instance count -- a printed constant ('Cascade, cascade' = 2), not a choice",
    "etb_exile_free_cast_max_mv": "oracle MV cap on Breaching Dragonstorm's free cast -- a printed constant",
    "damage_opp_creatures_mv_cast": "CFT damage clause: untargeted rules-forced sweep off the mv-cast accumulator -- nothing to choose, no decision surface",
    "self_bounce_on_etb_subtype": "BD Dragon-bounce: a mandatory ('return', not 'may') triggered ability -- fires from the universal enter cascade, no choice",
    # stats / computed values
    "damage": "damage amount", "draw": "draw count", "cast_draw": "draw count",
    "power_bonus": "stat bonus", "tough_bonus": "stat bonus",
    "power_equals_creature_count": "computed P/T", "damage_equals_top_mv": "computed damage",
    # Escalating trick pumps. Both are MULTIPLIER CONSTANTS read at resolution, not choices:
    # Fortifying Draught's is scaled by Player::life_gained_this_turn (a running total nobody
    # picks), and Luxurious Libation's by the {X} paid. Libation's X IS a real decision, but it
    # rides the `chosen_x` plan-variant axis -- enumerated in TurnSolver, listed in
    # tools/play/DECISIONS.md as a human-picked plan index, and emitted as "x" on the plan JSON
    # (main.cpp) -- so it is surfaced by main_phase, exactly like `x_damage_multiplier` below.
    "pump_per_life_gained_power": "computed P/T (x life gained this turn)",
    "pump_per_life_gained_tough": "computed P/T (x life gained this turn)",
    "pump_per_x_power": "computed P/T (x the {X} paid; the X pick itself rides chosen_x -> main_phase)",
    "pump_per_x_tough": "computed P/T (x the {X} paid; the X pick itself rides chosen_x -> main_phase)",
    "verse_damage": "damage detail", "x_damage_multiplier": "X-spell damage scale ({X}->main_phase)",
    "animate_power": "animated P/T", "animate_toughness": "animated P/T",
    "attack_token_power": "token P/T", "attack_token_toughness": "token P/T",
    "attack_token_subtypes": "token subtypes", "cast_token_power": "token P/T",
    "cast_token_toughness": "token P/T", "cast_token_subtypes": "token subtypes",
    "cast_trigger_subtype": "token subtype detail", "tap_token_power": "token P/T",
    "tap_token_toughness": "token P/T", "tap_token_subtypes": "token subtypes",
    "tap_token_requires_subtypes": "token gating detail", "upkeep_token_power": "token P/T",
    # Speaker of the Heavens (Colossus Hammer, 2026-10-17). Colour and keywords are fixed
    # characteristics of the forced token (CreateToken, no chooser). The life gate is an activation
    # RESTRICTION -- it REMOVES the option while life < StartingLife() + N, it never asks anything;
    # the activation itself rides tap_token_cost -> verb:taptoken (BOARD_ACTIVATIONS).
    "tap_token_color": "token colour; fixed characteristic of a forced token",
    "tap_token_keywords": "token keywords; fixed characteristic of a forced token",
    "tap_token_min_life_above_start": "activation restriction (relative life gate) -- removes the option, no choice",
    "upkeep_token_toughness": "token P/T", "upkeep_token_subtypes": "token subtypes",
    # Luxurious Libation's Citizen. Same shape as the cast_/attack_/upkeep_token_* triples above:
    # ResolveTrickPayload calls CreateToken with these three fixed param values and no chooser, so
    # the token's existence, P/T and subtypes are all forced once the spell resolves. The only
    # CHOICE Libation carries is which creature it targets, which rides `solo_target_trick` ->
    # main_phase (already mapped), plus its {X} on the chosen_x plan-variant axis.
    "trick_token_power": "token P/T", "trick_token_toughness": "token P/T",
    "trick_token_subtypes": "token subtypes",
    # ---- Mirrorwing v3 (Frontline Heroism / Oracle's Restoration) ----
    # USER-SIGNED-OFF 2026-08-31: "it should do the ideal order by default. Arguably we can add an
    # option for choosing, but I'm not too worried about this." So the dominant order ships as the
    # default (which is what MTG_FRONTLINE_FIRST=ON already does) and a viewer chooser is a
    # nice-to-have, explicitly NOT a gap that needs closing.
    #
    # Frontline Heroism's token keyword. Exactly the shape of the cast_/attack_/upkeep_token_*
    # families above: a fixed characteristic of a FORCED token (CreateToken is called with these
    # values and no chooser), so nothing about it is picked by anyone.
    "created_token_haste": "token keyword; fixed characteristic of a forced token",
    # Oracle's Restoration's "target creature YOU CONTROL". A targeting RESTRICTION, the same
    # category as `must_attack` above -- it REMOVES illegal options (an opponent's creature can
    # never be chosen, CR 115.4) rather than creating a choice. The choice that remains, WHICH of
    # your creatures, rides `solo_target_trick` -> main_phase, already mapped.
    "trick_own_target_only": "targeting restriction (CR 115.4); the target pick itself rides solo_target_trick -> main_phase",
    # Loran's Escape ("target artifact or creature", either side): WIDENS the legal set rather than creating a
    # choice. The pick itself rides solo_target_trick -> main_phase (one searched variant per target) and the
    # viewer's board-click `target` prompt (ResolveSoloTargetTrick -> g_play_target_chooser, the same chooser).
    "trick_targets_artifact_or_creature": "targeting scope (artifact or creature, either side); the pick rides solo_target_trick -> main_phase + the trick's target prompt",
    # Frontline Heroism's copy clause. THE HONEST NOTE: unlike the two above, this one does create
    # a real choice -- Heroism's trigger and a Zada/Mirrorwing magnet trigger fire on the same cast
    # and CR 603.3b lets the controller order them, which changes the outcome (5 payload instances
    # on a Zada + 2-creature board vs 4). It is classified inert because the choice is STRICTLY
    # DOMINATED, not absent: taking Heroism first gives an extra hasty body an extra copy of a pump
    # with no downside against a passive opponent, so no controller would ever pick the other order.
    # The engine takes the dominant order via MTG_FRONTLINE_FIRST (default ON; =0 exists only to
    # BOUND how much of Heroism's measured value depends on the ordering). Disclosed here rather
    # than silently dropped. The user ruled the default correct and a viewer chooser optional, so
    # a bucket-B `trigger_order` decision type remains POSSIBLE but is not owed.
    "frontline_copy_tokens": "CR 603.3b trigger-order choice that is STRICTLY DOMINATED (5 copies vs 4, no downside); auto-taken in the dominant direction via MTG_FRONTLINE_FIRST -- disclosed known gap, not an absent choice",
    # ---- Minotaur: automatic triggers / statics / restrictions (no choice) ----
    # Kragma "whenever a Minotaur you control attacks, it gets +2/+0": an automatic team trigger
    # applied to every declared attacker; the player picks attackers, not who the trigger hits.
    "attack_pump_matching_power": "automatic attack trigger, applies to every matching attacker",
    # Fanatic of Mogis "damage to EACH OPPONENT equal to your devotion to red": no target choice
    # (one opponent, and 'each opponent' is not a target), and the amount is computed (CR 700.5).
    "etb_damage_devotion_color": "ETB damage to each opponent, computed from devotion -- no target",
    # Sethron's token trigger: forced creation, fixed 2/3 Minotaur, no choice of any kind.
    "etb_token_includes_self": "automatic ETB token trigger (self-inclusive), no choice",
    # Neheb's hand-size anthem: a continuous static ability. Note the DECISION that drives it --
    # whether to empty your hand -- lives on the discard/cast choices, which ARE surfaced.
    "hand_size_anthem_max":   "conditional static anthem, no choice",
    "hand_size_anthem_power": "conditional static anthem, no choice",
    "hand_size_anthem_tough": "conditional static anthem, no choice",
    # Deathbellow Raider "attacks each combat if able": a RESTRICTION -- it REMOVES a choice.
    "must_attack": "attack restriction (CR 508.1a) -- removes a choice rather than creating one",
    # Ragemonger's cost reduction: a continuous static applied at cast-cost time.
    "reduces_subtype_colored_subtype": "static cost reduction, no choice",
    "reduces_subtype_colored_cost":    "static cost reduction, no choice",
    # Slaughter-Priest's sacrifice WATCHER: fires automatically off any sacrifice; the choice is
    # the sacrifice itself (mapped to `sacrifice` above), not the pump.
    "sacrifice_watch_pump_power": "automatic sacrifice-watch trigger, no choice",
    # automatic triggers / static effects (no choice)
    "affects_all_creatures": "board-wide static, no target",
    "attack_creates_tokens": "automatic attack trigger",
    # ---- WhiteKnights (2026-09-25) ----
    "battle_cry_power": "battle cry (CR 702.92, Accorder Paladin / Hero of Bladehold) -- a mandatory automatic attack trigger with no 'may', no target, no mode and no division: the pump goes to EACH other attacking creature, exhaustively. The magnitude is the printed constant. Trigger ORDER against the same card's token trigger is a CR 603.3b choice but is resolved the one way a player would always take (tokens enter attacking FIRST, so they are pumped too), which is strictly dominant vs an opponent that never blocks -- more power on more bodies, no downside. The only decision is WHETHER to attack, which is the always-wired main_phase/attackers plan",
    "attack_tokens_per_opponent": "whether attack_creates_tokens scales with the opponent count -- a reading of the card's own oracle ('for each opponent' vs a flat 'create two'), not a choice",
    "attack_tokens_require_self_attacking": "the SCOPE of the attack_creates_tokens trigger -- whether it reads 'Whenever THIS CREATURE attacks' (Hero of Bladehold, true) or 'Whenever YOU attack' (Adeline, false, the default). A trigger CONDITION transcribed from the card's own oracle, not a choice: the player never elects it, and once the condition is met the tokens are mandatory (no 'may', no target, no count choice). The only decision anywhere near it is WHETHER to attack with the source, which is the always-wired main_phase/attackers plan. Added 2026-09-26 with the fix for a real defect -- Hero's tokens were firing on any attack, even with Hero itself home -- so the param exists precisely to make the two scopes distinguishable rather than to offer anything",
    "soulbond_grants_double_strike": "the soulbond PAYLOAD (Silverblade Paladin, 'both creatures have double strike'). A static continuous effect with no target, no mode, no division and no 'may' -- CreatureHasDoubleStrike just reads it. The only decision on this card is WHICH creature to pair with, which is separately mapped to the `attach_host` board-click, with a decline arm for the printed 'you may pair'",
    "attack_trigger_life_loss": "automatic attack trigger",
    "cast_trigger_creates_tokens": "automatic on-cast trigger",
    "controller_lifegain_equals_power": "automatic lifegain",
    "death_trigger_damage": "automatic death trigger, no target in goldfish",
    "destroy_all_enchantments": "destroy-all, no target choice",
    "exile_all_permanents_hands_graveyards": "Worldfire: exile ALL permanents/hands/graveyards, no target or choice",
    "each_player_life_becomes": "Worldfire: each life total becomes N, no choice",
    "etb_opponent_lifegain": "automatic ETB", "opponent_lifegain": "automatic",
    "lifegain_to_loss": "automatic replacement", "on_cast_trigger_damage": "automatic on-cast self-damage",
    "on_cast_trigger_max_mv": "trigger threshold", "tap_opponent_lifegain": "automatic on tap",
    "tap_mana_damage_each_opponent": "automatic on tap (end-step free ping: no decision)",
    "tap_ping_target": "shapes tap_ping_damage's `target` decision (players only vs any target) -- no decision of its own",
    "cast_color_untap_self": "Cinder Pyromancer's 'may untap' on a red cast -- always taken (untapped dominates); the ping in response asks tap_ping_damage's `target`",
    "creature_cast_trigger_plus_counters": "automatic on-cast trigger (Herald of Ilharg: mandatory, untargeted, fixed count; Boars I2b)",
    "any_spell_cast_self_plus_counters": "automatic on-cast trigger (Forgotten Ancient: any caster, any spell; the 'may' is a sound dominance, always taken)",
    "hideaway_play_min_total_power": "activation threshold (Mosswort Bridge: 'if creatures you control have total power 10 or greater' gates when the {G},{T} play is offered -- a condition, no choice; the play itself is hideaway_play_cost's main_phase row)",
    "creature_cast_counter_damage_min_mv": "trigger threshold (Herald of Ilharg: damage to EACH opponent, no target; Boars I2b)",
    "etb_other_creatures_pump_power": "automatic ETB team pump (End-Raze Forerunners: mandatory, untargeted, every OTHER own creature; Boars I3a)",
    "etb_other_creatures_pump_tough": "automatic ETB team pump (End-Raze Forerunners, toughness half; Boars I3a)",
    "etb_other_creatures_grant_vigilance": "automatic ETB team keyword grant (End-Raze Forerunners: vigilance until EOT, no choice; Boars I3a)",
    "tap_self_damage": "automatic on tap", "taps_spawn_opp_token": "automatic on tap (Forbidden Orchard)",
    "tap_self_damage_is_trigger": "classification of City of Brass's ping (a triggered ability, removed by Blood Sun); no choice",
    "lands_lose_nonmana_abilities": "static (Blood Sun, layer 6): changes how lands enter / tap, offers no choice; the land-position axis it opens is the existing land= / landat= queue",
    "unlimited_land_plays": "Fastbond -- static unlimited land drops (folded into the static extra drops); HOW MANY lands to play is the main_phase land drop the viewer already offers while a drop remains, one land per click, no choice of its own",
    "lose_life_on_resolve": "Grim Tutor's 'You lose 3 life' -- automatic life loss on resolution, no choice (the tutor's target is the `tutor` pick)",
    "land_play_damage_after_first": "Fastbond's trigger -- automatic damage to you on each land play after the first; no choice (the human chooses how many lands to play through the land drop)",
    "upkeep_creates_tokens": "automatic upkeep trigger", "landfall_damage": "damage modifier (rides `targeting`)",
    "grants_double_strike": "static grant", "grants_haste": "static grant",
    "lord_excludes_self": "lord effect detail", "affinity_for_subtype": "cost reduction",
    "hinata_cost_reducer": "cost reduction", "no_max_hand_size": "static (Reliquary Tower)",
    "max_casts_after": "spell-count restriction, no choice", "creature_mana_only": "mana-usage restriction",
    "discard_random_after_tutor": "random discard, no choice",
    # targeting/dig/tutor DETAIL params that ride an already-mapped decision
    "discount_max_targets": "targeting detail (rides `targeting`)",
    "discount_self_safe": "targeting-safety detail", "discount_targets_permanents": "targeting detail",
    "discount_targets_scale_x": "targeting/X detail", "etb_dig_requires_subtypes": "dig detail (rides etb_dig_count)",
    "etb_dig_subtypes": "dig detail (rides etb_dig_count)",
    "tutor_types": "tutor detail (rides tutor)", "subtypes_affected": "lord/replicate subtype list",
    # mana production (color/source auto-resolved in the payment engine, not a surfaced choice today)
    "produces": "mana production (color auto-resolved in payment)", "produces_amount": "mana amount",
    # Misty Rainforest (Sea Creatures I1): its battlefield hold is offered to the HUMAN (the land drop's hold variant +
    # the held activation's tutor_etb target, both existing decisions); the flag only keeps AUTONOMOUS play on the
    # immediate route. It creates no decision of its own.
    "fetch_hold_human_only": "Misty Rainforest: autonomous play keeps the immediate fetch; the human's hold/targets ride the existing fetch decisions",
    "mdfc_back_produces": "MDFC back-face mana (colour auto-resolves once the face is picked; the face pick itself rides main_phase via mdfc_back_name)",
    "mana_rock": "mana source (color auto-resolved)", "is_filter": "mana filter (color auto-resolved)",
    "ramp_filter": "mana filter (color auto-resolved)", "reflecting": "Reflecting-Pool mana (auto-resolved)",
    "ritual_floating_mana": "ritual mana added",
    # lands: static enter-state
    "enters_tapped": "static land property", "enters_tapped_with_depletion": "static land property",
    "enters_with_mana_counters": "counter count on entry; mana mode and color are chosen through manual pre-tap or plan payment",
    "mana_counters_are_mining": "counter label only; mana mode and color are chosen through manual pre-tap or plan payment",
    "sacrifice_when_mana_counters_empty": "mandatory consequence of paying the last counter; mana mode and color are chosen through manual pre-tap or plan payment",
    # targeting MODIFIER -- the target choice surfaces via `targeting` (already mapped). NB the card
    # CAN target an opponent creature (real line: Invigorate + Swords to Plowshares); the goldfish
    # model picks own best attacker only because the passive opponent has no board -> a disclosed
    # (2) card-modeling limitation, NOT a viewer restriction.
    "target_own_creature": "targeting modifier; choice rides `targeting` (can also hit opponent creatures)",
    # ---- EldraziDisplacerFlicker (flicker combo) --------------------------------------------
    # Detail params that ride an already-mapped decision.
    "blink_own_only": "blink legality detail (rides blink_cost -> main_phase)",
    "blink_returns_tapped": "blink resolution detail (rides blink_cost -> main_phase)",
    "land_aura_extra_mana": "mana amount (the host pick rides is_land_aura -> main_phase)",
    "land_aura_produces": "mana colour (auto-resolved in payment, like `produces`)",
    # Vernal Bloom / Gauntlet of Power / Nissa's static (Hydras, 2026-11-10): a GLOBAL triggered MANA
    # ability on a land tap (CR 605.1b/605.4a). Like a land Aura's bonus it rides the tap itself -- no
    # stack, no target, no choice: a fixed colour, or (Gauntlet) the colour LOCKED at entry, whose pick
    # is the etb_choose_color -> choose_color decision. The extra mana just appears in the hand-tap
    # faces' yield and the pool, exactly as Wild Growth's does.
    "land_tap_bonus": "mana amount on every qualifying land tap (no decision; a mana ability resolving inside the tap)",
    # X Hydras (2026-11-11): Primordial Hydra's upkeep doubling is mandatory and untargeted (a `trigger`
    # play event); Neverwinter Hydra's X d6 is a RANDOM OUTCOME, not a choice (a `roll` play event) -- its X
    # rides enters_with_x_plus_counters -> main_phase.
    "upkeep_double_self_counters": "Primordial Hydra's mandatory self-doubling upkeep trigger (no target, no choice)",
    # Hydras I3 (2026-11-11): Kalonian Hydra's attack trigger is mandatory and untargeted; several copies'
    # triggers commute (each doubles what the last left), so their order is not a choice either.
    "attack_double_team_counters": "Kalonian Hydra's mandatory team counter doubling on attack (no target, no choice; copies commute)",
    "enters_with_x_dice_sides": "Neverwinter Hydra's dice size -- a seeded random outcome shown as a roll event, not a choice (X rides enters_with_x_plus_counters -> main_phase)",
    "land_tap_bonus_subtype": "land-tap bonus qualifying detail (rides land_tap_bonus)",
    "land_tap_bonus_basic": "land-tap bonus qualifying detail (rides land_tap_bonus)",
    "land_tap_bonus_produces": "land-tap bonus colour, or Gauntlet's colour MENU (the pick rides etb_choose_color -> choose_color)",
    "land_tap_bonus_same_color": "land-tap bonus qualifying detail (rides land_tap_bonus)",
    "land_tap_bonus_same_as_land": "Mirari's Wake -- the added mana is a type THAT TAP made, so the tap face the player picks fixes it (no separate decision while no land makes two types in one tap)",
    "land_tap_bonus_you_only": "land-tap bonus controller filter (rides land_tap_bonus)",
    # Gauntlet of Power's "Creatures of the chosen color get +1/+1": a static P/T anthem keyed on the
    # colour locked at entry (the choose_color decision); the anthem itself takes no decision.
    "chosen_color_pump_power": "static anthem on the chosen colour (the colour rides etb_choose_color -> choose_color)",
    "chosen_color_pump_tough": "static anthem on the chosen colour (the colour rides etb_choose_color -> choose_color)",
    # Trace of Abundance. Shroud is a STATIC ability, so it takes no decision at any point: it
    # narrows the set of legal enchant targets for LATER auras, and that pick already rides
    # is_land_aura -> main_phase, where the legality filter applies before the variants are
    # offered. The one thing worth naming is that it is not merely a filter on the opponent --
    # it is symmetric (CR 702.18a) and so restricts OUR OWN aura stacking, which is exactly why
    # cast order ranks a shroud-granting land aura LAST among land auras. That ordering is a
    # heuristic in the provider, not a surfaced choice.
    "land_aura_grants_shroud": "static targeting restriction; the host pick it filters rides is_land_aura -> main_phase",
    # Utopia Sprawl's "Enchant Forest": a static enchant RESTRICTION, the same class as shroud above --
    # it narrows the legal host set before the host variants are offered (is_land_aura -> main_phase).
    "land_aura_host_subtype": "static enchant restriction (Enchant Forest); the host pick it filters rides is_land_aura -> main_phase",
    "etb_modal_lifegain": "Trufflesnout's life-mode PAYLOAD -- automatic once the MODE is chosen; the mode rides etb_modal_self_counters -> attack_mode",
    # Living Wish. `wish_from_sideboard` REDIRECTS the search zone of an already-mapped tutor
    # (library -> sideboard) rather than adding a decision -- the pick itself is the same
    # tutor_choice axis, chooser and viewer branch, which is the whole reason the wish was built
    # on the tutor apparatus instead of a parallel one. That the pool shown is the SIDEBOARD and
    # not the library is a correctness property the runtime sweep checks, not a second decision.
    "wish_from_sideboard": "tutor search-ZONE redirect (rides tutor_to_hand -> main_phase/tutor)",
    # "Exile Living Wish" -- a mandatory resolution-zone replacement with no `you may`, so there
    # is nothing to offer. Listed rather than left unclassified because a destination change CAN
    # be load-bearing (it denies a later graveyard decision its fuel); here it denies nothing this
    # deck can act on, and any such later decision is surfaced by its OWN param regardless.
    "exiles_self_on_resolve": "mandatory exile-instead-of-graveyard on resolution, no choice",
    # Aether Hub. `etb_energy` is a mandatory resource gain (no `you may`). The coloured tap is a
    # genuine either/or in the abstract -- "{T}: Add {C}" vs "{T}, Pay {E}: Add one mana of any
    # color" -- but the engine resolves it INSIDE the payment DFS, which snapshots and restores
    # energy_counters as it backtracks (SpellEffects.cpp), so both branches are actually explored
    # and the mode is picked as part of paying the cast. That makes it the same shape as tap order:
    # a searched sub-choice of an already-mapped cast, not a separate offer.
    # DISCLOSED sub-choice (Stage 6a): with Aether Hub as the deck's ONLY energy sink, the sole
    # cost of spending is not holding the {E} for a later turn, and the DFS optimises the cast in
    # front of it rather than across turns -- so a line that could have been paid without the
    # energy may still burn it. Ceiling is 3 {E} for the whole game.
    "etb_energy": "mandatory energy gain on ETB, no choice",
    "energy_per_colored_tap": "coloured-tap mode resolved inside the payment DFS (backtracked, like tap order); rides the cast -> main_phase. Cross-turn hoarding is a disclosed heuristic sub-choice",
    "tap_damage_each_opponent": "damage amount (rides tap_damage_cost)",
    # ---- SelesnyaLifegain (2026-09-30) ----
    "sac_lifegain_per_creature": "Blighted Steppe -- life gained PER CREATURE (2), a printed constant of the card; the activation itself rides sac_lifegain_per_creature_cost -> main_phase, and the total (2xN) is fixed by the board with nothing to pick at resolution (no target, no X, no mode, no 'may')",
    "tap_lifegain_count_all": "Wellwisher -- COUNT SCOPE: true = 'each Elf on the battlefield' (both players, Priest of Titania's reading), false = 'Elves you control'. A reading of the oracle text, not a choice; the activation rides tap_lifegain_per_subtype -> main_phase / verb:taplife",
    "tap_draw_cost_less_per_rad": "cost-reduction detail (rides tap_draw_cost)",
    "tap_draw_count": "printed number of cards drawn by the tap_draw_cost activation",
    "reduces_creature_activation": "cost reduction (static, like hinata_cost_reducer)",
    # Emiel the Blessed's "you may pay {G/W} ... put a +1/+1 counter on it". A DISCLOSED
    # always-taken "you may": a +1/+1 counter is monotone-good against an opponent that never
    # blocks, removes or races, so declining is never right -- the same shape as Suture Priest's
    # may-always-taken enter triggers above. The counter count and the Unicorn bump are fixed
    # values, not picks.
    "other_creature_etb_counter_cost": "disclosed always-taken 'you may pay' (monotone vs a passive opponent)",
    "other_creature_etb_counters": "counter count, no choice",
    "other_creature_etb_counter_subtype": "counter-bump gating detail",
    "other_creature_etb_counters_subtype": "counter count, no choice",
    # Mariposa Military Base's "You may have this land enter tapped ... you get two rad counters".
    # A DISCLOSED always-DECLINED auto-decision, with the reasoning in the card's bracket note:
    # entering tapped costs a full turn of the land's mana to shave at most {2} off one activation
    # of a {5} draw that is already worse than Stroke of Genius, and the rad mill is a real cost to
    # a deck that wins by drawing its library. PROVISIONAL -- awaiting user sign-off.
    "etb_optional_tapped_rad": "disclosed always-declined enter-tapped mode (see the card's bracket note); PROVISIONAL",
    # "When this creature enters, untap up to N lands" (Peregrine Drake 5 / Cloud of Faeries 2).
    # NOT inert, and recorded here as a DISCLOSED KNOWN GAP rather than a non-choice: WHICH lands
    # to untap is a real decision and is currently auto-resolved (highest per-tap yield, with the
    # damage sink promoted inside a blink loop). It matters -- the yield order alone made Shivan
    # Gorge unreachable, which is why the loop carries a priority. A human cannot currently
    # override it. Wiring it needs a NEW multi-pick decision type (the Dragonstorm `dragon` shape,
    # "choose up to N of these lands"), which is a bucket-B build, not a mapping.
    # PROVISIONAL -- surfaced for user sign-off; see docs/design/analysis-Eldrazi Displacer Flicker.md.
    # Cipher (2026-12-24), PROVISIONAL -- disclosed to the user in docs/design/analysis-Cipher.md.
    "instant_sorcery_cast_count_damage": "Sentinel Tower: the target is always the opponent's face; nothing else on a passive opponent's side is worth damage. PROVISIONAL",
    "cast_lifegain_per_spell_this_turn": "Aetherflux Reservoir: mandatory lifegain trigger, no choice",
    "pay_life_damage": "Aetherflux Reservoir: fired only when it wins on the spot, never offered otherwise. PROVISIONAL",
    "etb_untap_lands": "DISCLOSED VIEWER GAP (not inert): which lands to untap is auto-resolved by yield order; needs a new multi-pick type. PROVISIONAL",
    # self-declared
    "goldfish_inert": "self-declared inert marker",
    # "This spell can't be countered" (Niv-Mizzet, Parun; Emrakul): a static property read only by the
    # remand rider (the Remand still resolves and draws; the spell then resolves). No player choice.
    "cant_be_countered": "static property (a Remand on it draws and does not counter) -- no choice",
    # Emrakul's protection from colored spells: a static target-legality rule (a colored spell's target menu simply
    # omits it); no player choice.
    "protection_from_colored_spells": "static target-legality property (colored spells can't target it) -- no choice",
    # --- Creature Giving (gift-the-opponent drain) -----------------------------------------
    # Every trigger here is automatic (no player choice): the enter-watchers are mandatory-taken
    # "you may" beneficials, the gifts are fixed-count opponent tokens, the sweep hits every
    # qualifying opponent creature, and the cumulative upkeep is a disclosed always-paid
    # auto-decision (weakly dominant vs the passive opponent; see the War-Riders bracket note).
    "etb_opp_creates_tokens": "automatic ETB gift (fixed count, single opponent -> no target)",
    # Vexing Devil: "any opponent may have it deal 4 damage to them. If a player does, sacrifice it."
    # The choice is the OPPONENT's, resolved by the USER-ruled passive-opponent model
    # (VexingDevilOpponentTakesDamage, ledger 2026-11-17); the controller makes no decision.
    "etb_opp_may_take_damage_to_sac": "opponent's choice (Vexing Devil), USER-ruled passive-opponent model -- no player decision",
    # Browbeat: "any player may have it deal 5 damage to them; if no one does, target player draws three". The
    # choice that matters is the OPPONENT's (PROVISIONAL policy A, BrowbeatOpponentTakesDamage); our own 'take 5'
    # is dominated and never offered. History event only.
    "opp_may_take_damage_instead_of_draw": "opponent's choice (Browbeat), PROVISIONAL passive-opponent model (policy A) -- no player decision; our own 'take 5' is dominated",
    "any_creature_enters_lifegain": "automatic enter trigger (Soul Warden; Soul's Attendant / Auriok Champion's 'you may' always taken -- disclosed 6a)",
    "own_creature_enters_lifegain": "automatic enter trigger (Suture Priest, may-always-taken)",
    # ---- Angels (2026-09-17). Every one of these is a MANDATORY, UNTARGETED trigger, a static
    # ability, a token-spec constant, or a legality FILTER on a pick that is already surfaced
    # elsewhere -- so none of them creates an interactive choice for the human. Listed explicitly
    # rather than left unmapped, because the self-guard is what stops a new interactive mechanic
    # from shipping unwired, and silence is exactly what it must never accept.
    "enters_watch_subtypes": "subtype FILTER on an automatic enter trigger (Bishop of Wings / Seraph Sanctuary / Righteous Valkyrie) -- legality, not a choice",
    "own_creature_enters_lifegain_toughness": "automatic enter trigger whose AMOUNT is computed from the entering creature's live toughness (Righteous Valkyrie) -- mandatory, untargeted, nothing to pick",
    "own_creature_enters_self_counters": "automatic enter trigger putting +1/+1 counters on ITS OWN source (Youthful Valkyrie) -- mandatory, and the source is not a target",
    "own_creature_enters_self_temp_power": "automatic enter trigger pumping ITS OWN source +N/+0 until end of turn (Mausoleum Wanderer) -- mandatory, untargeted",
    "own_creature_enters_self_temp_tough": "automatic enter trigger pumping ITS OWN source +0/+N until end of turn (Mausoleum Wanderer) -- mandatory, untargeted",
    "life_above_start_anthem_life": "conditional static team anthem keyed on life vs STARTING life (Righteous Valkyrie) -- continuous, no activation, no choice",
    "life_above_start_anthem_power": "anthem spec constant", "life_above_start_anthem_tough": "anthem spec constant",
    "other_subtype_enters_counters_subtype": "as-enters +1/+1 counter REPLACEMENT effect (Giada, CR 614) -- mandatory, applies itself, nothing to pick",
    "other_subtype_enters_counters_per_each": "replacement spec constant (counters per already-controlled match)",
    "mana_only_subtype": "restricted-mana legality FILTER (Giada: Angel spells only) -- narrows which spells a source may pay for; the engine allocates it during payment and the viewer deliberately never offers a restricted source for hand pre-tapping (see 6a)",
    "grants_lifelink": "static subtype keyword lord (Lyra Dawnbringer) -- continuous, no choice",
    "dies_token_keywords": "death-token spec constant (Bishop of Wings' Spirit has flying)",
    # The Ocelot Pride end-step block itself was never classified (it predates the self-guard's
    # fail-closed default and only surfaced now, when Angels became the second deck to use it).
    # Mandatory, untargeted, no "may" -- the token's stats are printed constants.
    "endstep_lifegain_tokens": "mandatory end-step trigger creating N tokens (Ocelot Pride / Resplendent Angel) -- no 'may', no target, nothing to pick",
    "endstep_token_power": "end-step token spec constant", "endstep_token_toughness": "end-step token spec constant",
    "endstep_token_color": "end-step token spec constant", "endstep_token_subtypes": "end-step token spec constant",
    "endstep_token_ascend_copy": "the city's-blessing half of the end-step trigger (Ocelot Pride) -- mandatory, applies to a computed set, no choice",
    "endstep_lifegain_threshold": "intervening-if THRESHOLD on a mandatory end-step trigger (Resplendent Angel, 'gained 5 or more life') -- a condition, not a choice",
    "endstep_token_keywords": "end-step token spec constant (flying + vigilance)",
    "firebreathing_tough": "self-pump spec constant (the +2 toughness half); the activation itself is surfaced as a main_phase ActivatePump variant",
    "wish_requires_name": "NAME filter on an already-mapped tutor (rides tutor_to_hand -> main_phase plan variants); narrows the pool, adds no decision",
    # ---- Bruna (2026-10-05) ----
    "wish_requires_multicolored": "COLOUR-COUNT filter on an already-mapped tutor (Glittering Wish; rides tutor_to_hand -> main_phase plan variants); narrows the pool, adds no decision",
    # ---- Bruna sideboard (2026-10-06) ----
    "tutor_from_graveyard": "tutor search-ZONE redirect to the GRAVEYARD (Auroral Procession / Reborn Hope regrowth; rides tutor_to_hand -> main_phase/tutor chooser off the live graveyard)",
    "aura_color_bonuses": "Steel of the Godhead's colour-conditional static grant -- continuous, no choice (the host is the Aura's already-mapped enchant target)",
    "mana_only_spell_min_mv": "mana-usage restriction (Troyan: spells of MV 5+), like creature_mana_only; allocation is the payment engine's, never hand pre-tapped",
    "mana_only_spell_or_x": "mana-usage restriction detail (rides mana_only_spell_min_mv)",
    "produces_one_color": "mana-ability shape (Somberwald Sage: three of ONE colour) -- the colour is allocated at payment like every mana source; no viewer decision of its own (a creature-only source is never hand pre-tapped, disclosed 6a)",
    "aura_etb_tap_host": "Colossification's mandatory, untargeted ETB tap of its own host -- no choice (the host was chosen when the Aura was cast/put)",
    "aura_set_base_power": "Almost Perfect's static base-P/T set -- continuous, no choice (the host is the Aura's already-mapped enchant target)",
    "aura_set_base_toughness": "Almost Perfect's static base-P/T set -- continuous, no choice",
    "opp_creature_enters_life_loss": "automatic enter trigger (Suture Priest, may-always-taken)",
    "etb_opp_creatures_debuff": "automatic ETB sweep, hits every qualifying opponent creature",
    "opp_dies_life_loss": "automatic death trigger",
    "cumulative_upkeep_opp_token": "always-paid auto-decision (disclosed; weakly dominant in goldfish)",
    "upkeep_sac_tutor_opp_min": "trigger threshold (rides upkeep_sac_tutor_creatures -> sac_tutor)",
    # --- Dragonstorm (mono-red ritual/storm combo) -----------------------------------------
    # Token creation is automatic (no choice); its P/T/subtypes are computed detail.
    "attack_per_matching_creates_tokens": "automatic attack trigger (Utvara: per-attacking-Dragon token)",
    "attack_per_token_power": "token P/T", "attack_per_token_toughness": "token P/T",
    "attack_per_token_subtypes": "token subtypes",
    "attack_token_requires_subtypes": "token gating detail (which attackers make a token)",
    "etb_other_subtype_creates_tokens": "automatic ETB trigger (Lathliss: per other nontoken Dragon)",
    "etb_created_token_power": "token P/T", "etb_created_token_toughness": "token P/T",
    "etb_created_token_subtypes": "token subtypes", "etb_token_requires_subtype": "ETB token gating detail",
    # automatic triggers, no choice
    "tutor_shuffle_after": "automatic shuffle after tutor, no choice",
    "impulse_exile": "automatic exile of top N (Apex: exile top 7); which exiled cards to CAST rides main_phase",
    "impulse_expiry_this_turn": "automatic end-of-turn expiry of staged exile, no choice",
    "ritual_float_gy_self_bonus": "automatic graveyard-count float scaling (Rite of Flame), no choice",
    # mana production -- color/amount auto-resolved by the payment engine (user: 'mana we leave to the engine')
    "impulse_float_amount": "impulse mana float amount; color auto-resolved in payment (left to engine)",
    "sac_for_mana_amount": "Lotus Bloom sac-for-mana amount; color auto-resolved (left to engine); when-to-sac rides the search plan",
    "sac_for_mana_color": "sac-for-mana color PIN (Dwarven Ruins/Svyelunite Temple {R}{R}/{U}{U}): a printed constant, no color choice; when-to-crack rides the search plan like sac_for_mana_amount",
    "ritual_float_color": "ritual float color (fixed R), no choice",
    "storage_land": "storage battery: charge auto-while-idle; burst amount search-resolved via payment (like other mana sources)",
    "storage_charge_mode": "storage charge timing (auto-while-idle), no choice",
    # static cost reducer
    "reduces_spell_color": "static per-copy color cost reducer (Ruby Medallion), no choice",
    # pump-amount detail params that ride the DEFERRED firebreathing/team_pump decision
    "firebreathing_power": "pump power-per-{R} detail (rides firebreathing_cost, DEFERRED)",
    "team_pump_power": "team pump power detail (rides team_pump_cost, DEFERRED)",
    "team_pump_subtypes": "team pump subtype filter detail (rides team_pump_cost, DEFERRED)",
    # --- Auras (Bogles): effect/stat/trigger detail params -- no interactive player choice ---
    "aura_power_bonus": "aura stat grant (rides is_aura)", "aura_tough_bonus": "aura stat grant (rides is_aura)",
    "aura_grants_lifelink": "automatic lifelink grant, no choice",
    "aura_damage_life_gain": "mandatory Spirit Link or Armadillo Cloak damage trigger; life gain has no target or mode",
    "aura_scale_kind": "aura scaling selector (rides is_aura)", "aura_scale_power": "aura scaling stat (rides is_aura)",
    "aura_scale_tough": "aura scaling stat (rides is_aura)",
    "aura_enchant_requires": "aura enchant-target restriction (narrows the is_aura main_phase variants)",
    "aura_self_buff_power": "Kor static per-aura self-buff, computed P/T", "aura_self_buff_tough": "Kor static per-aura self-buff, computed P/T",
    "draw_on_aura_cast": "Kor may-draw auto-resolved as always-draw (strictly good in goldfish), no meaningful choice",
    # ---- NivMizzetCombo (2026-10-17): the draw/damage loop, resolved by the shared iterative
    # ResolveDrawTriggers (SpellEffects.h). The only real choices on these cards are Curiosity's HOST
    # (is_aura -> main_phase enchant-target variant) and Lookout's PARTNER (soulbond -> attach_host).
    "draw_trigger_damage": "Niv-Mizzet's 'whenever you draw a card, 1 damage to ANY TARGET' -- any-target collapses to the opponent's face in the goldfish (the etb_damage_any / dragon_ping_on_enter precedent; the face hit is also what a Curiosity / paired Lookout on the Niv draws off). Automatic, not asked of a human (disclosed)",
    "cast_trigger_instant_sorcery_draw": "Niv-Mizzet, Parun's 'whenever a player casts an instant or sorcery spell, you draw a card' -- MANDATORY, no target, no mode, no 'may'",
    "aura_damage_trigger_draw": "Curiosity's 'you MAY draw a card' auto-resolved as draw iff the library is non-empty (PROVISIONAL dominance fold, the draw_on_aura_cast precedent; declining from an empty library is forced). WHICH creature it enchants is the is_aura main_phase enchant-target variant",
    "soulbond_damage_trigger_draw": "Tandem Lookout's soulbond PAYLOAD -- a granted MANDATORY draw trigger on both halves of the pair; no target, no mode, no 'may'. The decision on the card is WHICH partner, which is the soulbond attach_host board-click (with a decline arm)",
    "cant_be_countered": "Niv-Mizzet, Parun's 'this spell can't be countered' -- a static property, no choice (inert vs the passive opponent; read by a self-targeted Remand)",
    "draw_on_cast_subtypes": "Sram's on-cast draw is MANDATORY -- there is no 'may' at all (unlike Puresteel and Kor), so nothing is auto-resolved and there is no choice to surface",
    "draw_on_cast_types": "Enchantress's Presence's on-cast draw (the Sram shape keyed on the cast card's TYPE) is MANDATORY -- no 'may', no target, nothing to surface",
    "grants_other_enchantments_shroud": "Sterling Grove's static shroud grant -- no choice; it only REMOVES our own enchantments from every targeting site's legal set",
    "static_all_permanents_enchantments": "Enchanted Evening's layer-4 static (every permanent is also an enchantment) -- no target, mode or 'may'; it only changes what the enchantment readers see",
    "static_animate_other_nonaura_enchantments_mv": "Opalescence's layer-4/7b static (other non-Aura enchantments are MV/MV creatures) -- no choice; the new attackers surface through the existing attackers decision",
    "sac_tutor_top_types": "Sterling Grove's search spec (the activation's tutor types) -- the choice is the sac_tutor_top_cost main_phase variant",
    "equip_scale_power_per_equipment": "Golem-Skin Gauntlets' dynamic +1/+0 per Equipment attached to the host. A static characteristic-modifying value with no target, mode, division or 'may'; the only decision on the card is WHICH host, which is the existing equip plan-line axis",
    "equip_scale_tough_per_equipment": "toughness twin of equip_scale_power_per_equipment; same reasoning -- a static value, no choice",
    "equip_grants_vigilance": "Cathar's / Accorder's Shield vigilance grant. A static keyword grant read only by the combat attack-tap; no target, no mode, no 'may'",
    "equip_cost_less_per_target_color": "Dragonfire Blade's per-colour equip discount. A COST modifier, not a choice -- it changes the price of the existing equip plan line, and WHICH host (the thing the colour count reads) is already that line's own axis",
    "hone_counters_on_enter_or_attack": "Dwalin's hone trigger is MANDATORY and UNTARGETED ('put a hone counter on EACH Equipment you control') -- no target, no mode, no division, no 'may', and no cost. Nothing to offer a human; the counter total is surfaced as a board badge, which is a display requirement rather than a decision",
    "gy_return_sacrifices_source": "whether the gy-return source is sacrificed or merely tapped is a property of the printed COST, not a player choice. WHICH card returns is separately a real searched/human-picked decision, already mapped as verb:gyreturn",
    "fastland_max_other_lands": "static land property (conditional enters-tapped, Razorverge)",
    # --- Goblins: automatic triggers / static effects / computed detail (NO player choice) -----
    # Combat/attack triggers -- automatic, applied at declare-attackers, no choice:
    "attack_pump_power_per_other_matching": "automatic attack trigger (Piledriver +2/+0 per other attacking Goblin)",
    "attack_self_pump_per_other_subtype": "automatic attack trigger (Muxus +1/+1 per other Goblin)",
    "attack_self_pump_power": "attack-trigger pump amount detail", "attack_self_pump_tough": "attack-trigger pump amount detail",
    "attack_self_pump_flat_power": "automatic fixed attack-trigger pump amount (Jumbo Cactuar)",
    "other_nontoken_enters_counter_haste": "mandatory enter trigger on another nontoken creature (Surrak and Goreclaw)",
    # ETB triggers -- automatic, no choice (damage targets face in goldfish; reveal puts ALL matching):
    "etb_self_creates_tokens": "automatic ETB token creation (Mogg 1, Siege-Gang 3), no choice",
    "etb_damage_any": "automatic ETB damage, no target in goldfish (face)",
    "etb_damage_each_opponent": "automatic ETB AoE (each opponent + their creatures), no choice",
    "etb_reveal_count": "automatic ETB reveal (Muxus reveal-6, put ALL matching Goblins MV<=5), no choice",
    "etb_reveal_put_creatures_only": "Muxus reveal gating detail (rides etb_reveal_count)",
    "etb_reveal_put_max_mv": "Muxus reveal MV cap detail (rides etb_reveal_count)",
    "etb_reveal_put_subtypes": "Muxus reveal subtype filter detail (rides etb_reveal_count)",
    # Death-watch triggers -- automatic on a Goblin dying, no choice (damage to face; impulse auto):
    "dies_watch_subtype": "death-watch subtype gating detail", "dies_watch_includes_self": "death-watch self-inclusion detail",
    "dies_trigger_damage": "automatic death trigger, no target in goldfish (Pashalik ping -> face)",
    "dies_trigger_creates_tokens": "automatic death trigger (Mogg death token), no choice",
    "dies_trigger_tokens_per_counter": "Kinsbaile Borderguard's mandatory death trigger creates one token per counter it had; no player choice",
    "dies_token_power": "death token P/T detail", "dies_token_toughness": "death token P/T detail", "dies_token_subtypes": "death token subtypes",
    "dies_trigger_impulse_exile": "automatic death trigger (Rundvelt impulse-exile top card); which exiled card to CAST rides main_phase",
    "dies_impulse_requires_subtype": "death-impulse castability gating detail (rides dies_trigger_impulse_exile)",
    "dies_impulse_expiry_next_turn": "death-impulse expiry-window detail (rides dies_trigger_impulse_exile)",
    # Sac-outlet EFFECT detail -- the ACTIVATION rides main_phase (sac_creature_outlet); these are its payload/cost:
    "sac_creature_cost": "sac-outlet activation cost detail (rides sac_creature_outlet main_phase)",
    "sac_creature_requires_subtype": "sac-outlet victim gating detail (which subtype; rides sac_creature_outlet)",
    "sac_outlet_prevent_combat_damage": "Kami of False Hope: automatic sac payload ('prevent all combat damage that would be dealt this turn') -- untargeted, no choice; rides sac_creature_outlet -> activate",
    "sac_outlet_self_only": "sac-outlet victim gating detail ('Sacrifice THIS creature' -- the source is the only legal victim, so the `sacrifice` decision is a forced non-choice; rides sac_creature_outlet -> activate)",
    # ---- CritterLifegain (2026-09-08) -- every trigger here is automatic and untargeted except Heliod's (MANIFEST) ----
    "lifegain_self_counters": "automatic 'whenever you gain life' trigger: +1/+1 counter on THIS creature (Ajani's Pridemate / Voice of the Blessed / the Ajani token) -- no target, no may",
    "lifegain_self_counters_that_many": (
        "the AMOUNT form of lifegain_self_counters above (Ageless Entity: 'whenever you gain life, put "
        "THAT MANY +1/+1 counters on this creature'). Same class and the same absence of a decision -- "
        "no target, no may, no amount to elect: the count is whatever the life-gain event gained, read "
        "off the one shared GainLife hook. It is a SEPARATE param from the int above only because that "
        "int alone sets the CritterLifegain archetype signature in DetectDecisionProvider, which is a "
        "routing concern and not a viewer one"
    ),
    "counter_threshold_flying_vigilance": "static keyword grant at N +1/+1 counters (Voice of the Blessed) -- no decision",
    "counter_threshold_indestructible": "static keyword grant at N +1/+1 counters (Voice of the Blessed) -- no decision",
    "counter_threshold_trample": "static keyword grant at N +1/+1 counters (Pelt Collector's trample at 3) -- no decision",
    "lifegain_each_own_creature_counters": "automatic 'whenever you gain life' trigger: +1/+1 counter on EACH creature you control (Archangel of Thune), or on each creature of one subtype when lifegain_counters_subtypes narrows it (Lyra, Archangel of Dawn) -- no target, no may",
    "lifegain_each_own_creature_counters_that_many": (
        "the AMOUNT form of lifegain_each_own_creature_counters above (Nykthos Paragon: 'put THAT MANY "
        "+1/+1 counters on each creature you control'). Pure amount scaling and no viewer choice of its "
        "own -- the count is whatever the life-gain event gained, read off the one shared GainLife hook, "
        "and the recipients are 'each creature you control' (untargeted, mandatory once the spend is "
        "taken). The ONE decision on that card is WHETHER to spend a once-each-turn use, which rides "
        "lifegain_counters_once_each_turn -> lifegain_counters in the MANIFEST. It is a SEPARATE param "
        "from the int above only because that int alone sets the CritterLifegain archetype signature in "
        "DetectDecisionProvider -- a routing concern, not a viewer one (the lifegain_self_counters_that_many "
        "precedent)"
    ),
    # ---- SelesnyaLifegain: Blossoming Bogbeast's attack trigger -- mandatory, untargeted, no modes ----
    "attack_trigger_lifegain": (
        "automatic attack trigger (Blossoming Bogbeast: 'whenever this creature attacks, you gain 2 life') "
        "-- mandatory, no target, no may, no amount to elect; fired at declare-attackers per attacking copy "
        "by the shared ApplyAttackLifegainTeamPump. WHICH creatures attack is the already-wired `attackers` "
        "decision"
    ),
    "attack_team_pump_per_life_gained": (
        "the second half of the same printed trigger ('then creatures you control get +X/+X until end of "
        "turn, where X is the amount of life you gained this turn') -- automatic, untargeted and team-wide, "
        "so there is nothing to pick: the recipient set is 'creatures you control' and X is a computed "
        "constant read off life_gained_this_turn. Trigger ORDER among simultaneous attack triggers (CR "
        "603.3b) is deliberately not surfaced -- the engine has never offered trigger ordering, and the pump "
        "is additive so no ordering changes X"
    ),
    "lifegain_counters_subtypes": "RECIPIENT subtype filter on the trigger above (Lyra, Archangel of Dawn: 'each Angel you control') -- it narrows WHO gets a counter, it does not add a choice; the trigger stays automatic, untargeted and non-optional, so it is inert for the viewer exactly as its parent is",
    "own_creature_dies_lifegain": "automatic death trigger (Daxos: 'another creature you control dies, you gain 1') -- no choice",
    "toughness_equals_devotion_color": "CDA (Daxos's toughness = devotion to white) -- static, no choice",
    "pt_equals_devotion_color": "CDA (Primalcrux's chroma = devotion to green, both axes) -- static, no choice",
    "life_threshold_pump_life": "conditional static self-buff threshold (Serra Ascendant's 30 life) -- no choice",
    "life_threshold_pump_power": "conditional static self-buff magnitude (Serra Ascendant +5) -- no choice",
    "life_threshold_pump_tough": "conditional static self-buff magnitude (Serra Ascendant +5) -- no choice",
    "creature_requires_devotion": "layer-4 type-changing static (Heliod isn't a creature below devotion 5) -- no choice",
    "devotion_color": "the colour Heliod's devotion gate counts -- a printed constant, no choice",
    "sac_outlet_add_mana_color": "sac-outlet mana output color (Skirk {R}); auto-resolved (left to engine)",
    "sac_outlet_add_mana_amount": "sac-outlet mana output amount; auto-resolved (left to engine)",
    "sac_outlet_draw": "automatic sac-outlet draw (Psychotrope Thallid, 1 card), no choice in the payload; the ACTIVATION rides sac_creature_outlet -> activate and WHICH Saproling dies is the `sacrifice` board decision",
    "sac_outlet_damage": "automatic sac-outlet damage, no target in goldfish (Siege-Gang -> face); in a graveyard-order deck (Krovikan Horror) the 'any target' is asked at resolution through g_play_target_chooser",
    "upkeep_return_self_gy_life_cost": "Master of Death: the life cost of the upkeep return -- the decline IS the gy_return_one alt button ('Don't pay 1 life'), riding upkeep_return_self_gy_to_hand",
    "upkeep_lifegain_hand_minus": "Ivory Tower: upkeep gain of hand minus N -- no choice (resolved after the upkeep returns, a sound order fold)",
    "sac_outlet_creates_tokens": "automatic sac-outlet token creation (Pashalik 2), no choice",
    "sac_outlet_token_power": "sac-outlet token P/T detail", "sac_outlet_token_toughness": "sac-outlet token P/T detail",
    "sac_outlet_token_subtypes": "sac-outlet token subtypes detail",
    # Krenko token detail -- the {T} activation rides main_phase (tap_creates_tokens_per_controlled_subtype):
    "tap_created_token_power": "Krenko token P/T detail", "tap_created_token_toughness": "Krenko token P/T detail",
    "tap_created_token_subtypes": "Krenko token subtypes detail",
    # Channel damage payload -- the {1}{R}-discard ACTIVATION rides main_phase (channel_cost); damage is to face:
    "channel_damage": "automatic Channel damage payload, no target in goldfish (Twinshot -> face)",
    # Three Tree City board-scaled mana -- a mana SOURCE; color/amount auto-resolved by the payment engine:
    "mana_per_creature_subtype": "Three Tree {2},{T} board-scaled mana source; color/amount auto-resolved (left to engine)",
    "mana_per_creature_feeder_generic": "Three Tree scaled-mana activation feeder cost detail (rides mana_per_creature_subtype)",
    # Static cost reducer / mana restriction -- no choice:
    "reduces_spell_subtype": "static Goblin-spell cost reducer (Warchief, {1} less), no choice",
    "reduces_spell_subtype_also": "second OR-matched subtype on Banneret's mandatory cost reduction, no separate choice",
    "tap_target_pump_grants_unblockable": "effect of a targeted tap activation; the target is chosen on the live battlefield",
    "tap_target_pump_power_per_subtype": "Douser's computed magnitude; the target is chosen on the live battlefield",
    "tap_target_pump_requires_subtype": "Sovereign target legality filter; the target is chosen on the live battlefield",
    "tap_target_pump_sets_island": "Tidal Warrior effect; the land is chosen on the live battlefield",
    "tap_target_pump_taps_target_land": "Dockhand effect; the land is chosen on the live battlefield",
    "tap_target_pump_targets_land": "land target legality filter; the land is chosen on the live battlefield",
    "reduces_graveyard_cast_generic": "static graveyard-spell cost reducer (Patrician Geist, {1} less), no choice",
    # Millicent, Restless Revenant (integrator C1): the FLAT sibling of combat_damage_tokens_per_damage and
    # two token filters on her mandatory, untargeted triggers -- no target, mode, 'may' or division.
    "combat_damage_tokens_per_trigger": "automatic combat-damage token trigger (Millicent: one 1/1 Spirit per connecting nontoken Spirit), mandatory and untargeted; simultaneous copies only ADD tokens, so their CR 603.3b order is inert",
    "combat_damage_watch_nontoken": "combat-damage watch filter detail (connecting tokens do not trigger), no choice",
    "combat_damage_watch_self": "Koma: the combat-damage token trigger watches only the source's own connection -- a scope qualifier of the mandatory, untargeted trigger, no choice",
    "combat_damage_token_name": "Koma's Coil: the created tokens' printed name -- cosmetic qualifier of the mandatory token trigger, no choice",
    "attack_may_pay_tap_permanents": "Lorthos: the optional {8} tap-up-to-eight is STRICTLY DOMINATED (mana spent mid-combat buys nothing; tapping or freezing never helps vs the passive opponent and hurts on our side) -- recorded, unread, always declined, DISCLOSED 6a, PROVISIONAL (ledger Q5)",
    "bounce_all_creatures": "Whelming Wave: an untargeted symmetric mass bounce ('all creatures ... except'), no target / mode / may; exhaustive. The only decision is whether to cast it (main_phase plan; the Sea provider never casts it autonomously, human play is offered it)",
    "bounce_all_creatures_except_subtypes": "Whelming Wave: the excepted subtypes of the untargeted mass bounce, no choice",
    "dies_watch_nontoken": "death-watch filter detail (a dying token does not trigger), no choice",
    # The three riders below are MAGNITUDE/SCOPE on that same static reduction (Dragonspeaker Shaman
    # and Urza's Incubator read "{2} less"; the Incubator's applies to creature spells only). A cost
    # reduction is applied by the engine at payment time -- the player never chooses whether or how
    # much to reduce -- so none of them creates a decision to surface.
    "reduces_spell_subtype_amount": "magnitude of the static subtype cost reduction, no choice",
    "reduces_spell_subtype_creature_only": "scope of the static subtype cost reduction, no choice",
    # Urza's Incubator's "as this enters, choose a creature type" MOVED TO MANIFEST (`creature_type`,
    # Boars I1 2026-11-13): the human is now asked; autonomous play keeps the provider's deck-derived pick.
    # Dragon Tempest's "whenever a creature you control with flying enters, it gains haste until end
    # of turn" -- mandatory, untargeted, and it grants to the creature that just entered. Nothing to
    # pick. Sits beside grants_haste / equip_grants_haste, which are classified the same way.
    "haste_on_flying_enter": "static haste grant to entering fliers, no choice",
    # Inferno of the Star Mounts' "when its power becomes 20 THIS WAY, it deals 20 damage to any
    # target". The trigger is automatic once the threshold is crossed and "any target" collapses to
    # the opponent's face vs a passive opponent (the Scourge precedent), so there is nothing to pick.
    # The firebreathing ACTIVATION itself is the combat-time pump, already surfaced as the
    # `firebreathe` chooser -- these two params only say where the rider fires and for how much.
    "firebreathing_threshold_power": "power at which the firebreathing rider fires, no choice",
    "firebreathing_threshold_damage": "damage the firebreathing rider deals to the face, no choice",
    # Printed keywords on a created token (Lathliss's and Utvara's are "with flying"). Pure token
    # data -- the player never chooses a token's keywords.
    "etb_created_token_keywords": "printed keywords on the ETB-created token, no choice",
    "attack_per_token_keywords": "printed keywords on the attack-created token, no choice",
    "colored_creature_only": "Cavern of Souls mana restriction (spend only on creature spells), no choice",
    "colored_creature_ability_ok": "widens the colored_creature_only restriction above to also permit an ACTIVATED ABILITY whose source is a creature (Secluded Courtyard's 'or activate an ability of a creature source of the chosen type'). A payment-LEGALITY predicate read by the mana solver, not a player decision -- the human never picks whether it applies",
    # --- FiveColour: automatic triggers / mana production / detail params (NO player choice) ---
    # (Choice-bearing FiveColour params are in MAINPHASE_PARAMS below; the underlying resolution
    # decisions -- Archangel banking, Unite mode collapse, Deathrite fungible-fuel picks, the
    # planeswalker/Garth heuristic sub-picks -- were user-approved 2026-08-06, disclosed in 6a.)
    "attack_draw_cards": "automatic attack trigger (Two-Headed Hellkite: draw on attack), no choice",
    "attack_untap_snow_permanents": "automatic attack trigger (Jorn: untap each snow permanent), no choice",
    "attack_untap_mana_ability_attackers": "automatic attack trigger (Raggadragga: untap each attacking mana creature), no choice; Boars I3b",
    "lord_affects_mana_ability_creatures": "static anthem (Raggadragga: creatures with a mana ability +2/+2), no choice; Boars I3b",
    "cast_trigger_bounce_min_mv": "Brinelin's MV>=6 gate on its cast-trigger bounce (the target is cast_trigger_bounce_nonland's decision), no choice",
    "cast_trigger_bounce_spell_opponent": "Hullbreaker Horror's mode 1 (target spell you don't control): folded into cast_trigger_bounce_nonland's target decision (kind-2 stack targets); never legal against the goldfish",
    "cast_trigger_untap_pump_power": "Raggadragga's cast-trigger pump amount (the target is cast_trigger_untap_pump_target_min_spent's decision)",
    "cast_trigger_untap_pump_tough": "Raggadragga's cast-trigger pump amount (the target is cast_trigger_untap_pump_target_min_spent's decision)",
    "cast_trigger_untap_pump_grants_trample": "Raggadragga's trample grant: recorded, inert (no blocker path; D2 PROVISIONAL)",
    "cast_trigger_team_pump_power": "Decimator of the Provinces' MANDATORY untargeted cast trigger (creatures you control +2/+2 until end of turn), no choice; Boars I4",
    "cast_trigger_team_pump_tough": "Decimator of the Provinces' cast-trigger pump amount, no choice; Boars I4",
    "cast_trigger_team_pump_trample": "Decimator's trample grant: recorded, inert (no blocker path; D2 PROVISIONAL)",
    "resolve_team_pump_greatest_power": "Overwhelming Stampede's untargeted resolution team pump; X is computed at resolution (greatest power), no choice",
    "resolve_team_pump_trample": "Overwhelming Stampede's trample grant: recorded, inert (no blocker path; D2 PROVISIONAL)",
    "to_graveyard_from_battlefield_return_to_hand": "Rancor's return to hand: mandatory, untargeted -- a play event, no choice",
    "attack_put_return_at_end_step": "Ilharg, the Raze-Boar's MANDATORY delayed return of the put creature at the beginning of the end step, no choice; Boars I5a",
    "colored_cast_lifegain": "automatic on-cast lifegain (Ancient Cornucopia, once per turn), no choice",
    "fed_two_colors_walker_only": "Interplanar Beacon's {1},{T} two-colour mode for planeswalker spells: a mana-solver cost transform paid by the auto-payer (no search branch, USER 2026-12-16) -- no separate decision",
    "combat_damage_player_loses_game": "Vraska the Unseen's Assassin token (definition): mandatory, untargeted combat-damage trigger -- that player loses the game (won_by_effect), no choice",
    "cast_planeswalker_gain_life": "automatic on-cast lifegain (Interplanar Beacon: whenever you cast a planeswalker spell, gain 1), no choice",
    "endstep_walker_entered_zombie": "mandatory end-step Zombie (Oath of Liliana, intervening-if: a walker entered under your control this turn) -- no 'may', no target",
    "etb_each_opponent_sacrifices_creature": "Oath of Liliana's ETB edict: EACH OPPONENT sacrifices a creature of THEIR choice -- the opponent chooses, never us; no target",
    "walker_spells_any_color_mana": "Oath of Nissa's static (spend mana as though any colour on planeswalker spells) -- a payment permission the mana solver applies; no choice to surface",
    "multicolor_cast_damage_per_color": "automatic on-cast trigger (Mana Cannons); 'any target' -> face in goldfish (disclosed)",
    "domain_mana": "domain-scaled mana production (Faeburrow/Bloom Tender); color/amount auto-resolved in payment (left to engine)",
    "domain_self_pump": "computed P/T (Faeburrow Elder +1/+1 per color among permanents), no choice",
    "equip_cost_generic": "equip cost detail (rides is_equipment)",
    "equip_grants_double_strike": "static grant detail (rides is_equipment): Lizard Blades' 'Equipped creature has double strike', no choice",
    "equip_grants_haste": "static grant detail (rides is_equipment)",
    "equip_grants_first_strike": "static grant detail (rides is_equipment)",
    "equip_grants_shroud": "static grant detail (goldfish-inert; rides is_equipment)",
    "graveyard_replace_shuffle_library": "automatic replacement effect (Progenitus shuffle-in), no choice",
    # Progenitus. A static RESTRICTION, not a choice: protection from everything makes the creature
    # an illegal target, and the only place that bites in a goldfish game is our OWN equip (equip
    # targets, CR 702.6b), where the engine's answer is to REMOVE Progenitus from the host set
    # (TurnSolver CollectActions, both the battlefield and hand host loops). Removing an illegal
    # option is the correct viewer behaviour -- there is nothing for a human to decide, and offering
    # the host would be offering an illegal play. Nothing else about protection is reachable against
    # a passive opponent: it has no damage, no targeting and no blockers. Classified 2026-08-26; it
    # was the last SELF-GUARD failure in the deck sweep and had been deferred as "needs a user
    # decision" since 2026-08-25.
    "protection_from_everything": "static restriction (illegal equip host, CR 702.6b) -- the engine "
                                  "removes the illegal option rather than offering it; no choice",
    # --- StompySurprise (mono-green elf ramp) ---
    "etb_life_floor": "automatic ETB life set (Elderscale Wurm), no choice",
    "mana_per_creature_count_all": "scaled-dork count scope detail (rides mana_per_creature_subtype)",
    "mana_per_life_gained": (
        "scaled-dork YIELD source (Accomplished Alchemist: '{T}: Add X mana of any one color, where X "
        "is the amount of life you gained this turn'). The per-tap amount, not a choice -- the two {T} "
        "abilities collapse to max(1, life gained) by weak dominance, so there is no mode to elect. "
        "The one thing the human does pick, WHICH COLOUR, is the already-wired manual pre-tap colour "
        "suffix (tap=<card>#<n>:G), not a new decision"
    ),
    "mana_requires_land_subtype": "conditional mana gate (Arbor Elf); WHICH Forest untapped is fungible -- disclosed",
    "etb_team_pump_per_creature": "automatic ETB team pump (Craterhoof), no choice",
    "creature_enters_min_power": "enter-watcher power filter detail (Vaultborn)",
    "own_creature_enters_draw": "automatic enter-trigger draw rider (may-always-taken)",
    "creature_enters_max_power": "Enduring Innocence: enter-watcher MAXIMUM-power filter detail on the entrant (power 2 or less), no choice",
    "own_creature_enters_draw_once_each_turn": "Enduring Innocence: the 'triggers only once each turn' cap on its mandatory enter-draw -- a per-copy limit, no choice",
    "dies_return_as_noncreature_enchantment": "Enduring Innocence: mandatory, untargeted dies trigger ('return it to the battlefield ... It's an enchantment') -- no choice",
    "creature_enters_includes_self": "enter-watcher self-inclusion detail",
    "dies_trigger_copy_self_token": "automatic death trigger (Vaultborn copy), no choice",
    "created_token_color": "token colour detail",
    "look_put_counter_bonus": "counter-bonus detail (rides look_top_put_creature_count)",
    "look_put_counter_bonus_max_mv": "counter-bonus threshold detail",
    "untap_creature_subtype": "untap-target subtype detail (rides untap_creature_cost)",
    "tutor_color": "tutor colour filter detail (rides the tutor target axis)",
    # --- Shadowborn Apostle (INT-2, 2026-11-03) -- PROPOSED inert classifications (USER sign-off owed) ---
    "tutor_required_subtype": "tutor subtype filter detail ('Demon creature card'; rides the Demon plan variant)",
    "sac_named_activation_cost": "the {B} mana half of Shadowborn Apostle's activation; the decisions are sac_named_count's",
    "endstep_destroy_excluded_subtype": "Reaper's 'non-Demon' target filter detail (rides endstep_morbid_destroy_target_creature's `target` click)",
    "endstep_each_player_discards_hand": "Sire of Insanity discards the WHOLE hand of each player at each end step -- no selection",
    "etb_tokens_per_devotion_color": "Abhorrent Overlord's ETB token count = devotion at resolution; no choice",
    "creature_count_anthem_tiers": "Jetmir's static tiered anthem thresholds; no choice",
    "creature_count_anthem_power": "Jetmir's static per-tier +power; no choice",
    "creature_count_anthem_keywords": "Jetmir's static per-tier keyword grants (vigilance / trample / double strike); no choice",
    "loyalty_start": "starting loyalty stat, no choice",
    "modal_damage_per_choice": "modal payload detail (rides modal_choose_n)",
    "modal_draw_per_choice": "modal payload detail (rides modal_choose_n)",
    # Zada/Mirrorwing trick payload details (the CHOICE -- which creature / strive count -- rides
    # solo_target_trick / strive_cost, both mapped to main_phase plan variants above):
    "trick_up_to_one": "trick payload detail (adds the untargeted variant; rides solo_target_trick)",
    "pump_per_cards_drawn_power": "computed pump (rides solo_target_trick)",
    "gy_self_power_bonus": "computed pump (rides solo_target_trick)",
    "pump_per_treasure_power": "computed pump (rides solo_target_trick)",
    "pump_per_treasure_tough": "computed pump (rides solo_target_trick)",
    "creates_treasures": "automatic token creation (Treasure; sac-for-mana is a searched plan action)",
    "grants_temp_haste": "automatic until-EOT grant to the chosen target (rides solo_target_trick)",
    # Loran's Escape (Stuffy Doll step 7). Hexproof is recorded only (goldfish-inert, PROVISIONAL).
    "grants_temp_indestructible": "automatic until-EOT indestructible on the chosen target (rides solo_target_trick)",
    "grants_temp_hexproof": "automatic until-EOT hexproof on the chosen target; recorded, not modelled (the passive opponent never targets) -- no choice",
    # Morph INT-1 pump family (the target rides solo_target_trick; Vines' kicked/unkicked rides kicker_cost):
    "grants_temp_double_strike": "automatic until-EOT double strike on the chosen target (rides solo_target_trick)",
    "trick_double_power": "computed +X/+0, X = the target's power at resolution (rides solo_target_trick)",
    "trick_destroy_at_end_if_attacked": "mandatory delayed destroy of the chosen target iff it attacked; no choice",
    "cast_only_before_combat_damage": "cast-timing restriction (not offered in a post-combat main); no choice",
    "mainphase_power_bonus": "computed pump, main-phase 'instead' amount (rides solo_target_trick)",
    "mainphase_tough_bonus": "computed pump, main-phase 'instead' amount (rides solo_target_trick)",
    "kicked_power_bonus": "kicked-face pump (the kicked/unkicked choice rides kicker_cost)",
    "kicked_tough_bonus": "kicked-face pump (the kicked/unkicked choice rides kicker_cost)",
    "spell_target_watch_pump_power": "Wild Defiance's mandatory untargeted trigger (+N/+N to the targeted creature); no choice",
    "spell_target_watch_pump_tough": "Wild Defiance's mandatory untargeted trigger (+N/+N to the targeted creature); no choice",
    "mdfc_back_enters_tapped": "the MDFC land back always enters tapped; no choice (the face choice rides mdfc_back_name)",
    # Morph INT-2:
    "endstep_sacrifice_self": "Blistering Firecat's mandatory end-step self-sacrifice (face up only); no choice",
    "combat_damage_self_may_draw": "Hystrodon's 'may draw' FOLDED to draw iff the library is non-empty (the Curiosity fold, PROVISIONAL); no surfaced choice",
    "counters_on_target": "automatic counter on the chosen target (rides solo_target_trick)",
    "cast_lifegain": "automatic lifegain",
    # Weather the Storm (AccomplishedAlchemist, 2026-10-18): STORM's copy count is
    # max(1, spells_cast_this_turn), fixed by the turn's cast history -- no choice (CR 702.40a: the
    # copies are put on the stack automatically; this spell has no targets to re-choose). The player's
    # only lever is cast ORDER, which is the always-wired main_phase plan.
    "storm": "automatic storm copy count (Weather the Storm): one cast_lifegain event per instance, no target / mode / X; cast order is the main_phase plan",
    # Drain magnitudes / scope riding drain_cost (MANIFEST main_phase): printed constants, no choice.
    "drain_amount": "drain magnitude (rides drain_cost -> main_phase), a printed constant",
    "drain_self_gain": "drain's lifegain half (rides drain_cost -> main_phase), automatic, a printed constant",
    "drain_each_opponent": "Scholar of Athreos 'EACH opponent' scope of the drain (rides drain_cost -> main_phase): x opposing heads, no target -- nothing to choose",
    # Brindle Boar: "Sacrifice this creature: You gain 4 life" -- the payload is automatic; the
    # ACTIVATION rides sac_creature_outlet -> activate and the victim is forced (sac_outlet_self_only).
    "sac_outlet_lifegain_per_revealed_color": "Martyr of Sands' reveal colour; the X it scales is surfaced as x_value (reveal kind) -- mapped in expected_types",
    "sac_outlet_lifegain": "automatic sac-outlet lifegain (Brindle Boar, 4), no choice in the payload; the activation rides sac_creature_outlet -> activate, the victim is the source itself",
    "cast_lifegain_ferocious": (
        "the FEROCIOUS amount of an automatic untargeted lifegain (Feed the Clan: 'you gain 10 life "
        "instead if you control a creature with power 4 or greater'). No choice anywhere: no target, "
        "no mode, no 'may', no X -- the gate is a board CONDITION read off our own battlefield at "
        "resolution, and both amounts are printed on the card. The player's only lever is the one "
        "that is always wired: whether, and in what order, to cast it (main_phase)"
    ),
    "ferocious_min_power": (
        "the threshold of the gate above (4, the ability word's fixed printed value). A condition "
        "transcribed from the oracle, never elected -- same class as creature_enters_min_power (an "
        "enter-watcher power filter) and equip_min_power (an attach legality gate), both already "
        "classified here"
    ),
    "cast_lifegain_landfall": (
        "the LANDFALL amount of an automatic lifegain (Rest for the Weary: 'that player gains 8 life "
        "instead' if a land entered under your control this turn). Same class as cast_lifegain_ferocious "
        "above: a CONDITION read at resolution off the turn's history, both amounts printed, no mode, no "
        "'may', no X. Its 'target player' choice is a separate param, cast_lifegain_target_player, "
        "mapped to the `target` decision above; the amount itself is never elected. The remaining "
        "levers -- whether to cast it, and whether a land drop comes first -- are the always-wired "
        "main_phase plan"
    ),
    "grants_extra_land_drop": "automatic bonus land drop (the drop itself is the normal land choice)",
    "token_copy_of_target": "automatic token copy of the chosen target (rides solo_target_trick)",
    "etb_lifegain": "automatic land ETB lifegain (Kazandu Refuge)",
    "checkland_subtypes": "static land entry condition (Rootbound Crag), no choice",
    # --- KittyEquipment: equipment rider/legality/trigger detail params (NO new player choice) ---
    # The choice-bearing equipment params are in MANIFEST above: is_equipment (host pick ->
    # main_phase equip variants + attach_host), attack_dig_attach_count (-> dig + attach_host),
    # equip_combat_damage_charges (-> jitte), attach_all_equipment_cost / tap_put_from_hand_cost
    # (-> main_phase), tuck_to_library (-> target). Everything below is payload/legality detail
    # riding one of those, or an automatic trigger.
    "equip_power_bonus": "equipment stat grant (rides is_equipment)",
    "equip_tough_bonus": "equipment stat grant (rides is_equipment)",
    "equip_grants_lifelink": "automatic lifelink grant while equipped, no choice",
    "equip_min_power": "equip legality gate (O-Naginata power>=3); narrows is_equipment host variants, no extra choice",
    "equip_sacrifices_prior_host": "mandatory unattach-sac trigger (Grafted Wargear), no choice",
    "metalcraft_equip_zero_artifacts": "static conditional cost modifier (Puresteel metalcraft), no choice",
    "first_equip_free": "Forge Anew's 'you MAY pay {0} rather than pay the equip cost of the first equip ability you activate during each of your turns' -- an alternative cost auto-taken by dominance ({0} instead of N with an identical board is never worse vs the passive opponent); WHICH equip gets it is the per-plan max-cost fold (StoriedWaivedEquipId), and a human ordering their own activations gets it on their FIRST equip (the per-slice trailing pass) -- no decision to surface",
    "storied_first_equip_free": "Kili the Resourceful's storied first-equip waiver -- the same alternative cost as first_equip_free (shared predicate FirstEquipWaiverOnBattlefield), auto-taken by dominance; no decision to surface",
    "double_strike_while_equipped": "static conditional keyword grant (Kor Duelist), no choice",
    "double_strike_min_equipment": "static conditional keyword grant threshold (Balan), no choice",
    "draw_on_equipment_etb": "Puresteel may-draw auto-resolved as always-draw (strictly good; disclosed in 6a), no meaningful choice",
    "upkeep_tokens_per_equipment": "mandatory upkeep trigger (Kemba cat per Equipment), token count computed, no choice",
    "charge_pump_power": "Jitte mode payload detail (mode pick surfaces as main_phase JitteModeAbility; combat spend rides equip_combat_damage_charges -> jitte)",
    "charge_pump_tough": "Jitte mode payload detail (rides equip_combat_damage_charges)",
    "charge_minus_power": "Jitte -1/-1 mode payload detail (the creature pick surfaces as per-target main_phase JitteModeAbility variants)",
    "charge_minus_tough": "Jitte -1/-1 mode payload detail (rides equip_combat_damage_charges)",
    "charge_lifegain": "Jitte lifegain mode payload detail (mode pick surfaces as main_phase JitteModeAbility)",
    "allow_self_target": "targeting-legality broadening detail (Unexpectedly Absent, Swords to Plowshares, Path to Exile; "
                         "the pick itself rides targeting / tuck_to_library -> target)",
    "tap_put_from_hand_types": "put-from-hand card-type filter detail (rides tap_put_from_hand_cost -> main_phase)",
    # --- Fluctuator (cycling combo) ---
    "reduces_cycling_activation": "Fluctuator: STATIC cycling-cost reduction, no choice of its own -- it only makes the existing cycling activations cheaper (often FREE), and those already surface as cycling_cost main_phase plays. Nothing is decided when it applies.",
    "cost_less_per_opponent_noncombat_damage": "Static cost reduction from recorded actual noncombat damage to opponents this turn; existing main_phase spell plans reflect the live cost.",
    "cost_less_per_cycle_or_discard": "Hollow One: STATIC cost reduction scaled by a per-turn counter (cards cycled or discarded this turn). Like any cost reducer it creates no decision -- it only changes what the existing main_phase cast plans cost, and the cycling that drives the counter is itself already surfaced as cycling_cost main_phase plays.",
    "cycle_trigger_damage_each_opponent": "Drannith Stinger: MANDATORY triggered ability on every cycle ('deals 1 damage to each opponent'). Not a may-ability and it takes no target -- 'each opponent' is the whole set, which in a goldfish is one player. No choice.",
    # --- Pirates (2026-09-26; USER-APPROVED 2026-09-27: "3 is approved"). Each is a mandatory/
    # untargeted effect or a payload detail. Two hide a real choice resolved automatically, both
    # disclosed as known inert gaps: the chosen creature type (from the deck, exactly like
    # chooses_creature_type above) and Daring Buccaneer's reveal-or-pay (auto-reveal; paying is
    # strictly dominated -- consistent with the user's D5 ruling "okay if there is something to reveal").
    # chosen_type_added_to_self MOVED TO MANIFEST (`creature_type`, Boars I1 2026-11-13).
    "other_chosen_subtype_enters_counters": "Pirates: Metallic Mimic's mandatory as-enters +1/+1 counter replacement (CR 614) on other creatures of the chosen type, no choice",
    "lord_affects_chosen_subtype": "Pirates: Adaptive Automaton's static lord scope (the chosen type), no choice",
    "etb_creates_treasures": "Pirates: Corsair Captain's mandatory ETB Treasure (sac-for-mana is a searched plan action / payment choice)",
    "attack_pump_tough_per_other_matching": "Pirates: automatic attack trigger toughness half (Dire Fleet Captain +1/+1 per other attacking Pirate), no choice",
    "static_artifact_threshold": "Pirates: conditional static self-buff threshold (Goblin Tomb Raider: control an artifact) -- no choice",
    "static_artifact_power": "Pirates: conditional static self-buff magnitude (Goblin Tomb Raider +1/+0) -- no choice",
    "static_artifact_tough": "Pirates: conditional static self-buff magnitude -- no choice",
    "static_artifact_haste": "Pirates: conditional static haste (Goblin Tomb Raider, artifact controlled) -- no choice",
    "own_creature_enters_opp_life_loss": "Pirates: automatic enter trigger (Forerunner of the Coalition) -- mandatory, untargeted ('each opponent loses 1'), nothing to pick",
    "nth_spell_trigger_n": "Pirates: automatic on-cast trigger count (Malcolm, the Eyes: second spell), no choice",
    "nth_spell_investigate": "Pirates: mandatory investigate on the Nth spell (Malcolm); the Clue crack surfaces as a main_phase SacDraw plan action via the Clue Token def",
    "etb_investigate": "Martyr Lifegain: mandatory ETB investigate (Thraben Inspector); the Clue crack surfaces as a main_phase SacDraw plan action via the Clue Token def",
    "reveal_or_pay_subtype": "Pirates: Daring Buccaneer 'reveal a Pirate card from your hand or pay {2}' -- auto-REVEAL whenever possible because paying is STRICTLY DOMINATED (revealing is free; the passive opponent gains nothing from the information; nothing in the engine reads revealed cards or mana spent). WHICH Pirate is revealed is inert (it stays in hand). A human who wants the {2} line can still reach it by casting the last other Pirate first (every cast is priced live). DISCLOSED in 6a",
    "reveal_or_pay_cost": "Pirates: Daring Buccaneer's pay-instead amount ({2}) -- a printed constant of the additional cost, charged automatically only when no reveal is possible; no choice",
    "land_aura_sets_island": "Spreading Seas: automatic continuous land-type effect while attached; host choice is surfaced by land_aura_can_target_opponent",
    "self_pump_if_land_subtype": "Kumena's Speaker: automatic static self-buff condition; no player choice",
    "self_pump_if_opponent_island": "Tide Shaper: automatic static self-buff condition; no player choice",
    "self_pump_if_other_subtype_or_land": "Kumena's Speaker: automatic static self-buff condition; no player choice",
    # ---- Prevent Damage (2026-09-27, phase I1) -- the damage-event / lifegain-replacement core ----
    "tap_self_damage_any_mode": "Ancient Tomb: the pain applies to its ONLY mana ability ({C}{C}) -- a land property read by the payment, no choice (same class as tap_self_damage)",
    "noncreature_damage_lifegain": "Tamanoa: automatic 'whenever a noncreature source you control deals damage, you gain that much life' trigger -- no target, no may, no mode",
    "land_tap_damage_each_player": "Manabarbs: automatic 'whenever a player taps a land for mana' damage trigger to the tapping player -- no target, no may. The damage-event triggers it and Tamanoa create resolve in the one order a player would always take (all lifegain first, then each Manabarbs hit), a CR 603.3b ordering choice that is weakly DOMINANT for survival and never worse for the drain -- disclosed, not surfaced",
    "prevent_noncombat_to_self_gain": "Purity: a prevention+lifegain REPLACEMENT effect (no stack, no choice)",
    "lifegain_multiplier": "Rhox Faithmender: lifegain REPLACEMENT (x2), no choice. When two replacements apply (Faithmender + Bilbo) CR 616.1 lets the affected player order them; the engine always takes +1 first, which is strictly better ((a+1)*2 > a*2+1) -- a dominated choice, disclosed",
    "lifegain_plus": "Bilbo, Birthday Celebrant: lifegain REPLACEMENT (+1), no choice (ordering vs Faithmender: see lifegain_multiplier)",
    "lifegain_target_opp_loses_that_much": "Vito: 'target opponent loses that much life' -- the only legal target is the one opponent (2HG: one head's worth off the shared pool), so the target is a forced non-choice",
    "lifegain_each_opp_loses": "Dina: automatic 'each opponent loses 1 life' lifegain trigger -- no target, no may",
    "opp_loses_life_gain_that_much": "Exquisite Blood: automatic 'whenever an opponent loses life, you gain that much life' trigger -- no target, no may; the Blood + Sanguine Bond / Vito loop is mandatory",
    # ---- Prevent Damage (2026-09-27, phase I2) -- the deck's spells ----
    "on_cast_trigger_any_mv": "Spellshock: widens the Eidolon cast trigger to every mana value -- a trigger THRESHOLD, no choice (the damage is automatic, to the caster)",
    "ping_all_amount": "Pyrohemia: damage per activation (1) -- a printed constant; the activation itself (and its count) rides ping_all_cost -> main_phase",
    "upkeep_gy_reanimate_land_subtype": "Emeria: the intervening-if's land SUBTYPE (Plains) -- a legality condition, no choice; the pick rides upkeep_gy_reanimate -> gy_return_one",
    "upkeep_gy_reanimate_land_threshold": "Emeria: the intervening-if's land COUNT (7) -- a condition, no choice",
    "upkeep_gy_reanimate_may": "Emeria: 'you may' -- the decline IS the gy_return_one alt_text button ('Return nothing'), riding upkeep_gy_reanimate",
    "endstep_modal_lifegain": "Abiding Grace's gain-mode PAYLOAD -- automatic once the mode is chosen; the mode rides endstep_modal_reanimate_mv -> gy_return_one (its alt_text button)",
    "endstep_sac_if_no_creatures": "Pyrohemia: mandatory intervening-if end-step SACRIFICE of this enchantment -- no target, no may",
    "tutor_max_mv_is_lands": "Beseech the Queen: tutor MV cap = lands you control -- a legality FILTER read at resolution; the pick rides tutor_to_hand -> main_phase / the resolution re-ask",
    "shuffles_self_into_library_on_resolve": "Green Sun's Zenith: the resolved spell shuffles itself into the library -- automatic, no choice",
    # ---- Prevent Damage (2026-09-27, phase I3) -- creatures + sideboard ----
    "activate_min_life": "Bilbo: 'Activate only if you have 111 or more life' -- an activation RESTRICTION (legality gate), no choice; the activation rides life_gated_put_creatures_cost -> main_phase",
    # ---- Soldiers (2026-10-04). Classified inert by the integrator; PENDING USER OK per the self-guard
    #      (recorded in docs/design/analysis-Soldiers.md -- surfaced, not blocking).
    "etb_each_other_own_creature_counters": "Thalia's Lieutenant ETB: a +1/+1 counter on EACH other Human you control -- mandatory, untargeted, exhaustive; no choice",
    "etb_counters_subtypes": "recipient subtype filter on the Lieutenant ETB above -- narrows WHO, adds no choice",
    # ---- Vampires cluster C (2026-10-18). Classified inert by the integrator; PENDING USER OK per the
    #      self-guard (surfaced in docs/design/vampires/integration_C_notes.md -- not blocking).
    "grants_first_strike": "static subtype keyword lord (Stromkirk Captain / Field Marshal / Neheb / Striking Sliver) -- continuous, no choice; read only by the CR 510.4 damage-step split",
    "aura_grants_first_strike": "automatic first-strike grant of an attached Aura, no choice",
    "combat_damage_counters_each_attacker": "Drana's combat-damage trigger: a +1/+1 counter on EACH attacking creature you control -- mandatory, untargeted, exhaustive; no choice",
    "attack_one_or_more_tokens": "Mavren Fein's attack trigger: one token per combat in which a matching attacker is declared -- mandatory, untargeted; which creatures attack is the always-wired attackers decision",
    "attack_one_or_more_subtypes": "Mavren trigger's attacker subtype filter -- a printed constant",
    "attack_one_or_more_nontoken": "Mavren trigger's 'nontoken' attacker filter -- a printed constant",
    "attack_one_or_more_token_power": "token spec constant", "attack_one_or_more_token_toughness": "token spec constant",
    "attack_one_or_more_token_subtypes": "token spec constant", "attack_one_or_more_token_color": "token spec constant",
    "attack_one_or_more_token_keywords": "token spec constant (lifelink)",
    "etb_each_other_own_creature_counters_if_opp_lost_life": "Vampire Socialite intervening-if ETB: a +1/+1 counter on EACH other Vampire you control -- mandatory, untargeted, exhaustive; no choice",
    "opp_lost_life_other_enters_counters": "Vampire Socialite's as-enters +1/+1 counter REPLACEMENT (CR 614) -- mandatory, applies itself, nothing to pick",
    "opp_lost_life_other_enters_subtype": "replacement spec constant (which entrants get the counter)",
    "noncreature_spell_tax": "Thalia's static symmetric tax ({1} on noncreature spells) -- a continuous cost increase, no choice",
    "etb_untap_control_subtypes": "Fortified Beachhead: untapped while you CONTROL a Soldier -- a forced condition (the reveal half rides etb_untap_reveal_subtypes -> land_entry, and is suppressed when this condition already holds)",
    "team_pump_taps_source": "Fortified Beachhead: the {T} half of its team pump's cost -- a cost detail; the activation count rides the combat `firebreathe` decision",
    "team_pump_tough": "the toughness half of a team pump (Beachhead +1/+1) -- magnitude constant, no choice",
    "attack_with_n_threshold": "Harbin: 'whenever you attack with five or more Soldiers' -- an automatic, untargeted controller-level attack trigger; which creatures attack is the always-wired attackers decision",
    "attack_with_n_subtype": "Harbin trigger's counted subtype -- a printed constant",
    "attack_with_n_team_pump_power": "Harbin trigger's pump magnitude -- a printed constant",
    "attack_with_n_team_pump_tough": "Harbin trigger's pump magnitude -- a printed constant",
    "pay_token_self_counters": "King Darien: the +1/+1 counter rider on its token activation (always on itself) -- no choice; the activation and its count ride pay_token_cost",
    "activated_dig_count": "Recruitment Officer dig detail (rides activated_dig_cost -> dig)",
    "activated_dig_types": "Recruitment Officer dig detail (rides activated_dig_cost -> dig)",
    "activated_dig_max_mv": "Recruitment Officer dig detail (rides activated_dig_cost -> dig)",
    "lord_min_controlled_matching": "Rick's 'as long as you control four or more Humans' -- a conditional static threshold, no choice",
    "etb_choose_keyword_menu": "Rick's keyword menu (rides etb_choose_keyword_count -> choose_abilities)",
    "keyword_grant_subtypes": "Rick's grant recipients ('Humans you control') -- exhaustive, no choice",
    "daybound_back_name": "Brutal Cathar's night face -- day/night is a turn-based action (CR 726.3a), not a player choice",
    "nightbound_front_name": "Moonrage Brute's day face -- day/night is a turn-based action (CR 726.3a), not a player choice",
    # ---- Vampires B (2026-10-18) ----
    "steal_tap_subtype": "Captivating Vampire's cost detail ('Vampires') -- rides steal_tap_count -> target / verb:steal",
    "steal_adds_subtype": "Captivating Vampire's 'It becomes a Vampire' -- a fixed characteristic of the effect, no choice",
    # ---- Clerics C (2026-12-02) ----
    "tap_subtype_cost_subtype": "Ancestor's Prophet's cost detail ('Clerics') -- rides tap_subtype_cost_count -> target / verb:tapgain",
    "tap_subtype_lifegain": "Ancestor's Prophet's fixed gain (10) -- no choice",
    # ---- Clerics E (2026-12-02) ----
    "tap_token_life_cost": "Westvale Abbey's 'Pay 1 life' -- a fixed part of the token cost (legal at life >= 1), no choice",
    "tap_sac_transform_back_name": "Westvale Abbey's back face (Ormendahl) -- the face it becomes, no choice",
    "tap_sac_transform_untap": "Westvale Abbey's 'then untap it' -- a fixed part of the effect, no choice",
    "transform_front_name": "Lord of Lineage's front face -- the card it becomes OFF the battlefield (CR 712.8a), no choice",
    "transform_min_controlled_subtype": "Bloodline Keeper's activation restriction detail (rides transform_cost -> verb:transform)",
    "transform_min_controlled_count": "Bloodline Keeper's activation restriction detail (rides transform_cost -> verb:transform)",
    # ---- Sagas (World War Hulk 2026-09-17; Sea Creatures I3 2026-11-17) ----
    "saga_chapters": "a Saga's final chapter number -- lore counters are added automatically (CR 714.3b) and the sacrifice is a state-based action (CR 714.4), no choice",
    "saga_ch1_token_power": "Kiora Bests the Sea God I's printed token (8/8) -- fixed characteristic, no choice",
    "saga_ch1_token_toughness": "Kiora Bests the Sea God I's printed token (8/8) -- fixed characteristic, no choice",
    "saga_ch1_token_subtypes": "Kiora Bests the Sea God I's printed token (Kraken) -- fixed characteristic, no choice",
    "saga_ch1_token_color": "Kiora Bests the Sea God I's printed token (blue) -- fixed characteristic, no choice",
    "saga_ch1_token_keywords": "Kiora Bests the Sea God I's printed token (hexproof) -- fixed characteristic, no choice",
    "saga_ch2_tap_opp_nonland": "Kiora Bests the Sea God II taps ALL nonland permanents of the target opponent -- one opposing player in goldfish, so the target is forced (2HG head choice unmodeled: every opposing permanent is tapped)",
    "saga_ch1_bounce_creatures_except_subtypes": "Summon: Leviathan I returns EACH non-Kraken/Leviathan/Merfolk/Octopus/Serpent creature to its owner's hand -- mandatory sweep, no choice",
    "saga_eot_attack_draw_chapters": "Summon: Leviathan II/III 'until end of turn, whenever a sea creature you control attacks, draw a card' -- mandatory draws, no choice",
    "saga_eot_attack_draw_subtypes": "Summon: Leviathan II/III's qualifying attacker types -- fixed, no choice",
    # ---- Stuffy Doll (2026-11-17, damage-reflection step 5b; classification surfaced to the USER) ----
    "cost_less_per_creature_on_battlefield": "Blasphemous Act's STATIC cost reduction ({1} less per creature on the battlefield, counted at cast) -- a cost detail, not a choice; the cast is the existing main_phase plan",
    "damage_all_creatures_count_creatures": "Chain Reaction's X = the number of creatures on the battlefield at resolution -- computed, never chosen; an untargeted symmetric sweep, so the only decision is the main_phase cast",
    "reflect_player_cant_gain_life": "Screaming Nemesis's mandatory rider ('if a player is dealt damage this way, they can't gain life for the rest of the game') -- no choice; WHO is hit rides reflect_dealt_damage -> target",
    # ---- Recursion (2026-12-27, I21 Stage 5h; SIGNED OFF by the USER 2026-12-28: "Those sound fine.") ----
    "escalate_cost": "Collective Defiance's escalate price, paid once per mode beyond the first -- a cost detail; WHICH modes rides collective_defiance_modal -> main_phase",
    "damage_equals_hand_size": "Fateful Showdown's damage = the hand count on resolution -- computed, never chosen; the target rides the fixed-burn target (main_phase variant / target)",
    "dies_trigger_damage_per_gy_land": "Cavalier of Flame's dies trigger: X = land cards in our graveyard counted at resolution, to EACH opponent -- computed, untargeted, no choice",
}

# Decisions the human makes by picking among main_phase PLAN VARIANTS or a board-click
# activation -- surfaced, but not as a distinct verifiable decision `type`. Classified as
# MAPPED (they pass the guard); the per-deck obligation is that every legal variant/activation
# is OFFERED (unpruned) in the plan list -- verified in the sweep, not by a distinct type.
MAINPHASE_PARAMS = {
    "cast_spells_from_library_top": "One with the Multiverse's paid top cast is a physical main_phase source variant (casttop=), distinct from a hand copy",
    "free_hand_or_top_cast_once_own_turn": "One with the Multiverse's optional free cast selects a physical granting permanent and hand/top source in the main_phase variants; native priority uses the same source identity",
    "boros_charm_modal": "Boros Charm modes and double-strike creature target are separate main_phase plan variants (chosen_x and enchant_target)",
    # Last Stand sideboard (2026-12-24): both offered UNPRUNED in human play (the provider's self-harm fold is
    # autonomous-only).
    "destroy_target_artifact_creature_enchantment_land": "Decimate's four targets (artifact, creature, enchantment, land; both sides) = one main_phase plan variant per identity-class assignment (Action::tutor_target 'DC' pin, #DC in the plan signatures, plan label lists the four)",
    "tutor_max_mv_is_converge": "Bring to Light's colour spend (converge) = one main_phase plan variant per legal colour mask (Action::chosen_x = the WUBRG mask, Action::cost the specialised bill, #BL in the plan signatures, the CheckLine `modal` sub 'converge N (spend +...)'), offered unfolded in human play",
    "modal_exile_all_card_type": "Merciless Eviction's mode (artifacts / creatures / enchantments / planeswalkers) = one main_phase plan variant per mode (Action::tutor_target 'ME' pin, #ME in the plan signatures, the CheckLine `modal` sub)",
    # Fury (2026-10-18): "Evoke--Exile a red card from your hand" -- WHICH red card is exiled is one
    # main_phase CastFromHand evoke variant per distinct legal red hand name (Action::pitch_name, #EX in
    # the plan signature, the CheckLine `pitch` sub after the `evoke` mode sub), offered unpruned.
    "evoke_exile_color":   "PITCH EVOKE (Fury): which red hand card is exiled = one main_phase evoke variant per distinct legal red name (Action::pitch_name, CheckLine `pitch` sub) -- surfaced at queue/commit time",
    "discard_land_damage": "Land's Edge discard-a-land activation (board-click source, main.cpp:100)",
    # Courser of Kruphix (2026-10-15): WHICH land and FROM WHERE (a hand copy vs the revealed library
    # top) is a main_phase plan variant -- Plan::land_from_top, branched against every hand land
    # (never folded), offered unpruned to the human; the viewer shows me.library_top and the line
    # verb is `landtop=<name>` (`landtop=<name>;landat=all` for after the casts). The top land's own
    # sub-choices reuse the existing `face` / `fetch` subs and the `bounce` decision.
    "play_lands_from_library_top": "Courser of Kruphix's 'You may play lands from the top of your library' -- the land drop's SOURCE is a main_phase plan variant (Plan::land_from_top; line verb landtop=, board field library_top)",
    "cast_merfolk_from_library_top": "Emperor Mihail II's permission is a distinct main_phase cast source (Action::cast_from_top; casttop= verb; private library_top field)",
    "cycling_cost":        "cycling = discard-to-draw activation from hand (main_phase play)",
    # Street Wraith (2026-10-26): "Cycling--Pay 2 life" -- the LIFE half of the cycling cost. It prices the
    # same cycling_cost main_phase play (offered only while life > N; the viewer's offer probe and every
    # payer read CyclingLifePayable), so it adds no decision of its own.
    "cycling_life_cost":   "life half of a cycling cost (Street Wraith); prices the cycling_cost main_phase play, no choice",
    # Remand (2026-10-17): "Counter target spell ... put it into its owner's hand ... Draw a card." Its
    # only legal target is one of OUR OWN spells on the stack, so WHICH spell it answers is a main_phase
    # PLAN VARIANT -- Action::remand_by on the target's cast ("X + Remand on it"), one per legal target,
    # offered unpruned; the line is declared "cast=X;cast=Remand" and CheckLine's `remand` sub picks the
    # target when the line casts more than one spell. The draw itself is no choice.
    "counters_target_spell_to_hand": "Remand's target spell is a main_phase plan variant (Action::remand_by; line cast=X;cast=Remand + the `remand` sub)",
    "suspend_cost": "Search for Tomorrow's Suspend 2--{G}: the suspend is a main_phase plan action (the suspend= verb, the hand's suspend badge); the cost only prices it",
    # Unearth ("Return target creature card with mana value 3 or less from your graveyard to the
    # battlefield"). The CAST is an ordinary main_phase plan. WHICH graveyard creature comes back is
    # AUTO-RESOLVED (highest mana value within the cap, ties by lowest per-copy number) -- a disclosed
    # 6a gap in the same class as Wirewood Lodge's untap target and the loyalty sub-targets.
    # In the Fluctuator deck the pick is STRUCTURALLY FORCED and nothing is lost: Drannith Stinger
    # (MV 2) is the only creature in the 60 within the cap (Hollow One is MV 5) and its copies are
    # fungible. A deck holding several DISTINCT legal targets would want the per-name plan-variant
    # fan that Haven of the Spirit Dragon's gy_return_cost already uses (GYR#).
    "reanimate_creature_max_mv": "Unearth graveyard-reanimate cast = a main_phase plan action; WHICH creature returns is auto-resolved (highest MV within the cap) -- disclosed 6a, and forced to a single legal target in this deck",
    # ---- Fungus (2026-09-17) ----
    # The spore outlet is a BOARD ACTIVATION: an Action::Kind::ActivatePermAbility with
    # PermAbilityMode::SporeSaproling, so it appears as a main_phase plan action on the clicked
    # permanent. Its cost is COUNTERS (no mana, no {T}), so it is repeatable within a turn and the
    # activation count K rides chosen_x as a searched plan variant -- the human reaches K=2 by
    # choosing it twice, exactly as for the drain/exile sinks.
    "spore_saproling_cost": "spore outlet = a main_phase board activation (ActivatePermAbility/SporeSaproling); K rides chosen_x",
    # Slimefoot, the Stowaway: "{4}: Create a 1/1 green Saproling creature token." The same
    # BOARD ACTIVATION shape one step over -- an Action::Kind::ActivatePermAbility with
    # PermAbilityMode::PayToken -- but its cost is MANA rather than counters. No {T} and no
    # sacrifice, so it is repeatable within a turn and K rides chosen_x as a searched plan
    # variant; the human reaches K=2 by choosing it twice, exactly as for the drain/exile sinks.
    # Distinct from tap_token_cost below, whose {T} makes it once-per-untap.
    "pay_token_cost":      "mana-only, no-{T} activated token maker = a main_phase board activation (ActivatePermAbility/PayToken); K rides chosen_x",
    # Saproling Burst. Same BOARD ACTIVATION shape as the spore outlet -- counter-costed, no {T},
    # no mana -- so it is a main_phase plan action on the clicked permanent and K rides chosen_x.
    # It is NOT pooled the way the spore outlets are: two Bursts on different counter totals mint
    # different-sized tokens, so each keeps its own axis and the human sees both sources.
    "fade_saproling_cost": "fade outlet = a main_phase board activation (ActivatePermAbility/FadeSaproling); K rides chosen_x",
    # Pyrohemia ("{R}: 1 damage to each creature and each player"): the Drain / PayToken BOARD
    # ACTIVATION shape -- ActivatePermAbility/PingAll, no {T}, repeatable. K rides chosen_x in the
    # search (full range); the human reaches K by choosing it again after each re-prompt.
    "ping_all_cost":       "mana-only, no-{T} repeatable sweeper ping = a main_phase board activation (ActivatePermAbility/PingAll); K rides chosen_x",
    "evoke_cost":          "EVOKE vs hard cast (Reveillark, Shriekmaw) = two main_phase CastFromHand variants of one hand slot (Action::evoke, #E1/#E0 in the plan signature, the CheckLine `evoke` sub in the choose-variant dialog) -- the choice is surfaced at queue/commit time, not at resolution",
    "hand_put_self_cost":  "Talon Gates of Madara's {4} put-from-hand = a from-HAND activation (Channel kind, channel= verb, badged 'put') = a main_phase plan action; the land enters through the shared EnterLand (not a land drop), no further choice (its ETB phase-out is inert and not modelled -- bracket note)",
    "transmute_cost":      "Dimir House Guard Transmute = a from-HAND {1}{B}{B}-discard activation (Channel kind, channel= verb) = a main_phase plan action; the FOUND card is one searched variant per legal MV-4 library name autonomously, and the shared tutor chooser at resolution in human play",
    "unearth_cost":        "Unearth (Hellspark Elemental) = a from-GRAVEYARD sorcery-speed activation = a main_phase plan action (Action::Kind::Unearth, unearth= verb, the viewer's graveyard click via unearth_gy; one action per graveyard copy); returns with haste, exiled at end step / if it would leave -- no further choice",
    "eternalize_cost":     "Timeless Witness Eternalize = a from-GRAVEYARD {5}{G}{G} activation = a main_phase plan action (Action::Kind::Eternalize, eternalize= verb, the viewer's graveyard click); the token's ETB return is the `dig` decision (etb_return_gy_to_hand)",
    "life_gated_put_creatures_cost": "Bilbo's {2}{W}{B}{G},{T},exile activation at >= 111 life = a main_phase board activation (ActivatePermAbility/LifeGatedPutCreatures, `activate`); WHICH creatures is the multi-pick `dragon` chooser at resolution (provider pick preselected). Not in BOARD_ACTIVATIONS: the life gate makes never-offered the normal case",
    # Rolling Earthquake: X is a main_phase PLAN VARIANT (chosen_x), every X from 0..max offered
    # unpruned in human play -- the {X} catalogue row, no new decision type.
    "x_damage_each_creature_and_player": "Rolling Earthquake -- X = a main_phase plan variant (chosen_x, full 0..max range); an untargeted symmetric sweep, so nothing else to choose",
    # Exsanguinate (Shades 2026-12-14): X is a main_phase PLAN VARIANT (chosen_x), every legal X 0..max in human play.
    "x_drain_each_opponent": "Exsanguinate -- X = a main_phase plan variant (chosen_x, full 0..max range in human play); 'each opponent' is untargeted, nothing else to choose",
    # Debt to the Deathless (Panglacial Ramp 2026-12-25): the drain's factor of two; X itself is x_drain_each_opponent's.
    "x_drain_multiplier": "Debt to the Deathless -- life lost per X (rides x_drain_each_opponent; no decision)",
    # Farewell / Merciless Eviction: the mode set is a main_phase PLAN VARIANT (chosen_x = mask; the `modal` sub).
    "exile_all_modes": "Farewell / Merciless Eviction -- the chosen mode(s) = main_phase plan variants (chosen_x mask, every legal set offered in human play, 'modal' sub in the choose dialog); untargeted, nothing else to choose",
    "exile_all_modes_min": "fewest modes (rides exile_all_modes)",
    "exile_all_modes_max": "most modes (rides exile_all_modes)",
    # In Garruk's Wake (Shades 2026-12-14): untargeted, mandatory -- casting it is the only choice.
    "destroy_opp_creatures_planeswalkers": "In Garruk's Wake -- an untargeted destroy-all of the opponent's creatures and planeswalkers; casting it is the main_phase choice, nothing else to choose",
    # Jokulhaups (Curses 2026-12-24): untargeted, mandatory, symmetric -- casting it is the only choice (the tap-first
    # float of our untapped lands is automatic, like Lotus Field's victims).
    "enchanted_player_damage_multiplier": "Curse of Bloodletting -- a replacement doubling damage to the enchanted player (dmgscale); no choice (the order of several doublers is irrelevant, the product is the same); its only choice is the enchant-player `target`, riding enchant_player",
    "destroy_all_artifacts_creatures_lands": "Jokulhaups -- an untargeted destroy-all of artifacts, creatures and lands (both sides); casting it is the main_phase choice, nothing else to choose (our untapped lands float first, automatically)",
    # Toxic Deluge (Black Drain, 2026-12-04): X is LIFE, not mana -- a main_phase PLAN VARIANT (chosen_x, the
    # CheckLine "x" sub names X and the life), every legal X 0..life-1 offered in human play (the autonomous search
    # folds it soundly). Cast only by a provider that opts in (CastsModelledInertCard); untargeted, nothing else.
    # Delve (Treasure Cruise / Dig Through Time, Donate 2026-12-09): the exile COUNT is a main_phase PLAN VARIANT
    # (Action::delve_exile; the `delve` sub 'delve max' / 'delve k (pay the rest in mana)', CheckLine `delve=<name>:<k>`);
    # WHICH cards is an exact identity fold (oldest first; no name-level graveyard reader in the deck).
    "delve": "Delve -- the exiled count = a main_phase plan variant (delve_exile, every count in human play, the `delve` sub / CheckLine `delve=` key); which cards is an exact identity fold (oldest first)",
    # Dig Through Time's look size: the take (dig_take) is the decision, the look is its parameter.
    "dig_look": "Dig Through Time look size (the decision is dig_take's `dig` prompt)",
    "pay_x_life_all_creatures_minus_x": "Toxic Deluge -- X (life paid) = a main_phase plan variant (chosen_x, every X 0..life-1 in human play, CheckLine `x` sub); an untargeted symmetric -X/-X sweep, so nothing else to choose",
    "sacrifice_draw_cost": "Fiery Islet sac-to-draw activation (main_phase play)",
    "stages_cards":        "Light Up the Stage: staged cards become castable (main_phase plays)",
    "tap_token_cost":      "Sliver Hive activated token ability (main_phase play)",
    # Vampires B: Bloodline Keeper's "{B}: Transform this creature" -- a main_phase board activation
    # (ActivatePermAbility/TransformSelf, the transform= verb); its in-combat window is the `dig`
    # "(combat transform)" reuse, keyed on transform_back_name in MANIFEST.
    "tap_sac_transform_cost": "Westvale Abbey's {5},{T},sacrifice-five transform = a main_phase board activation (transform= verb); the five bodies are `sacrifice` prompts (tap_sac_transform_count)",
    "transform_cost":      "Bloodline Keeper's {B} transform = a main_phase board activation (transform= verb); the in-combat window is `dig` (transform_back_name)",
    "alt_cost_requires_subtype": "free-pitch alt cost = a distinct cast plan variant",
    "alt_lifegain_cost":   "free-pitch alt cost (opponent-lifegain half is goldfish-inert)",
    "animate_cost":        "animate = main_phase activation",
    "can_animate":         "capability flag; animate rides main_phase",
    "splice_onto_arcane":  "Desperate Ritual splice count = a main_phase plan variant (emitted in main.cpp)",
    "suspend_time_counters": "Lotus Bloom suspend = a {0} main_phase action; when-to-suspend is a plan variant",
    "is_aura":             "Aura enchant-target = a main_phase plan variant (one per legal creature, offered unpruned; SummarizePlan labels it, main.cpp emits enchant_target)",
    # --- Goblins: activated abilities the search enumerates as top-level plan actions ---------
    "sac_creature_outlet": "sac-a-Goblin outlet activation (Skirk {R}/Siege-Gang {1}{R}/Pashalik {3}{R}): the ACTIVATION rides main_phase via the sacout= line verb (LineSpec::sac_outlets), and WHICH victim dies is the `sacrifice` board decision at resolution (ChooseSacOutletVictimIndex) -- no longer a disclosed heuristic gap (2026-08-08)",
    "channel_cost":        "Twinshot Sniper Channel = a from-HAND {1}{R}-discard activation = a main_phase plan action (Channel action)",
    "tap_creates_tokens_per_controlled_subtype": "Krenko {T}: make X Goblins = a main_phase tap activation (TapForTokens action)",
    # --- FiveColour: activations / choices the search enumerates as main_phase plan variants ---
    "gy_land_exile_mana": "Deathrite land-exile mana activation = a main_phase plan action (DRE#); which land = fungible-fuel heuristic sub-choice (disclosed 6a)",
    "gy_exile_instant_sorcery_drain": "Deathrite instant/sorcery-exile drain activation = a main_phase plan action (DRE#); which card = fungible (disclosed 6a)",
    # Haven of the Spirit Dragon's "{2},{T}, Sacrifice: return target Dragon creature card from your
    # graveyard to your hand". Unlike Deathrite's, the target here is NOT fungible -- distinct Dragons
    # are distinct choices -- so it is enumerated as one main_phase plan variant PER legal graveyard
    # name (GYR# in the plan signature) and written as gyreturn=<returned card>. BOARD_ACTIVATIONS
    # separately verifies the verb:gyreturn marker actually reaches the human-play decision JSON.
    "gy_return_cost": "Haven graveyard-return activation = a main_phase plan action, one variant per legal target (GYR#)",
    "gy_return_requires_subtype": "target filter on the gy-return ability, not a separate choice",
    "gy_return_requires_creature": "target filter on the gy-return ability, not a separate choice",
    "gy_exile_creature_lifegain": "Deathrite creature-exile lifegain activation = a main_phase plan action (DRE#); which card = fungible (disclosed 6a)",
    "is_equipment": "Equip = a main_phase plan action (EQ#), one variant per legal creature target",
    "loyalty_abilities": "planeswalker loyalty activation = a main_phase plan action (PW#), one variant per affordable ability; ability sub-targets heuristic-resolved (disclosed 6a)",
    # Planeswalkers batch D (2026-12-24): Nicol Bolas, Dragon-God's static. Each BORROWED loyalty ability is a main_phase
    # plan action on Bolas exactly like his own (PW#, its lender named in the label -- LoyaltyActionLabel), and each one's
    # own sub-decisions are the lender's (target / dig / scry ... -- audited on the lender's card).
    "has_other_walkers_loyalty_abilities": "Nicol Bolas, Dragon-God's static: every borrowed loyalty ability = a main_phase plan action on Bolas (lender named in the label); its sub-decisions are the lender's",
    "garth_copy_ability": "Garth One-Eye conjure-cast = a main_phase plan action (GARTH#), one variant per un-used name; conjured-card sub-targets heuristic-resolved (disclosed 6a)",
    "modal_choose_n": "Unite the Coalition: S in [0..5] mode-count split = main_phase plan variants (#S); mode collapse user-approved 2026-08-06 (disclosed 6a)",
}

# DEFAULT after onboarding = SURFACE every decision (user 2026-07-17). "Let the AI decide" is a
# per-decision USER opt-in in the viewer's options menu for convenience (e.g. shocklands, where
# constant prompting gets annoying). It lives in the VIEWER (localStorage-backed), not here: the
# engine still ALWAYS emits every decision, so surfacing is never silently skipped at the engine
# level. The two land-entry choices (shockland pay-life `etb_pay_life_to_untap`, Snarl reveal
# `etb_untap_reveal_subtypes`) are now MAPPED to the `land_entry` type (wired per DECISIONS.md);
# they ship default-OFF in that menu (the heuristic pays/reveals only when it benefits you). And
# targets are NEVER restricted in human-play: the target dialog offers every legal target (own AND
# opponent), per the "provider must not narrow in human-play" invariant -- a truncated target list
# is a surfacing bug, not a heuristic.

# Known unwired decision gaps, DEFERRED with the user's sign-off (disclosed in Stage 6a).
DEFERRED_PARAMS = {
    # (Mycoloth's DEVOUR was disclosed here 2026-09-17 and CLOSED 2026-09-18. The rationale for
    #  deferring it was that wiring it "means a MULTI-select sacrifice, which the existing
    #  single-victim `sacrifice` chooser has no shape for". That was the wrong shape to look for:
    #  asking the existing single-victim chooser ONCE PER VICTIM, over the candidates not yet
    #  picked, needs no new type, no multi-select and no new GUI branch. Kept as a note because the
    #  mistake is reusable -- a deferral resting on "no shape exists" should be re-read as "which
    #  existing shape, repeated, would do?" before it is written down. USER: "As usual it should
    #  use the targeting approach (pick directly on the board) for sacrifice.")
    # (devour MOVED to the MANIFEST 2026-09-18 -- WHICH creatures are devoured is now the
    #  `sacrifice` board-click decision, asked once per victim. See ChooseDevourVictimIndices.)
    # (cascade_max_mv moved to the MANIFEST 2026-09-03: the may-cast surfaces as `free_cast`
    # at the cascade trigger's resolution; the hit itself is rules-forced, not a choice.)
    "untap_x_mana_sources": "Reality Spasm untap mode -- engine model shipped default-ON (4f449fbd, "
                            "MTG_SPASM_UNTAP_LITERAL); the viewer CHOICE wiring is what remains deferred",
    # Dragonstorm: pump + ping are real player choices but currently search-resolved. User (2026-07-19)
    # signed off on deferring the WIRING to the planned viewer options-menu toggle system ("every choice
    # toggleable... can be done in the future"), with these defaults:
    "firebreathing_cost":   "Scourge firebreathing pump amount -- currently search-resolved w/ leftover "
                            "combat mana; user wants it a toggleable choice, ON by default (deferred to the "
                            "viewer options-menu toggle system)",
    # SCOPE OF THIS ENTRY (narrowed 2026-09-25): it covers the COMBAT-TIME CONVERTER consumer of
    # team_pump_cost -- ApplyFirebreathing spending leftover combat mana on Lathliss's +1/+0, where
    # the deferred choice is the AMOUNT. It is NOT a blanket sign-off on every card that sets the
    # param, because DEFERRED_PARAMS is keyed by param NAME and a new card setting team_pump_cost
    # would otherwise inherit a deferral it was never granted (the same inherited-bracket-note trap
    # that produced a fabricated note on Worthy Knight). Cards riding the SEARCHED ActivatePump path
    # instead -- Sethron via team_pump_grants_haste, Valiant Knight via team_pump_grants_double_strike
    # -- are genuinely SURFACED in the plan menu (both are mapped to `main_phase` in the manifest
    # above) and are not relying on this deferral. For Valiant Knight there is no amount to defer at
    # all: the grant is idempotent and K is capped at 1.
    "team_pump_cost":       "Lathliss team pump amount -- currently search-resolved; user wants it a "
                            "toggleable choice, ON by default (deferred to the options-menu toggle system)",
    "dragon_ping_on_enter": "Scourge ETB ping target -- any-target collapses to face in the goldfish; user "
                            "wants a toggleable target choice, OFF by default (deferred to the options-menu "
                            "toggle system; matters more in phase-2 with a real opponent)",
}

DEC_RE = re.compile(r"<<<CLAUDE_DECISION>>>\n(.*?)\n<<<END_DECISION>>>", re.S)
RES_RE = re.compile(r"<<<CLAUDE_RESULT>>>")


# STATE-GATED decision types: (param, type) -> why a sweep that CASTS the card still never sees the
# decision, and the unit test that proves it is wired. The Boros Garrison / Stingscourger lesson (see the
# ESCALATE note in the diff) and the life-gated activation exemption above, for a decision whose gate the
# targeted seed-search cannot reach either: a forward driver can only cast cards, it cannot stock a
# graveyard. Keep this list SHORT and every entry backed by a test that exercises the human chooser.
# The params of a card that raises a beginning-of-end-step trigger its controller orders (core/EndStepHuman.h): the
# blinkers, the self-sacrificers, unearth, the delayed sacrifice / return / destroy puts, Athreos's coin, the token
# makers, Pyrohemia, Manabond, Abiding Grace, Reaper, Sire, Wilderness Reclamation. (Venser's +2 delayed return is
# ordered too, but is not attributed: a loyalty-ability key would soft-gate every planeswalker's `dig`; the Venser list
# holds the blinkers, which carry the attribution.)
ENDSTEP_TRIGGER_PARAMS = (
    "endstep_blink_target", "endstep_sacrifice_self", "unearth_cost", "tap_put_sac_at_end_step",
    "attack_trigger_reanimate_sac_end_step", "attack_put_return_at_end_step", "trick_destroy_at_end_if_attacked",
    "athreos_shroud", "endstep_lifegain_tokens", "endstep_tokens_equal_descend", "endstep_sac_if_no_creatures",
    "endstep_may_dump_hand_lands_discard_hand", "endstep_modal_reanimate_mv", "endstep_morbid_destroy_target_creature",
    "endstep_each_player_discards_hand", "end_step_untap_lands",
)
_ENDSTEP_ORDER_GATE = (
    "The END-STEP TRIGGER ORDER prompt `dig` 'End step triggers (end-step trigger order)' (core/EndStepHuman.h, "
    "PerformEndStepHuman) is asked only when two or more DIFFERENT beginning-of-end-step triggers the player controls "
    "(kind, source and target; identical ones are interchangeable) will do something at one end step -- e.g. a "
    "Hellspark Elemental unearthed (its unearth exile and its own sacrifice), Reaper beside Sire, two blinkers, a "
    "blinker and Venser's return. Pinned per kind by test/unit/test_endstep_human.cpp ('each kind with every default = "
    "the autonomous end step', 'Sire of Insanity and an end-step blink of Wall of Omens -- the order decides the hand').")
STATE_GATED_TYPES = {
    ("etb_destroy_own_noncreature_max", "target"):
        "Terastodon's count choice is in the cast plan (or the put-entry X prompt). A separate target "
        "frame exists only after a positive count K is chosen and more legal permanents remain than "
        "the remaining forced picks; K=0 and exactly K legal permanents have no target choice. "
        "Pinned by test/unit/test_terastodon_k.cpp 'Terastodon victims (human): an unanswered prompt "
        "destroys exactly what the rule destroys' and 'every noncreature permanent is offered'.",
    ("retrace", "retrace_discard"):
        "Throes of Chaos asks WHICH land to discard only when cast from the graveyard with at least "
        "two lands in hand; a cast from hand or a single legal land has no choice. The live "
        "retrace_discard protocol frame is recorded in references/Treasure_Hunt/claude_s8_gi7.json "
        "and emitted by the shared ApplyPlan retrace-cost path.",
    ("cast_trigger_untap_pump_target_min_spent", "target"):
        "Raggadragga asks for a target only after a spell costing at least seven mana is cast while it is "
        "on the battlefield; the short forward sweep can cast Raggadragga without reaching that later "
        "state. Pinned by test/unit/test_boars_raggadragga.cpp 'human target chooser sees every legal "
        "creature after a seven-mana cast' and the Boars external-play sweep (seed 97001-97016) in "
        "docs/design/analysis-Boars.md, which observed the target decision.",
    ("cast_trigger_bounce_nonland", "target"):
        "Hullbreaker Horror / Brinelin ask for a target only when a spell is cast while one is already on the "
        "battlefield (Brinelin: MV >= 6); a short forward sweep can cast the 7-8 drop without reaching that later "
        "state. Pinned by test/unit/test_sea_bounce.cpp 'human play -- the full legal set (both sides) and (no "
        "target) declines'.",
    ("combat_damage_self_proliferate", "dragon"):
        "Bloated Contaminator asks only when it CONNECTS (combat damage to the opponent) and something then has a "
        "counter -- always true after its own toxic poison, but a short forward sweep rarely reaches an attack with the "
        "3-drop one-of. Pinned by test/unit/test_beasts_cards.cpp 'Contaminator: the human proliferate chooser sees "
        "every candidate, an empty reply stands'.",
    ("as_enters_harvest_counters", "dragon"):
        "Sin, Unending Cataclysm asks only when a counter-bearing artifact / creature / enchantment is on the "
        "battlefield as it enters (in Sea Creatures: a Saga mid-chapter); a short forward sweep can cast the 7-drop "
        "onto a counterless board. Pinned by test/unit/test_sea_sin.cpp 'human play -- the dragon multi-pick, "
        "default preselected; an empty reply stands'.",
    ("dies_put_counters_on_own_creature_shuffle_self", "target"):
        "Sin, Unending Cataclysm asks only when it DIES with two or more creatures of ours on the battlefield; no list "
        "in the repo can kill it (Sea Creatures has no sacrifice outlet, wipe or second Sin, and the goldfish "
        "opponent never removes), so no forward sweep reaches it. Pinned by test/unit/test_sea_sin_dies.cpp "
        "'human play -- the target click offers every creature we control'.",
    ("etb_exile_library_lands_set_base_pt", "dig"):
        "Trench Gorger is an 8-mana one-of: a short forward sweep rarely resolves it. Pinned by "
        "test/unit/test_sea_gorger.cpp 'human play -- dig yes/no then the dragon multi-pick over every library land'.",
    ("etb_exile_library_lands_set_base_pt", "dragon"):
        "Trench Gorger is an 8-mana one-of: a short forward sweep rarely resolves it. Pinned by "
        "test/unit/test_sea_gorger.cpp 'human play -- dig yes/no then the dragon multi-pick over every library land'.",
    ("loyalty_abilities", "free_cast"): "Chandra's first +1 needs a payable nonland on top; deterministic paid/decline/unpayable fixtures cover the branches",
    ("loyalty_abilities", "target"): "Chandra -3 needs a creature and the emblem needs seven loyalty; dedicated unit fixtures exercise both target paths",
    ("loyalty_effect:emblem_creature_cast_tutor_put", "tutor_etb"):
        "Garruk, Caller of Beasts' emblem asks at each creature cast only after the -7, which needs three +1s on "
        "three turns after he lands (4 -> 7) and a creature cast after that; a short forward sweep rarely reaches it "
        "(Green Stompy's viewer sweep cast Garruk without reaching the emblem, 2026-12-21). Keyed on the loyalty "
        "EFFECT, not on `loyalty_abilities`, so Liliana's every-turn +1 Swamp pick stays audited. Pinned by "
        "test/unit/test_greenstompy_garruk.cpp \"Garruk's emblem: human play asks over every name plus the "
        "fail-to-find; -1 declines\".",

    # (Manabond's own yes / no is a `dig` asked whenever it triggers: not soft-gated.)
    **{(k, "dig"): _ENDSTEP_ORDER_GATE for k in ENDSTEP_TRIGGER_PARAMS
       if k != "endstep_may_dump_hand_lands_discard_hand"},
    ("aura_host_damage_back", "dig"):
        "Guilty Conscience's `dig` prompts are both state-gated. The trigger-order prompt '(reflection order)' (step 9f) "
        "needs one damage event to raise two or more triggers whose order can change the outcome (e.g. Chain Reaction "
        "X=2 on a GC'd Boros Reckoner beside a Screaming Nemesis); pinned by test/unit/test_rfx_pipeline.cpp 'rfx step "
        "9f: human play is asked the order ...'. "
        "Guilty Conscience's attack-hold prompt '(may attack)' exists only when a GC enchants a creature of ours "
        "that is NOT indestructible and can attack (a settled Boros Reckoner / Screaming Nemesis / Mogg Maniac / "
        "Spiteful Sliver / Nomads en-Kor), and only under a provider that names it (StuffyDollProvider::"
        "MayDeclineAttack); a short sweep can miss that board (a 60-seed default-answer --claude-play probe reached "
        "it on 10 seeds, step 9e). Pinned by "
        "test/unit/test_rfx_pipeline.cpp 'rfx step 9e: human play asks ...' and 'rfx step 9e: a "
        "--force-attackers replay ...'.",
    ("transform_back_name", "dig"):
        "Bloodline Keeper's in-combat transform window is asked only when the five-Vampire restriction holds "
        "at declare-attackers -- in this list only via Mavren Fein's attack token -- with {B} still open; a "
        "forward sweep rarely builds that board. Pinned by test/unit/test_vampires_lords.cpp 'Combat window: "
        "Mavren Fein's token makes the fifth Vampire ...' and the hand-built --claude-play repro in "
        "docs/design/analysis-Vampires.md (cluster B).",
    ("landfall_return_self_from_gy", "revive"):
        "Bloodghast's `revive` is asked only when a land enters while a Bloodghast is IN THE GRAVEYARD; a "
        "forward driver that casts the card puts it on the battlefield, and only a discard / sacrifice choice it "
        "does not make stocks the graveyard. Pinned by test/unit/test_vampires_outlets.cpp 'Bloodghast (human): "
        "the `revive` decision can decline -- it stays in the graveyard' and the hand-built repro "
        "`--claude-play --seed 91011 --choices 0,1,1,0,-1,-1,0,0,1,-1,-1,38` (Stromkirk Condemned discards "
        "Bloodghast on T2; the T3 land drop asks `revive`; docs/design/analysis-Vampires.md).",
    ("tap_sac_transform_count", "sacrifice"):
        "Westvale Abbey's transform needs {5} from five other sources and five creatures at once (a mid-game "
        "board); its five-body prompts are pinned by test/unit/test_westvale_abbey.cpp 'human play: five "
        "sacrifice prompts'.",
    ("tap_subtype_cost_count", "target"):
        "Ancestor's Prophet needs five untapped Clerics at once (a mid-game board); its five-body prompts are "
        "pinned by test/unit/test_ancestors_prophet.cpp 'human play: five target prompts'.",
    ("steal_tap_count", "target"):
        "Captivating Vampire's steal needs five untapped Vampires AND an opponent creature at once (a "
        "late-game, spawn-pattern-dependent board); its target + five-body prompts are pinned by the "
        "hand-built --claude-play repro in docs/design/analysis-Vampires.md (cluster B) and "
        "test/unit/test_vampires_lords.cpp 'Steal effect ...'.",
    ("etb_return_equipment_from_gy", "dig"):
        "Forge Anew asks only with TWO OR MORE Equipment in the graveyard (one is a forced pick, none has no "
        "target), and Equipment almost never reaches this list's graveyard; the multi-card prompt is pinned by "
        "test/unit/test_forge_anew.cpp 'Forge Anew (human): the dig chooser shows the graveyard ...'",
    ("cast_target_player_sacrifices_creature", "sacrifice"):
        "Consuming Vapors asks for OUR victim only when it targets US with two or more creatures of ours on the "
        "battlefield (one is a forced pick; aimed at the opponent, the opponent chooses -- its lowest toughness). "
        "The forward sweep's games aim it at the opponent. Pinned by test/unit/test_black_drain_removal.cpp "
        "'Consuming Vapors on ourselves in human play: the sacrifice choice is surfaced with every creature' and "
        "the --verify-card protocol run (seed 75000 gi 11: free_cast + sacrifice) in docs/design/analysis-Black "
        "Drain.md 5h. USER confirmed 2026-12-04: 'There is no choice after we have targeted ourselves unless we "
        "have mulitple creatures.'",
    ("loyalty_effect:target_player_sacrifices_creature", "sacrifice"):
        "Liliana of the Veil's -2 asks for OUR victim only when it targets US with two or more creatures of ours on "
        "the battlefield (Consuming Vapors' resolution and the same condition; aimed at the opponent, the opponent "
        "chooses). The Planeswalkers sweep never reached that board (seed 7001, 12 games + the 40-game targeted "
        "search). Pinned by test/unit/test_planeswalkers_batch_c1.cpp 'Liliana -2 on ourselves in human play: the "
        "sacrifice choice is surfaced with every creature'.",
    ("spell_each_player_sacrifice_creature", "sacrifice"):
        "Innocent Blood asks for our victim only with two or more of our creatures on the battlefield; "
        "zero or one offers no choice. The seed-20000/20-game Donate targeted verifier cast it but never "
        "reached that board state. Pinned by test/unit/test_donate_control.cpp "
        "'Innocent Blood: human sacrifice chooser selects between two own creatures'.",
}


def load_deck_cards(deck_path, cards_json="src/cards/data/cards.json", include_side=False):
    names = set()
    counts = {}   # copies per name (the legend-rule keep needs two copies of one legend)
    if deck_path.lower().endswith(".cod"):
        # Cockatrice XML: <card number="4" name="..."/> under the "main" zone (plus the "side" zone
        # with --sideboard: a wish deck -- Prevent Damage's four Living Wish -- plays its sideboard,
        # so those cards' decisions are in scope too. Opt-in, so no other deck's result moves.)
        import xml.etree.ElementTree as ET
        root = ET.parse(deck_path).getroot()
        for zone in root.iter("zone"):
            if zone.get("name") != "main" and not (include_side and zone.get("name") == "side"):
                continue
            for card in zone.iter("card"):
                nm = card.get("name")
                if nm:
                    names.add(nm.strip())
                    try:
                        counts[nm.strip()] = counts.get(nm.strip(), 0) + int(card.get("number") or 1)
                    except ValueError:
                        counts[nm.strip()] = counts.get(nm.strip(), 0) + 1
    else:
        for ln in open(deck_path):
            ln = ln.strip()
            if not ln or ln.lower() in ("sideboard", "mainboard"):
                continue
            nm = re.sub(r"^\s*\d+x?\s+", "", ln).strip()
            names.add(nm)
            m = re.match(r"^\s*(\d+)", ln)
            counts[nm] = counts.get(nm, 0) + (int(m.group(1)) if m else 1)
    d = json.load(open(cards_json))
    cards = d if isinstance(d, list) else list(d.get("cards", d.values()))
    # An alternate printing listed by its oracle name (an entry's scryfall_name) is the same card.
    alias = {c["scryfall_name"]: c["name"] for c in cards if c.get("scryfall_name") and c.get("name")}
    names = {alias.get(n, n) for n in names}
    counts = {alias.get(n, n): k for n, k in counts.items()}
    out = [c for c in cards if c.get("name") in names]
    for c in out:
        c["_deck_count"] = counts.get(c.get("name"), 1)
    return out, names


def expected_for_card(card, deck_cards=None):
    """(set of expected decision types, set of unmapped choice-param keys) for one card."""
    p = card.get("parameters", {}) or {}
    exp, unmapped = set(), set()
    for key, val in p.items():
        if key in MANIFEST:
            dtype, pred = MANIFEST[key]
            if pred(val):
                exp.add(dtype)
        elif key in INERT_PARAMS or key in MAINPHASE_PARAMS or key in DEFERRED_PARAMS:
            pass  # classified: inert / main_phase-ride / user-approved deferral
        else:
            unmapped.add(key)   # UNCLASSIFIED -> unmapped decision (wire it to surface) or new param -> guard trips
    # Congregation reveals a selected set, then privately orders that set on top.
    if p.get("tutor_top_count", 1) > 1:
        exp.add("reorder")
    # Blast of Genius uses the generic hand-choice fan for its post-draw discard.
    # put_back_from_hand is a `dig` prompt only for a real library put-back (Brainstorm).
    if p.get("put_back_from_hand", 0) > 0 and p.get("post_draw_discard", 0) > 0:
        exp.discard("dig")
    # Fiend Hunter / Leonin Relic-Warder: the OPTIONAL exile-until-leaves is the `dig` modal, never O-Ring's `target`.
    if p.get("etb_exile_until_leaves_optional") and p.get("etb_exile_nonland_until_leaves"):
        exp.discard("target")
    # Morph / megamorph (INT-2b): beside the main_phase plan variants, the opponent-end-step flip window
    # surfaces the `face_up` board prompt (one flip per answer, -1 = done).
    if p.get("morph_cost") or p.get("megamorph_cost"):
        exp.add("face_up")
    # Every beginning-of-end-step trigger a person controls (core/EndStepHuman.h, PerformEndStepHuman; the Flicker
    # items 13, 10/15 prompt generalised 2026-12-20): when two or more DIFFERENT ones will do something at one end step,
    # their ORDER is the `dig` prompt "End step triggers (end-step trigger order)". Its source names no card, so it is
    # attributed here to each card that can raise such a trigger (state-gated: STATE_GATED_TYPES).
    if any(p.get(k) for k in ENDSTEP_TRIGGER_PARAMS):
        exp.add("dig")
    # Trench Gorger: the "may search" yes/no asked before the dragon exile pick.
    if p.get("etb_exile_library_lands_set_base_pt"):
        exp.add("dig")
    # Incandescent Soulstoke (agent F, 2026-11-14): beside the main-phase put (verb:sfput), the opponent-end-step
    # window surfaces the `eot_put` modal (one put per answer, -1 = done) -- a creature put only (Stoneforge's
    # Equipment put stays sorcery-timed).
    if p.get("tap_put_from_hand_cost") and p.get("tap_put_from_hand_creature_only"):
        exp.add("eot_put")
    # Dimir Machinations (Blood Sun 5h): "target player" -- the players-only `target` board click, asked at the
    # resolution in apply_one (HumanLookTargetPlayer) beside the exile_reorder disposition.
    if p.get("look_top_target_player_exile_reorder", 0) > 0:
        exp.add("target")
    if p.get("etb_ring_tempts", 0) > 0:
        exp.update({"discard", "upkeep_priority"})  # loot plus Ring ETB response window

    if p.get("cast_trigger_instant_sorcery_damage_each_opponent", 0) > 0 or p.get("cast_token_keywords"):
        exp.add("upkeep_priority")

    # Midrange Burn: the activation itself, any-target damage, and two non-targeting fuel costs.
    if p.get("tap_graveyard_exile_damage", 0) > 0:
        exp.update({"main_phase", "target", "gy_return_one"})
    # Loyalty effect primitives can introduce additional decisions beyond the mode action.
    loyalty_effects = {a.get("effect") for a in p.get("loyalty_abilities", [])}
    if "exile_top_cast_or_damage" in loyalty_effects:
        exp.add("free_cast")  # paid_cast=true; reuses the optional-cast protocol
    if loyalty_effects & ({"damage_target_creature", "emblem_spell_cast_damage", "untap_land_animate",
                          "swamps_pump_or_shrink_target",
                          # Venser, the Sojourner (Flicker int#3): the +2's own-permanent target and the -8 emblem's
                          # cast-trigger target, both the shared `target` board click.
                          "blink_own_permanent_until_end_step", "emblem_spell_cast_exile_target"} | B1_TARGET_LOYALTY_EFFECTS):
        exp.add("target")   # Nissa +1: the land target, asked at resolution over the full legal set
    if "search_swamp_to_hand" in loyalty_effects:
        exp.add("tutor_etb")   # Liliana of the Dark Realms +1: the Swamp pick (PerformLandSearch's prompt)
    # Garruk, Caller of Beasts (Green Stompy, 2026-12-20): the +1's "rest on the bottom in any order" is the Kaboom!
    # `bottom_order` loop (g_play_top_chooser, LookKind::BottomPick; asked only with two or more non-creatures); the -3's
    # put card rides main_phase plan variants (one per green creature name + the human's "put nothing"); the -7 emblem's
    # creature pick is the `tutor_etb` dialog at each creature cast (ResolveCreatureCastTutorEmblem: every library
    # creature name, the fail-to-find entry, -1 = decline).
    if "reveal_top_creatures_to_hand" in loyalty_effects:
        exp.add("bottom_order")
    if "emblem_creature_cast_tutor_put" in loyalty_effects:
        exp.add("tutor_etb")
    # Planeswalkers batch C1 (2026-12-24). Karn Liberated -3 / Kaya -1 / Jace -1: the permanent is the `target` board
    # click at resolution (B1_TARGET_LOYALTY_EFFECTS); Liliana -2 at us: the `sacrifice` dialog
    # (ResolveTargetPlayerSacrificeCreature); Liliana +1: our card is the `discard` decision (ChooseNonCleanupDiscardIndex);
    # Karn +4 at us and Kaya +1: the `dig` chooser (roles exile_from_hand / exile_from_graveyard); Jace 0: Brainstorm's
    # put-back `dig`; Jace +2: the `scry` dialog (g_play_top_chooser, LookKind::Scry); Liliana -6: the pile split rides
    # main_phase plan variants. Karn -14 is not modelled (no decision).
    if "target_player_sacrifices_creature" in loyalty_effects:
        exp.add("sacrifice")
    if "each_player_discards_one" in loyalty_effects:
        exp.add("discard")
    if loyalty_effects & {"target_player_exiles_hand_card", "exile_from_single_graveyard_gain_if_creature",
                          "draw_put_back_from_hand"}:
        exp.add("dig")
    if "look_top_target_player_may_bottom" in loyalty_effects:
        exp.add("scry")
    if "separate_piles_target_player_sacrifices" in loyalty_effects:
        exp.add("main_phase")
    # Planeswalkers batch C2 (2026-12-24). Narset, Parter of Veils -2: the shared look-take `dig` chooser (-1 = the
    # printed "may"). Teferi, Time Raveler -3: "return nothing" vs a target is two main_phase plan actions, the target the
    # `target` board click at resolution (B1_TARGET_LOYALTY_EFFECTS). Narset's / Teferi's statics and Teferi +1 are inert.
    if "dig_noncreature_nonland_bottom_random" in loyalty_effects:
        exp.add("dig")
    if "bounce_up_to_one_art_cre_ench_draw" in loyalty_effects:
        exp.add("main_phase")
    # X spells: {X} in the mana cost -> chosen_x plan variant (rides main_phase)
    if "{X}" in (card.get("mana_cost") or ""):
        exp.add("main_phase")
    # ...EXCEPT "target player draws X" (template draw_x: Stroke of Genius, Braingeyser): human play
    # enumerates ONE representative cast per target and asks the X at the cast -- the `x_value`
    # decision (g_play_x_value_chooser in TurnSolver apply_one, WriteXValueDecisionJson,
    # xValuePanelHtml). One plan per X made the menu ~2*(float) wide after an untap loop and the
    # viewer plan-space valve dropped the card (AccomplishedAlchemist sweep seed 80016, 2026-10-19).
    if card.get("template") == "draw_x":
        exp.add("x_value")
    if p.get("tooth_and_nail"):
        exp.add("main_phase")
    # Bring to Light: the colour spend rides main_phase (MAINPHASE_PARAMS), the search is the `tutor` dialog, which
    # the engine emits as JSON type `tutor_etb` (WriteTutorDecisionJson writes that type for every tutor pick; the
    # registry's `tutor` row names the chooser, not the JSON type). Expecting "tutor" was a HARD MISS no binary could
    # clear (Stage 5, 2026-12-27: the surfaced decision is type tutor_etb, source "Bring to Light").
    if p.get("tutor_exile_may_cast_free"):
        exp.update({"main_phase", "tutor_etb"})
    if p.get("finale_of_devastation"):
        exp.add("x_value")
    # Martyr of Sands' "Reveal X white cards" (sac_outlet_lifegain_per_revealed_color): the X is asked
    # at the activation's cost in ApplySacCreatureOutlet (x_value, reveal kind).
    if p.get("sac_outlet_lifegain_per_revealed_color"):
        exp.add("x_value")
    if card.get("name") in NAME_CHOICES:
        exp.add(NAME_CHOICES[card["name"]])
    # The legend rule (CR 704.5j): two copies of one legendary permanent -> the board-click `legend_keep`
    # (LegendKeepPick in SpellEffects.h; every legend since Boars I5b item 4, not just Chandra). Asked only when the
    # copies differ (identical copies fold), so a sweep can legitimately miss it; expected only for a deck that runs
    # two or more copies of the card.
    if ("Legendary" in (card.get("supertypes") or []) and card.get("_deck_count", 1) >= 2
            and not set(card.get("types") or []) <= {"Instant", "Sorcery"}
            # a noncreature Shrine's copies are always identical (LegendCopiesInterchangeable), so nothing is asked
            and not ("Shrine" in (card.get("subtypes") or []) and "Creature" not in (card.get("types") or []))):
        exp.add("legend_keep")
    if p.get("klothys_first_main"):
        exp.add("choose_color")
    if p.get("first_main_shrine_loot"):
        exp.add("discard")
    if p.get("replenish_enchantments") and deck_cards is not None:
        # Its only choice is an Aura's attachment host. A deck with no Aura
        # cannot surface that prompt, even when Replenish is cast repeatedly.
        if not any("Aura" in (c.get("subtypes") or []) for c in deck_cards):
            exp.discard("target")
    if "jitte" in exp and deck_cards is not None and not any(_can_double_strike(c) for c in deck_cards):
        # The combat `jitte` prompt fires ONLY when an equipped attacker has double strike
        # (src/main.cpp JitteMidStepSpendable: the mid-step spend is the one real combat choice; every
        # other spend is the main-phase JitteModeAbility plan line, checked as verb:jittemode in
        # BOARD_ACTIVATIONS, and an unanswered combat spend BANKS -- USER 2026-08-27). A deck with no
        # double-strike source therefore cannot surface it however long the sweep (Martyr Lifegain
        # 2026-11-13: a HARD_MISS that was the expectation, not the viewer).
        exp.discard("jitte")
    return exp, unmapped


def _can_double_strike(card):
    """Conservative: any printed keyword, param or oracle mention of double strike counts.
    Bracketed implementation notes are not card text (Speaker of the Heavens' note discusses a
    hypothetical double striker's lifelink), so they are stripped first."""
    if any("double strike" in str(k).lower() for k in (card.get("keywords") or [])):
        return True
    if any("double_strike" in k and v for k, v in (card.get("parameters") or {}).items()):
        return True
    text = re.sub(r"\[[^\]]*\]", "", card.get("oracle_text") or "")
    return "double strike" in text.lower()


# ---------------------------------------------------------------------------
# ORACLE-TEXT CROSS-CHECK (advisory). The param manifest above can only see choices that
# were IMPLEMENTED as params -- if the card modeling dropped a Tier 1-3 clause (the exact
# "hand-waved the gist" failure analyze-deck warns about), a param-only audit is blind to
# it. So also read the real oracle text for choice-creating phrases and diff what the TEXT
# implies against what the PARAMS model. A gap is advisory (regex on prose is fuzzy), and
# means one of: a genuinely dropped/unmodeled choice (-> Stage 2), a goldfish-inert clause
# (-> disclose; usually carries a bracket note), or a regex false match (-> ignore).
# ---------------------------------------------------------------------------
ORACLE_PATTERNS = [
    ("target",    re.compile(r"\bany target\b|\btarget (creature|permanent|artifact|"
                             r"enchantment|nonland permanent|creature or planeswalker)\b", re.I)),
    ("sacrifice", re.compile(r"\bsacrifice (a|an|another) (creature|land|artifact|"
                             r"permanent|enchantment|nonland permanent)\b", re.I)),
    ("search",    re.compile(r"\bsearch your library\b", re.I)),
    ("scry",      re.compile(r"\bscry \d", re.I)),
    ("surveil",   re.compile(r"\bsurveil \d", re.I)),
    ("modal",     re.compile(r"\bchoose (one|two|three|one or more|up to)\b", re.I)),
    ("divide",    re.compile(r"\bdivided (as you choose|among|evenly)\b", re.I)),
    ("bounce",    re.compile(r"\breturn .{0,40}\bland\b.{0,25}to (its|their) owner'?s? hand", re.I)),
    ("discard",   re.compile(r"\bdiscard (a|one|two|three|\d+) .{0,20}?card(?!.{0,12}at random)", re.I)),
]

# Planeswalkers batch B1 (2026-12-24): loyalty effects whose target is asked at RESOLUTION through the `target`
# decision -- the any-target damage of Ajani Vengeant -2 / Ral Zarek -2 (g_play_target_chooser, the searched player the
# default), Chandra Nalaar's +1 / -8 (the players-only chooser) and -X (the creature board click), and Ral Zarek +1's
# untap (g_play_loyalty_chooser over every permanent, the mana layer's pick the default). The target-player axis itself
# is two main_phase plan variants ("-> opponent" / "-> you").
B1_TARGET_LOYALTY_EFFECTS = {"damage_any_target_gain_life", "damage_any_target", "damage_target_player",
                             "damage_x_target_creature", "damage_target_player_and_creatures",
                             "untap_own_mana_permanent",
                             # Oko +1: artifact or creature, through the full legal loyalty target chooser.
                             "elk_transform",
                             # Planeswalkers batch B2 (2026-12-24), both HUMAN-PLAY-ONLY abilities whose target is the
                             # board click at resolution (g_play_loyalty_chooser over the full legal set): Sorin, Grim
                             # Nemesis -X (target creature or planeswalker; X rides main_phase plan variants) and Vraska
                             # the Unseen -3 (target nonland permanent).
                             "damage_x_creature_or_walker_gain_life", "destroy_target_nonland_permanent",
                             # Planeswalkers batch C1 (2026-12-24): Karn Liberated -3, Kaya -1, Jace -1 -- the board
                             # click at resolution over the full legal set (the searched opponent target preselected).
                             "exile_target_permanent", "exile_target_nonland_permanent_mv_le",
                             "bounce_target_creature",
                             # Planeswalkers batch C2 (2026-12-24): Teferi, Time Raveler -3 -- the board click at resolution
                             # over every artifact / creature / enchantment (its "return nothing" is a separate action).
                             "bounce_up_to_one_art_cre_ench_draw",
                             # Planeswalkers batch D (2026-12-24): Nicol Bolas, Dragon-God -3 -- the board click at
                             # resolution over every creature / planeswalker (the searched opponent target preselected).
                             "destroy_target_creature_or_planeswalker",
                             # Planeswalkers batch E (2026-12-26): Nicol Bolas, Planeswalker +3 (target noncreature
                             # permanent) and -2 (target creature we do not control) -- the board click at resolution, the
                             # searched opponent target preselected. His -9 hits the opponent only (no decision).
                             "destroy_target_noncreature_permanent", "gain_control_target_creature"}


def _state_gate_key(params, key):
    """A STATE_GATED_TYPES key matches a card when its param is truthy; `loyalty_effect:<effect>` matches a
    planeswalker holding a loyalty ability with exactly that effect (so one walker's rare ability can be exempted
    without exempting every walker's `loyalty_abilities`)."""
    if key.startswith("loyalty_effect:"):
        eff = key.split(":", 1)[1]
        return any(a.get("effect") == eff for a in params.get("loyalty_abilities", []) or [])
    return bool(params.get(key))

INERT_NOTE = re.compile(r"\[[^\]]*(inert|deferred|not modelled|not modeled|resolved by|"
                        r"goldfish|simplified)[^\]]*\]", re.I)


def modeled_tokens(card):
    """The choice tokens the card's PARAMS actually surface a decision for."""
    p = card.get("parameters", {}) or {}
    t = set()
    if p.get("incinerator_damage_trigger") or p.get("tap_graveyard_exile_damage", 0) > 0 or any(
        a.get("effect") in {"damage_target_creature", "emblem_spell_cast_damage", "untap_land_animate",
                            "swamps_pump_or_shrink_target"} | B1_TARGET_LOYALTY_EFFECTS
        for a in p.get("loyalty_abilities", [])
    ):
        t.add("target")
    if real_target(p.get("targeting", "none")) or p.get("keranos_first_draw") or p.get("spectacle_cost") \
            or p.get("target_pump_cost") or "tap_target_pump_cost" in p or "tap_fight_cost" in p or p.get("untap_target_land") \
            or p.get("etb_modal_fight_opp_creature") or p.get("remove_counter_destroy_art_ench_cost") \
            or p.get("donate_own_permanent") or p.get("upkeep_exchange_control_nonland"):
        t.add("target")
    if p.get("sacrifice_land") or p.get("tavern_flip_cost"):
        t.add("sacrifice")  # Tavern's victim is a named main-phase plan variant.
    if p.get("etb_scry", 0) > 0 or p.get("cast_scry", 0) > 0:              t.add("scry")
    if p.get("cycle_or_discard_trigger_scry", 0) > 0:                      t.add("scry")   # Curator
    if p.get("etb_surveil", 0) > 0:                                        t.add("surveil")
    if p.get("damage_divided"):                                           t.add("divide")
    if p.get("etb_damage_divided_creatures", 0) > 0:                      t.add("divide")   # Fury's ETB
    if p.get("upkeep_move_self_plus_counters"):                           t.add("divide")   # Forgotten Ancient
    if p.get("redirect_shield_cost"):   # en-Kor shields: the divide IS the choice of each shield's target
        t.add("divide"); t.add("target")
    if p.get("redirect_pull_cost"):     # Shaman en-Kor's pull: "target creature" (any number, up to the mana)
        t.add("target")
    if p.get("etb_bounce_land"):                                          t.add("bounce")
    if p.get("dig_take", 0) > 0:                                          t.add("dig")   # Dig Through Time
    if p.get("retrace") or p.get("discard_land_damage"):                  t.add("discard")
    if (p.get("tap_draw_then_discard") or p.get("post_draw_discard", 0) > 0
            or p.get("tap_post_draw_discard", 0) > 0 or p.get("threshold_loot_cost") is not None):
        t.add("discard")   # Troyan / Study / Magus / Coliseum
    # Vampires A2: Pit Fighter / Condemned / the Blood token (Voldaren Estate's reminder text quotes the
    # Blood's "Discard a card", whose crack is the token's own `discard` decision).
    if p.get("sac_outlet_discard_cost", 0) > 0 or p.get("discard_team_pump_power", 0) > 0 \
            or p.get("blood_draw_cost") or p.get("tap_blood_cost"):
        t.add("discard")
    # Vampires A1: Falkenrath Gorger's reminder text ("If you discard a card with madness ...") quotes
    # the madness trigger; the discard itself is whichever outlet / cleanup `discard` decision makes it,
    # and the madness answer is the `madness` decision.
    if p.get("grants_madness_creature_subtype"):
        t.add("discard")
    if p.get("tutor_to_hand") or p.get("tutor_to_top") or p.get("fetch_land_types") \
            or p.get("tutor_library_position", 0) > 1 \
            or p.get("tutor_to_battlefield_single") or p.get("tutor_land_to_battlefield") \
            or p.get("look_top_put_creature_count", 0) > 0 \
            or p.get("tooth_and_nail") or p.get("finale_of_devastation") \
            or any(a.get("effect") in {"fetch_forests_tapped", "search_swamp_to_hand", "emblem_creature_cast_tutor_put"}
                   for a in p.get("loyalty_abilities", [])):
        t.add("search")   # Nissa -8: the COUNT of Forests rides main_phase plan variants (chosen_x)
    # Natural Order's "sacrifice a green creature" additional cost is a modeled plan-variant
    # choice (sac victim variants), so its "sacrifice a/an" phrase is covered.
    if p.get("sac_additional_creature_color"):
        t.add("sacrifice")
    # Diabolic Intent / Culling the Weak (any creature) and Lake of the Dead's two Swamp sacrifices:
    # all surfaced through the `sacrifice` board click (see MANIFEST).
    if p.get("sac_additional_creature") or p.get("etb_replace_sacrifice_land_subtype") \
            or p.get("sac_for_mana_victim_land_subtype") or p.get("buyback_sacrifice_islands") \
            or p.get("emerge_cost") \
            or p.get("etb_replace_sacrifice_untapped_lands", 0) > 0 \
            or p.get("etb_sacrifice_lands", 0) > 0 \
            or p.get("each_player_sacrifices_lands", 0) > 0:   # + Decimator's emerge victim (Boars I4); the Lotus lands; Wildfire
        t.add("sacrifice")
    # Shadowborn INT-2: the Apostle's six (and its Demon search, a plan variant) and the Overlord's upkeep
    # sacrifice are `sacrifice` board clicks; Reaper's morbid destroy is a `target` board click.
    # Clerics E: Westvale Abbey's five bodies are `sacrifice` board clicks (ApplyPermAbility TapSacTransform).
    if p.get("tap_sac_transform_count", 0) > 0:
        t.add("sacrifice")
    if p.get("sac_named_count") or p.get("upkeep_sacrifice_creature"):
        t.add("sacrifice")
        if p.get("sac_named_count"):
            t.add("search")
    if p.get("endstep_morbid_destroy_target_creature"):
        t.add("target")
    if p.get("upkeep_destroy_least_power_creature") or p.get("x_damage_max_targets"):
        t.add("target")   # Drop of Honey's tie pick; Fall of the Titans' up-to-two targets
    if p.get("upkeep_destroy_least_power_creature"):
        t.add("modal")    # its "you choose one of them" IS that tie pick (the loyalty/target board click)
    # Shadowborn INT-3: Thrumming Stone's ripple -- reveal (`dig`) and the free casts (`free_cast`).
    if p.get("grants_ripple") or p.get("ripple"):
        t.update({"reveal", "cast"})
    if p.get("tooth_and_nail"):
        t.add("modal")
    # Bring to Light: "Search your library ... You may cast that card" (the `tutor` and `free_cast` dialogs).
    if p.get("tutor_exile_may_cast_free"):
        t.update({"search", "cast"})
    # Elder Gargaroth's "choose one" attack trigger IS the 3-option `attack_mode` pick (Beasts C).
    if p.get("attack_choose_one"):
        t.add("modal")
    if p.get("boros_charm_modal"):
        t.update({"modal", "target"})
    if p.get("exile_all_modes"):
        t.add("modal")
    # Last Stand sideboard: Merciless Eviction's "choose one" (the main_phase mode variant + `modal` sub) and
    # Decimate's four targets (the main_phase target-assignment variants).
    if p.get("modal_exile_all_card_type"):
        t.add("modal")
    if p.get("destroy_target_artifact_creature_enchantment_land"):
        t.add("target")
    # Kitesail Larcenist: "for each player, choose up to one other target artifact or creature" IS
    # the treasurify choice (human play: the treasurify board-pick chooser on BOTH sides; the own side
    # is a searched chosen_x plan variant only in autonomous play),
    # so both the 'target' and the 'choose up to' (modal) phrases are covered.
    if p.get("etb_treasurify_each_player"):
        t.update({"target", "modal"})
    # A creature-sac outlet ("Sacrifice another creature", Dina) surfaces WHICH creature through the
    # `sacrifice` board-pick at resolution (ChooseSacOutletVictimIndex) -- modeled.
    if p.get("sac_creature_outlet") and not p.get("sac_outlet_self_only"):
        t.add("sacrifice")
    # Prevent Damage phase I3: Shriekmaw / Acidic Slime ETB targets (the `target` board-click);
    # Transmute's and Bilbo's library searches (the tutor chooser / the multi-pick).
    if (p.get("etb_destroy_nonartifact_nonblack") or p.get("etb_destroy_artifact_enchantment_land")
            or p.get("etb_destroy_artifact_enchantment")):   # + Indrik Stomphowler (Green Stompy)
        t.add("target")
    if p.get("etb_bounce_opp_creature"):   # Reflector Mage (Flicker): the `target` board-click
        t.add("target")
    if p.get("etb_choose_bounce_other_nonland"):   # Aether Channeler (Flicker int#4): the bounce mode's `target` click
        t.add("target")
    # Foundation Breaker's optional twin (the `dig` "(may destroy)" pick IS its target choice) and
    # Fulminator Mage's sacrifice payload (the `target` board-click).
    if (p.get("etb_destroy_artifact_enchantment_optional") or p.get("sac_outlet_destroy_nonbasic_land")
            or p.get("sac_outlet_destroy_artifact_enchantment_optional")
            or p.get("sac_outlet_destroy_artifact_enchantment")):   # + Qasali Pridemage (Last Stand)
        t.add("target")
    # Skyclave Apparition's optional exile (the `dig` "(may exile)" pick IS its target choice); White
    # Orchid Phantom's optional nonbasic-land destroy (the `dig` pick) + our basic search (tutor_etb).
    if p.get("etb_exile_opp_nonland_nontoken_max_mv", -1) >= 0:
        t.add("target")
    # Nova Chaser's champion pick (the `dig` "(champion)" modal IS its exile choice).
    if p.get("champion_subtype"):
        t.add("target")
    if p.get("etb_destroy_nonbasic_land_optional"):
        t.update({"target", "search"})
    # Unpredictable Cyclone phase 2: the Ulamogs' targeted CAST triggers (the `target` board-click,
    # one pick per target, at ChooseCastTriggerTargets).
    if (p.get("cast_trigger_exile_target_permanents", 0) > 0 or p.get("cast_trigger_destroy_target_permanents", 0) > 0
            or p.get("cast_trigger_untap_pump_target_min_spent", 0) > 0):   # + Raggadragga (Boars I3b)
        t.add("target")
    if p.get("cast_trigger_bounce_nonland") or p.get("etb_bounce_nonland"):   # Hullbreaker / Brinelin (Sea I4)
        t.add("target")
    if p.get("etb_exile_target_permanent", 0) > 0 or p.get("dies_exile_target_permanent", 0) > 0:   # Ashen Rider (B4)
        t.add("target")
    if p.get("etb_choose_card_type_protection"):   # Serra's Emissary (Wild Pair B4)
        t.add("choose_card_type")
    if p.get("transmute_cost") or p.get("life_gated_put_creatures_cost") or p.get("upkeep_curse_tutor"):
        t.add("search")
    # Seahunter / Maze's End / Elvish Clancaller: "{cost}, {T}: Search your library for ..." -- the find rides the
    # TapTutorPut main_phase plan variants (one per distinct legal name + fail-to-find).
    if "tap_tutor_put_cost" in p:
        t.add("search")
    # The land-search cluster: every "search your library for ... land" is the tutor_etb prompts.
    if p.get("land_search_count", 0) > 0:
        t.add("search")
    if p.get("etb_exile_library_lands_set_base_pt"):   # Trench Gorger (Sea I6): the dig yes/no + dragon exile pick
        t.add("search")
    # Rick, Steadfast Leader's "choose two abilities from among ..." IS the choose_abilities
    # decision (verified end-to-end 2026-10-04). Brutal Cathar's "exile target creature an
    # opponent controls" IS the `target` board-click (the loyalty-shape chooser in
    # ExileOppCreatureUntilLeaves, offered whenever more than one opponent creature is legal).
    if p.get("etb_choose_keyword_count", 0) > 0:
        t.add("modal")
    # Voracious Hydra's "choose one -- double the counters / fight" IS the `attack_mode` (trigger etb)
    # pick at resolution, then the fight's `target` click (Hydras 5h, 2026-11-11, verified by a
    # --choices repro that shows both modes and every opponent creature).
    if p.get("etb_modal_double_self_counters"):
        t.add("modal")
    if p.get("etb_or_transform_exile_opp_creature_until_leaves"):
        t.add("target")
    if p.get("etb_exile_nonland_until_leaves"):
        t.add("dig" if p.get("etb_exile_until_leaves_optional") else "target")
    # Vampires B: Captivating Vampire's "Gain control of target creature" IS the `target` board-click
    # (then the five bodies of its cost, the same prompt) -- PayTapSubtypeCost / ApplyPermAbility.
    if p.get("steal_tap_count", 0) > 0:
        t.add("target")
    # Clerics C: Ancestor's Prophet's five bodies are the same `target` board-click (PayTapSubtypeCost).
    if p.get("tap_subtype_cost_count", 0) > 0:
        t.add("target")
    # Magnetic Theft's "target Equipment ... target creature" IS the two-click `target` decision.
    if p.get("attach_target_equipment"):
        t.add("target")
    # Abiding Grace's end-step "choose one -- ... return TARGET creature card": the mode AND the target are
    # ONE `gy_return_one` pick (a graveyard card, or the alt_text gain button). Emeria's "you may return
    # target creature card" is the same decision (upkeep_gy_reanimate, below).
    if isinstance(p.get("endstep_modal_reanimate_mv"), int) and p.get("endstep_modal_reanimate_mv") >= 0:
        t.update({"target", "modal"})
    # Emeria's upkeep "you may return target creature card" -- the same `gy_return_one` pick.
    if p.get("upkeep_gy_reanimate"):
        t.add("target")
    # Thunderkin Awakener's attack trigger "choose target Elemental creature card" -- the `gy_return_one` pick.
    if p.get("attack_trigger_reanimate"):
        t.add("target")
    # Creature Burn's tap pingers (Vulshok Sorcerer's "any target"): every ping asks the shared `target` decision.
    if isinstance(p.get("tap_ping_damage"), int) and p.get("tap_ping_damage") > 0:
        t.add("target")
    # Teetering Peaks' "target creature gets +2/+0" -- the same shared `target` board-click.
    if isinstance(p.get("etb_target_creature_pump_power"), int) and p.get("etb_target_creature_pump_power") > 0:
        t.add("target")
    return t


def oracle_advisories(card):
    """[(token, snippet, has_inert_note)] for choice phrases in the text NOT modeled by params."""
    text = (card.get("oracle_text") or "")
    if not text:
        return []
    modeled = modeled_tokens(card)
    has_note = bool(INERT_NOTE.search(text))
    # Scan the ORACLE text with implementer bracket-notes stripped -- those are comments, not
    # card text, and their prose causes false matches (e.g. a note mentioning "Scry 3").
    scan = re.sub(r"\[[^\]]*\]", "", text)
    out = []
    for token, rx in ORACLE_PATTERNS:
        m = rx.search(scan)
        if m and token not in modeled:
            s = m.start()
            snippet = scan[max(0, s - 10):s + 40].replace("\n", " ").strip()
            out.append((token, snippet, has_note))
    return out


def step(deck, prof, seed, gi, choices, max_turns, jitte=None, force_attackers=None):
    # Game seed = base + gi: the engine uses --seed VERBATIM as the game's shuffle seed
    # (--game-index only sets numbering/labels -- same convention as the single-game repro
    # recipe). Passing a constant base seed here made every "game" of the sweep the SAME
    # shuffle replayed n_games times, which silently gutted coverage and made every
    # verify-card "seed-search" search one game.
    #
    # --jitte-prompt: surface the turn-keyed jitte side-channel decision (Umezawa's Jitte
    # counter spend) exactly as the play viewer does (server.js always passes it). Without it
    # the engine silently replays the greedy default -- which reads as a HARD MISS here.
    # Harmless on decks without a Jitte (the chooser never fires). Replies accumulate in
    # `jitte` as "turn:count" pairs, NOT in the positional --choices stream.
    cmd = [BIN, deck]
    if prof != "-":
        cmd += ["--profile", prof]
    cmd += ["--claude-play", "--seed", str(seed + gi),
           "--game-index", str(gi), "--max-turns", str(max_turns),
           "--reveal", "6", "--choices", ",".join(map(str, choices)), "--jitte-prompt",
           "--firebreathe-prompt"]
    if force_attackers is not None:
        cmd += ["--force-attackers", force_attackers]
    # The `jitte` list carries BOTH turn-keyed side channels: "fb|<turn>:<count>" entries are the
    # firebreathe / team-pump answers (--firebreathe; --firebreathe-prompt surfaces the decision the
    # way the viewer does -- server.js always passes it; without it Ezuri's / Lathliss's combat pump
    # resolved greedily and read as "silent", AccomplishedAlchemist sweep seeds 80003/80006/80008),
    # plain "<turn>:<count>" entries are Jitte's.
    if jitte:
        jit = [e for e in jitte if not e.startswith("fb|")]
        fb  = [e[3:] for e in jitte if e.startswith("fb|")]
        if jit:
            cmd += ["--jitte", ",".join(jit)]
        if fb:
            cmd += ["--firebreathe", ",".join(fb)]
    # UNCAPPED plan list. MTG_PLAY_PLANS_CAP defaults to 200 (the viewer's DISPLAY cap, an ENOBUFS
    # guard), and this sweep's whole question is "does the engine ever OFFER this action" -- which
    # must be asked of the full enumeration, not of a truncated render. On a wide KittyEquipment
    # board Stoneforge's sfput variants sort below the cap, so the board-activation gate reported
    # `Stoneforge Mystic: tap_put_from_hand_cost -> NO plan action carried 'verb:sfput'` across 240
    # driven games for an ability that is enumerated every one of them. test/viewer_protocol_check.py
    # carries the identical note on its own replay() for the same reason.
    result = subprocess.run(cmd, capture_output=True, text=True,
                            env=dict(os.environ, MTG_PLAY_PLANS_CAP="0"))
    if result.returncode not in (0, 70):
        raise RuntimeError(f"viewer engine exited {result.returncode}: {result.stderr[-2000:]}"
                           f"\nReplay command (JSON argv): {json.dumps(cmd)}")
    if RES_RE.search(result.stdout):
        return None
    m = DEC_RE.search(result.stdout)
    if m is None:
        raise RuntimeError(f"viewer engine emitted no decision or result: {result.stderr[-2000:]}"
                           f"\nReplay command (JSON argv): {json.dumps(cmd)}")
    return json.loads(m.group(1))


def pick(d):
    """Drive a *developing* line so as many cards as possible get cast."""
    t = d.get("type")
    # mulligan/bottom use ai_choice (NOT heuristic_default); defaulting to 0 on a mulligan
    # means "mulligan again" -> an infinite mulligan loop that never reaches a turn.
    if t == "mulligan":
        ac = d.get("ai_choice")
        return ac if isinstance(ac, int) else 1          # 1 = keep, so we make progress
    if t == "bottom":
        ac = d.get("ai_choice")
        if isinstance(ac, dict):
            return ac.get("index", 0)
        return ac if isinstance(ac, int) else 0
    if t == "main_phase":
        plans = d.get("plans", [])
        if not plans:
            return -1
        # Prefer a plan that casts something (longest summary ~ most actions).
        return max(plans, key=lambda p: len(p.get("summary", "")))["index"]
    if t == "dragon":
        # Dragonstorm put override: a MULTI-int reply (one 0/1 flag per candidate). Follow the AI
        # default (ai_set) -- return a list; the driver's append helper extends the choices stream.
        ai = set(d.get("ai_set") or [])
        return [1 if c.get("index") in ai else 0 for c in (d.get("candidates") or [])]
    if "heuristic_default" in d:
        return d["heuristic_default"]
    return 0


def push_choice(choices, choice):
    """Append a decision's reply to the --choices stream. Most decisions reply a single int; the
    multi-int ones (dragon put override) reply a LIST of ints, extended positionally."""
    if isinstance(choice, list):
        choices.extend(choice)
    else:
        choices.append(choice)


def pick_toward(d, target_lc, land_names=(), avoid_verbs=frozenset()):
    """Like pick(), but on a main_phase choice PREFER a plan that casts the target card, so a
    seed-search can force a specific card into play to verify its decision surfaces."""
    if d.get("type") == "main_phase":
        plans = d.get("plans", [])
        if not plans:
            return -1
        # MDFC land lines name the FRONT in `land=<front> -> <back>`, but they do not cast
        # that front. Prefer a real action carrying the card before falling back to the
        # summary for land-only choices.
        def target_action(p):
            return any(target_lc == str(a.get("card", "")).lower()
                       and a.get("verb", "cast") not in avoid_verbs
                       for a in p.get("actions", []))
        want = [p for p in plans if target_action(p)]
        if not want:
            want = [p for p in plans if target_lc in p.get("summary", "").lower()
                    and not any(target_lc == str(a.get("card", "")).lower()
                                and a.get("verb", "cast") in avoid_verbs
                                for a in p.get("actions", []))]
        pool = want or [p for p in plans if not any(
            target_lc == str(a.get("card", "")).lower() and a.get("verb", "cast") in avoid_verbs
            for a in p.get("actions", []))] or plans
        return max(pool, key=lambda p: len(p.get("summary", "")))["index"]
    if (d.get("type") == "tutor_etb" and target_lc == "klothys, god of destiny"
            and "klothys" in str(d.get("source", "")).lower()):
        for candidate in d.get("candidates", []):
            if any(name + " (#" in candidate.get("name", "") for name in land_names):
                return candidate["index"]  # land exile should surface the red/green mana choice
    return pick(d)


def pick_curses_madness_window(d, target_lc):
    """Fool's Wisdom has no discard outlet in Curses. Keep lands developing, hold the
    spells, then deliberately discard it at cleanup. Hard-casting the target cannot
    exercise madness; the ordinary longest-plan forcing used to report a false miss.
    """
    if target_lc != "curse of fool's wisdom":
        return None
    if d.get("type") == "main_phase":
        idle = [p for p in d.get("plans", []) if not p.get("actions") and not p.get("casts")]
        with_land = [p for p in idle if p.get("land") or p.get("summary", "").startswith("land=")]
        if with_land or idle:
            return (with_land or idle)[0]["index"]
        return -1
    if d.get("type") == "discard":
        for o in d.get("options", []):
            if str(o.get("name", "")).lower() == target_lc:
                return o["index"]
    return None


def pick_face_up_window(d, target_lc):
    """FACE_UP forcing (Morph): the opponent-end-step `face_up` prompt exists only while we control a
    face-down permanent AND its morph/megamorph cost is payable from the mana we left UNTAPPED. The
    developing line (pick_toward: the longest plan) hard-casts the card, or casts it face down and then
    taps out on the following turns, so that window never opens -- which is how all three Morph cards
    read as HARD MISS with a wired emitter (INT-4, 2026-11-12). So, on a main_phase choice:
      * a face-down `target` of ours on the battlefield -> a plan that casts NOTHING (land drop if one
        is offered; else pass), keeping every land open for the end-step flip;
      * else `target` in hand -> the cheapest plan that casts it FACE DOWN (`face_down: 1`).
    Returns a choice, or None to defer to pick_toward."""
    if d.get("type") != "main_phase":
        return None
    plans = d.get("plans", [])
    if not plans:
        return None
    bf = (d.get("me") or {}).get("battlefield") or []
    if any(b.get("face_down") and str(b.get("name", "")).lower() == target_lc for b in bf):
        idle = [p for p in plans if not p.get("actions") and not p.get("casts")]
        with_land = [p for p in idle if p.get("land")]
        if with_land or idle:
            return (with_land or idle)[0]["index"]
        return -1
    fd = [p for p in plans
          if any(str(a.get("card", "")).lower() == target_lc and a.get("face_down") == 1
                 for a in p.get("actions", []))]
    if fd:
        return min(fd, key=lambda p: (len(p.get("actions", [])), 0 if p.get("land") else 1))["index"]
    return None


def pick_eot_put_window(d, target_lc, put_names_lc):
    """EOT_PUT forcing (Incandescent Soulstoke, agent H2 2026-11-15): the opponent-end-step `eot_put` modal exists
    only while we control an UNTAPPED source that has been ours since our most recent turn began, {1}{R} is payable
    from the mana we left untapped, and a matching creature card (`put_names_lc`) is in hand. The developing line
    (pick_toward: the longest plan) taps out and attacks, so that window never opens -- the same shape as the
    Morph face_up HARD MISS (INT-4). So, on a main_phase choice with the source on our battlefield and a matching
    card in hand: a plan that casts NOTHING (land drop if one is offered; else pass), keeping every land and the
    source untapped. Returns a choice, or None to defer to pick_toward."""
    if d.get("type") != "main_phase":
        return None
    plans = d.get("plans", [])
    if not plans:
        return None
    me = d.get("me") or {}
    bf = me.get("battlefield") or []
    hand = me.get("hand") or []
    if not any(str(b.get("name", "")).lower() == target_lc for b in bf):
        return None
    if not any(str(c.get("name", "")).lower() in put_names_lc for c in hand):
        return None
    idle = [p for p in plans if not p.get("actions") and not p.get("casts")]
    with_land = [p for p in idle if p.get("land")]
    if with_land or idle:
        return (with_land or idle)[0]["index"]
    return -1


# Games the sweep's auto-escalation drives per candidate card. 40 is what the manual --verify-card
# runs used to settle Boros Garrison / Stingscourger / Shard Volley; the escalation only fires for a
# card the sweep already flagged, so the cost is paid on failures, not every run.
VERIFY_BUDGET = 40
# A BOARD ACTIVATION needs a strictly harder state than a cast, so its search gets its own,
# longer budget. A cast only needs the card in hand and its mana; an activation needs the SOURCE
# already in play and untapped and past summoning sickness (so at least the turn AFTER it landed),
# its own cost spare on top of whatever the turn otherwise spends, and -- for a put/tutor ability --
# the card it acts on still in hand rather than already cast. Measured on KittyEquipment's lone
# Stoneforge Mystic: the full conjunction holds in 3 of 60 games at 14 turns, and in NONE of 40 at
# 10, which is exactly how a wired, reachable ability got reported as an unverified gap.
VERIFY_ACT_BUDGET = 80
VERIFY_ACT_TURNS  = 14


def verify_card(deck, prof, card_name, expected_types, base_seed, budget, max_turns):
    """Seed-search for a game that casts `card_name`, then confirm its expected decision
    type(s) surface. Returns (status, detail): VERIFIED / HARD_MISS / NOT_FORCED.

    Closes the auditor's UNVERIFIED tail without an engine change: instead of hoping a card
    is drawn in the fixed sweep, drive many deterministic games biased toward casting it.
    Type-level attribution (a decision of the expected type appeared in a game where the card
    was cast) -- unambiguous unless the deck has two cards producing the SAME type.

    EVERY expected type must be seen, and coverage ACCUMULATES across the whole budget. This used
    to return VERIFIED the moment ANY one of them appeared in a single game, which is how Shard
    Volley -- expecting {'sacrifice', 'target'} -- reported VERIFIED on `target` alone while its
    sacrifice prompt was genuinely dead (AIEngine::CastSpellFromHand had a private copy of the
    sac-land rule that never consulted the chooser). A verifier that stops at the first hit cannot
    be used as the gate that decides a HARD MISS, which is exactly what the sweep now does with it.
    """
    target_lc = card_name.lower()
    want = set(expected_types)
    card = next((c for c in load_deck_cards(deck)[0] if c.get("name", "").lower() == target_lc), {})
    land_names = {c.get("name", "") for c in load_deck_cards(deck)[0]
                  if "Land" in c.get("types", [])}
    creature_names_lc = {c.get("name", "").lower() for c in load_deck_cards(deck)[0]
                         if "Creature" in c.get("types", [])}
    back_lc = str((card.get("parameters") or {}).get("mdfc_back_name") or "").lower()
    # eot_put forcing: the hand cards the source can put (its tap_put_from_hand_types, creature cards only).
    put_types = set((card.get("parameters") or {}).get("tap_put_from_hand_types") or [])
    cast_only_types = {"exile_reorder", "target"} if (card.get("parameters") or {}).get("transmute_cost") else set()
    avoid_verbs = frozenset({"channel"}) if want & cast_only_types else frozenset()
    eot_put_names_lc = {c.get("name", "").lower() for c in load_deck_cards(deck)[0]
                        if "Creature" in c.get("types", []) and put_types & set(c.get("subtypes", []))}
    # Pin each attack declaration empty in this targeted repro. The human combat path is
    # automatic, so otherwise Soulstoke attacks even after the driver saves every land and
    # passes the main phase. The existing reference-replay side channel makes the real
    # opponent-end-step window reachable without changing search or normal viewer play.
    hold_attackers = (";".join(f"{turn}:" for turn in range(1, max_turns + 1))
                      if "eot_put" in want else None)
    covered, cover_src, first_hit = set(), set(), {}
    cast_seen_anywhere = False
    sacrifice_choice_state_seen = False
    route_seen = set()
    drawn_games = 0             # games where the card was ever in hand (distinguishes NOT_FORCED reasons)
    for gi in range(budget):
        choices, jitte, guard = [], [], 0
        observed = set()            # (type, source_lc)
        action_routes_here = set()
        land_back_here = False
        in_hand_here = False
        seen_states = set()         # repeat-state pass rule; see run_sweep
        while guard < 220:
            guard += 1
            d = step(deck, prof, base_seed, gi, choices, max_turns, jitte, hold_attackers)
            if d is None:
                break
            t = d.get("type")
            if t not in ("main_phase", "mulligan", "bottom", "?"):
                observed.add((t, (d.get("source") or "").lower()))
            if t == "madness":
                # Madness source is the discard CAUSE (e.g. Cleanup); the physical card is a separate field.
                observed.add((t, str(d.get("card") or "").lower()))
            if t == "face_up":   # source is "Opponent's end step": attribute to the OPTIONS' cards
                for o in d.get("options", []):
                    observed.add((t, str(o.get("name", "")).lower()))
            # A sub-decision that lives as a plan-action KEY rather than its own frame still counts
            # as surfaced -- see PLAN_KEY_SATISFIES. Sourced from the action's own card so the
            # "was it THIS card's decision" test below stays exact.
            for pl in d.get("plans", []):
                for a in pl.get("actions", []):
                    for k, kt in PLAN_KEY_SATISFIES.items():
                        if k in a:
                            observed.add((kt, str(a.get("card") or "").lower()))
            hand = (d.get("me", {}) or {}).get("hand") or []
            if any(str(c.get("name", "")).lower() == target_lc for c in hand):
                in_hand_here = True
            choice = pick_toward(d, target_lc, land_names, avoid_verbs)
            if "madness" in want:
                madness = pick_curses_madness_window(d, target_lc)
                if madness is not None:
                    choice = madness
                if t == "discard" and any(o.get("index") == choice and
                        str(o.get("name", "")).lower() == target_lc for o in d.get("options", [])):
                    action_routes_here.add("madness")
            if "face_up" in want:
                fu = pick_face_up_window(d, target_lc)
                if fu is not None:
                    choice = fu
            if "eot_put" in want:
                ep = pick_eot_put_window(d, target_lc, eot_put_names_lc)
                if ep is not None:
                    choice = ep
            if t in ("jitte", "firebreathe"):   # side-channel reply, keyed by turn (see step())
                jitte.append(("fb|" if t == "firebreathe" else "") + f"{d.get('turn_seq', d.get('turn'))}:{choice}")
                continue
            if t == "main_phase":
                key = (d.get("turn"),
                       tuple(sorted(p.get("summary", "") for p in d.get("plans", []))))
                if key in seen_states:
                    choice = -1
                else:
                    seen_states.add(key)
            if t == "main_phase" and isinstance(choice, int) and choice >= 0:
                for pl in d.get("plans", []):
                    if pl.get("index") != choice:
                        continue
                    prior_creature_casts = 0
                    for a in pl.get("actions", []):
                        if target_lc != str(a.get("card", "")).lower():
                            if (a.get("verb") == "cast" and
                                    str(a.get("card", "")).lower() in creature_names_lc):
                                prior_creature_casts += 1
                            continue
                        # Innocent Blood asks for a sacrifice pick only when we
                        # control at least two creatures. A cast with zero or
                        # one creature has no interactive choice to surface.
                        if (card.get("parameters") or {}).get("spell_each_player_sacrifice_creature"):
                            own = (d.get("me") or {}).get("battlefield") or []
                            # The protocol emits current P/T for creatures, not a
                            # `types` array (JsonBattlefield in main.cpp).
                            sacrifice_choice_state_seen |= (
                                sum("power" in b for b in own) + prior_creature_casts >= 2)
                        # Channel is a from-hand ability, not a cast. Dimir
                        # Machinations can transmute for a tutor prompt, but
                        # only its spell cast can ask exile/reorder.
                        action_routes_here |= ({"search"} & want) if a.get("verb") == "channel" else want - {"land_entry", "madness"}
                    if (back_lc and pl.get("summary", "").lower().startswith("land=" + target_lc)
                            and back_lc in pl.get("summary", "").lower()):
                        land_back_here = True
                    break
            push_choice(choices, choice)
        if in_hand_here:
            drawn_games += 1
        if action_routes_here or land_back_here:
            cast_seen_anywhere = True
            route_seen |= action_routes_here
            if land_back_here: route_seen.add("land_entry")
            for (t, s) in observed:
                if t not in want or (t != "land_entry" and t not in action_routes_here):
                    continue
                if back_lc and t == "land_entry" and (not land_back_here or back_lc not in s):
                    continue
                if back_lc and t == "target" and ("target" not in action_routes_here or target_lc not in s):
                    continue
                if t == "face_up" and target_lc not in s:   # three morph cards share the type
                    continue
                if ((card.get("parameters") or {}).get("upkeep_curse_tutor")
                        and t == "tutor_etb" and target_lc not in s):
                    continue   # Reach's tutor in a game that casts Misfortunes does not prove its upkeep fired.
                if t not in covered:
                    first_hit[t] = gi
                covered.add(t)
                if target_lc in s or (t == "land_entry" and back_lc and back_lc in s):
                    cover_src.add(t)
            if covered >= want:
                return ("VERIFIED", {"seed": base_seed, "game_index": gi,
                                     "types": sorted(covered),
                                     "source_confirmed": sorted(cover_src) == sorted(want),
                                     "first_seen": first_hit})
    if cast_seen_anywhere:
        missing = sorted(want - covered)
        if (set(missing) == {"sacrifice"}
                and (card.get("parameters") or {}).get("spell_each_player_sacrifice_creature")
                and not sacrifice_choice_state_seen):
            return ("NOT_FORCED", {"note": "card was cast, but no chosen cast had two own creatures "
                                    "on the battlefield; the sacrifice has no choice with zero or one",
                                    "missing": missing, "covered": sorted(covered)})
        if not set(missing) <= route_seen:
            return ("NOT_FORCED", {"note": "the action route needed for " + ", ".join(missing)
                                    + " was not chosen in the seed search", "missing": missing,
                                    "covered": sorted(covered)})
        if back_lc and not set(missing) <= route_seen:
            return ("NOT_FORCED", {"note": "MDFC face needed for " + ", ".join(missing)
                                    + " was not played in the seed search", "missing": missing,
                                    "covered": sorted(covered)})
        if set(missing) <= {"eot_put"}:
            # Incandescent Soulstoke's opponent-end-step put needs the source UNTAPPED at that end step, ours
            # since our turn began. The engine decides combat in the claude-play protocol (no attack/hold axis in
            # the plans), and its searched hold (Plan::atk_dork_release = 4) never takes a tie, so the source
            # attacks and the window closes in every seed-searched game -- even with pick_eot_put_window keeping
            # the mana open. The emitter is wired (viewer_wiring); the window's autonomous play is covered by the
            # Soulstoke scenario fixture and the "Soulstoke eot:" unit tests, but nothing forces the HUMAN prompt.
            # A human cannot hold an attacker back in the viewer, which is a USER question (Red Elementals ledger,
            # Stage 5 runtime verification).
            return ("NOT_FORCED", {"note": "card was cast, but its source attacked every turn (the engine's combat "
                                    "is not a protocol choice), so the opponent-end-step window never opened",
                                    "missing": missing, "covered": sorted(covered)})
        if set(missing) <= {"firebreathe"}:
            # This is a combat-spend choice, not a cast trigger. The source
            # must remain in play while we attack AND have spare payable mana;
            # a seed that casts it proves neither condition. The targeted
            # Purphoros chooser test constructs that state directly.
            return ("NOT_FORCED", {"note": "card was cast, but no combat with an attacker "
                                    "and payable pump mana was reached",
                                    "missing": missing, "covered": sorted(covered)})
        if set(missing) <= {"legend_keep"}:
            # The legend rule's board-click needs a SECOND copy on the battlefield beside the first, and identical
            # copies fold (no prompt). Casting one copy forces nothing; the search seldom casts a redundant legend
            # (Sea Creatures 2026-11-17: Koma / Brinelin cast, a twin never landed). The prompt itself is generic
            # (LegendKeepPick, every legend since Boars I5b) and covered by the legend_keep unit tests.
            return ("NOT_FORCED", {"note": "card was cast, but a second differing copy never reached the "
                                    "battlefield beside it, so the legend rule offered no choice",
                                    "missing": missing, "covered": sorted(covered)})
        return ("HARD_MISS", {"note": "card was cast but these expected decisions never surfaced: "
                                      + ", ".join(missing),
                              "missing": missing, "covered": sorted(covered)})
    if drawn_games:
        return ("NOT_FORCED", {"note": f"card was in hand in {drawn_games}/{budget} games but never "
                               f"cast (never castable/offered on the driven line -- try a hand-built "
                               f"--choices line, more turns, or a wider seed)"})
    return ("NOT_FORCED", {"note": f"card never drawn in {budget} games from seed {base_seed} "
                           f"(try a different/wider seed or more games)"})


def verify_activation(deck, prof, card_name, marker, base_seed, budget, max_turns):
    """Seed-search for a game where an enumerated plan action carries `marker` for `card_name`.

    The board-activation twin of verify_card, and needed for the same reason: the sweep's
    "source reached play but no action carried the marker" is evidence only if the sweep reached a
    board where the ability was legal AND affordable. Sliver Hive's {5} taptoken is the standing
    example -- it is real, wired and reachable, and simply never affordable in 6 games x 8 turns.
    Returns (status, detail): VERIFIED / NOT_FORCED.
    """
    target_lc = (card_name or "").lower()
    in_play_games = 0
    settled_games = 0        # ... and survived into a LATER turn (past summoning sickness)
    for gi in range(budget):
        choices, jitte, guard = [], [], 0
        seen_states, in_play = set(), False
        arrived_turn, settled = None, False
        while guard < 220:
            guard += 1
            d = step(deck, prof, base_seed, gi, choices, max_turns, jitte)
            if d is None:
                break
            for b in ((d.get("me") or {}).get("battlefield") or []):
                if str(b.get("name", "")).lower() == target_lc:
                    in_play = True
                    t = d.get("turn")
                    if arrived_turn is None:
                        arrived_turn = t
                    elif t is not None and arrived_turn is not None and t > arrived_turn:
                        settled = True
            for pl in d.get("plans", []):
                for a in pl.get("actions", []):
                    if str(a.get("card", "")).lower() != target_lc:
                        continue
                    if marker in _activation_marker(a):
                        return ("VERIFIED", {"seed": base_seed, "game_index": gi,
                                             "turn": d.get("turn"), "marker": marker})
            choice = pick_toward(d, target_lc)
            if d.get("type") in ("jitte", "firebreathe"):
                jitte.append(("fb|" if d.get("type") == "firebreathe" else "") + f"{d.get('turn_seq', d.get('turn'))}:{choice}")
                continue
            if d.get("type") == "main_phase":
                key = (d.get("turn"),
                       tuple(sorted(p.get("summary", "") for p in d.get("plans", []))))
                if key in seen_states:
                    choice = -1
                else:
                    seen_states.add(key)
            push_choice(choices, choice)
        if in_play:
            in_play_games += 1
        if settled:
            settled_games += 1
    # Report the CONJUNCTION, not just "was it in play". The three terms fail for very different
    # reasons and only the last is a wiring gap: never in play (the card was not drawn/cast), in
    # play but never past its arrival turn (still summoning-sick, so the {T} was never legal), or
    # settled yet still never offered (which is what a real gap looks like).
    return ("NOT_FORCED", {"note": f"{card_name} was in play in {in_play_games}/{budget} games, "
                           f"untapped past its arrival turn in {settled_games}/{budget}, and no "
                           f"enumerated action ever carried '{marker}'",
                           "in_play_games": in_play_games, "settled_games": settled_games,
                           "budget": budget, "max_turns": max_turns})


def run_sweep(deck, prof, base_seed, n_games, max_turns, mana_names=frozenset()):
    """Return (observed decision types, text of the plans actually CHOSEN).

    Only the chosen plan's summary counts as "cast" -- scanning every offered variant would
    mark a card merely OFFERED as cast and produce false hard-misses.
    """
    # A finite cap prevents a broken decision loop. Extra-turn decks can reach this
    # cap during real play, so distinguish those games by recent turn_seq progress.
    GUARD = 160
    # A selected Frenetic action queues a finite number of flips. With a Thumb,
    # each flip can add a separate keep-choice prompt without advancing the turn.
    # Give only explicitly chosen batches their declared prompt allowance; an
    # unproductive decision loop still exhausts the ordinary guard.
    deck_cards, _ = load_deck_cards(deck)
    finite_flip_sources = {c["name"] for c in deck_cards
                           if c.get("parameters", {}).get("frenetic_coin_ability")}
    observed = collections.Counter()
    activations = set()             # activation markers OFFERED (board-activation gate, below)
    # name -> the most mana the controller plausibly had while that permanent sat UNTAPPED. Proxy
    # for "was the ability ever affordable", so an unaffordable {5} is UNVERIFIED, not a hard miss.
    max_open_mana = collections.defaultdict(int)
    cast_text = []
    stuck = 0                       # games that hit the guard without finishing (driver pathology)
    productive_truncations = 0      # games still advancing through extra turns at the cap
    for gi in range(n_games):
        choices, jitte, guard = [], [], 0
        guard_limit = GUARD
        seen_states = set()         # (turn, plan-summaries) already offered this game -- see below
        recent_turn_seqs = collections.deque(maxlen=32)
        while guard < guard_limit:
            guard += 1
            d = step(deck, prof, base_seed, gi, choices, max_turns, jitte)
            if d is None:
                break
            if isinstance(d.get("turn_seq"), int):
                recent_turn_seqs.append(d["turn_seq"])
            observed[d.get("type", "?")] += 1
            # Board activations are gated on being OFFERED, not chosen: the question is whether a
            # human COULD express the ability, which the plan menu answers on its own.
            for pl in d.get("plans", []):
                for a in pl.get("actions", []):
                    activations |= _activation_marker(a)
                    for k, t in PLAN_KEY_SATISFIES.items():
                        if k in a:
                            observed[t] += 1
            if d.get("type") == "main_phase":
                bf = (d.get("me") or {}).get("battlefield") or []
                open_mana = sum(1 for b in bf if not b.get("tapped")
                                and (b.get("is_land") or b.get("name") in mana_names))
                for b in bf:
                    if not b.get("tapped"):
                        nm = b.get("name")
                        if open_mana > max_open_mana[nm]:
                            max_open_mana[nm] = open_mana
            choice = pick(d)
            if d.get("type") in ("jitte", "firebreathe"):   # side-channel reply, keyed by turn (see step())
                jitte.append(("fb|" if d.get("type") == "firebreathe" else "") + f"{d.get('turn_seq', d.get('turn'))}:{choice}")
                continue
            # Free repeatable actions (equip {0}: Lightning Greaves, metalcraft) legally recur
            # forever -- the engine faithfully re-offers "move the equipment back" after every
            # apply, so a driver that always takes a plan toggles it until the guard trips.
            # A real player passes; do the same when this exact decision state has already
            # been offered this game (progress always changes the plan list).
            if d.get("type") == "main_phase":
                key = (d.get("turn"),
                       tuple(sorted(p.get("summary", "") for p in d.get("plans", []))))
                if key in seen_states:
                    choice = -1
                else:
                    seen_states.add(key)
            if d.get("type") == "main_phase" and isinstance(choice, int) and choice >= 0:
                for pl in d.get("plans", []):
                    if pl.get("index") == choice:
                        # `land=Sink into Stupor -> Soporific Springs` is a land play,
                        # not a cast of Sink's targeted front face. Count only actions.
                        cast_text.append(" ".join(str(a.get("card", "")).lower()
                                                  for a in pl.get("actions", [])))
                        guard_limit += sum(a["x"] for a in pl.get("actions", [])
                                           if a.get("activate")
                                           and a.get("card") in finite_flip_sources
                                           and isinstance(a.get("x"), int) and a["x"] > 0)
                        break
            push_choice(choices, choice)
        if guard >= guard_limit:
            if len(recent_turn_seqs) > 1 and recent_turn_seqs[-1] > recent_turn_seqs[0]:
                productive_truncations += 1
            else:
                stuck += 1
    if productive_truncations:
        print(f"  {productive_truncations} game(s) reached the decision cap while still advancing "
              "through turns; their observed choices count toward decision coverage.")
    return observed, cast_text, stuck, activations, max_open_mana


def print_oracle_crosscheck(cards):
    """Advisory: what the oracle TEXT implies vs what the params model. Never fails the
    build (fuzzy), but every line is a card whose text mentions a choice the modeling does
    not surface -- triage each: real drop -> Stage 2; inert -> disclose; false match -> ignore."""
    findings = []
    for c in cards:
        for token, snippet, note in oracle_advisories(c):
            findings.append((c["name"], token, snippet, note))
    print("\n--- ORACLE-TEXT CROSS-CHECK (advisory) ---")
    if not findings:
        print("  No oracle-text choice phrase is left unmodeled by params. Clean.")
        return
    print("  Card text mentions a choice the params do NOT model a decision for. Triage each\n"
          "  (real dropped choice -> Stage 2/2c-ter; goldfish-inert -> disclose; regex false\n"
          "  match -> ignore). '[note]' = the card carries a disclosed inert/deferred note.")
    for name, token, snippet, note in findings:
        tag = "  [has inert/deferred note]" if note else ""
        print(f"  {name}: text implies '{token}'  (...{snippet}...){tag}")


def main():
    raw = sys.argv[1:]
    no_sweep = "--no-sweep" in raw
    include_side = "--sideboard" in raw
    verify_name = None
    if "--verify-card" in raw:
        i = raw.index("--verify-card")
        verify_name = raw[i + 1] if i + 1 < len(raw) else None
        raw = raw[:i] + raw[i + 2:]
    argv = [a for a in raw if not a.startswith("--")]
    if len(argv) < 1:
        print(__doc__)
        return 2
    deck = argv[0]
    prof = argv[1] if len(argv) > 1 else None
    base_seed = int(argv[2]) if len(argv) > 2 else 9001
    n_games   = int(argv[3]) if len(argv) > 3 else 40
    max_turns = int(argv[4]) if len(argv) > 4 else 12

    # --verify-card mode: seed-search to confirm one card's decision surfaces (targeted repro).
    if verify_name:
        if prof is None:
            print("ERROR: --verify-card needs a profile path (or '-' for the default policy).")
            return 2
        cards, _ = load_deck_cards(deck, include_side=include_side)
        match = next((c for c in cards if c["name"].lower() == verify_name.lower()), None)
        if match is None:
            print(f"ERROR: '{verify_name}' not found in {deck}.")
            return 2
        exp, _ = expected_for_card(match, cards)
        exp.discard("main_phase")
        if not exp:
            print(f"{verify_name}: no param-driven interactive decision expected. Nothing to verify.")
            return 0
        print(f"Verifying '{verify_name}' surfaces {sorted(exp)} "
              f"(seed-searching {n_games} games from {base_seed})...")
        status, detail = verify_card(deck, prof, match["name"], exp, base_seed, n_games, max_turns)
        print(f"  {status}: {detail}")
        return 1 if status == "HARD_MISS" else 0
    if not no_sweep and not os.path.exists(BIN):
        print(f"ERROR: {BIN} not found -- build Release first "
              f"(cmake --build build --config Release), or pass --no-sweep for static-only.")
        return 2

    cards, names = load_deck_cards(deck, include_side=include_side)
    # Per-card expectations + self-guard.
    expected_types = set()
    per_card = {}
    guard_fail = {}
    for c in cards:
        exp, unmapped = expected_for_card(c, cards)
        exp.discard("main_phase")   # always present; not an interesting expectation
        if exp:
            per_card[c["name"]] = exp
            expected_types |= exp
        if unmapped:
            guard_fail[c["name"]] = unmapped

    print(f"Deck: {deck}  ({len(cards)} card defs matched)")
    print(f"Expected interactive decision types (from card params): "
          f"{sorted(expected_types) or '(none)'}")

    # ---- oracle-text cross-check (advisory, always run -- it is static & instant) ----
    print_oracle_crosscheck(cards)

    # ---- self-guard: unmapped choice params are a hard fail -----------------
    if guard_fail:
        params_to_cards = collections.defaultdict(list)
        for nm, keys in guard_fail.items():
            for k in keys:
                params_to_cards[k].append(nm)
        print("\nSELF-GUARD FAILURE -- UNCLASSIFIED cards.json param(s): present on a deck card but "
              "in NEITHER the decision MANIFEST nor INERT_PARAMS. Each MUST be classified before the "
              "viewer gate can pass -- either it creates a player decision (map it to a type in "
              "MANIFEST + wire it per tools/play/DECISIONS.md), or it creates no choice (add it to "
              "INERT_PARAMS with a reason -- which needs the user's OK).\n"
              "  NOTE TO AGENTS: 'needs the user's OK' means COLLECT the sign-off, NOT halt on it. "
              "This gate is viewer paperwork and gates NOTHING else -- value-leaf and mulligan "
              "generation depend on play correctness, not on this manifest. Propose the "
              "classification, keep working, and batch the sign-off into your closing message. "
              "Blocking here once cost the user a weekend of an idle 32-core box (CLAUDE.md, "
              "'NEVER BLOCK ON A QUESTION'):")
        for k in sorted(params_to_cards):
            print(f"  {k}: on {sorted(set(params_to_cards[k]))}")
        return 1

    if no_sweep:
        print("\n--no-sweep: static analysis only (param expectations + oracle cross-check). "
              "Run without --no-sweep to verify decisions actually surface.")
        return 0

    # A deck with no decision-TYPE expectations can still have board activations to verify (a pure
    # equipment/manland deck), so this early exit must ask about both -- it used to skip the sweep
    # entirely and report PASS without driving a single game.
    def _has_board_activation(cs):
        for c in cs:
            for key, (_marker, pred, _cf) in BOARD_ACTIVATIONS.items():
                v = (c.get("parameters") or {}).get(key)
                if v is not None and pred(v) and not _board_activation_exempt(key, c.get("parameters") or {}):
                    return True
        return False
    if not expected_types and not _has_board_activation(cards):
        print("No param-driven interactive decisions expected for this deck. PASS.")
        return 0
    if prof is None:
        print("ERROR: a profile path (or '-' for the default policy) is required for the dynamic sweep "
              "(or pass --no-sweep for static-only).")
        return 2

    print(f"Driving {n_games} games from seed {base_seed} to observe surfaced decisions...")
    # Nonland permanents that make mana (dorks / rocks), so the open-mana proxy above counts them.
    mana_names = frozenset(c.get("name") for c in cards
                           if (c.get("parameters") or {}).get("produces")
                           or (c.get("parameters") or {}).get("mana_rock"))
    observed, cast_text, stuck, activations, max_open_mana = run_sweep(
        deck, prof, base_seed, n_games, max_turns, mana_names)
    obs_types = set(observed) - {"main_phase", "mulligan", "bottom", "?"}
    print(f"Observed decision types: {sorted(obs_types) or '(none)'}")

    # A driver that never reaches a turn (e.g. an infinite mulligan loop) produces an all-
    # UNVERIFIED result that masquerades as benign. Fail loudly instead.
    if stuck:
        print(f"\nDRIVER FAILURE -- {stuck}/{n_games} games hit the step guard without "
              f"finishing (stuck decision loop; the sweep never reached real turns). "
              f"UNVERIFIED results below are meaningless until this is fixed.")
        if stuck >= max(1, n_games // 2):
            return 1

    # ---- diff -------------------------------------------------------------
    hard_miss, unverified, gated = [], [], []
    joined = " ".join(cast_text)
    for name, exp in per_card.items():
        missing = exp - obs_types
        if not missing:
            continue
        # Did the sweep actually cast this card? (heuristic: card name appears in a summary)
        cast = name.lower() in joined
        params = next(((c.get("parameters") or {}) for c in cards if c.get("name") == name), {})
        for m in missing:
            why = next((r for (k, t), r in STATE_GATED_TYPES.items() if t == m and _state_gate_key(params, k)), None)
            if cast and why:
                gated.append((name, m, why))
                continue
            (hard_miss if cast else unverified).append((name, m, cast))
    if gated:
        print("\nSTATE-GATED (soft): cast, but the decision exists only in a board state a forward sweep "
              "of this list does not reach; each is pinned by the unit test named:")
        for name, m, why in gated:
            print(f"  {name}: expected '{m}' -> {why}")

    # ESCALATE before accusing. "The sweep cast this card and the type never appeared" is NOT the
    # same as "a human cannot reach the decision" -- and conflating them made this gate cry wolf on
    # two of its three reported hard misses (2026-08-26). Boros Garrison's Karoo bounce only prompts
    # when you control more than one land to return; Stingscourger's echo comes due at the NEXT
    # upkeep and only when its cost is affordable. Both are demonstrably reachable, and both read as
    # HARD MISS purely because a 6-game / 8-turn sweep never hit the board state that offers them.
    # A wolf-crying gate is worse than no gate: it trains the reader to discount it, and it buries
    # the one entry (of three) that was real. So every candidate now goes through the targeted
    # seed-search that already exists for the UNVERIFIED tail, and only a card the search ALSO
    # fails to surface is reported as unreachable.
    escalated = []
    # Bound before the branch: a sweep with NO hard miss skips it, and the never-cast tail below still
    # extends `unverified` with it (Maze's End 2026-11-18: UnboundLocalError after a clean sweep, rc=1).
    unreached = []
    if hard_miss and prof:
        by_card = {}
        for name, m, _ in hard_miss:
            by_card.setdefault(name, set()).add(m)
        print(f"\nESCALATING {len(by_card)} sweep miss(es) to a targeted seed-search "
              f"({VERIFY_BUDGET} games each) before reporting -- a short sweep not reaching a "
              f"board state is not evidence the decision is unreachable...")
        still, unreached, reached = [], [], []
        for name, miss in sorted(by_card.items()):
            card = next((c for c in cards if c.get("name") == name), None)
            status, detail = (("NOT_FORCED", {"note": "card not found"}) if card is None
                              else verify_card(deck, prof, name, miss, base_seed,
                                               VERIFY_BUDGET, max(max_turns, 10)))
            print(f"  {name}: expected {sorted(miss)} -> {status} {detail}")
            if status == "VERIFIED":
                reached.append((name, sorted(miss)))
            elif status == "HARD_MISS":
                still.extend((name, m, True) for m in sorted(detail.get("missing") or miss))
            else:
                unreached.extend((name, m, False) for m in sorted(detail.get("missing") or miss))
        if reached:
            print("  -> REACHABLE after all (sweep coverage, not a wiring gap): "
                  + "; ".join(f"{n} {ms}" for n, ms in reached))
        escalated = reached
        hard_miss = still

    # The UNVERIFIED tail gets the SAME escalation. "Never cast in the sweep" is the weakest
    # possible evidence, and leaving it as a standing caveat is what let three real gaps hide behind
    # a soft label for months. The targeted search either reaches it (report clean) or does not
    # (report it, honestly, as unreached rather than as broken).
    if unverified and prof:
        by_card = {}
        for name, m, _ in unverified:
            by_card.setdefault(name, set()).add(m)
        print(f"\nESCALATING {len(by_card)} unverified expectation(s) to a targeted seed-search...")
        still, late_gated = [], []
        for name, miss in sorted(by_card.items()):
            status, detail = verify_card(deck, prof, name, miss, base_seed,
                                         VERIFY_BUDGET, max(max_turns, 10))
            print(f"  {name}: expected {sorted(miss)} -> {status} {detail}")
            if status == "VERIFIED":
                escalated.append((name, sorted(miss)))
            elif status == "HARD_MISS":
                # The targeted search CAST the card, so the STATE-GATED exemption applies here exactly as
                # it does to a card the forward sweep cast (above). Without this a state-gated type on a
                # card the short sweep happened not to cast (Bloodline Keeper's combat transform, Vampires
                # 2026-10-19) skipped the exemption and read as a HARD MISS.
                params = next(((c.get("parameters") or {}) for c in cards if c.get("name") == name), {})
                for m in sorted(detail.get("missing") or miss):
                    why = next((r for (k, t), r in STATE_GATED_TYPES.items() if t == m and _state_gate_key(params, k)), None)
                    if why:
                        late_gated.append((name, m, why))
                    else:
                        still.append((name, m, True))
            else:
                still.extend((name, m, False) for m in sorted(miss))
        if late_gated:
            print("\nSTATE-GATED (soft): cast by the targeted search, but the decision exists only in a "
                  "board state it does not reach; each is pinned by the unit test named:")
            for name, m, why in late_gated:
                print(f"  {name}: expected '{m}' -> {why}")
        unverified = [(n, m, c) for (n, m, c) in still if not c]
        hard_miss += [(n, m, c) for (n, m, c) in still if c]

    # A miss already classified NOT_FORCED by the first targeted search is resolved as
    # unverified. Do not seed-search it again through the never-cast tail.
    unverified.extend(unreached)
    if unverified:
        print("\nUNVERIFIED (not reachable by the targeted search either -- needs a hand-built repro):")
        for name, m, _ in unverified:
            print(f"  {name}: expected '{m}' (not reached)")

    # ---- BOARD-ACTIVATION GATE (the fifth wiring site) --------------------
    # An ability of a permanent already in play is not a decision `type` at all, so the diff above
    # is blind to it: it rides the main-phase LINE and needs `activate: true` (to make the board
    # thumb clickable) plus, when `cast=<name>` would be ambiguous, its own LineSpec verb. Four
    # abilities shipped unreachable behind the unverified "rides main_phase" classification -- see
    # BOARD_ACTIVATIONS. `joined` (the CHOSEN plan summaries) is what tells a never-offered ability
    # apart from one whose source never reached play.
    act_miss, act_unver = [], []
    for name, card in ((c.get("name"), c) for c in cards):
        for key, (marker, pred, cost_from) in BOARD_ACTIVATIONS.items():
            v = (card.get("parameters") or {}).get(key)
            if v is None or not pred(v) or _board_activation_exempt(key, card.get("parameters") or {}):
                continue
            if marker in activations:
                continue
            # Never affordable while the source was untapped -> the sweep could not have offered it
            # whatever the wiring says. Soft, not a miss.
            if max_open_mana.get(name, 0) < _cost_mv(card, cost_from):
                act_unver.append((name, key, marker + "  [never affordable in this sweep]"))
                continue
            # LIFE-GATED (Speaker of the Heavens: "only if you have at least 7 life more than your
            # starting life total"): never-offered is the NORMAL case in a sweep that never reached
            # the gate -- the Bilbo argument -- so it is soft, and the targeted search may verify it.
            if ((card.get("parameters") or {}).get("tap_token_min_life_above_start") or 0) > 0 \
                    and key == "tap_token_cost":
                act_unver.append((name, key, marker + "  [life-gated: never offered below the gate]"))
                continue
            # Source reached play? For a LAND the name shows up as `land=<name>`; for a spell as a
            # cast. Either way `joined` holds the chosen summaries, which is the same evidence the
            # decision-type diff uses.
            reached = (name or "").lower() in joined
            (act_miss if reached else act_unver).append((name, key, marker))
    if act_unver and prof:
        print(f"\nESCALATING {len(act_unver)} unverified board activation(s) to a targeted "
              f"seed-search...")
        still_unver = []
        for name, key, marker in act_unver:
            bare = marker.split("  [")[0]
            status, detail = verify_activation(deck, prof, name, bare, base_seed,
                                               VERIFY_ACT_BUDGET,
                                               max(max_turns, VERIFY_ACT_TURNS))
            print(f"  {name}: {key} -> {status} {detail}")
            if status == "VERIFIED":
                escalated.append((name, [key]))
            else:
                still_unver.append((name, key, marker))
        act_unver = still_unver
    if act_miss and prof:
        print(f"\nESCALATING {len(act_miss)} board-activation miss(es) to a targeted seed-search...")
        still_miss = []
        for name, key, marker in act_miss:
            status, detail = verify_activation(deck, prof, name, marker, base_seed,
                                               VERIFY_ACT_BUDGET,
                                               max(max_turns, VERIFY_ACT_TURNS))
            print(f"  {name}: {key} -> {status} {detail}")
            if status == "VERIFIED":
                escalated.append((name, [key]))
            else:
                still_miss.append((name, key, marker))
        act_miss = still_miss
    if act_unver:
        print("\nUNVERIFIED board activations (not reached by the targeted search either):")
        for name, key, marker in act_unver:
            print(f"  {name}: {key} -> expected a plan action carrying '{marker}' (not reached)")
    if act_miss:
        print("\nHARD MISS -- board ACTIVATION unusable by a human. The source reached play but no "
              "enumerated plan action carried the marker, so the viewer has no way to express the "
              "ability (see 'Board activations' in tools/play/DECISIONS.md for the three things it "
              "needs: the `activate: true` flag, a LineSpec verb, and a CheckLine SubChoice):")
        for name, key, marker in act_miss:
            print(f"  {name}: {key} -> NO plan action carried '{marker}'")

    if hard_miss:
        print("\nHARD MISS -- card WAS cast but its decision never surfaced "
              "(silently heuristic-resolved; go back to Stage 2c-ter and wire it):")
        for name, m, _ in hard_miss:
            print(f"  {name}: expected '{m}' -> NOT surfaced")
    if hard_miss or act_miss:
        return 1

    if unverified:
        print("\nNo hard misses. Some expectations UNVERIFIED (see above) -- "
              "confirm with targeted repros before calling 5h clean.")
        return 0

    print("\nAll expected viewer decisions surfaced. 5h PASS.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
