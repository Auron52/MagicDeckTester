#pragma once

// End-of-turn STATE DOMINANCE -- the sound core of docs/design/eot-dominance-pruning.md.
//
// ============================================================================================
// STATUS: NOT ADOPTED (user decision, 2026-08-15). BOTH FLAGS DEFAULT OFF; this file is DORMANT.
//
// It passed every gate -- must-find 12/12 decks (zero wins lost at unbounded budget), train and
// held-out regression A/Bs (0 and 2 slower, the latter both classified `churn`), clean-env smoke
// byte-identical. It was not adopted because the BENEFIT DOES NOT APPEAR IN THE CONDITIONS THIS
// PROJECT ACTUALLY RUNS IN:
//   * at a FIXED per-decision budget (what every real workload uses -- 10/20/40/80/200/3000 ms)
//     the search spends its budget either way, so the prune can only show up as better quality,
//     and that measured at noise level (net -0.0002 turns across both seed sets);
//   * at UNBOUNDED budget it is a genuine 1.59x on fivecolour (39.2% fewer states, deterministic)
//     -- but nothing in production searches unbounded, so that speedup is unreachable in practice;
//   * on mirrorwing, the Class B monster that MOTIVATED the whole design, it saves 0.15% of the
//     tree and costs ~5%.
// Do not re-enable on the strength of the passing gates alone -- re-measure the benefit first.
// ============================================================================================
//
// !!! MAINTENANCE HAZARD -- READ BEFORE ADDING A FIELD TO Permanent / Player / GameState !!!
//
// The "fails closed" discipline below is enforced by the AUTHOR, not by the compiler. Build()
// folds an EXPLICIT list of fields, so a NEWLY ADDED field is not "undeclared -> exact match" --
// it is INVISIBLE, which is fail-OPEN: two states differing only in the new field compare EQUAL
// or DOMINATING, and the prune deletes a reachable line. The static_asserts below are a tripwire
// for exactly that: if one fires, a struct grew, and you must classify every new field into one
// of the three categories (directional axis / exact match / boundary assertion) and fold it in
// Build() before updating the expected size. Do NOT just bump the number.
//
// This hazard is dormant while the flags are off, and it is the main reason re-enabling this file
// is not free.
//
// Two states reached by different lines of the SAME decision, at the SAME end-of-turn boundary,
// with the SAME draws consumed, can be ordered: if A holds every resource B holds and more, then
// under goldfish rules (the opponent never attacks and never blocks, so no resource can be turned
// against us) every future available to B is available to A. B can therefore be dropped without
// dropping a strictly-earlier win. That is the whole claim, and it is why this file is so
// conservative about what counts as "every resource".
//
// ONE comparator, TWO consumers. `MTG_DOM_CENSUS` buckets siblings and prunes nothing (pricing);
// `MTG_DOM_PRUNE` drops the dominated ones. They share this code deliberately: the first pricing
// (2026-08-15) was measured by a probe whose board axis never executed -- `aura_attached_to >= 0`
// is always true, so every permanent fell into the fail-closed exact bucket and the reported
// floors were hand-subset-plus-life only. A census that can measure something the prune does not
// use is worse than no census, so there is exactly one implementation.
//
// SOUNDNESS DISCIPLINE (the reason for the shape of DomSnap):
//   * EVERY field of Permanent / Player / GameState is either a DECLARED DIRECTIONAL AXIS, an
//     EXACT-MATCH field, or a BOUNDARY ASSERTION. There is no fourth category and nothing is
//     skipped -- an omitted field is how identity keys grow holes (the 2026-08-14 storage-counter
//     find), and a hole in a PRUNE silently deletes reachable wins rather than merely colliding
//     two memo entries.
//   * Anything undeclared fails closed to exact match, so the failure mode of forgetting a field
//     is lost prune REACH, never a lost line.
//   * The boundary is ENFORCED, not assumed (the doc's hard rule): mid-turn state has no
//     monotonicity argument at all, so a state carrying floats / storm / until-EOT effects is
//     refused outright rather than compared.
//
// Directions come from the deck's DecisionProvider (generic monotone table in the base class,
// per-deck overrides in the archetype) -- see DecisionProvider.h's DomAxis / DomDir.

#include <type_traits>
#include "../core/GameState.h"
#include "DecisionProvider.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

// TRIPWIRE for the maintenance hazard documented at the top of this file. Build() folds an
// explicit field list, so a struct that GROWS silently gains a field this comparator cannot see --
// fail-OPEN, i.e. a deleted reachable line rather than merely lost reach. These asserts turn that
// silent unsoundness into a BUILD FAILURE. When one fires: classify each new field as a directional
// axis, an exact-match field, or a boundary assertion; fold it into Build(); THEN update the size.
// Bumping the number without doing that re-opens the hole these asserts exist to close.
//
// Sizes are a proxy, not a proof (a same-size field swap slips through, and padding is
// ABI-dependent), so they are a prompt to re-check, not a guarantee of correctness.
// 256 -> 264 (2026-09-03): Permanent gained `copy_printed_name` (InternedName, 8 bytes), the
// PRINTED name of a Sakashima's-Protege copy-entrant. Classification: DISPLAY-ONLY -- read by
// exactly one site, the viewer's JsonBattlefield ("printed" field); the copy's game behaviour is
// fully determined by the copied card + m_number, both already folded. A field no game-logic path
// reads cannot make two states evolve differently, so it is deliberately NOT folded into Build().
// 264 -> 272 (2026-09-06): ManaCost (embedded in Card, embedded in Permanent) gained `snow_pips`
// ({S} pip count -- see Card.h). Classification: a CARD CONSTANT -- it is a static property of the
// printed cost, fully determined by the card identity (m_number, already folded), identical for
// the same card in any two states Build() could compare. Nothing to fold (the copy_printed_name
// argument verbatim).
// 272 -> 280 (2026-09-08): Permanent gained `temp_lifelink` (Heliod, Sun-Crowned's "gains lifelink
// until end of turn"). Classification: BOUNDARY ASSERTION -- until-EOT state that cleanup clears,
// folded into AtCleanBoundary beside temp_haste (a state still carrying it is refused, never
// compared).
// 280 -> 288 (2026-09-17): Permanent gained `spore_counters` and `quest_counters` (the Fungus
// deck's Thallid family and Beastmaster Ascension). Classification: DIRECTIONAL AXES -- both are
// stored resources that only ever buy something, so both are folded into Build() below as
// DomAxis::SporeCounters / DomAxis::QuestCounters with MoreDominates. Unlike ChargeCounters they
// have no aim-for-a-value shape (no cap, no upkeep cost, and the quest anthem is a >= test), so
// more is never worse.
// 288 -> 296 (2026-09-24): Permanent gained `fade_counters` and `created_by_number` (Saproling
// Burst -- the engine's first fading card). Two DIFFERENT classifications, and the split is the
// point:
//   * fade_counters is a DIRECTIONAL AXIS -- folded below as DomAxis::FadeCounters with
//     MoreDominates. More is never worse: more activations left, BIGGER tokens (their P/T tracks
//     this count, CR 604.3) and a later sacrifice. Unlike ChargeCounters it has no aim-for-a-value
//     shape, and unlike age_counters it carries no upkeep cost.
//   * created_by_number is token PROVENANCE, i.e. IDENTITY, not a resource. It is deliberately NOT
//     an axis: a board is not "better" for its tokens having come from a particular Burst. It is
//     already covered for comparison purposes because the SOURCE's fade_counters is an axis and
//     the tokens' live P/T is written onto the Card (so EffectivePower sees it) -- two boards that
//     differ only in provenance have identical counters and identical P/T, and folding it as an
//     axis would refuse comparisons that are genuinely equal.
// 296 -> 320 (2026-09-25): NO NEW FIELD. `counters` changed STORAGE only, from std::vector<Counter>
// to the fixed-capacity inline CounterList (see the rationale block in Permanent.h) so that
// Permanent becomes trivially copyable and vector<Permanent> erase/realloc lower to memmove/memcpy.
// Nothing is added to Build(): the same `counters` sequence, in the same order, with the same
// .size(), is already folded as DomAxis::Counters. This bump is the one case the note below does
// NOT apply to -- there is no new state to classify, only a different container holding the old
// state -- which is why the sequence semantics were preserved exactly rather than collapsing to a
// per-Type slot array (that WOULD have changed .size() and moved this axis).
// 320 -> 288 (2026-09-25): NO FIELD ADDED OR REMOVED FROM THE GAME STATE -- a pure CACHE-LAYOUT
// pass, so Build() is untouched and every key is bit-for-bit what it was. Two changes: the dead
// `Permanent* attached_to` stub (never read by anything; every attachment already rode a stable
// card m_number) was deleted, and the members were REORDERED so the fields a whole-board scan
// reads sit in one cache line. Measured cause: `GatherBoardSources` spent 29.9% of its self time
// on the single byte load `cmpb $0x0,0x101(%rbx)` -- `def_absent` at offset 257 -- reached with a
// 320-byte stride, while `controller_index` (136) and `card.m_def` (128) sat on two OTHER lines,
// so one iteration missed three times. They are now all within bytes 0-191. sizeof(Card) went
// 136 -> 128 in the same pass (see the member-order contract at the top of Card.h).
// THE ONE THING TO CHECK when this number next moves: whether it moved because a FIELD changed
// (classify it below) or only because the layout did (nothing to do here but the number).
// The two entries below were written against the OLD 320-byte layout on the other machine the same
// day (WhiteKnights); at the rebase their fields were placed into the new layout (temp_double_strike
// beside temp_lifelink, paired_with beside the cold ints) and the number re-measured: 288 -> 296.
// 320 -> 320 (2026-09-25): Permanent gained `temp_double_strike` (Valiant Knight's "{3}{W}{W}:
// Knights you control gain double strike until end of turn"). THE SIZE DID NOT CHANGE -- the bool
// landed in existing padding -- so the static_assert below did NOT fire, which is exactly why this
// note is here: a new field can slip past that guard entirely, and the assert is a tripwire for
// LAYOUT changes, not a complete census of state. Classification: BOUNDARY ASSERTION, the verbatim
// temp_lifelink argument -- until-EOT state that cleanup clears, folded into AtCleanBoundary beside
// temp_haste/temp_lifelink (a state still carrying it is refused, never compared), so it needs no
// DomAxis. Do not read the unchanged number as "nothing to classify".
// 320 -> 328 (2026-09-25): Permanent gained `paired_with`, the SOULBOND partner's m_number
// (CR 702.46b, Silverblade Paladin). Classification: an EXACT-MATCH field, folded into Build()
// below gated on nonzero -- NOT a boundary assertion and NOT an axis. It is future-determining
// (which creature is paired decides who double-strikes for the rest of the game) and no direction
// can be declared over it (pairing the biggest body is better now, but the pair persists and the
// partner can be outgrown). It is emphatically NOT until-EOT state: it survives cleanup, so putting
// it in AtCleanBoundary beside temp_double_strike would have refused every comparison from the turn
// a Paladin pairs onward -- the two new fields on this card pair look alike and are classified
// oppositely, which is the whole reason this log exists.
// 296 -> 296 (2026-09-27, Prevent Damage): Permanent gained `mana_tap_mark` (a uint8_t in existing
// padding -- the tripwire did not fire). Classification: BOUNDARY ASSERTION. It records a mana tap's
// pending damage-event triggers only for the life of a payment and is cleared by the payment's flush
// (a backstop flush runs at ApplyPlanDirect entry and at the end of every executor main phase), so a
// state still carrying one is not at a clean boundary -- AtCleanBoundary refuses it rather than
// comparing it. Never written on an unarmed board, so the refusal is byte-identical everywhere else.
// 296 -> 296 (2026-09-30, SelesnyaLifegain): Permanent gained `lifegain_counters_used_this_turn`
// (Nykthos Paragon's "Do this only once each turn", PER PERMANENT). A bool in existing padding, so
// THE TRIPWIRE DID NOT FIRE -- recorded here for exactly the reason the temp_double_strike entry
// above gives. Classification: an EXACT-MATCH field, folded in Build() below GATED ON SET -- and the
// gating is the deliberate part: an unconditional mfold beside colored_cast_lifegain_used_this_turn
// (which is how the historical once-per-turn flags are folded) would re-hash every permanent in
// every deck and move ground truth for a field no other deck can set. Future-determining: an unused
// copy can still put the next gain's whole amount on every creature we control, a spent one cannot
// even trigger. NOT an axis ("unused is better" only holds in combination with a gain still to come
// this turn, so no direction survives alone) and NOT a boundary assertion -- unlike the until-EOT
// grants it is consumed by the untap step, not by cleanup, so it must be COMPARED rather than
// refused. Unlike colored_cast_lifegain_used_this_turn it FLIPS MID-TURN, which is why it is also
// folded into TurnSolver's BuildSimKey (and thus the mid-turn breakpoint and dedup keys).
// 296 -> 304 (2026-10-01, KittyEquipment v2-puresteel-hammer): Permanent gained `hone_counters`
// (Dwalin, Weaponmaster -- "whenever Dwalin enters or attacks, put a hone counter on each Equipment
// you control", each granting +1/+0 to the equipped creature). THE TRIPWIRE DID FIRE on this one,
// unlike the temp_double_strike / mana_tap_mark / lifegain_counters_used_this_turn entries above,
// so the int did not land in padding. Classification: a DIRECTIONAL AXIS, folded in Build() below
// as DomAxis::HoneCounters with MoreDominates -- a pure stored pump with no cap, no upkeep cost and
// no sink to spend it at, so unlike ChargeCounters there is no aim-for-a-value shape and an extra
// counter is never a liability (it banks happily on an UNATTACHED Equipment and cashes on a later
// equip). NOT a boundary assertion: hone counters survive cleanup and the untap step, so refusing
// them in AtCleanBoundary would refuse every comparison from the turn a Dwalin attacks onward.
// Also folded into TurnSolver's BuildSimKey (nonzero-gated), because the attack half FLIPS
// MID-TURN -- the Beastmaster Ascension property -- and the sim key's `/c` field records only
// counters.SIZE, which is the storage-counter key-hole defect this repo has already paid for once.
// 304 -> 304 (2026-10-18, Vampires A2): Permanent gained `once_per_turn_used` (Stromkirk Condemned's
// "Activate only once each turn", PER OBJECT) and `cond_haste` (Bloodghast's opponent-life conditional
// haste). Two plain bools crossed an alignment step (+8, measured), so they are 1-bit fields sharing the
// byte storied_draw_used_this_turn occupied (now a bit-field too) -- THE TRIPWIRE DID NOT FIRE.
// Classification: once_per_turn_used is an EXACT-MATCH field, folded in Build() below GATED ON SET -- the
// lifegain_counters_used_this_turn argument verbatim (consumed by the untap step, flips mid-turn, so it is
// also in BuildSimKey; no direction survives alone). cond_haste is DERIVED (a function of the definition
// and the opponent's life, both already compared) and re-derived at entry / beginning of combat, so it
// needs no fold.
// 304 -> 304 (2026-10-22, LandfallElementals / Incandescent Soulstoke, rebased onto Vampires A2):
// Permanent gained `sac_at_end_step` ("Sacrifice it at the beginning of the next end step" -- the put
// creature's delayed trigger), a 1-bit field in the byte above, so the size held. Classification: a
// BOUNDARY ASSERTION in AtCleanBoundary, beside exile_at_end (the Twinflame twin): it is set mid-turn and
// swept at the beginning of the end step -- before the post-SimulateEndAndStartNextTurn point this
// comparator works at -- so a state still carrying one is not at a clean boundary. Also folded into
// TurnSolver's BuildSimKey and every per-permanent sim key, gated on set, because it decides mid-turn
// whether a body survives the turn.
// 304 -> 312 (2026-11-01, Merfolk): Permanent gained `islandize_target`, Tide Shaper's
// persistent link to a land that becomes an Island while Shaper remains. Classification:
// EXACT-MATCH attachment wiring, like aura_attached_to: the target's identity affects mana,
// land subtypes, and creature bonuses. Fold it with the stable permanent id below and treat any
// such link as a wired board. It is also folded in TurnSolver's mid-turn state key.
// Figure of Destiny extends ManaCost's hybrid metadata from four to six symbols. This adds eight
// bytes to every Card/Permanent but no mutable Permanent field; existing card and state folds apply.
// Extraplanar Lens adds an interned imprinted land name (8 bytes). It is exact-match state:
// two otherwise identical Lenses can double different named lands. Folded below when set.
// 328 -> 328 (2026-11-13, Boars I3a): Permanent gained `temp_vigilance` (End-Raze Forerunners' until-EOT
// team grant), a bool in existing padding -- THE TRIPWIRE DID NOT FIRE. Classification: BOUNDARY
// ASSERTION, the verbatim temp_double_strike argument (until-EOT, cleared at cleanup; refused in
// AtCleanBoundary, never compared). Also folded into the sim keys, gated on set.
// 328 -> 328 (2026-11-17, Stuffy Doll step 4): Permanent gained `chosen_player` (int8, the Doll's "as
// this enters, choose a player"), in the pad byte after chosen_keyword_mask -- THE TRIPWIRE DID NOT
// FIRE. Classification: EXACT-MATCH per-object state (which player the Doll's reflection hits),
// folded below and in the sim keys, gated on >= 0.
// 328 -> 336 (2026-11-20, Creature Burn / Keldon Marauders): Permanent gained `time_counters` (VANISHING,
// CR 702.63), an int with no pad hole left to sit in, so the size moved. Classification: EXACT-MATCH,
// folded below GATED ON NONZERO -- NOT a directional axis: more time counters is a LONGER life (more
// attacks) but a LATER leave trigger (Marauders' 1 damage), so no direction survives on its own. Also
// folded into every sim / signature key that carries fade_counters, nonzero-gated.
// 328 -> 336 (2026-11-21, Beasts E): Permanent gained `oil_counters` (Migloz, Maze Crusher -- "enters with five oil
// counters", spent as the COST of its pump / vigilance grant / destroy). No padding was left (the int pushed the
// two InternedNames to the next 8-byte boundary). Classification: a DIRECTIONAL AXIS, DomAxis::OilCounters with
// MoreDominates -- oil has no sink but those three costs and no upkeep, so more is never worse. It survives
// cleanup, so it is compared, not refused at the boundary. Also folded NONZERO-gated into BuildSimKey,
// BoardSignature, FungibilityKey, FoldPhysicalCards, the legend interchangeability check and RouteSig.
// Beasts E perf moved oil_counters into padding as an int16 and packed two activation flags. With
// Creature Burn's time_counters also present, Permanent is 336 bytes; both counters are folded below.
// 336 -> 344 (P15, 2026-12-24, control decks): Permanent gained `coated_artifact_eot` (Liquimetal's until-EOT grant: a
// BOUNDARY ASSERTION in AtCleanBoundary, the temp_vigilance argument), `mv_animated_p0/p1` (Karn +1 until its
// controller's next turn: EXACT-MATCH, folded in Build when set) -- three bits of the bit-field run after
// temp_base_set (20 bits, still 3 bytes) -- and `ts_stamp` / `ts_anim_stamp` (uint16 each, the 7b TIMESTAMPS;
// NOT folded: they only order 7b sets whose result is the folded P/T). There was no pad after time_counters
// (time_counters had taken it, 328 -> 336), so the 4 stamp bytes pushed the two 8-aligned InternedNames: 344.
// MSVC confirmed by CI (the 336 assert fired, run 51683744145); GCC computed 344 from the same layout -- confirm at
// the first local build.
// Control-deck pre-merge (2026-12-25): P9's two regen bits and P18's three Monument bits join the same run; 344
// MEASURED (GCC 13) at the first integrated compile.
// PREMERGE-W3-SIZE: computed 344 (unchanged): W3-OFF's maze_shield_eot is one more bit in the P9 regen / P15 / P18 Monument
// bit-field run (26 bits, still inside the run's 4th byte). MEASURE at first compile.
// PREMERGE-INT: wip/ctl-nogreedy adds Permanent::cant_regen_this_turn (Jaya Ballard) as one more bit of the same run
// (27 bits with Maze, still inside the fourth byte): +0, 344 expected. MEASURE.
// MEASURED at the integration build (wip/ctl-integrated, GCC, 2026-12-25): the computed value holds.
// Gorgons (2026-12-28): Permanent::monstrous joins the run, and storage_hold_this_turn (a whole bool before it) became a
// 1-bit member of the same run to make room: 34 bits in 5 bytes from offset 167 (chosen_color stays at 172) -- 344,
// MEASURED with an offsetof probe under -fsyntax-only (GCC). monstrous is folded EXACT-MATCH in Build when set.
// Gorgons i4 (Xathrid Gorgon): petrified (1 bit) + petrification_counters (2 bits) join the same run: 37 bits, still
// inside its 5 bytes -- 344 (this assert is the measurement, checked by -fsyntax-only). Both folded EXACT-MATCH when set.
// Gorgons merge (2026-12-28): with i2's walker_dmg_destroys (Vraska +1) and i3's temp_deathtouch (Reaper) the run holds
// 39 bits (monstrous 34, walker_dmg_destroys 35, temp_deathtouch 36, petrified 37, petrification_counters 38-39) of
// its 40: 344 still (this assert, checked by -fsyntax-only on the merged tree). ONE free bit left in the run.
// Gorgons i4 (Sisters of Stone Death): must_block_source (int) took the 4-byte pad after ts_anim_stamp (offset 324,
// MEASURED with an offsetof probe) -- 344. Folded EXACT-MATCH when set; refused at the clean boundary (until EOT).
// WK-D1 (2027-01-02, wip/idea-wk-engine): Permanent::guard_chosen (int, Dauntless Bodyguard's chosen creature) after
// must_block_source. The layout had no pad left (Card 136, then ints/bools/the 40-bit run packed to 204, CounterList 52,
// 15 ints, two uint16 stamps, must_block_source at 324, the two InternedNames at 328 and 336 -- 344 with zero padding),
// so it grows to 352: guard_chosen at 328, 4 bytes of pad, the names at 336 / 344. MEASURED 352 (a sizeof probe under clang
// -fsyntax-only; this assert passed -fsyntax-only with the build's GCC flags). Folded EXACT-MATCH in Build when set (the paired_with classification).
static_assert(sizeof(Permanent) == 352,
              "Permanent changed size -- fold any new field into dominance::Build() (see the "
              "MAINTENANCE HAZARD note at the top of Dominance.h) before updating this number.");
// The point of CounterList: this is what makes the erase path a memmove. If a future field breaks
// it, vector<Permanent>::_M_erase silently reverts to a member-wise move loop over 320 bytes and
// a quarter of the engine's runtime comes back -- so assert it rather than hope.
static_assert(std::is_trivially_copyable_v<Permanent>,
              "Permanent must stay trivially copyable -- see CounterList in Permanent.h.");
// 160 -> 184 (2026-09-02): Player gained `sideboard`, the OUTSIDE-THE-GAME zone a wish searches
// (Living Wish). Classification: an EXACT-MATCH zone, folded below beside staged_cards /
// suspended_cards. It is future-determining and NOT monotone -- which singletons remain decides
// what the next wish can fetch, and no direction can be declared over "fewer cards left" (having
// spent the wish on the right card is better, on the wrong one worse). Folded gated on non-empty,
// so every deck that does not wish keeps its exact prior key.
// 184 -> 192 (2026-09-02): Player gained `energy_counters` (Aether Hub). Classification: an
// EXACT-MATCH field, folded below beside rad_counters. It is future-determining -- each unit buys
// one any-colour tap, and under the blink loop's untaps that is what separates "this Hub can still
// fix" from "it is a plain {C} source" -- and it is NOT monotone in the goldfish sense we could
// declare a direction over, because a state that SPENT its energy bought a coloured mana with it.
// 192 -> 200 (2026-09-15): Player gained `has_city_blessing` (ASCEND, CR 702.131 -- Ocelot Pride).
// Classification: an EXACT-MATCH field, folded below gated on being TRUE. It is future-determining
// (a player holding it doubles their end-step tokens; one without it does not) and, unusually for a
// player field, MONOTONE -- it is a designation held "for the rest of the game", never reset at
// untap and never lost. Monotone does NOT make it droppable: the direction is "having it is at
// least as good", but dominance here is an EQUALITY key, not an ordering, so two states differing
// in it must not be merged. Gating the fold on true keeps every non-ascend deck byte-identical.
// 200 -> 200 (2026-09-27): Player gained `emblem_team_pump` (int, the count of "Creatures you
// control get +1/+1" emblems -- Gideon, Ally of Zendikar -4) and THE SIZE DID NOT MOVE: the int
// landed in the 3+ bytes of padding that already followed has_city_blessing, so this tripwire did
// NOT fire. That is the same blind spot the scripted_tectonic_mode entry below records -- size is a
// proxy, not a proof, and a same-slot addition is exactly what it cannot catch. Logged here anyway,
// because the log is the real record and the assert is only its alarm. MEASURED, not guessed
// (sizeof printed from a scratch TU, both before and after).
// Classification: an EXACT-MATCH field, folded in Build() gated on nonzero, taking its
// classification verbatim from has_city_blessing above -- future-determining and MONOTONE (an emblem
// is held for the rest of the game, never reset at untap, and CR 114 gives neither player any way to
// remove it), which again does not make it droppable, because this is an equality key and not an
// ordering.
// 200 -> 200 (2026-10-14, The Mycotyrant): Player gained `gy_size_at_turn_start` (int, DESCEND's
// per-turn baseline) and THE SIZE DID NOT MOVE -- it was DELIBERATELY declared immediately after
// `life`, in the four bytes of padding that preceded `hand`'s 8-byte alignment, so this tripwire did
// NOT fire. That is the emblem_team_pump entry's blind spot again, so it is logged here: both
// layouts were compiled and printed (beside the graveyard it is 208/1096; at offset 4 it is
// 200/1080), because GameState is deep-copied per search node on the heaviest deck in the suite.
// Classification: GAME STATE, and it IS folded in Build() below -- gated on GyR_DescendCount, as
// the two operands (graveyard size, this baseline) rather than the derived descend count. It is
// future-determining for a deck holding a descend reader: two states differing only in whether a
// Peat Bog has sacrificed itself make a different number of end-step tokens. The gate is what keeps
// every other deck byte-identical, and a clear bit PROVES no card in the game reads descend.
// 200 -> 200 (2026-10-22, Rest for the Weary): Player gained `land_entered_this_turn` (bool, the
// landfall-condition event history) and THE SIZE DID NOT MOVE -- it fills the byte of padding after
// the three bools before emblem_team_pump, so this tripwire did NOT fire; logged for the same reason
// as the two entries above. Classification: a PER-TURN field that is NOT future-determining at this
// file's boundary and is deliberately NOT folded in Build(). Its only reader is a spell resolving in
// the SAME turn (LandEnteredUnderControlThisTurn), both untap sites clear it before any next-turn
// cast, and Build() compares only END-OF-TURN states -- so two end-of-turn siblings differing only in
// it have identical futures. (Mid-turn identity keys are another matter: TurnSolver's BuildSimKey
// folds its vanished-land residual, gated on a same-turn reader in hand.)
// 216 -> 224 (2026-12-24, W1-2 Ob Nixilis Reignited): Player gained `emblem_draw_life_loss` (int; the -8 emblem).
// Folded in Build() beside the other emblems (nonzero only). INTEGRATOR: the 224 is computed, not measured (4 bools +
// 5 ints after the 8-int block ends 8-aligned; one more int pads to the next 8). Fix the number if the compiler says
// otherwise; GameState's own tripwire moves by 2 x the same delta.
// 216 -> 224 (W1-3, Approach of the Second Sun): Player gained `named_recast_casts`, the per-game count of casts of a
// win_on_named_recast_from_hand spell. FUTURE-DETERMINING (a second cast from hand wins), so it IS folded in Build(),
// gated on nonzero so every deck without the card keeps its exact prior key.
// Control-deck pre-merge (2026-12-25): W1-2 and W1-3 together -- 224 MEASURED (GCC 13): both ints fit the 8-aligned
// tail, so the stacked size did not move past either branch's own figure.
// 216 -> 240 (W3-R3, duel exchange): Player gained `casting` (std::vector<Card>, 24 bytes), the stack zone of a duel
// exchange. Classification: NOT folded -- it is empty in every state this file compares (it exists only inside a duel
// exchange's driver, asserted empty at every exchange leaf and after every real exchange). Same shape as `sideboard`.
// PREMERGE-W3-SIZE: computed 248 = measured 224 + W3-R3 casting (std::vector<Card>, +24 if it lands 8-aligned). MEASURE at first compile.

// 224 -> 232 (2026-12-25, P24 Veil of Summer -- COMPUTED, NOT MEASURED: the write-ahead branch was not compiled):
// Player gained `colors_cast_this_turn` and `hexproof_from_colors_this_turn` (uint8 each) after the 4 bools, which
// pushes the 7-int block to 128..156 and the vectors to 160. Both folded in Build() when nonzero. P25's two pending
// next-upkeep draw bytes take the remaining 2 pad bytes of that slot, so they do not move it again.

// PREMERGE-INT (integrator #2): W3 248 + P24 +8 (the two uint8 after the 4 bools) = 256 COMPUTED -- MEASURE.
// P25 (Arcane Denial, COMPUTED, NOT MEASURED): `pending_upkeep_draws` / `pending_upkeep_may_draw` (uint8 each) took
// those 2 pad bytes -- 232 unchanged. Both folded in Build() (and BuildSimKey) when nonzero.
// PREMERGE-INT (integrator #2): P25 bytes fill the pad after P24's two -- 256 COMPUTED -- MEASURE.
// MEASURED at the integration build (wip/ctl-integrated, GCC, 2026-12-25): the computed value holds.
static_assert(sizeof(Player) == 256,
              "Player changed size -- fold any new field into dominance::Build() (see the "
              "MAINTENANCE HAZARD note at the top of Dominance.h) before updating this number.");
// 688 -> 696 (2026-09-01): ManaPool gained `wild_c`, and GameState embeds one as floating_mana.
// Classification: NOT a new axis and NOT a new exact-match field -- it is a SUBSET COUNT of
// ManaPool::wild, so wild_c > 0 implies wild > 0 implies floating_mana.Total() > 0, which the
// boundary assertion at :285 below already stands the whole comparator down on. Nothing to fold.
// 696 -> 744 (2026-09-02): GameState embeds two Players, each of which grew by the `sideboard`
// vector above. No new GameState field of its own beyond the two deck-out bools, which are folded
// at the top of Build() gated on opponent_library_dealt.
// 744 -> 760 (2026-09-02): the two embedded Players each gained energy_counters, above (8 bytes
// each once padding settles).
// 760 -> 768 (2026-09-03): GameState gained `mv_cast_this_turn` (int, Call Forth the Tempest's
// damage accumulator) + `deck_reads_mv_cast` (bool). Classification: mv_cast_this_turn is an
// EXACT-MATCH turn-scoped counter, folded in Build() beside its pair spells_cast_this_turn,
// gated on deck_reads_mv_cast (same guard rationale as opponent_library_dealt: an unconditional
// fold would shift every key for every deck). deck_reads_mv_cast itself is a DECK CONSTANT
// (stamped once at SetupGame), identical across every pair of states Build() could ever
// compare -- nothing to fold, exactly like deck_feeds_combat above it.
// 768 -> 776 (2026-09-06): ManaPool gained `wild_phantom` (the fed no-free-filter amount-phantom
// subset; Arcum's Astrolabe), and GameState embeds one as floating_mana. Same classification as
// wild_c above verbatim: a SUBSET COUNT of ManaPool::wild, so wild_phantom > 0 implies wild > 0
// implies floating_mana.Total() > 0, which the mid-turn boundary assertion below already stands
// the whole comparator down on. Nothing to fold.
// 776 -> 792 (2026-09-15): the two embedded Players each gained `has_city_blessing` (8 bytes each
// once padding settles), folded above. GameState itself gained `deck_reads_endstep_lifegain`, which
// is a DECK CONSTANT (stamped once at SetupGame) -- identical across every pair of states Build()
// could ever compare, so nothing to fold, exactly like deck_reads_mv_cast above it.
// 792 -> 800 (2026-09-16): GameState gained `next_opp_spawn_number` (per-copy ids for the passive
// opponent's scheduled spawns, which used to share id 0). Classified NOT folded in Build() beside
// next_token_number, for the same reason.
// 792 -> 800 (2026-09-15): GameState gained `top_stacked_card_number` (int, the identity of a
// deliberately stacked library top) + padding. Classification: an EXACT-MATCH field, folded in
// Build() as a PAIR with the pre-existing `top_stacked_turn` and gated on that stamp being set.
// Rationale is identical to scripted_vial_charge's: both are written during a turn's apply and read
// at the NEXT turn's upkeep, so they are live across precisely the end-of-turn boundary this
// comparator runs on. NOTE this also folds `top_stacked_turn`, which had been unfolded since it was
// introduced -- harmless while nothing read it across the boundary, but the MTG_UPKEEP_CALL window
// now does, and an unfolded stamp would merge a state whose window opens with one whose does not.
// 800 -> 808 (2026-09-17, REBASE): the two entries above were developed in parallel on two branches
// and BOTH claimed 792 -> 800 -- `next_opp_spawn_number` on one side, `top_stacked_card_number` on
// the other. Rebasing puts both fields in the struct, so the real size is one int-plus-padding
// larger than either branch measured alone. Each field keeps the classification its own entry gives
// it; nothing about either is changed by the other's presence. This is exactly the collision the
// static_assert below exists to catch, and it caught it.
// 808 -> 816 (2026-09-19): GameState gained `deck_has_subtype_enter_counters` and
// `deck_has_etb_counter_payer` (two bools + padding), the presence gates for the two ETB-cascade
// watcher scans whose param test sat INSIDE the walk. Classification: both are DECK CONSTANTS,
// stamped once in StampDeckTraits and never written again, so they are identical across every pair
// of states Build() could ever compare -- nothing to fold, exactly like deck_reads_endstep_lifegain
// and deck_reads_mv_cast above. (The same classification the three earlier deck_has_* gates carry.)
// 816 -> 824 (2026-09-22, Giants): GameState gained TWO ints, `scripted_fling_victim` (Surtland
// Flinger's searched fling victim / decline) and `scripted_tectonic_mode` (Tectonic Giant's
// searched attack-trigger mode). They share one 8-byte slot -- the first consumed 4 bytes plus
// 4 of padding, the second filled that padding -- so the size moved only once. NOTE that means
// the tripwire did NOT fire for the second field: size is a proxy, not a proof (the header says
// so), and a same-slot addition is exactly the case it cannot catch. Classification for BOTH:
// FUTURE-DETERMINING, exactly like `scripted_cheat_choice` -- each is written during the turn's
// plan apply and consumed in that same turn's declare-attackers step, so two states differing
// only in a pin play out differently. BOTH are folded in Build() beside the cheat pin.
// 824 -> 832 (2026-09-22, Giants): a THIRD int, `scripted_tectonic_keep` (which of mode B's two
// exiled cards is staged). Same FUTURE-DETERMINING classification and the same fold in Build().
// This time the tripwire DID fire, because the 824 slot was already full -- which is the point of
// the note above: whether it fires is a property of struct padding, not of whether the field
// matters. Measured, not guessed.
// 832 -> 832 (2026-09-27): the two embedded Players each gained `emblem_team_pump`, and since that
// field cost Player no bytes at all (see its entry above), GameState did not move either -- this
// tripwire did not fire for the same padding reason. GameState itself gained no field of its own: an
// emblem is a PLAYER object (CR 114), not game-wide state, which is what lets two Gideons under
// different controllers hold independent counts.
// 832 -> 832 (2026-09-27, Prevent Damage): GameState gained `dmg_events_armed` and `own_death_live`
// (two bools in existing padding -- the tripwire did not fire). Classification: DECK CONSTANTS,
// stamped once in StampDeckTraits and never written again -- nothing to fold, exactly like
// deck_reads_mv_cast. The STATE they gate (our own death) needs no new fold either: a loss is
// represented by parking our life at dmgev::kLostLife, and life_self is already an axis (MORE
// dominates), so a dead line can never dominate a live one.
// 832 -> 832 (2026-09-29, SelesnyaLifegain): GameState gained `deck_reads_lifegain_in_play` (one
// bool placed IN the dmg_events_armed / own_death_live padding on purpose, so the tripwire did not
// fire -- recorded here anyway, since the 824 entry above is explicit that a same-slot addition is
// exactly the case size cannot catch). Classification: DECK CONSTANT, stamped once in
// StampDeckTraits and never written again, so it is identical across every pair of states Build()
// could ever compare -- nothing to fold, exactly like deck_reads_mv_cast and
// deck_endstep_lifegain_max_threshold. The STATE it gates needs no new fold either:
// `life_gained_this_turn` is ALREADY folded unconditionally in Build() below (it is only the
// TurnSolver MID-TURN sim key that gates it), which is why this stamp is a sim-key concern only.
// 832 -> 840 (2026-10-03, Fungus candidate-b): GameState gained `deck_has_soulbond`, the presence
// gate for the soulbond scan in FireEtbWatchers (measured at 15.07% of all runtime on the
// candidate-b floor pass -- its own loop was the presence test, so a deck with no soulbond card
// paid a full board walk per creature entering). Unlike the three entries above this one did NOT
// land in existing padding, so the tripwire fired as designed. Classification: DECK CONSTANT,
// stamped once in the GoldFishRunner deck scan and never written again, so it is identical across
// every pair of states Build() could compare -- nothing to fold, exactly like deck_reads_mv_cast
// and deck_reads_lifegain_in_play. The STATE it gates needs no fold either: it gates only whether
// a scan that provably finds nothing is skipped, so the set of reachable states is unchanged.
// 840 (2026-10-03, same slot): GameState gained `deck_has_cost_reducer`, the presence gate for
// EffectiveSpellCost's three battlefield walks (Medallion / Warchief / Incubator / Ragemonger). The
// tripwire fired when this landed on 832, which is the 824 entry's point restated: whether it
// fires is a property of padding, not of whether the field matters. On the REBASE onto
// deck_has_soulbond above it shares the 8-byte slot that field opened, so the size does not move
// again -- the two notes describe one growth step, not two.
// Classification: DECK CONSTANT, stamped once in StampDeckTraits and never written again, so it is
// identical across every pair of states Build() could ever compare -- nothing to fold, exactly like
// deck_reads_mv_cast and the five earlier deck_has_* gates. The STATE it gates needs no new fold
// either: it gates only how a cost is COMPUTED, and the computed cost is already reflected in
// whatever the line went on to pay (floating mana, tapped sources, board), all of which Build()
// already folds.
// +24 bytes (2026-09-30, rebased onto 840 on 2026-10-03; size set from a measured sizeof, main-2 land drop = newly arrived lands only): `m1start_hand_mask[2]` + `m1start_hand_turn`.
// Classification: DERIVED -- stamped from the hand at the start of each pre-combat main, and the
// dominance probe runs on turn-start states whose hand it already compares, so nothing to fold.
// +bool (2026-10-02; size set from a measured sizeof after the 2026-10-03 rebase, proven no-win finish): `proven_no_win`. Classification: GAME CONTROL --
// written only on the REAL state by AIEngine::TakeTurn after a complete search through max_turns, and
// read only by GameEngine::PlayOutFrom to end the game. Every state a dominance probe could compare
// inside one search carries the same value (it is never written by the search), so nothing to fold.
// +bool (2026-10-03, no size change -- it sits in the padding after uses_second_main): `deck_has_attack_untap`.
// Classification: DECK CONSTANT, stamped once in StampDeckTraits; only short-circuits
// UntapSecondMainLive, so it is identical across every pair of states Build() compares -- nothing to fold.
// +bool +bool +uint8 (2026-10-04, Soldiers; no size change -- all three land in existing padding):
// `deck_has_spell_tax` (Thalia) and `deck_has_attack_threshold` (Harbin) are DECK CONSTANTS stamped
// once in StampDeckTraits that only skip provably-empty walks -- nothing to fold. `day_night` (Brutal
// Cathar, CR 726) is GAME STATE and IS folded above (nonzero-gated). Permanent gained
// `chosen_keyword_mask` (Rick) and `linked_exile_number` (Brutal Cathar), both in existing padding
// (sizeof(Permanent) unchanged) and both folded above, nonzero-gated.
// +104 bytes (2026-10-05; size set from a measured sizeof): `pay_ledger` (PayRollbackLedger, the
// same-turn mana-payment rollback's record of this turn's committed taps -- src/ai/PayRollback.h).
// Classification: MID-TURN SCRATCH, DEAD AT THE BOUNDARY. It is stamped by (turn, player) and reset
// the moment a new turn starts, and this comparator only ever compares END-OF-TURN states (mid-turn
// state is refused outright, see the boundary assertion), where the ledger's content has no effect on
// any future line. With MTG_PAY_ROLLBACK off it is never written at all. Nothing to fold.
// +48 bytes (2026-10-05, Bruna): `floating_creature_mana` (a ManaPool, the creature-only float --
// Somberwald Sage) plus two ints, `scripted_bruna_gather` and `scripted_combat_aura_swap`.
// Classification: the creature-only float is MID-TURN state exactly like floating_mana -- a BOUNDARY
// ASSERTION in AtCleanBoundary (it is emptied at every phase/turn reset). Both pins are
// FUTURE-DETERMINING (the Tectonic pins' class) and are folded in Build(), value-gated. Permanent
// gained `etb_tap_pending` (Colossification's responded-to ETB tap) in existing padding (size
// unchanged) -- a mid-turn deferral cleared by the beginning of combat and the untap step, folded
// beside skip_next_untap in the sim keys and asserted absent at the boundary below.
// +56 bytes (2026-10-06, Bruna sideboard): `floating_bigspell_mana` (a ManaPool, Troyan's
// big-spell-only float) + `floating_bigspell_pp` (the restriction it carries). Classification: the
// creature-only float's class exactly -- MID-TURN state, emptied at every phase/turn reset, a
// BOUNDARY ASSERTION in AtCleanBoundary. The pointer is meaningful only while the pool is non-empty.
// +0 bytes (2026-10-06, existing padding): `scripted_combat_aura_swap_in`, the FIXED Aura of a
// human-play deferred Arcanum Wings swap (TurnSolver::DeferHumanAuraSwapToCombat). Same class and
// lifetime as scripted_combat_aura_swap -- FUTURE-DETERMINING, folded value-gated in Build(); -1 in
// every autonomous game, so every key is unchanged there.
// +bool (2026-10-06, SelesnyaLifegain keep-gen bulk cost; no size change -- existing padding):
// `deck_has_land_aura`. Classification: DECK CONSTANT, stamped once in StampDeckTraits and never
// written again; it only skips land-Aura walks that provably find nothing -- nothing to fold.
// +uint8 (2026-10-09, restricted-mana rank; no size change -- the padding after m1_hand_n):
// `deck_creature_pip_colors`. Classification: DECK CONSTANT, stamped once in StampDeckTraits and
// never written again, so it is identical across every pair of states Build() compares -- nothing to
// fold. It decides only which source a payment taps; the tapped sources are already folded.
// +8 bytes (2026-10-08, the Omnitool's restricted second main): `combat_hand[2]` (uint8 card
// numbers, 0 = empty sentinel), `combat_hand_turn` (int16) and the deck constant
// `deck_has_attack_dig_hand`. Measured, not estimated: 864 -> 872, and the first shape (int[4] plus
// a separate count) cost +24, so the sentinel and the narrow turn stamp removed two thirds of it;
// wedging the four bytes into m1_hand_n's padding gap was tried and measured at the same 872.
// Classification: the bool is a DECK CONSTANT stamped once in StampDeckTraits that only
// short-circuits DigSecondMainLive -- identical across every pair of states Build() compares, so
// nothing to fold. The other two are GAME STATE and ARE folded above (deck-, nonzero- and
// turn-gated, XOR over the members so trigger order cannot split equivalent states). THEY MUST BE
// FOLDED, and the reason is the whole point of the field: two states can hold the IDENTICAL hand and
// still differ here -- one dug the card during combat, the other has held it since main 1 -- and only
// the first may cast it in the restricted post-combat main, so merging them would play an option the
// restriction forbids.
// REBASE NOTE (2026-10-08): the 864 -> 872 above is the pre-rebase measurement. Rebased onto
// upstream's 1072 the same three fields land differently in padding, so the number below is a FRESH
// measured sizeof under the merged layout, not 1072 + 8 arithmetic.
// +bool (2026-10-13, Fungus/index-carry; NO size change -- it lands in the existing bool padding,
// which is why the number below is unmoved): `deck_has_discard_land_damage` (Land's Edge). Same
// classification as `deck_has_spell_tax` / `deck_has_attack_threshold` above: a DECK CONSTANT stamped
// once in StampDeckTraits that only skips a provably-empty walk (AppendSubdecisionAxes' per-node
// library scan), so it is identical across every pair of states Build() compares -- nothing to fold.
// +0 (2026-10-14, The Mycotyrant/DESCEND; NO size change): GameState itself gained no field -- the
// new state is Player::gy_size_at_turn_start, placed in Player's offset-4 padding so neither this
// number nor Player's moved (see the 200 -> 200 entry above for the measurement and the fold).
// `GyR_DescendCount` is a new bit in the existing deck_gy_readers mask, not a new field.
// +0 (2026-12-28, Rancid Earth's threshold; NO size change): `GyR_SelfSize` is a new bit in deck_gy_readers, not a
// new field; Build() folds the graveyard size under it. Helldozer's nonbasic untap reuses cast_untap_refunds (its
// classification above: only a change within one apply is read, nothing to fold).
// +bool (2026-10-15, Landfall; NO size change -- it lands in the existing bool padding beside
// deck_has_land_aura, which is why the number below is unmoved): `deck_has_landfall`. Classification:
// DECK CONSTANT, stamped once in StampDeckTraits and never written again; it only skips the landfall
// dispatch walk (OnLandEntered) that provably finds no watcher -- identical across every pair of
// states Build() compares, nothing to fold. (The landfall-target policy pin is THREAD-LOCAL, not
// GameState, and is folded into the solve memo key while live -- TurnSolver's ACTIVE SCRIPTED PINS.)
// +8 bytes (2026-10-15, the land-search cluster): `scripted_attack_land_search` (Primeval Titan's
// searched attack pick, consumed at THIS turn's declare-attackers) and `scripted_upkeep_land_search`
// (Search for Tomorrow's searched off-suspend pick, consumed at the NEXT upkeep). Classification: both
// FUTURE-DETERMINING (the Tectonic / Vial-charge pin classes) and FOLDED in Build(), value-gated, so
// every deck without either card keeps its exact key.
// +8 bytes (2026-10-15, same cluster, follow-up (a)): `scripted_combat_land_search_crack` (the in-combat
// Khalni Heart Expedition crack bitmask, consumed at THIS turn's declare-attackers) -- FUTURE-DETERMINING,
// folded value-gated in Build() like the two above. `deck_has_land_search` (a bool, landed in existing
// padding) is a DECK CONSTANT stamped once in StampDeckTraits that only skips provably-empty walks --
// identical across every pair of states Build() compares, nothing to fold. Measured sizeof, not summed.
// +bool (2026-10-15, Landfall perf; NO size change -- existing bool padding after deck_has_land_search):
// `deck_has_other_subtype_enter_draw`. Classification: DECK CONSTANT, stamped once in StampDeckTraits
// and never written again; it only skips FireEtbWatchers' subtype-enter draw walk that provably finds
// no watcher -- identical across every pair of states Build() compares, nothing to fold.
// +16 bytes (2026-10-15, burn): GameState::m2_stage_turn + m2_prestaged_mask (folded value-gated above).
// Both +16s (the land-search cluster above, burn here) were made against 1080 on parallel branches; together
// 1112, measured (the static_assert compiles) on the rebased tree, 2026-10-16.
// +8 bytes (2026-10-17, Galadriel -- the bool run before casts_remaining_this_turn was full, so one
// more bool costs an alignment step; measured 1112 -> 1120): `deck_has_scry_watcher`. Classification:
// DECK CONSTANT, stamped once in
// StampDeckTraits; it only skips FireScryWatchers' walk that provably finds no watcher, and widens the
// land-position axis for a deck that holds one -- identical across every pair of states Build()
// compares, nothing to fold.
// +16 bytes (2026-10-17, Galadriel claude-play sweep; measured 1120 -> 1136): ManaPool gained
// `wild_conv` (the fed FREE-mode any-colour filter subset -- a colour from it costs a feed), and
// GameState embeds three pools (floating_mana, floating_creature_mana, floating_bigspell_mana).
// Same classification as wild_c / wild_phantom verbatim: a SUBSET COUNT of ManaPool::wild, so
// wild_conv > 0 implies that pool's Total() > 0, which the mid-turn boundary checks already reject
// for all three -- nothing to fold.
// +2 bools (2026-10-17, Lizard Blades; NO size change -- measured 1112 -> 1112, they sit in the
// padding between on_the_play and m_provider): `deck_has_reconfigure` and `deck_has_equip_ds_grant`.
// Classification: DECK CONSTANTS, stamped once in StampDeckTraits and never written again; each only
// skips a walk that provably finds nothing (RefreshReconfigureCreatures, the equipment double-strike
// grant scan) -- identical across every pair of states Build() compares, nothing to fold. The STATE
// the reconfigure refresh writes (a piece's creature type bit) is folded per permanent above.
// +2 bools (2026-10-17, Forge Anew; same padding): `deck_has_gy_equipment_return` and
// `deck_has_first_equip_waiver`. Classification: DECK CONSTANTS, stamped once in StampDeckTraits, never
// written again; each only skips a walk that provably finds nothing (the site-10 graveyard-Equipment
// snapshot, FirstEquipWaiverOnBattlefield) -- nothing to fold. The STATE they read is folded already:
// the graveyard's Equipment under GyR_EquipmentNames above, `equip_activated_this_turn` per player.
// +0 bytes (2026-10-17, Raubahn, Bull of Ala Mhigo; measured 1112 -> 1112): `scripted_attack_attach`
// (an int16_t, in the padding before m_provider -- an int cost +8 anywhere it was tried) and the bool
// `deck_has_attack_attach` (same padding). Classification: the pin is FUTURE-DETERMINING (the Bruna
// gather pin's class: set in a main phase, consumed at THIS turn's declare-attackers) and is FOLDED in
// Build(), value-gated; the bool is a DECK CONSTANT stamped once in StampDeckTraits that only skips
// provably-empty scans (the axis fan-out, CountAttackAttachPump, FireAttackAttachEquipment) -- nothing
// to fold.
// +0 bytes (2026-10-17, the combat landfall-target rank; measured 1112 -> 1112):
// `scripted_combat_landfall_target` (an int8_t, in the bool padding after deck_has_attack_dig_hand -- an
// int beside the combat pins cost +8). Classification: FUTURE-DETERMINING, the in-combat Khalni crack's
// class (set by the main-1 plan, read at THIS turn's declare-attackers), FOLDED in Build(), value-gated.
// Galadriel's +24 and the Colossus padding-only fields above were made on parallel branches; together
// 1136, measured (the static_assert compiles) on the rebased tree, 2026-10-17.
// +0 bytes (2026-10-17, NivMizzetCombo; measured 1136 -> 1136, both in the bool padding before
// casts_remaining_this_turn): `deck_has_draw_ping` (bool) and `draw_trigger_mark` (int16_t).
// Classification: the bool is a DECK CONSTANT stamped once in StampDeckTraits that only skips a
// provably-empty flush -- nothing to fold. The mark is TRANSIENT: every resolution / apply boundary
// flushes, after which it equals the active player's cards_drawn_this_turn (folded above), so two
// states Build() compares can only differ in it if they already differ in that count -- nothing to fold.
// +0 bytes (2026-10-20, the searched banked hold; the last byte of the bool padding after
// deck_has_discard_land_damage): `scripted_fb_hold` (int8_t). Classification: FUTURE-DETERMINING, the
// combat landfall-target rank's class (set by the main-1 plan, read at THIS turn's combat pump), FOLDED
// in Build(), value-gated.
// +0 bytes (2026-10-18, Vampires A2; measured 1136 -> 1136): `deck_has_cond_haste` (a bool in the padding
// after inf_life_possible -- beside the other deck_has_* bools before m_provider it cost +8). Classification:
// DECK CONSTANT, stamped once in StampDeckTraits; it only skips RefreshOppLifeHaste's provably-empty walk --
// nothing to fold. The graveyard state Bloodghast reads is folded under GyR_GyLandfallNames above.
// +0 bytes (2026-10-18, Vampires B; measured 1136 -> 1136): `scripted_combat_transform` (an int8_t beside
// scripted_combat_landfall_target, same padding) -- FUTURE-DETERMINING, the in-combat Khalni crack's class
// (set by the main-1 plan, read at THIS turn's declare-attackers), FOLDED in Build(), value-gated; and the
// bools `deck_has_transform` / `deck_has_tap_steal` (beside deck_has_madness, same padding) -- DECK
// CONSTANTS stamped once in StampDeckTraits that only skip provably-empty scans, nothing to fold.
// The NivMizzetCombo / banked-hold fields and the Vampires fields above each fit the padding against 1136
// on parallel branches; together they overflow it by one alignment step: 1152, measured on the rebased
// tree, 2026-10-20. No new field -- every one is classified above.
// +0 bytes (2026-10-27, LifegainHeliodCombo / Martyr of Sands): `deck_reads_life_total` (a bool in the last
// byte of padding after pending_extra_combats). Classification: DECK CONSTANT, stamped once in
// StampDeckTraits; it only keeps a self-only lifegain sac outlet on the autonomous menu -- nothing to fold.
// +0 bytes (2026-10-27, LifegainHeliodCombo / Walking Ballista): `deck_has_counter_ping` (a bool in the
// padding after deck_has_attack_attach, before m_provider -- measured 1152 unchanged). Classification: DECK
// CONSTANT, stamped once in StampDeckTraits; gates CounterPingFinish / the CounterPingReach projection /
// the Heliod bump scan -- nothing to fold.
// +0 bytes (2026-10-27, LifegainHeliodCombo / Abiding Grace): `deck_has_endstep_reanimate` (a bool) and
// `scripted_grace_choice` (an int16_t), both in the padding after deck_has_counter_ping, before m_provider
// (measured with gdb ptype /o: a 3-byte hole at 1093). Classification: the bool is a DECK CONSTANT stamped
// once in StampDeckTraits that only skips provably-empty end-step walks -- nothing to fold; the pin is
// FUTURE-DETERMINING (set by the turn's plan apply, consumed at THIS turn's end step), FOLDED in Build()
// value-gated beside the saga pin (and in BuildDedupKey's pending pins).
// +0 bytes (2026-10-27, LifegainHeliodCombo / Emeria, the Sky Ruin): `scripted_upkeep_gy_reanimate` (an
// int16_t) and `deck_has_upkeep_reanimate` (a bool), both in the 4-byte hole after m_discard_protect
// (measured with gdb ptype /o: 1124 / 1126, total 1152 unchanged). Classification: the pin is
// FUTURE-DETERMINING (set by the turn's plan apply, consumed at the NEXT turn's upkeep -- live across the
// turn boundary, the scripted_upkeep_land_search class), FOLDED in Build() value-gated (and in
// BuildDedupKey's pending pins); the bool is a DECK CONSTANT stamped once in StampDeckTraits that only
// skips provably-empty upkeep walks -- nothing to fold.
// +0 bytes (2026-10-28, the payment refine's untapper rule): `deck_has_mana_untapper` (a bool, in the bool padding
// after deck_has_look_top_watcher). Classification: a DECK CONSTANT stamped once in StampDeckTraits -- identical
// across every pair of states Build() compares, nothing to fold. It decides whether the payment refine may trade a
// floated unit for a released source (ManaOracle.cpp RefinePayment); the refine memo keys it in its context bits.
// +0 bytes (2026-10-29, the Tectonic cast route): `deck_has_attack_modal` (a bool in the 2-byte hole after
// deck_creature_pip_colors, before m1_hand_turn -- beside the deck_has_* run before m_provider it cost +8,
// measured 1160). Classification: a DECK CONSTANT stamped once in StampDeckTraits that only skips the Tectonic
// axis's provably-empty cast-route scan -- nothing to fold. (The same change PACKS scripted_tectonic_mode /
// _keep per trigger ordinal -- SpellEffects.h TectonicModePinAt; same ints, still FOLDED raw in Build().)
// +0 bytes (2026-10-29, the searched echo): `deck_has_echo` (a bool) and `scripted_echo` (an int16_t), both in
// the 3-byte hole after scripted_fb_hold (measured with gdb ptype /o: 941 / 942, total 1152 unchanged).
// Classification: the bool is a DECK CONSTANT stamped once in StampDeckTraits that only skips the echo axis's
// provably-empty plan walk -- nothing to fold; the pin is FUTURE-DETERMINING (set by the turn's plan apply,
// consumed at the NEXT upkeep), FOLDED in Build() value-gated (and in BuildDedupKey's pending pins).
// +0 bytes (2026-10-29, the Lackey cast route): `deck_has_combat_put` (a bool, the last byte of the deck_has_attack_modal hole).
// Classification: DECK CONSTANT, nothing to fold. (scripted_cheat_choice is now PACKED per damaging-Lackey
// trigger -- SpellEffects.h LackeyRankAt; same int, still FOLDED raw in Build().)
// +0 bytes (2026-10-29, the searched Defense of the Heart put list): `scripted_doth_put` (an int32_t, in the 4-byte
// hole after floating_haste_c: 772) and `deck_has_sac_tutor` (a bool, in the 1-byte hole after deck_has_draw_ping:
// 825), measured with gdb ptype /o, total 1152 unchanged. Classification: the bool is a DECK CONSTANT stamped once
// in StampDeckTraits that only skips the boundary fan's provably-empty battlefield walk -- nothing to fold; the pin
// is FUTURE-DETERMINING (set by the turn's plan apply, consumed at the NEXT upkeep), FOLDED in Build() value-gated
// (and in BuildDedupKey's pending pins and BuildBreakpointKey).
// Midrange Burn adds noncombat-damage tracking and its pending triggers; see the
// matching fields folded in Build() below before changing this size assertion.
// +16 bytes on the current-main layout (2026-10-30, measured 1216 -> 1232): ten one-byte fields beside
// pending_extra_combats. Classification: `pending_extra_turns`, `extra_turns_taken`, `in_extra_turn` are
// FUTURE-DETERMINING (an owed extra turn; the turns-taken count every same-turn stamp reads through
// TurnSeq) -- FOLDED in Build(), value-gated (both counts 0 for every deck without an extra-turn card).
// `deck_has_extra_turn`, `deck_has_gy_shuffle`, `deck_has_annihilator`, `deck_has_cast_target_trigger` are
// DECK CONSTANTS stamped once in StampDeckTraits -- nothing to fold. `gy_shuffle_batch` /
// `pending_gy_shuffles[2]` are 0 outside one simultaneous event (GyShuffleBatch), never live at a
// snapshot -- nothing to fold.
// +0 bytes (2026-11-03, Shadowborn INT-2): `deck_has_morbid`, `deck_has_count_anthem`, `deck_has_demon_triggers`
// (bools in the 3-byte hole after deck_tracks_noncombat_damage), `deck_has_sac_named` (a bool in the 1-byte hole
// after deck_has_upkeep_reanimate) and `scripted_demon_trigger` (an int16_t in the 2-byte hole after
// opponent_decked), measured with gdb ptype /o, total unchanged (1232 then; 1240 with upkeep_tutor). Classification: the bools are DECK
// CONSTANTS stamped once in StampDeckTraits -- nothing to fold; the pin is FUTURE-DETERMINING (set by the turn's
// plan apply, consumed at this turn's end step and the NEXT upkeep), FOLDED in Build() value-gated (and in
// BuildDedupKey's pending pins and BuildBreakpointKey). INT-1's `creature_died_this_turn` (MORBID) is now read
// (Reaper) and is FOLDED in Build() and BuildSimKey, gated on deck_has_morbid.
// +32 bytes (2026-11-03, Shadowborn INT-3, measured 1232 -> 1264): `deck_has_ripple` (a DECK CONSTANT stamped once in
// StampDeckTraits -- nothing to fold) and `ripple_script` (RippleScript: the ripple chain's searched answers, stamped
// by every hard cast from its Action pins and consumed by that cast's own chain; reset at both untap sites). The
// script is NOT folded: a chain finishes inside the cast that stamped it, so at any snapshot it only holds a
// finished chain's leftovers, which the next hard cast overwrites before anything reads them -- except an F1
// name's per-name reveal budget, which a later copy of the SAME name carrying kRippleContinue reads; two states
// that differ only there differ only in what such a copy (a plan duplicate of the first copy's own budget line)
// reveals, never in a decision the search scored from the key.
// +0 bytes (2026-11-04, c-wild): `deck_spends_c_pip` (a bool in padding; total unchanged at the time). Classification: DECK CONSTANT stamped once in StampDeckTraits that
// only picks the payer's generic drain order (GenericCFirstScope) -- identical across every compared pair,
// nothing to fold.
// +0 bytes (2026-11-04, c-wild): `floating_prepay_c` / `floating_prepay_c_stamp` (two uint8_t, in padding). The
// prepay's kept {C} still floating, EDF only (0 elsewhere). FUTURE-DETERMINING within the phase (it orders the
// payer's generic drain): mixed value-gated into the main-phase key (TurnSolver, beside floating_haste_c),
// which, like floating_haste_c, Build() does not fold separately.
// The on-demand deck trait and searched early-payment pin add eight bytes after
// the existing trait group. The trait is constant for a deck; the pin is folded
// below when set, so equal dominance keys still imply equal future payments.
// +2 bits (2026-11-10, Hydras; no size change -- the deck_has_turn_gods bitfield byte): `deck_has_land_tap_bonus`
// and `deck_has_chosen_color_pump`. Classification: DECK CONSTANTS, stamped once in StampDeckTraits and never
// written again; they only skip walks that provably find nothing -- nothing to fold.
// +0 bytes (2026-11-12, morph's searched opponent-end-step flip): `scripted_eot_face_up` (an int16_t, in the hole
// after keranos_first_own_draw_seen). Classification: FUTURE-DETERMINING (set by the turn's plan apply, consumed at
// the opponent's end step of the crossing), FOLDED in Build() value-gated (and in BuildDedupKey's pending pins).
// +24 bytes (2026-11-13, MTG_DOUBLER_AFTER_EXALTED): the dbl_defer_* run and the dbl_pay_* probe verdict.
// Classification: FUTURE-DETERMINING within the turn (the run decides this turn's combat damage), FOLDED in Build()
// value-gated through GameState::DoublerDeferKey (and in BuildDedupKey); the probe verdict only gates marking.
// +16 bytes (2026-11-13, mana-clean item A; 1408 -> 1424 on its own): `prepay_wild_true` (GameState::PrepayWildTrue, 11 bytes: the prepay's
// colour-restricted `wild` per pool + its turn/phase stamp; MTG_PREPAY_WILD_TRUE). Same classification as
// floating_prepay_c: MID-TURN state that rides a non-empty float (dead once the float empties at a boundary, which
// this Build() never keys across), FUTURE-DETERMINING within the phase -> value-gated into the main-phase key
// (TurnSolver, PrepayWildTrueKey) and the mana oracle's refine hash. Permanent::mana_flex (in padding, size
// unchanged) is SCRATCH read only inside the BatchPrepayMainCasts call that wrote it: never folded.
// +8 bytes (2026-11-13, mana-clean item A round 2; 1424 -> 1432 on its own): `prepay_wild_true` grows to 17 bytes (8 one-byte colour MASKS
// per pool instead of 5 per-colour counts: a dual's unit is {U,R}, committed at spend -- the approved route (a)).
// Same classification and the same value-gated fold (PrepayWildTrueKey now mixes the canonical masks).
// +8 bytes (2026-11-13, mana-clean item A round 3; 1456 -> 1464): `prepay_wild_true` grows to 27 bytes (gfund[5] /
// cfund[5]: the literal booking's per-pool generic-funding subset counts, MTG_PREPAY_WILD_LITERAL; slots now pack
// mask + count). Same classification and the same value-gated fold (PrepayWildTrueKey mixes the clamped counts).
// +32 bytes (2026-11-13, MTG_DOUBLER_COMBAT_PAY, Morph INT-16): `dbl_defer_ndef[2]` (the run's combat-PAID count) and
// the `dbl_cp` ledger (a vector, empty off a Morph turn with exalted + a doubler plan). Classification: FUTURE-
// DETERMINING within the turn (which doublers are combat-paid, what the combat pool holds), FOLDED in Build() through
// GameState::DoublerDeferKey (value-gated: ndef only when nonzero, the ledger only when it has records).
// Integrated (morph-integ, 2026-11-13): origin's item A rounds (1464) + MTG_DOUBLER_COMBAT_PAY's +32 = 1496 (measured).
// +8 bytes (2026-11-14, mana-clean item W; 1496 -> 1504): `prepay_wild_true` grows to 33 bytes (gheld[5] + gtot: the
// generic pips' re-assignable credits, MTG_PREPAY_WILD_DEFER). Same classification and the same value-gated fold
// (PrepayWildTrueKey mixes the loaded credits, which are 0 whenever gtot no longer matches the float).
// Mill/Archive Trap, Fatal Push revolt, and Merfolk tap watchers occupy upstream storage.
// Boars adds the Horn upkeep pin and the Ilharg / legend pins. Recheck this size after merging fields.
// +8 bytes (2026-11-17, Maze's End I3; 1608 -> 1616): `scripted_crossing_lands` (int64, Manabond / Burgeoning's
// searched crossing pin). Classification: FUTURE-DETERMINING (set by the turn's plan apply or the crossing fan,
// consumed by our end step and the opponent's land play), FOLDED in Build() value-gated (and in the TurnSolver keys).
// `deck_has_static_land_drops` / `deck_has_crossing_land_put` (bools in padding): DECK CONSTANTS, never folded.
// +0 bytes (2026-11-17, Stuffy Doll damage reflection): GameState gained `reflect_armed` (a bool in
// the 3-byte hole after deck_reads_lifegain_in_play) and `cant_gain_life_rest_of_game_mask` (a uint8 in the
// 1-byte hole after damage_cant_be_prevented_this_turn); gdb ptype /o, the tripwire did not fire. The first
// is a DECK CONSTANT (stamped once in StampDeckTraits) -- nothing to fold. The second is GAME STATE, monotone
// and future-determining (Screaming Nemesis: that player can never gain life again) -- folded in Build()
// beside players_cant_gain_life_this_turn, only when nonzero.
// +24 bytes (2026-11-17, Stuffy Doll step 5b; 1616 -> 1640 after Maze's End I3): `scripted_combat_reflect` (std::vector<int>, no hole fits a
// vector) -- the plan's combat-time reflection-target pins. FUTURE-DETERMINING within the turn (which target each
// combat GC cascade's reflection takes), FOLDED in Build() beside scripted_prophets_sac (value-gated: empty on
// every deck without reflect_armed). Measured by the tripwire (1632 before Maze's End I3).
// +8 bytes (2026-11-18 rebase): Maze's End's padding bools took the holes that held reflect_armed /
// cant_gain_life_rest_of_game_mask, so those two now add a padded 8 bytes. Same classification and fold as above.
// +56 bytes (2026-11-17, every deck's opponent plays lands; integrated onto 1648 after Maze's End + Stuffy Doll): 2HG's second head
// `opponent2_hand` + `opponent2_library` (folded in Build() when opponent2_slot is set: sizes, ordinal,
// hand). The one-byte opponent slots / ordinals and `opponent_library_read` (a deck constant) fit padding.
// +8 bytes (2026-11-21, opponent-lockdown FREE TURNS, MTG_FREE_TURNS; 1712 -> 1720): pending_free_turn (never live
// at a search node: raised and consumed inside one turn transition -- not folded), in_free_turn + free_turns_taken
// (FOLDED in Build() value-gated, and in BuildSimKey), deck_has_free_turn (a DECK CONSTANT, never folded).
// +8 bytes (2026-11-21, Beasts C): Elder Gargaroth's `scripted_attack_choose_mode` (int16, FUTURE-DETERMINING within
// the turn -- the packed per-ordinal attack-trigger modes; FOLDED in Build() value-gated beside the Thunderkin pin)
// and two DECK CONSTANTS `deck_has_attack_choose_one` / `deck_life_inert` (stamped once in StampDeckTraits --
// nothing to fold). No hole fit after the Thunderkin / Soulstoke bools, so the three add a padded 8 bytes.
// +0 bytes (2026-11-21, Beasts D): Garruk's Harbinger's `scripted_combat_dig` (int16, FUTURE-DETERMINING within the
// turn -- the packed per-ordinal dig ranks; FOLDED in Build() value-gated beside the Gargaroth pin) and the DECK
// CONSTANT `deck_has_combat_damage_dig` both fit the padding Beasts C left, so the size is unchanged.
// +0 bytes (2026-11-22, Beasts G): `scripted_combat_dig` widened to int32 (its bits 16-30 carry Bloated Contaminator's
// PROLIFERATE ranks; still FOLDED value-gated, now as a uint32) and MOVED into the 6-byte hole after
// scripted_athreos_coin; the DECK CONSTANTS `deck_has_combat_proliferate` / `deck_poison_hit_bound` take its old bytes
// (nothing to fold). Opponent POISON is folded below (Player::poison_counters, exact) -- now a live win term.
// +8 bytes (2026-11-22, Beasts J): combat_resource_turn opens a restricted post-combat main
// only in its stamped turn. It is folded into the mid-turn sim key and dead at the clean boundary.
// +0 bytes (2026-11-24, Maze's End rank): `deck_spell_pip_colors` (uint8, the 3-byte hole after eot_attack_draw_n).
// Classification: a DECK CONSTANT stamped once in StampDeckTraits -- nothing to fold. It decides only which source a
// payment taps (MazesEndProvider::ManaSourceRank); the tapped sources are already folded.
// +0 bytes (2026-11-24, Maze's End rank tie-breaks): `deck_spell_major_color` (uint8, the next byte of the same hole).
// Same classification: a DECK CONSTANT stamped in StampDeckTraits, read only by that rank -- nothing to fold.
// +8 bytes (2026-11-25, Enchanted Evening / Sterling Grove): the DECK CONSTANT deck_has_enchantment_shroud (stamped
// once in the runner's deck-trait pass -- nothing to fold). No padding hole was left beside the Gargaroth bools.
// +8 bytes (2026-11-26, Zombies): two stamped deck constants for Blood Scrivener and Gravecrawler,
// and a post-entry Gravecrawler cast epoch. The epoch is a search continuation marker; equivalent
// physical game states remain equivalent for dominance, so only the size guard changes.
// +8 bytes (2026-11-28, control-scoring stage 2): GameState::ctrl_zt / ctrl_zt_mv, ctrl_inject's zero_toughness
// lock. Written only between turns by the real game's injection hook (like ctrl_tax_*), so constant inside every
// search tree: nothing to fold. 0 for every game without ctrl_inject.
// +40 bytes (2026-12-04, control-mode v5 Q5): GameState::ctrl_perms / ctrl_val_n / ctrl_val_tier / ctrl_val_num /
// ctrl_zt_src, our permanents as objects in a control replay. Written only by the real game's injection hook points
// (constant inside every search tree); the one derived reading (the lock's sources still on the battlefield) is a
// function of the battlefield, which Build() already folds. All 0 without ctrl_inject: nothing to fold.
// +24 bytes (2026-12-06, duel WP3 / R2-17): GameState::duel_leaves, HOW each duel projection left the battlefield this
// turn (sacrifice / SBA death / exile / bounce), read by the duel driver's Diff off the REAL state only. History, not
// position: two states differing only in it play identically, so it is not folded. Empty in every goldfish and control
// game (only projection numbers are recorded).
// +24 bytes (2026-12-08, duel WP7 / G9): GameState::duel_life, the life events touching the duel's other side this turn,
// recorded only into the duel driver's REAL state (g_duel_life_real) and read by its Diff. History, not position; empty
// in every search, goldfish and control state. Not folded.
// +8 bytes (2026-12-08, duel WP8 / R2-16): GameState::duel_opp_searched, the other side's "searched its library" bit,
// set by the duel Project and consumed (cleared) by the untap step before any search runs; false in every goldfish and
// control game. Not folded.
// +40 bytes (2026-12-22, duel suspended burn): target ranks, their consumed cursor, and alignment. Unconsumed
// ranks are future determining and folded in Build(); consumed ranks expire at this upkeep.
// +24 bytes (2026-12-24, W1-2): Player +8 (emblem_draw_life_loss, folded in Build(); see the Player tripwire) x 2,
// plus GameState::deck_has_attack_alone (a DECK CONSTANT, never folded): the bool run before m_provider starts 4 bytes
// past an 8-aligned offset (seven ints after dbl_cp) and was exactly full, so the eleventh bool pushes
// scripted_combat_dig 4 bytes out and m_provider's alignment costs +8. 1896 -> 1920 computed from the layout (the
// MSVC CI build reported only that 1896 was wrong); confirm on GCC at the local build.
// +16 bytes (W1-3): the two embedded Players each grew by named_recast_casts (above; folded per player).
// +8 bytes (2026-12-24, control-deck P11): GameState::all_cast_lock_mask / cant_attack_mask (core/CastLock.h), two
// uint8_t at the END of the struct (its tail is an 8-aligned uint64_t, so exactly +8). Turn-scoped legality: folded in
// Build() when nonzero. INTEGRATOR: sibling batches add fields too -- re-measure after merging, never add the deltas.
// P3 (2026-12-25, control decks): GameState::turn_player_locks, one byte of this-turn locks (Everybody Lives!), folded
// in Build() when nonzero. WRITTEN WITHOUT A BUILD: if it landed in padding the number below is unchanged; otherwise
// it moved by 8 -- the integrator measures and updates it.
// +24 bytes and any alignment (2026-12-24, control P5): GameState::flashback_grants, Snapcaster Mage's per-copy
// flashback grants. Cleared at every cleanup (and SimulateEndAndStartNextTurn), so EMPTY at every clean boundary
// Build() is called at: nothing to fold. (BuildSimKey folds live grants mid-turn.) Placed after an int, so exactly +24
// (1896 -> 1920) on MSVC and GCC alike.
// +0 bytes (2026-12-24, control decks P15 / P16): `deck_ctl_layers` and `deck_act_statics` (uint8 each) sit in the
// pad before scripted_attack_choose_mode. DECK CONSTANTS stamped from both lists (and ArmCrossSide) -- nothing to fold.
// +24 bytes (2026-12-25, P17 -- ESTIMATED, NOT MEASURED: the write-ahead batch was not compiled; the integrator
// measures with gdb ptype /o and corrects this number): GameState::scripted_doth_put_ext, a std::vector<uint8_t>
// beside scripted_suspend_burn_cursor. FUTURE-DETERMINING (the Defense of the Heart axis's ordinals past the
// fourth): FOLDED in Build() value-gated (non-empty only), so every existing deck keeps its exact key.
// +24 bytes (2026-12-25, P7 reanimation): GameState::aura_host_links (a std::vector<int> placed right after the vector
// athreos_coin_ids, so exactly +24 on GCC and MSVC). NOT folded: a function of the board at every clean boundary (see
// its GameState note). 1920 -> 1944 (computed, not built: confirm at the first compile; P5's flashback_grants is a
// second +24 on a sibling branch, so the integrated number is 1968).
// 2000 MEASURED (GCC 13) at the control-deck pre-merge's first compile (2026-12-25): every write-ahead branch's
// GameState members together (W1-2, W1-3, P11 masks, P3 turn_player_locks, P5 flashback_grants, P14 / P15 deck
// constants, P17 scripted_doth_put_ext, P7 aura_host_links, P18 / P19 / W1-5 additions). Each was classified on its
// own branch (folded or a deck constant); nothing new was introduced by the merge itself.
// +24 bytes (2026-12-25, control decks W3-LDF): GameState::duel_zone_ops, what this side's effects did to the other duel
// side's real hand this turn, recorded only into the duel driver's REAL state and read by its Diff (as duel_life).
// History, not position; empty in every search, goldfish and control state. Not folded. (duel_send_zones sits in
// existing padding.)
// +24 bytes (2026-12-25, W3-MODAL C8; hand-computed, not built: a std::vector after duel_leaves, both 8-aligned):
// GameState::duel_lent, this side's own permanents the other side controls (a steal), held off the battlefield by the
// duel driver's Apply / Project only. Constant inside every search tree (no search action reads or writes it; leave
// messages are applied between turns), empty in every goldfish and control game: nothing to fold.
// +48 bytes (W3-R3, duel exchange): GameState embeds two Players, each grown by `casting` (24). Not folded (above).
// +24 bytes (W3-HOLD, duel hold-vs-deploy H3): GameState::scripted_opp_reaction (std::vector<int>, beside
// scripted_combat_reflect), the crossing's opponent-turn reaction pin. FUTURE-DETERMINING while present (stamped just
// before a crossing, consumed by the duel hook inside it), FOLDED in Build() value-gated. WRITTEN UNCOMPILED: the
// integrator measures this number at the first compile (1944 + 24 if the vector packs beside the other one).
// +24 bytes (W3-HOLD H5): GameState::duel_fc_ctr (std::vector<int>, right after it), the line's counter counterfactual
// (the strikes of returned counters, duel/DuelChannel.h ForecastCounterAlts). GAME STATE of the line, FOLDED in Build()
// value-gated. WRITTEN UNCOMPILED: MEASURE at the first compile (1968 + 24 expected).
// PREMERGE-W3-SIZE: computed 2144 = measured 2000 + LDF duel_zone_ops (+24) + MODAL duel_lent (+24) + 2 x R3 Player::casting (+48) + HOLD scripted_opp_reaction (+24) + HOLD duel_fc_ctr (std::vector<int> right after it, +24). MEASURE at first compile.
// +0 bytes (2026-12-25, P1b / P18 no-greedy closures): GameState::scripted_trigger_ext (int32), the trigger-pin
// extension (destroy ordinals 1..4, Monument cleanup ranks). FUTURE-DETERMINING: FOLDED in Build() value-gated. Placed
// in the tail word the two P11 masks open (masks at +0/+1, the int32 at +4), so the size should not move.
// PREMERGE-INT: scripted_trigger_ext lands in existing padding (+0 expected); 2144 stays the W3 computed value -- MEASURE.
// P26 (2026-12-25, write-ahead, NOT MEASURED): GameState::doth_opp_upkeep_ord (a uint8 after scripted_doth_put_ext;
// +0 or +8 depending on the pad there -- the integrator measures with gdb ptype /o and corrects the number below).
// FUTURE-DETERMINING within the crossing (nonzero only between the opponent's upkeep and our next upkeep): FOLDED in
// Build() value-gated, so every existing deck keeps its exact key.
// PREMERGE-INT: doth_opp_upkeep_ord (P26) +0 or +8 on top of the W3 2144 -- MEASURE.
// 2000 -> 2016 (2026-12-25, P24 -- COMPUTED, NOT MEASURED): the two embedded Players grew by 8 each (above);
// GameState::turn_player_locks2 sits in the 1-byte hole after turn_player_locks (+0). Folded in Build() when nonzero.
// PREMERGE-INT (integrator #2): W3 2144 + P24 2 x Player +8 = 2160 COMPUTED -- MEASURE.
// P27 (control batch 5): +20 bytes, GameState::scripted_exchange_entrant + scripted_exchange_targets (int32 + 4 x int32,
// after scripted_upkeep_land_search), FOLDED value-gated above and in the sim keys. COMPUTED, NOT BUILT: 2000 + 20 = 2020,
// rounded to the struct's 8-byte alignment = 2024 if no hole absorbs it. INTEGRATOR: confirm at the first compile.
// PREMERGE-INT (integrator #2): 2160 + P27 +20 (-> +24 at 8-byte alignment) = 2184 COMPUTED -- MEASURE.
// +24 bytes (2026-12-25, P21 -- COMPUTED, NOT BUILT: confirm at the first compile): GameState::scripted_upkeep_plan, a
// std::vector<uint8_t> right after the vector scripted_doth_put_ext (so exactly +24 on GCC and MSVC). FUTURE-DETERMINING
// (the own-upkeep window's ordinals 1..): FOLDED in Build() value-gated (non-empty only), beside scripted_upkeep_tutor.
// PREMERGE-INT (integrator #2): 2184 + P21 +24 = 2208 COMPUTED (P26's uint8 now follows the P21 vector) -- MEASURE.
// +24 bytes (2026-12-25, W1-7 S5 Norin the Wary): GameState::delayed_bf_returns, a std::vector<int> placed right after the
// vector aura_host_links, so exactly +24 on GCC and MSVC: 2000 -> 2024 (computed, not built: confirm at the first compile;
// sibling write-ahead branches of batch 5 may add their own fields). FUTURE-DETERMINING: folded value-gated in Build().
// PREMERGE-INT (integrator #2): 2208 + W1-7 Norin +24 = 2232 COMPUTED -- MEASURE.
// MEASURED at the integration build (wip/ctl-integrated, GCC, 2026-12-25): the computed value holds.
// +24 bytes (2026-12-25, P27-X gap 1 -- COMPUTED, NOT BUILT: confirm at the first compile): GameState::scripted_exchange_tail,
// a std::vector<int32_t> right after the vector duel_fc_ctr (so exactly +24 on GCC and MSVC): 2232 -> 2256.
// FUTURE-DETERMINING: folded value-gated in Build(), beside scripted_combat_reflect.
// +8 bytes (2026-12-31, S10FIX FORECAST item 4): GameState::duel_fc_src, a std::int16_t right after the vector duel_fc_ctr
// and before the vector scripted_exchange_tail (2 bytes + 6 of padding on GCC and MSVC): 2256 -> 2264. MEASURED with
// g++ -fsyntax-only (GCC); placing it after duel_fc_hex measures the same. FUTURE-DETERMINING: folded value-gated (only
// when not -1) beside duel_fc_ctr in Build() and in TurnSolver's four key builders.
// +0 bytes (2027-01-02, Dragonstorm stage 2 S1): GameState::duel_exch_casts_this_turn, a std::int16_t right after duel_fc_src
// in its padding (MEASURE at the integration build). Folded value-gated (only when nonzero) beside duel_fc_src.
static_assert(sizeof(GameState) == 2264,   // control-injection lock bytes (Zombies marker and deck constants before)
// Thunderkin's attack pin is future determining and folded in Build(); its deck gate is constant.
              "GameState changed size -- fold any new field into dominance::Build() (see the "
              "MAINTENANCE HAZARD note at the top of Dominance.h) before updating this number.");

namespace dominance
{

// 64-bit mix used for every exact-match fold. Not a security hash: it only has to separate
// distinct field tuples, and a collision here would merge two states -- so it is a full
// avalanching mix rather than a cheap xor-sum.
inline std::uint64_t Mix(std::uint64_t a, std::uint64_t b)
{
    a ^= b + 0x9E3779B97F4A7C15ull + (a << 6) + (a >> 2);
    a ^= a >> 30; a *= 0xBF58476D1CE4E5B9ull;
    a ^= a >> 27; a *= 0x94D049BB133111EBull;
    a ^= a >> 31;
    return a;
}

// --- learned-model zone readers ---------------------------------------------------------------
// The graveyard/exile axes cannot be settled from the decklist alone: ExtractMidGameFeatures feeds
// GraveyardSize and ExileSize into the learned eval / value models, and UseValueModel() is adopted
// default-ON, so an attached model that BRANCHES on either feature makes that zone future-
// determining for a deck whose cards never touch it.
//
// "Branches on" is exactly checkable, and it is per-model rather than per-deck-name: a GBDT reads a
// feature only where some tree SPLITS on it (or a linear coef is nonzero). Measured across the
// twelve shipped sidecars, seven split on graveyard_size (antilife, dragonstorm, fivecolour, hinata,
// mirrorwing, burn, th) and five do not (auras, creature_giving, goblins, knights, slivers); NONE
// splits on exile_size. So this check is what lets goblins keep the graveyard-ignored reach while
// hinata correctly does not.
//
// The mask is computed ONCE where the models are attached and carried on GameState
// (m_model_feat_mask); see that field for why it is stamped rather than memoised on the pointers.
inline std::uint64_t ModelFeatureMask(const MidGameEvaluator* m)
{
    if (m == nullptr) { return 0; }
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < m->coefs.size() && i < 64; ++i)
    { if (m->coefs[i] != 0) { bits |= (1ull << i); } }
    for (const std::vector<MidGameTreeNode>& t : m->trees)
    {
        for (const MidGameTreeNode& n : t)
        { if (n.feature >= 0 && n.feature < 64) { bits |= (1ull << n.feature); } }
    }
    return bits;
}

// Does either attached model branch on `f`? Both are counted whenever attached, without consulting
// UseValueModel()/UseLearnedEval(): the conservative reading costs only reach, and the value leaf is
// default-ON anyway.
inline bool ModelReadsFeature(const GameState& s, MidGameFeature f)
{
    const int i = static_cast<int>(f);
    return i >= 0 && i < 64 && ((s.m_model_feat_mask >> i) & 1ull) != 0;
}

// A permanent's directional axes, NORMALISED so that BIGGER always dominates: a FewerDominates
// axis is stored negated. That normalisation is what lets domination be a plain componentwise
// `>=` and lets the group matcher below sort. EqualRequired axes are NOT here -- they are folded
// into DomPerm::match instead, which is the same statement expressed as an exact-match field.
using DomVec = std::array<std::int32_t, static_cast<std::size_t>(DomAxis::_Count) + 2>;
// The two trailing slots beyond DomAxis are engine-owned (never provider-overridable) because
// they are monotone under the rules themselves rather than per deck:
constexpr std::size_t kVecTapped = static_cast<std::size_t>(DomAxis::_Count);      // untapped dominates
constexpr std::size_t kVecSick   = static_cast<std::size_t>(DomAxis::_Count) + 1;  // not-sick dominates

struct DomPerm
{
    std::uint64_t match = 0;   // every exact-match field of this permanent, folded
    DomVec        v{};         // normalised directional axes (bigger dominates)
};

// True if `a` dominates-or-equals `b` on every normalised axis.
inline bool VecCovers(const DomVec& a, const DomVec& b)
{
    for (std::size_t i = 0; i < a.size(); ++i) { if (a[i] < b[i]) { return false; } }
    return true;
}

// One (match-key) group of permanents: the members are interchangeable apart from their axes.
struct DomGroup
{
    std::uint64_t       match = 0;
    std::vector<DomVec> members;   // sorted ascending, so the matcher can align tops
};

// A comparable snapshot of one end-of-turn state.
struct DomSnap
{
    // False when the state is NOT at a clean end-of-turn boundary, or carries something this
    // comparator refuses to reason about. Such a snapshot compares with NOTHING -- not even
    // itself -- so an unsupported state can never be pruned and can never prune another.
    bool comparable = false;

    // Caller-supplied identity key (the canon sim key). Used ONLY by the census's "identical"
    // bucket, for continuity with the first pricing; the dominance relation never reads it.
    std::uint64_t ident_h1 = 0, ident_h2 = 0;

    std::uint64_t exact = 0;   // every exact-match scalar / zone, folded into one value

    // The rollout win turn this state actually scored, filled in by the caller AFTER the rollout.
    // Census diagnostics only (the `harm` counter): -1 = not yet scored.
    int win_turn = -1;

    int life_self = 0;         // MORE dominates
    int life_opp  = 0;         // FEWER dominates

    std::vector<std::uint64_t> hand;    // sorted; SUPERSET dominates (holding a card is optional)
    std::vector<DomGroup>      ours;    // our battlefield, grouped by match key
    std::vector<DomGroup>      theirs;  // opponent's battlefield, grouped by match key
    DomDir                     opp_dir = DomDir::EqualRequired;   // how `theirs` compares
};

// --- group matching -------------------------------------------------------------------------
//
// Within one match group the members differ only in their directional axes, so "A's group covers
// B's group" is an injective assignment of each B member to a distinct dominating A member -- a
// bipartite matching under a partial order. The matcher below is GREEDY over both sides sorted
// ascending, aligned at the top: it can only FAIL to find an assignment that exists, never invent
// one, so it under-reports dominance and stays sound. On a single directional axis (the realistic
// case -- two Sandstone Needles at different depletion counts) sorted-aligned greedy is exact.
inline bool GroupCovers(const std::vector<DomVec>& a, const std::vector<DomVec>& b)
{
    if (a.size() < b.size()) { return false; }
    const std::size_t off = a.size() - b.size();   // align B against A's largest |B| members
    for (std::size_t i = 0; i < b.size(); ++i)
    {
        if (!VecCovers(a[i + off], b[i])) { return false; }
    }
    return true;
}

// Does side `a` cover side `b` under `dir`? MoreDominates: a superset (per group, per axis).
// FewerDominates: the mirror. EqualRequired: exact multiset equality.
inline bool SideCovers(const std::vector<DomGroup>& a, const std::vector<DomGroup>& b, DomDir dir)
{
    if (dir == DomDir::FewerDominates) { return SideCovers(b, a, DomDir::MoreDominates); }
    if (dir == DomDir::EqualRequired)
    {
        if (a.size() != b.size()) { return false; }
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            if (a[i].match != b[i].match || a[i].members != b[i].members) { return false; }
        }
        return true;
    }
    // MoreDominates: every group of b must be covered by the same-keyed group of a. Extra groups
    // in a are fine -- that is what "more" means. Both are sorted by match key.
    std::size_t i = 0;
    for (const DomGroup& gb : b)
    {
        while (i < a.size() && a[i].match < gb.match) { ++i; }
        if (i >= a.size() || a[i].match != gb.match)              { return false; }
        if (!GroupCovers(a[i].members, gb.members))               { return false; }
        ++i;
    }
    return true;
}

// Does A dominate-or-equal B? Mutual coverage means the two states are equivalent for our
// purposes; A-covers-B without the reverse is strict dominance.
inline bool Covers(const DomSnap& A, const DomSnap& B)
{
    if (!A.comparable || !B.comparable) { return false; }
    if (A.exact != B.exact)             { return false; }
    if (A.life_self < B.life_self)      { return false; }
    if (A.life_opp  > B.life_opp)       { return false; }

    // Hand: B's multiset must be contained in A's (both sorted). A card in hand is never a
    // liability in a goldfish -- it is an option we may decline -- so a superset dominates. This
    // is also what makes a WASTED cast prunable: the line that held the spell is a superset of
    // the line that cast it for no board change.
    {
        std::size_t i = 0;
        for (std::uint64_t h : B.hand)
        {
            while (i < A.hand.size() && A.hand[i] < h) { ++i; }
            if (i >= A.hand.size() || A.hand[i] != h)  { return false; }
            ++i;
        }
    }

    if (!SideCovers(A.ours, B.ours, DomDir::MoreDominates)) { return false; }
    if (!SideCovers(A.theirs, B.theirs, A.opp_dir))         { return false; }
    return true;
}

// --- snapshot construction ------------------------------------------------------------------

// Is the state at a CLEAN end-of-turn boundary? The doc's hard rule: dominance cannot be soundly
// judged mid-turn, because every monotonicity argument here assumes the ephemeral state has washed
// out. Enforced, not assumed -- these must all hold at the post-SimulateEndAndStartNextTurn point,
// and the one that realistically can NOT is floating mana (an echo cost paid off a lumpy source
// leaves float behind when UpkeepFloatClearEnabled is off), which is exactly why it is checked.
inline bool AtCleanBoundary(const GameState& s)
{
    if (!s.stack.empty())                     { return false; }
    if (s.floating_mana.Total() > 0)          { return false; }
    if (s.floating_creature_mana.Total() > 0) { return false; }   // creature-only float: same class
    if (s.floating_bigspell_mana.Total() > 0) { return false; }   // big-spell-only float (Troyan): same class
    // NOTE the line that is NOT here: `spells_cast_this_turn != 0`. It was an assertion at first
    // and cost dragonstorm 26.5% of its siblings, because CastOffSuspend counts a Lotus Bloom
    // arriving at THIS upkeep as a cast (CR 702.62e) -- so storm is legitimately 1 at a perfectly
    // clean boundary. The distinction this function draws is therefore: an assertion covers state
    // that must have WASHED OUT for the monotonicity argument to hold at all (the stack, floats,
    // until-EOT permanent state); a turn-scoped COUNTER that is legitimately nonzero is an
    // exact-match field instead (see Build), which still compares two siblings that share it.
    for (const Permanent& p : s.battlefield)
    {
        // Until-end-of-turn state that cleanup is supposed to have cleared. If any survives, the
        // state is not where we think it is and no comparison is safe.
        if (p.damage != 0 || p.pending_death_trigger != 0)          { return false; }
        if (p.temp_power_bonus != 0 || p.temp_tough_bonus != 0)     { return false; }
        if (p.temp_haste || p.is_animated || p.exile_at_end
            || p.sac_at_end_step || p.destroy_at_end_if_attacked
            || p.return_at_end_step || p.unearthed || p.temp_base_set
            || p.RegenShields() != 0   // P9: a regeneration shield (until end of turn)
            || p.cant_regen_this_turn   // P9 (nogreedy): Jaya's "can't be regenerated this turn"
            || p.maze_shield_eot   // W3-OFF: Maze of Ith's until-EOT prevention
            || p.temp_deathtouch) { return false; }   // Gorgons: Reaper of the Wilds' until-EOT deathtouch
        if (p.must_block_source != 0) { return false; }   // Gorgons: Sisters' until-EOT blocking requirement
        if (p.temp_lifelink)                                        { return false; }   // Heliod until-EOT grant
        if (p.temp_double_strike)                                   { return false; }   // Valiant Knight until-EOT grant
        if (p.temp_vigilance)                                       { return false; }   // End-Raze Forerunners until-EOT grant
        if (p.coated_artifact_eot)                                  { return false; }   // P15 Liquimetal until-EOT grant
        if (p.temp_evasion != 0)                                    { return false; }   // ctrl_block until-EOT evasion
        if (p.temp_hexproof)                                        { return false; }   // P3 Everybody Lives! grant
        if (p.TempHexproofFromMask() != 0)                          { return false; }   // P24 Veil of Summer grant
        if (p.temp_indestructible)                                  { return false; }   // Boros Charm until-EOT grant
        if (p.etb_tap_pending)                                      { return false; }   // Colossification deferral (mid-turn only)
        if (p.marked_for_destruction)                               { return false; }
        if (p.mana_tap_mark != 0)                                   { return false; }   // Prevent Damage: an unflushed tap trigger
    }
    return true;
}

// Build the comparable snapshot. `ident_h1/h2` is the caller's canon sim key (census bucket only).
inline DomSnap Build(const GameState& s, const DecisionProvider& prov,
                     std::uint64_t ident_h1 = 0, std::uint64_t ident_h2 = 0)
{
    ++combatpin::t_reads;   // folds the combat pins (GameState.h, COMBAT-PIN READ WITNESS)
    DomSnap n;
    n.ident_h1 = ident_h1;
    n.ident_h2 = ident_h2;
    if (!AtCleanBoundary(s)) { return n; }   // comparable stays false

    const int me  = s.active_player_index;
    const int opp = 1 - me;

    // Resolve the deck's axis directions once per snapshot (a switch per axis, not per permanent).
    std::array<DomDir, static_cast<std::size_t>(DomAxis::_Count)> dir{};
    for (std::size_t i = 0; i < dir.size(); ++i)
    {
        dir[i] = prov.DominanceAxisDirection(static_cast<DomAxis>(i));
    }
    n.opp_dir = prov.DominanceOpponentBoard();

    // ---- exact-match scalars and zones -------------------------------------------------------
    std::uint64_t e = 0x0D0117ull;
    auto fold = [&e](std::uint64_t v) { e = Mix(e, v); };

    fold(static_cast<std::uint64_t>(s.turn_number));
    // EXTRA TURNS: pending / taken / in_extra_turn are exact-match (more pending is never worse, but the
    // simple sound choice is equality). Value-gated: every deck without an extra-turn card keeps its key.
    if (s.pending_extra_turns != 0 || s.extra_turns_taken != 0
        || s.pending_opponent_extra_turns != 0)
    {
        fold(0xE77E000ull + static_cast<std::uint64_t>(s.pending_extra_turns) * 0x10000ull
             + static_cast<std::uint64_t>(s.extra_turns_taken) * 2ull + (s.in_extra_turn ? 1u : 0u));
        fold(s.pending_opponent_extra_turns);
        for (std::uint8_t target : s.extra_turn_order) { fold(target + 1u); }
    }
    // FREE TURNS (MTG_FREE_TURNS): exact-match, value-gated (0 / false for every game with the flag off).
    if (s.free_turns_taken != 0 || s.in_free_turn)
    { fold(0xF8EE000ull + static_cast<std::uint64_t>(s.free_turns_taken) * 2ull + (s.in_free_turn ? 1u : 0u)); }
    if (s.annihilator_lock_veto) { fold(0xA1F8EE1ull); }   // MTG_FREE_TURN_ANNIHILATOR_FAIR: value-gated
    if (s.discard_lock_veto) { fold(0xD15CF8EEull); }      // P20 discard fairness veto (USER Q6): value-gated
    fold(static_cast<std::uint64_t>(s.active_player_index));
    fold(static_cast<std::uint64_t>(s.priority_player_index));
    fold(static_cast<std::uint64_t>(s.phase));
    fold(static_cast<std::uint64_t>(s.step));
    fold(static_cast<std::uint64_t>(s.consecutive_passes));
    fold(s.player_lost_on_draw ? 1u : 0u);
    // Deck-out is terminal, so two states differing here are not comparable. Guarded on the deck
    // having an opponent library at all: an unconditional fold would shift every key for every
    // deck and give up byte-identity to record a field that is permanently false for them.
    if (s.opponent_library_dealt) { fold(s.opponent_decked ? 0xD3CDull : 0xD3CEull); }
    // Alternate win by effect (Maze's End) is terminal: a won state never merges with an unwon one.
    // Value-gated (folds only when set), so every deck that cannot set it keeps its keys.
    if (s.won_by_effect) { fold(0xA17E1Dull); }
    if (s.opponent_searched_library_this_turn) { fold(0xA8C41Eull); }
    if (s.hedron_mill_trigger_ordinal != 0)
    { fold(0x4844524Eull + s.hedron_mill_trigger_ordinal); }
    // Infinite-life marker (Melira Pod): a proven loop is a real state difference (it feeds the
    // no-win tiebreak), so states differing on it -- or on WHEN it was proven -- must not merge.
    // Only ever stamped in a deck that runs the loop, so this fold is byte-identical elsewhere.
    if (s.inf_life_turn >= 0) { fold(0x1F1F1Full + static_cast<std::uint64_t>(s.inf_life_turn)); }
    // DAY / NIGHT (CR 726, Brutal Cathar): future-determining game designation (which face every
    // daybound permanent shows, and whether a transform trigger fires). Exact-match; nonzero-gated,
    // so every deck that never runs a daybound card keeps its exact prior key.
    if (s.day_night != 0) { fold(0xDA1A00ull + static_cast<std::uint64_t>(s.day_night)); }
    // COMBAT HAND ARRIVALS (Adaptive Omnitool's attack dig): the restricted second main's admitted
    // option set. Two states with the IDENTICAL hand differ here when one dug the card in combat and
    // the other has held it since main 1 -- and only the first may cast it post-combat -- so they are
    // not interchangeable and must not fold together. Deck-gated, nonzero-gated and turn-gated, so
    // every other deck and every non-dig turn keeps its exact prior key. XOR so trigger order, which
    // is not a property of the position, cannot split two equivalent states.
    if (s.deck_has_attack_dig_hand && s.combat_hand[0] != 0
        && s.combat_hand_turn == static_cast<std::int16_t>(s.TurnSeq()))
    {
        std::uint64_t mix = 0xD16A100ull;
        for (std::uint8_t slot : s.combat_hand)
        { if (slot != 0) { mix ^= 0x9E3779B97F4A7C15ull * static_cast<std::uint64_t>(slot); } }
        fold(mix);
    }
    fold(s.on_the_play ? 1u : 0u);
    fold(s.opponent_lost_life_this_turn ? 1u : 0u);
    if (s.players_cant_gain_life_this_turn) { fold(0x5C011u); }
    // P3: Everybody Lives!'s this-turn locks (can't lose life / lose / win, player hexproof). Only when set.
    if (s.turn_player_locks != 0) { fold(0x5C0140u + static_cast<std::uint64_t>(s.turn_player_locks)); }
    if (s.turn_player_locks2 != 0) { fold(0x5C0240u + static_cast<std::uint64_t>(s.turn_player_locks2)); }   // P24
    // Screaming Nemesis's rest-of-game lock: monotone and future-determining (one state can gain life
    // for the rest of the game, the other cannot). Folded only when set -> byte-identical elsewhere.
    if (s.cant_gain_life_rest_of_game_mask != 0)
    { fold(0x5C0130u + static_cast<std::uint64_t>(s.cant_gain_life_rest_of_game_mask)); }
    if (s.damage_cant_be_prevented_this_turn) { fold(0x5C012u); }
    if (s.deck_tracks_noncombat_damage)
    {
        fold(0x1C1DE); fold(s.noncombat_damage_received_this_turn[0]);
        fold(s.noncombat_damage_received_this_turn[1]);
        for (const auto& e : s.pending_incinerator_damage)
        { fold(e.source.m_number); fold(e.source.m_name_hash); fold(e.controller); fold(e.damaged_player); fold(e.amount); }
        fold(s.noncombat_trigger_depth);
    }

    fold(static_cast<std::uint64_t>(s.vial_target_mv));
    fold(s.deck_feeds_combat ? 1u : 0u);
    fold(s.search_count);
    if (s.opponent_search_count != 0) { fold(0x0990ull ^ s.opponent_search_count); }
    // 2HG's land-only second head: nothing we do reaches its zones, so its sizes, shuffle ordinal and
    // hand (the next land it plays) determine its future.
    if (s.opponent2_slot != 0xFF)
    {
        fold(0x2EAD0000ull ^ (static_cast<std::uint64_t>(s.opponent2_library.size()) << 8)
             ^ s.opponent2_search_count);
        for (const Card& c : s.opponent2_hand) { fold(static_cast<std::uint64_t>(c.m_number)); }
    }
    // Turn-scoped counters that are legitimately nonzero at a clean boundary (see AtCleanBoundary):
    // storm from a Lotus Bloom arriving off suspend, and the per-turn pins. Exact-match rather than
    // asserted, so two siblings sharing the same value still compare.
    fold(static_cast<std::uint64_t>(s.spells_cast_this_turn));
    // MV-cast accumulator (CFT damage clause): turn-scoped like its pair above; deck-gated on a
    // reader existing, same rationale as the opponent_library_dealt guard (an unconditional fold
    // would shift every key for every deck to record a field permanently unread for them).
    if (s.deck_reads_mv_cast) { fold(static_cast<std::uint64_t>(s.mv_cast_this_turn)); }
    fold(static_cast<std::uint64_t>(s.casts_remaining_this_turn));
    // P11 THE CAST LOCK (core/CastLock.h): which players can't cast spells / declare attackers for the rest of the
    // turn -- two states differing only here offer different actions. Folded only when nonzero, so every game without
    // a lock card keeps its exact prior key.
    if (s.all_cast_lock_mask != 0 || s.cant_attack_mask != 0)
    {
        fold(0xCA571Cull + (static_cast<std::uint64_t>(s.all_cast_lock_mask) << 8)
             + static_cast<std::uint64_t>(s.cant_attack_mask));
    }
    // E18: Ranger-Captain of Eos's noncreature lock (duel only) changes what is legal exactly as the masks above do.
    if (s.noncreature_cast_lock) { fold(0xCA571C5ull); }
    fold(static_cast<std::uint64_t>(s.free_casts_available));
    fold(static_cast<std::uint64_t>(s.scripted_cheat_choice));
    fold(static_cast<std::uint64_t>(s.scripted_discard_choice));
    // Surtland Flinger's searched victim pin: written during the turn's apply, consumed in the
    // declare-attackers step of that same turn, so it is future-determining exactly like the
    // cheat pin above and must fold (the key is fail-closed by declaration).
    fold(static_cast<std::uint64_t>(s.scripted_fling_victim));
    // Tectonic Giant's searched mode pin -- same future-determining classification.
    fold(static_cast<std::uint64_t>(s.scripted_tectonic_mode));
    // Tectonic Giant's mode-B keep pin -- same future-determining classification as the mode.
    // Folded VALUE-GATED (the scripted_saga_target precedent below), not unconditionally: the
    // value is -1 in every deck that runs no modal attack trigger, so gating keeps every one of
    // them byte-for-byte identical BY CONSTRUCTION rather than leaving it to be discovered by a
    // regression sweep. The +1 keeps a pinned keep index 0 distinguishable from "no pin".
    if (s.scripted_tectonic_keep >= 0)
    { fold(static_cast<std::uint64_t>(s.scripted_tectonic_keep) + 1u); }
    // Bruna's gather-subset pin and Arcanum Wings' combat-swap pin: the same FUTURE-DETERMINING
    // classification as the Tectonic pins, folded VALUE-GATED so every deck without either card
    // keeps its exact key.
    if (s.scripted_bruna_gather >= 0)
    { fold(0xB2C0ull + static_cast<std::uint64_t>(s.scripted_bruna_gather)); }
    if (s.scripted_combat_aura_swap >= 0)
    { fold(0xA5A0000ull + static_cast<std::uint64_t>(s.scripted_combat_aura_swap)); }
    if (s.scripted_combat_aura_swap_in >= 0)   // human-play deferred swap's fixed Aura (value-gated)
    { fold(0xA5B0000ull + static_cast<std::uint64_t>(s.scripted_combat_aura_swap_in)); }
    // The doubler-after-exalted run (MTG_DOUBLER_AFTER_EXALTED): the same future-determining class as the
    // combat pins, value-gated (-1 = no live run).
    if (const long long dk = s.DoublerDeferKey(); dk != -1)
    { fold(0xD0B1E50000ull ^ (static_cast<std::uint64_t>(dk) << 5)); }
    // Raubahn's attack-attach pin: the same FUTURE-DETERMINING class as the Bruna pin, value-gated.
    if (s.scripted_attack_attach >= 0)
    { fold(0xA77A0000ull + static_cast<std::uint64_t>(s.scripted_attack_attach)); }
    // Thunderkin Awakener's packed attack-return ranks: the same FUTURE-DETERMINING class, value-gated.
    if (s.scripted_attack_reanimate >= 0)
    { fold(0x7A4E1C00000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.scripted_attack_reanimate))); }
    // Elder Gargaroth's packed attack-trigger modes: the same FUTURE-DETERMINING class, value-gated.
    if (s.scripted_attack_choose_mode >= 0)
    { fold(0x6A26C00000000ull + static_cast<std::uint64_t>(static_cast<std::uint16_t>(s.scripted_attack_choose_mode))); }
    // W1-7 Cityscape Leveler's packed attack-target ranks: the same FUTURE-DETERMINING class, value-gated.
    if (s.scripted_attack_destroy >= 0)
    { fold(0x1E7E1D00000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.scripted_attack_destroy))); }
    // Garruk's Harbinger's packed combat-dig ranks: the same FUTURE-DETERMINING class, value-gated.
    if (s.scripted_combat_dig >= 0)
    { fold(0xC0D16A0000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.scripted_combat_dig))); }
    // The trigger-pin extension (P1b destroy ordinals 1..4, P18 Monument cleanup ranks): the same FUTURE-DETERMINING
    // class, value-gated (-1 for every deck without those cards), own domain tag.
    if (s.scripted_trigger_ext >= 0)
    { fold(0x7E1C0E0000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.scripted_trigger_ext))); }
    // scripted_vial_charge is LIVE across the end-of-turn boundary by design (set during the
    // turn's apply, consumed at the NEXT turn's upkeep -- see its GameState note), so a pending
    // searched charge is future-determining and must fold exact-match like its sibling pins.
    fold(static_cast<std::uint64_t>(s.scripted_vial_charge));
    // scripted_saga_target: same classification, same reason -- set during a turn's apply and read
    // at the NEXT turn's draw step (AdvanceSagas), so a pending searched chapter target is
    // future-determining across exactly this boundary. Folded value-gated rather than
    // unconditionally so every deck without a Saga keeps its existing keys byte-for-byte; the +1
    // keeps a pinned rank 0 distinguishable from "no pin".
    if (s.scripted_saga_target >= 0)
    { fold(static_cast<std::uint64_t>(s.scripted_saga_target) + 1u); }
    // P27 (Confusion in the Ranks): the cast's searched exchange targets wait in the state, keyed on the entrant, until
    // its entry consumes them -- future-determining while set. Value-gated (0 in every game without the card), own tag.
    if (s.scripted_exchange_entrant != 0)
    {
        fold(0xE7C4E7C4E7ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.scripted_exchange_entrant)));
        for (const std::int32_t t : s.scripted_exchange_targets) { fold(static_cast<std::uint64_t>(static_cast<std::uint32_t>(t)) + 1u); }
    }
    // Summon: Leviathan's live until-end-of-turn attack-draw instances (GameState::eot_attack_draw_n): set at the
    // draw step, read at declare-attackers -- future-determining within the turn. Value-gated with its own tag so
    // every deck without the card keeps its exact key.
    if (s.eot_attack_draw_n != 0)
    { fold(0xE07D4A00ull + static_cast<std::uint64_t>(s.eot_attack_draw_n)); }
    // Abiding Grace's packed end-step pin: FUTURE-DETERMINING (set during the turn's apply, consumed at
    // THIS turn's end step), value-gated with its own domain tag so every deck without the card keeps
    // its exact key.
    if (s.scripted_grace_choice >= 0)
    { fold(0x6EACE0000ull + static_cast<std::uint64_t>(s.scripted_grace_choice)); }
    if (s.scripted_athreos_coin >= 0)
    { fold(0xA7E05C010000ull + static_cast<std::uint64_t>(s.scripted_athreos_coin)); }
    for (int id : s.athreos_coin_ids)
    { fold(0xA7E05C020000ull + static_cast<std::uint64_t>(id)); }
    // W1-7 S5: Norin's pending battlefield returns (FUTURE-DETERMINING; empty for every deck without the card).
    for (int code : s.delayed_bf_returns)
    { fold(0xD1BF0E7000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(code))); }
    // CARDS4 Jaya -2's this-turn attack mark (value-gated: 0 for every deck without the card).
    if (s.jaya_attack_mark != 0)
    { fold(0x1A7A2000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.jaya_attack_mark))); }
    // Emeria's packed next-upkeep pin: FUTURE-DETERMINING across the turn boundary (set during the turn's
    // apply, consumed at the NEXT upkeep), value-gated with its own domain tag so every deck without the
    // card keeps its exact key.
    if (s.scripted_upkeep_gy_reanimate >= 0)
    { fold(0xE3E41A0000ull + static_cast<std::uint64_t>(s.scripted_upkeep_gy_reanimate)); }
    // Shadowborn INT-2: the packed demon-trigger pin (end step + NEXT upkeep -- FUTURE-DETERMINING across
    // the turn boundary) and the MORBID flag (Reaper's end-step intervening if), each value-gated / deck-
    // gated with its own domain tag so every deck without the cards keeps its exact key.
    if (s.scripted_demon_trigger >= 0)
    { fold(0xDE404E0000ull + static_cast<std::uint64_t>(s.scripted_demon_trigger)); }
    if (s.deck_has_morbid && s.creature_died_this_turn) { fold(0x40B1D0000ull); }
    if (s.deck_has_revolt && s.permanent_left_under_control_this_turn) { fold(0xFA7A10000ull); }
    // Needle Drop's legal-target state: FUTURE-DETERMINING within the turn, deck-gated, folded when TRUE.
    if (s.deck_reads_damage_dealt)
    {
        if (s.player_dealt_damage_this_turn[0]) { fold(0xDA3D00000ull); }
        if (s.player_dealt_damage_this_turn[1]) { fold(0xDA3D10000ull); }
        // ...and the NONCOMBAT bit (GameState::kDealtNoncombatDamage): a provider's main-2 rule reads it (1 Drop
        // Burn), so it is future-determining within the turn. Only ever set while deck_m2_tracks_noncombat, so
        // every other deck and arm keeps its exact key.
        if (s.player_dealt_damage_this_turn[0] & GameState::kDealtNoncombatDamage) { fold(0xDA3D20000ull); }
        if (s.player_dealt_damage_this_turn[1] & GameState::kDealtNoncombatDamage) { fold(0xDA3D30000ull); }
    }
    // Kami of False Hope's prevention: FUTURE-DETERMINING within the turn (a prevented combat deals
    // nothing), so a "sacked Kami" board must not merge with an otherwise identical one (a Lurrus
    // recast or a Grace return can rebuild the same permanents). Folded only when TRUE.
    if (s.combat_damage_prevented_this_turn) { fold(0xFA15E40000ull); }
    // LAND SEARCH pins (core/LandSearch.h): Primeval Titan's attack-trigger pick (consumed at this
    // turn's declare-attackers) and Search for Tomorrow's off-suspend pick (consumed at the NEXT
    // upkeep -- live across exactly this boundary, the scripted_vial_charge class). Both
    // FUTURE-DETERMINING; folded VALUE-GATED (-1 in every deck without either card), with distinct
    // domain tags so the two can never alias each other or a sibling pin.
    if (s.scripted_attack_land_search >= 0)
    { fold(0x1A5D0000000ull + static_cast<std::uint64_t>(s.scripted_attack_land_search)); }
    if (s.scripted_upkeep_land_search >= 0)
    { fold(0x1A5E0000000ull + static_cast<std::uint64_t>(s.scripted_upkeep_land_search)); }
    if (s.scripted_combat_land_search_crack >= 0)
    { fold(0x1A5F0000000ull + static_cast<std::uint64_t>(s.scripted_combat_land_search_crack)); }
    // The combat landfall-target rank (Phylath's targets for the lands this combat puts): the same
    // future-determining class as the crack mask, value-gated, its own domain tag.
    if (s.scripted_combat_landfall_target >= 0)
    { fold(0x1A60000000ull + static_cast<std::uint64_t>(s.scripted_combat_landfall_target)); }
    // The searched banked-hold rank (MTG_FB_HOLD_SEARCHED): the same future-determining class (set by
    // the main-1 plan, read at THIS turn's combat pump), value-gated, its own domain tag.
    if (s.scripted_fb_hold >= 0)
    { fold(0xFB40000000ull + static_cast<std::uint64_t>(s.scripted_fb_hold)); }
    // Bloodline Keeper's in-combat transform mask (Vampires B): the same class, its own domain tag.
    if (s.scripted_combat_transform >= 0)
    { fold(0x1A61000000ull + static_cast<std::uint64_t>(s.scripted_combat_transform)); }
    if (s.scripted_militia_pride_pay >= 0)
    { fold(0x1A62000000ull + static_cast<std::uint64_t>(s.scripted_militia_pride_pay)); }
    if (s.scripted_mihail_pay_choice.IsPinned() || s.scripted_mihail_pay_choice.PaySpare())
    {
        fold(0x1A63000000ull);
        s.scripted_mihail_pay_choice.FoldValues(fold);
        fold(0x1A64000000ull + static_cast<std::uint64_t>(s.scripted_mihail_trigger_ordinal));
    }
    // Prophets' combat choices remain live until their corresponding damage triggers resolve.
    // Only the unconsumed suffix can affect this state's future.
    if (s.scripted_prophets_sac_cursor < static_cast<int>(s.scripted_prophets_sac.size()))
    {
        fold(0x1A65000000ull);
        for (std::size_t i = static_cast<std::size_t>(s.scripted_prophets_sac_cursor);
             i < s.scripted_prophets_sac.size(); ++i)
        { fold(static_cast<std::uint64_t>(s.scripted_prophets_sac[i] + 3)); }
    }
    // Damage reflection's combat-time target pins (Stuffy Doll step 5b): consumed pins are erased, so the whole
    // vector is the live suffix. Value-gated (empty on every deck without reflect_armed).
    if (!s.scripted_combat_reflect.empty())
    {
        fold(0x1A6E000000ull);
        for (int v : s.scripted_combat_reflect) { fold(static_cast<std::uint64_t>(static_cast<std::int64_t>(v) + 0x40000000LL)); }
    }
    // P27-X gap 1: Confusion's exchange tail (combat / end step / next upkeep entries). Value-gated: empty on every game
    // without a stamped exchange watcher.
    if (!s.scripted_exchange_tail.empty())
    {
        fold(0xE7C8E7A1ull);
        for (const std::int32_t v : s.scripted_exchange_tail) { fold(static_cast<std::uint64_t>(static_cast<std::int64_t>(v) + 0x50000000LL)); }
    }
    // W3-HOLD: the crossing's opponent-turn reaction pin (GameState::scripted_opp_reaction). Value-gated: empty on every
    // goldfish / control / mulligan state and every duel state without an instant-speed reaction.
    if (!s.scripted_opp_reaction.empty())
    {
        fold(0x4F5252ull << 16);
        for (int v : s.scripted_opp_reaction) { fold(static_cast<std::uint64_t>(static_cast<std::int64_t>(v) + 0x40000000LL)); }
    }
    // W3-HOLD H5: the line's counter counterfactual (GameState::duel_fc_ctr). Value-gated: empty outside a duel lookahead
    // line that countered a forecast spell with a returning counter.
    if (!s.duel_fc_ctr.empty())
    {
        fold(0x464343ull << 16);
        for (int v : s.duel_fc_ctr) { fold(static_cast<std::uint64_t>(static_cast<std::int64_t>(v) + 0x40000000LL)); }
    }
    // S10FIX FORECAST item 4: the forecast source the line's last notional opponent turn read (GameState::duel_fc_src).
    // Value-gated: -1 outside a duel lookahead line that read a removal alternative / counterfactual.
    if (s.duel_fc_src != GameState::kFcSrcMain)
    { fold((0x464353ull << 20) | static_cast<std::uint64_t>(static_cast<std::uint16_t>(s.duel_fc_src))); }
    // S1 (duel-stage2-dragonstorm.md): the spells cast through the duel exchange this turn (the storm count's other part,
    // GameState::duel_exch_casts_this_turn). Value-gated: 0 on every goldfish / control / mulligan state.
    if (s.duel_exch_casts_this_turn != 0)
    { fold((0x5745CAull << 20) | static_cast<std::uint64_t>(static_cast<std::uint16_t>(s.duel_exch_casts_this_turn))); }
    if (s.scripted_attack_put != -1)   // Ilharg's attack put (I5a), its own domain tag
    { fold(0x1A66000000ull + static_cast<std::uint64_t>(static_cast<std::uint32_t>(s.scripted_attack_put + 3))); }
    if (s.scripted_legend_keep != 0)   // the turn's legend-rule keep (Boars LK), its own domain tag
    { fold(0x1E6C700000ull + static_cast<std::uint64_t>(s.scripted_legend_keep)); }
    if (s.scripted_early_ondemand_crack) { fold(0xEA4CCA1100ull); }
    // The searched echo pin (Plan::echo_choice): FUTURE-DETERMINING across the turn boundary (set during the
    // turn's apply, consumed at the NEXT upkeep -- the scripted_upkeep_gy_reanimate class), value-gated with
    // its own domain tag so every deck without an echo card keeps its exact key.
    if (s.scripted_echo >= 0)
    { fold(0xEC40000000ull + static_cast<std::uint64_t>(s.scripted_echo)); }
    // The searched Defense of the Heart put list (Plan::doth_put_choice): the same class -- set by the turn's apply,
    // consumed at the NEXT upkeep -- value-gated with its own domain tag so every deck without the card keeps its key.
    if (s.scripted_doth_put >= 0)
    { fold(0xD0E700000000ull + static_cast<std::uint64_t>(s.scripted_doth_put)); }
    // ...and its extension past the fourth ordinal (P17; empty -- not folded -- for every pin of <= 4 ordinals).
    if (!s.scripted_doth_put_ext.empty())
    {
        fold(0xD0E7E0000000ull + s.scripted_doth_put_ext.size());
        for (std::uint8_t r : s.scripted_doth_put_ext) { fold(static_cast<std::uint64_t>(r) + 1); }
    }
    // P26: the upkeep-axis ordinals the opponent's notional upkeep already consumed (Curse of Surveillance); 0 -- not
    // folded -- for every deck without one and at every search root.
    if (s.doth_opp_upkeep_ord != 0) { fold(0xD0E70E000000ull + static_cast<std::uint64_t>(s.doth_opp_upkeep_ord)); }
    if (s.scripted_upkeep_tutor >= 0)
    { fold(0x555054555400ull + static_cast<std::uint64_t>(s.scripted_upkeep_tutor)); }
    // ...and the own-upkeep window's ordinals 1.. (P21; empty -- not folded -- for every existing deck).
    if (!s.scripted_upkeep_plan.empty())
    {
        fold(0x5550504C0000ull + s.scripted_upkeep_plan.size());
        for (std::uint16_t r : s.scripted_upkeep_plan) { fold(static_cast<std::uint64_t>(r) + 1); }
    }
    // Herald's Horn's take/leave mask (Boars I1): the same set-at-apply, consumed-at-next-upkeep class.
    if (s.scripted_upkeep_horn >= 0)
    { fold(0x484F524E0000ull + static_cast<std::uint64_t>(s.scripted_upkeep_horn)); }
    // P25 Arcane Denial's searched next-upkeep may-draw rank: the same set-at-apply, consumed-at-next-upkeep class.
    if (s.scripted_upkeep_may_draw >= 0)
    { fold(0x4D4159440000ull + static_cast<std::uint64_t>(s.scripted_upkeep_may_draw)); }
    if (s.scripted_miracle_choice >= 0)
    { fold(0x4D4952410000ull + static_cast<std::uint64_t>(s.scripted_miracle_choice)); }
    // Profane Tutor's off-suspend fetch (GameState::scripted_suspend_tutor): set at a crossing, consumed at the
    // upkeep -- the same class, value-gated with its own domain tag.
    if (s.scripted_suspend_tutor >= 0)
    { fold(0x5354555400000ull + static_cast<std::uint64_t>(s.scripted_suspend_tutor)); }
    if (s.scripted_suspend_burn_cursor < s.scripted_suspend_burn_targets.size())
    {
        fold(0x5355425500000ull);
        fold(s.scripted_suspend_burn_targets.size() - s.scripted_suspend_burn_cursor);
        for (std::size_t j = s.scripted_suspend_burn_cursor; j < s.scripted_suspend_burn_targets.size(); ++j)
        { fold(static_cast<std::uint64_t>(s.scripted_suspend_burn_targets[j] + 1)); }
    }
    if (s.scripted_draw_dredge >= 0)
    { fold(0xD0ED6E000000ull + static_cast<std::uint64_t>(s.scripted_draw_dredge)); }
    for (int v : s.scripted_boundary_dredge)
    { fold(0xD0ED6E120000ull + static_cast<std::uint64_t>(v + 1)); }
    if (s.boundary_dredge_active)
    { fold(0xD0ED6E130000ull + s.scripted_boundary_dredge_cursor); }
    if (s.scripted_boundary_klothys >= 0)
    { fold(0x4B4C4F540000ull + static_cast<std::uint64_t>(s.scripted_boundary_klothys)); }
    if (s.scripted_boundary_keranos >= 0)
    { fold(0x4B4552410000ull + static_cast<std::uint64_t>(s.scripted_boundary_keranos)); }
    if (s.scripted_eot_face_up >= 0)   // the searched opponent-end-step flip (morph), same class, value-gated
    { fold(0x464355500000ull + static_cast<std::uint64_t>(s.scripted_eot_face_up)); }
    if (s.scripted_crossing_lands >= 0)   // Manabond / Burgeoning (Maze's End I3), same class, value-gated
    { fold(0x584C414E440000ull); fold(static_cast<std::uint64_t>(s.scripted_crossing_lands)); }
    if (s.deck_has_turn_gods)
    {
        fold(0x474F44530000ull + (s.keranos_first_own_draw_seen ? 1ull : 0ull));
        fold(0x474F44531000ull + static_cast<std::uint64_t>(s.keranos_pending_land_draws));
        fold(0x474F44532000ull + static_cast<std::uint64_t>(s.keranos_pending_nonland_hits));
        fold(0x474F44533000ull + (s.ephara_creature_entered_this_turn ? 1ull : 0ull));
        fold(0x474F44534000ull + (s.ephara_creature_entered_last_turn ? 1ull : 0ull));
    }
    // Moraug's queued additional combats (GameState::pending_extra_combats): future-determining, value-gated.
    if (s.pending_extra_combats != 0)
    { fold(0xE7C0000ull + static_cast<std::uint64_t>(s.pending_extra_combats)); }
    // Deliberate top-stack marker + the identity of what was stacked. SAME CLASSIFICATION AS
    // scripted_vial_charge directly above, and for the same structural reason: written during a
    // turn's apply (PerformTutor's to-top placement) and READ AT THE NEXT TURN'S UPKEEP
    // (UpkeepRevealTopCandidate, the MTG_UPKEEP_CALL window), so it is live across exactly the
    // end-of-turn boundary this comparator runs on and is therefore future-determining. Two EOT
    // states alike but for which card sits stacked genuinely diverge next upkeep -- one puts a
    // Craterhoof into play for 4, the other draws it -- so they must not merge.
    //
    // Folded as a PAIR and gated on the stamp being set, so every deck that never stacks a top
    // (no tutor_to_top card at all) keeps its exact prior key -- the same guard rationale as
    // deck_reads_mv_cast above. The stamp is folded too, not just the identity: the turn number is
    // what separates "stacked LAST turn" (the window opens) from "stacked THIS turn" (the
    // main-phase compose, already handled), and those play differently.
    //
    // NOT MEASURED, deliberately, and stated plainly: the dominance path is not enabled in shipped
    // play, so this fold changes nothing today. It exists so that turning dominance on later cannot
    // silently merge two states this window would play apart. Same treatment, same reason, as the
    // DomAxis::LoreCounters guard added with the Sagas.
    if (s.top_stacked_turn >= 0)
    {
        fold(static_cast<std::uint64_t>(s.top_stacked_turn));
        fold(static_cast<std::uint64_t>(s.top_stacked_card_number));
    }
    // Post-combat productivity markers (GameState::hand_size_at_combat). Turn-scoped scratch: reset
    // to -1 at turn start, stamped by SimulateCombat, and read ONLY by the post-combat main -- so at
    // a clean END-OF-TURN boundary they carry no future value and could defensibly be ignored.
    // Folded EXACT anyway, per this file's "there is no fourth category" discipline: the cost of
    // exact-matching a dead field is lost prune REACH, and the cost of guessing wrong about which
    // fields are dead is a deleted reachable line. Cheap to revisit if this file is ever adopted
    // and the reach loss shows up in a census.
    fold(static_cast<std::uint64_t>(s.hand_size_at_combat));
    fold(static_cast<std::uint64_t>(s.battlefield_at_combat));
    // The main-2 stager marker (GameState::m2_stage_turn) -- same turn-scoped classification, folded
    // value-gated (only a restricting provider ever writes it) so every other deck keeps its exact key.
    if (s.m2_stage_turn >= 0)
    {
        fold(static_cast<std::uint64_t>(s.m2_stage_turn));
        fold(s.m2_prestaged_mask[0]);
        fold(s.m2_prestaged_mask[1]);
    }
    // ZONE OBSERVABILITY (graveyard / exile). Conditional, exactly like the storm counter: on for
    // the cards, decks and models that can read the zone, IGNORED otherwise -- because most cards
    // cannot read either one (USER, 2026-08-15). And what matters is the TYPE of cards in the
    // graveyard, not the zone as a whole (USER: "is there Throes of Chaos (retrace) in TH, or
    // fetchlands (for DRS) in fivecolour?"), so this folds a PROJECTION rather than the contents:
    //   * deck_gy_readers   -- GyReader bits from an ENGINE-side audit of every graveyard-reading
    //     site (GoldFishRunner::DeckGraveyardReaders). Deathrite is why fivecolour observes type
    //     counts (USER, 2026-08-15); retrace is why th observes its Throes/Flame Jab names;
    //   * ModelReadsFeature -- the attached learned model branching on graveyard_size / exile_size.
    //     GraveyardSize is the ONLY graveyard-derived feature in the whole set, so a model observes
    //     the SIZE and nothing else -- never which cards are there.
    // Both are future-stable (a deck constant and a per-game constant), which is what makes
    // ignoring the unobserved part SOUND: a per-STATE test would not be, since a card type that is
    // unreadable now can become readable later in the same line.
    //
    // The selectors are themselves folded, so two states are only compared when they AGREE about
    // what is observable -- a disagreement fails closed rather than comparing on mixed rules.
    const std::uint32_t gy_bits  = s.deck_gy_readers;
    const bool          gy_size  = ModelReadsFeature(s, MidGameFeature::GraveyardSize);
    // Prophets' linked exile is observable on the source leaving the battlefield. Its source ID,
    // owner, and physical card are part of the future even when the model does not read exile size.
    // Other decks only read exile size as a model feature (Apex/Light-Up staging lives in
    // Player::staged_cards, suspend in suspended_cards).
    const bool exile_live = ModelReadsFeature(s, MidGameFeature::ExileSize);
    fold(0x11A0ull + gy_bits);
    fold(gy_size ? 0x11Aull : 0x11Bull);
    fold(exile_live ? 0x21Aull : 0x21Bull);
    if (exile_live)
    {
        // ORDER-INSENSITIVE (size + commutative content sum): two lines can sweep the same tokens
        // in different battlefield order, and an ordered fold would call those states incomparable
        // for a difference no future can observe.
        fold(static_cast<std::uint64_t>(s.exile.size()));
        std::uint64_t acc = 0;
        for (const Card& c : s.exile) { acc += c.m_name_hash; }
        fold(acc);
    }
    if (s.deck_has_prophets)
    {
        for (const Card& c : s.exile)
        {
            if (c.m_staged_expiry > -0x20000000
                || c.m_staged_expiry <= -0x28000000 || c.m_is_staged) { continue; }
            fold(0x50524F504558ull);
            fold(c.m_name_hash);
            fold(static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.m_number)));
            fold(static_cast<std::uint64_t>(static_cast<std::uint32_t>(c.m_staged_expiry)));
        }
    }
    // NOT folded, deliberately: m_card_scores -- and this classification covers the whole family of
    // borrowed profile pointers it joins (m_provider, m_required_pieces, m_evaluator,
    // m_value_model). Each is stamped once per game from the deck's profile and is then the SAME
    // pointer in every state of that game, siblings included, so it cannot distinguish two futures
    // and folding it would fold a constant. What the pointed-to data DOES to play is already visible
    // in the fields it moves (a different discard leaves a different hand, which is folded).
    // NOT folded, deliberately: next_token_number. It only hands out ids to FUTURE tokens, and an
    // id decides nothing about an outcome -- two siblings that made different numbers of tokens
    // reach the same position with different counters. (Where an id DOES matter -- attachment
    // wiring -- the board fold below picks it up via card.m_number, and fails closed.)
    // NOT folded, deliberately: next_opp_spawn_number (2026-09-16). Same classification as
    // next_token_number: it hands out ids to FUTURE opponent spawns, and the spawns themselves are
    // scheduled (opponent_spawns, by turn), so two siblings at one end-of-turn boundary have made
    // the SAME spawns and hold the same counter anyway; the spawns already on the board are folded
    // below via card.m_number like every other permanent.
    // NOT folded, deliberately: m1_hand / m1_hand_n / m1_hand_turn (the order-condemnation
    // snapshot). Per-turn SCRATCH: its only consumer (the post-combat CollectActions
    // condemnation filter) guards on m1_hand_turn == turn_number, and the pre-combat entry of
    // every turn re-stamps it before that guard can pass again -- so at any END-OF-TURN
    // boundary the field is dead until overwritten and cannot distinguish two futures. Folding
    // it would only split states whose play is provably identical (lost reach, no soundness).

    for (int pi = 0; pi < 2; ++pi)
    {
        const Player& p = s.players[pi];
        fold(0x9100ull + static_cast<std::uint64_t>(pi));
        // Same draws consumed: without equal library POSITION the comparison is unsound (an extra
        // draw changes every future). The full order is folded, not just the size, so the
        // comparison holds under MTG_SEARCH_SHUFFLE too, where size no longer implies content.
        //
        // The OPPONENT's library is skipped unless the deck was actually dealt one
        // (opponent_library_dealt). Two reasons, and the first is not just tidiness: folding 53
        // extra card hashes per key, on every dominance key, is real cost on the hot path for
        // every deck that can never touch that zone. The second is that skipping makes those decks
        // byte-identical BY CONSTRUCTION rather than by an argument about hash equality classes.
        // When the opponent DOES have a library its size and order are future-determining -- a mill
        // deck's whole clock lives there -- so it is folded in full, same rule as ours.
        // Since 2026-11-17 every deck's opponent is dealt a library, but a deck with no card that
        // READS it (opponent_library_read) cannot change it: its order is then a function of its size
        // and shuffle ordinal (opponent_search_count, folded above), so those are folded instead of
        // 53 card hashes on every key.
        if (pi == 1 && s.opponent_library_dealt && !s.opponent_library_read)
        {
            fold(0x0991ull ^ static_cast<std::uint64_t>(p.library.size()));
        }
        else if (pi == 0 || s.opponent_library_dealt)
        {
            fold(static_cast<std::uint64_t>(p.library.size()));
            // INDEX-CARRY EXEMPTION (RawAt, not iteration -- see Library.h). This fold is an
            // EQUALITY TEST BETWEEN TWO STATES OF ONE RUN, never a value fed to a decision. If a
            // card sits undrawn in the library of both states being compared, substituting a
            // different card there perturbs BOTH keys identically, so the equality relation -- the
            // only thing dominance consumes -- is unchanged. Recording it as a whole-library read
            // would instead fire on EVERY dominance key, i.e. every node, and mark every game
            // fully-accessible: the carry would be sound but worthless. (Residual risk: a swap
            // could create or destroy a hash collision. That is the same collision exposure the
            // key already carries, not a new one.)
            for (std::size_t li = 0, ln = p.library.size(); li < ln; ++li)
            { fold(p.library.RawAt(li).m_name_hash); }
        }
        // Per-turn counters: equal across siblings at the same boundary, folded so they cannot
        // silently differ.
        fold(static_cast<std::uint64_t>(p.lands_played_this_turn));
        fold(static_cast<std::uint64_t>(p.bonus_land_drops_this_turn));
        fold(static_cast<std::uint64_t>(p.cards_drawn_this_turn));
        if (s.deck_has_miracle)
        {
            fold(0x4D4952410001ull + static_cast<std::uint64_t>(p.first_draw_card_number_this_turn));
            fold(0x4D4952410002ull + static_cast<std::uint64_t>(p.pending_miracle_card_number));
        }
        fold(static_cast<std::uint64_t>(p.life_gained_this_turn));
        // The city's blessing (ascend, Ocelot Pride). NOT a per-turn counter like its neighbours:
        // it is a monotone designation held for the rest of the game, so two states that differ in
        // it have different futures (one doubles its end-step tokens, the other does not) and must
        // never dominate one another. Folded only when TRUE -> byte-identical for every non-ascend
        // deck, which is the same guard the gated folds below use.
        if (p.has_city_blessing) { fold(0xCB1Eull); }
        // STORIED. Same classification as has_city_blessing above: future-determining and
        // MONOTONE (the designation is never lost), so it folds the same way. The per-turn equip
        // flag beside it is NOT monotone and is folded for the ordinary reason -- it changes what
        // the rest of the turn can pay for.
        if (p.has_enduring_story)        { fold(0x5709Aull); }
        if (p.equip_activated_this_turn) { fold(0xE9A1Full); }
        // Emblem anthem count (Gideon, Ally of Zendikar -4). Same classification as the city's
        // blessing directly above, for the same reasons: a monotone designation held for the rest of
        // the game, future-determining (every creature we ever play is bigger), and NOT droppable
        // despite being monotone, because dominance here is an EQUALITY key rather than an ordering.
        // Folded only when nonzero -> byte-identical for every deck with no emblem source.
        if (p.emblem_spell_cast_damage > 0)
        { fold(0xC4AD2ull); fold(static_cast<std::uint64_t>(p.emblem_spell_cast_damage)); }
        if (p.emblem_team_pump > 0)
        { fold(0xE3B1Eull); fold(static_cast<std::uint64_t>(p.emblem_team_pump)); }
        if (p.emblem_draw_life_loss > 0)   // W1-2 Ob Nixilis -8 emblem (monotone, future-determining)
        { fold(0x0B8E1ull); fold(static_cast<std::uint64_t>(p.emblem_draw_life_loss)); }
        if (p.emblem_copy_red_is > 0)   // CARDS4 Jaya -8 emblem (monotone, future-determining)
        { fold(0x1A7A8ull); fold(static_cast<std::uint64_t>(p.emblem_copy_red_is)); }
        if (p.emblem_artifact_tap_draw > 0)   // Tezzeret, Betrayer of Flesh -6 emblem (monotone, future-determining)
        { fold(0x7E2E6ull); fold(static_cast<std::uint64_t>(p.emblem_artifact_tap_draw)); }
        // P24 Veil of Summer's per-turn records (its draw condition; player hexproof from colours): only when set.
        if (p.colors_cast_this_turn != 0)
        { fold(0xC0C47ull); fold(static_cast<std::uint64_t>(p.colors_cast_this_turn)); }
        if (p.hexproof_from_colors_this_turn != 0)
        { fold(0x4EF27ull); fold(static_cast<std::uint64_t>(p.hexproof_from_colors_this_turn)); }
        // P25 Arcane Denial's pending next-upkeep draws: future-determining (cards arrive at the next upkeep), so two
        // states differing only in them are never equal. Folded only when nonzero.
        if (p.pending_upkeep_draws != 0)
        { fold(0xDE1A7D0ull); fold(static_cast<std::uint64_t>(p.pending_upkeep_draws)); }
        if (p.pending_upkeep_may_draw != 0)
        { fold(0xDE1A7D1ull); fold(static_cast<std::uint64_t>(p.pending_upkeep_may_draw)); }
        // Gorgons: Reaper of the Wilds' scry triggers owed from the other side's duel turn (resolved at the next upkeep).
        if (p.pending_death_scry != 0)
        { fold(0xDEA75C1ull); fold(static_cast<std::uint64_t>(p.pending_death_scry)); }
        fold(static_cast<std::uint64_t>(p.poison_counters));
        // Hollow One cycle/discard-count. NOT folded unconditionally like the counters above: every
        // dig deck (treasure_hunt / auras / dragons) drives this counter nonzero, so an
        // unconditional fold would change THEIR keys too and churn three unrelated decks' GT for a
        // value none of them reads. Gated exactly like the sim key's fold -- nonzero AND the hand
        // actually holding a cost_less_per_cycle_or_discard card -- so it is byte-identical
        // everywhere except a deck that really can cast a discount-scaled spell.
        if (p.cards_cycled_or_discarded_this_turn > 0)
        {
            bool reads_cycles = false;
            for (const Card& hc : p.hand)
            {
                const CardDefinition* hd = CardDatabase::Instance().LookupCached(hc);
                if (hd && hd->params.cost_less_per_cycle_or_discard > 0) { reads_cycles = true; break; }
            }
            if (reads_cycles)
            {
                fold(0xC7C1ull);
                fold(static_cast<std::uint64_t>(p.cards_cycled_or_discarded_this_turn));
            }
        }
        // DICE ROLLED (Neverwinter Hydra; Player::dice_rolled): per-GAME, future-determining (the next
        // roll's index into the seeded stream). Value-gated, so every deck that rolls nothing keeps its key.
        if (p.dice_rolled > 0) { fold(0xD1CEull); fold(static_cast<std::uint64_t>(p.dice_rolled)); }
        // RAD COUNTERS (Mariposa Military Base): NOT per-turn scratch like the three counters
        // above -- they persist across untaps and are future-determining twice over (they cheapen
        // Mariposa's draw, and they mill + cost life at every precombat main). Gated on nonzero so
        // every deck that never takes the rad mode keeps the EXACT prior key.
        if (p.rad_counters > 0) { fold(0x2AD0ull); fold(static_cast<std::uint64_t>(p.rad_counters)); }
        // ENERGY (Aether Hub): each unit buys one any-colour tap, so two states differing here can
        // pay different costs. Gated on nonzero, so every deck with no energy source keeps its
        // exact prior key.
        if (p.energy_counters > 0)
        { fold(0xE9E7ull); fold(static_cast<std::uint64_t>(p.energy_counters)); }
        // W1-3: Approach of the Second Sun's per-game cast count (a second cast from hand wins). Gated on nonzero.
        if (p.named_recast_casts > 0)
        { fold(0xA2205ull); fold(static_cast<std::uint64_t>(p.named_recast_casts)); }
        // Staged (Light Up the Stage) and suspended (Lotus Bloom) cards are future-determining
        // zones with timers; exact match rather than a subset rule (a timer is not monotone).
        fold(static_cast<std::uint64_t>(p.staged_cards.size()));
        for (const StagedCard& sc : p.staged_cards)
        { fold(sc.card.m_name_hash); fold(static_cast<std::uint64_t>(sc.expiry_turn)); }
        fold(static_cast<std::uint64_t>(p.suspended_cards.size()));
        for (const SuspendedCard& sc : p.suspended_cards)
        { fold(sc.card.m_name_hash); fold(static_cast<std::uint64_t>(sc.arrive_turn)); }
        // OUTSIDE THE GAME (the wish pool). Exact match, order-insensitive: which SINGLETONS remain
        // decides what a later wish can fetch, so two states that have spent their wishes
        // differently are not comparable. Unlike the two zones above there is no timer, so the sum
        // of name hashes is enough. Gated on non-empty -- staged/suspended are folded
        // unconditionally, and adding a third unconditional fold would shift every deck's key.
        if (!p.sideboard.empty())
        {
            fold(0x5B0Aull);
            fold(static_cast<std::uint64_t>(p.sideboard.size()));
            std::uint64_t sb = 0;
            for (const Card& c : p.sideboard) { sb += c.m_name_hash; }
            fold(sb);
        }
        // GRAVEYARD PROJECTION -- fold only what this deck's readers can observe (see gy_bits).
        // Every accumulator is order-insensitive: a graveyard's ORDER is not future-determining.
        // Each is EXACT rather than the doc's proposed subset rule, because the model reader makes
        // the zone non-monotone (a GBDT can push the estimate either way on size), so there is no
        // direction to declare.
        if (gy_size)
        {
            // The model observes SIZE only -- no card identity, no types.
            fold(0x5123ull); fold(static_cast<std::uint64_t>(p.graveyard.size()));
        }
        // THRESHOLD (Rancid Earth; GyR_SelfSize): the graveyard's SIZE decides what a spell does, so it is observable
        // whether or not a model reads it. Gated on the deck's bit (an unstamped state's 0xFFFFFFFF folds it: the safe
        // direction), so every other deck keeps its exact key.
        if ((gy_bits & GyR_SelfSize) != 0)
        { fold(0x5124ull); fold(static_cast<std::uint64_t>(p.graveyard.size())); }
        if (gy_bits != GyR_None)
        {
            std::uint64_t names = 0;                 // commutative sum of the OBSERVABLE names
            std::uint64_t n_land = 0, n_inst_sorc = 0, n_creature = 0;
            std::uint64_t pips[5] = { 0, 0, 0, 0, 0 };
            for (const Card& gc : p.graveyard)
            {
                const CardDefinition* gd = CardDatabase::Instance().LookupCached(gc);
                const Card& zc = gd ? gd->card : gc;   // ZoneCard: a zone copy's masks are empty
                if (gy_bits & GyR_TypeCounts)
                {
                    if (zc.IsLand())                          { ++n_land; }
                    if (zc.IsInstant() || zc.IsSorcery())     { ++n_inst_sorc; }
                    if (zc.IsCreature())                      { ++n_creature; }
                }
                if (gy_bits & GyR_ColorDemand)
                {
                    if (!zc.IsLand())
                    {
                        const ManaCost& mc = zc.m_mana_cost;
                        pips[0] += static_cast<std::uint64_t>(mc.white);
                        pips[1] += static_cast<std::uint64_t>(mc.blue);
                        pips[2] += static_cast<std::uint64_t>(mc.black);
                        pips[3] += static_cast<std::uint64_t>(mc.red);
                        pips[4] += static_cast<std::uint64_t>(mc.green);
                    }
                }
                // Name-level readers: a card's IDENTITY is observable only if some reader can name
                // it. Anything else in the graveyard is invisible and must not block a comparison.
                bool named = (gy_bits & (GyR_AllNames | GyR_BothAllNames)) != 0;   // + E43 goldfish side (W1-8)
                if (!named && gd)
                {
                    const CardParams& gp = gd->params;
                    named = ((gy_bits & GyR_RetraceNames)  && (gp.retrace || gp.flashback_cost))
                         || ((gy_bits & GyR_SelfCopyNames) && (gp.gy_self_power_bonus > 0
                                                            || gp.ritual_float_gy_self_bonus))
                         || ((gy_bits & GyR_LandsEdgeNames) && gp.discard_land_damage > 0)
                         || ((gy_bits & GyR_MulticolorNames) && zc.IsMulticolored())
                         // Haven / Haunted Fengraf: every creature card is a possible return.
                         || ((gy_bits & (GyR_CreatureNames | GyR_BothCreatureNames)) && zc.IsCreature())
                         // Bloodghast: a graveyard-landfall card returns on the next land.
                         || ((gy_bits & GyR_GyLandfallNames) && gd->gy_landfall_watcher)
                         // Lurrus of the Dream-Den: a nonland permanent card is a possible cast.
                         || ((gy_bits & GyR_GyCastNames) && !zc.IsLand() && zc.IsPermanentCard())
                         // E14 (Crucible of Worlds): a land card -- or an MDFC's land face -- is a possible drop.
                         || ((gy_bits & GyR_PlayableLandNames) && (zc.IsLand() || !gp.mdfc_back_name.empty()))
                         // Forge Anew: every Equipment card is a possible return.
                         || ((gy_bits & GyR_EquipmentNames) && [&zc]() {
                                for (const std::string& st : zc.m_subtypes)
                                { if (st == "Equipment") { return true; } }
                                return false; }());
                }
                else if (!named && !gd)
                {
                    named = true;                     // unknown card -> observe it (fail closed)
                }
                if (named) { names += gc.m_name_hash; }
            }
            if (names != 0) { fold(0x67A7ull); fold(names); }
            if (gy_bits & GyR_TypeCounts)
            { fold(0x7C05ull); fold(n_land); fold(n_inst_sorc); fold(n_creature); }
            if (gy_bits & GyR_ColorDemand)
            { fold(0xC01Dull); for (std::uint64_t v : pips) { fold(v); } }
        }
        // DESCEND (The Mycotyrant): the graveyard's SHAPE, folded as its two operands rather than
        // the derived count, exactly as BuildSimKey does -- O(1) and strictly finer, see the note
        // there. Kept OUTSIDE the `gy_bits != GyR_None` block above on purpose: that block's loop
        // is about card IDENTITY and TYPES, and this reader observes neither, so bundling them
        // would make a shape fold pay for a per-card LookupCached walk it has no use for.
        //
        // Build() is called at a turn BOUNDARY, where descend has already been read by the end step
        // and the next turn's rebase has not happened yet, so this is a DEFENSIVE fold in the same
        // sense as the per-turn counters above ("equal across siblings at the same boundary, folded
        // so they cannot silently differ") -- not a known hole. Gated, so every non-descend deck
        // keeps a byte-identical key -- in every STAMPED path. An unstamped state (the scenario
        // harness; `deck_gy_readers` defaults to 0xFFFFFFFF and only SetupGame stamps it) folds it
        // for every deck, which is the safe direction for a new fold and is argued where its twin
        // lives, in TurnSolver's BuildSimKey.
        if (gy_bits & GyR_DescendCount)
        {
            fold(0xDE5Cull);
            fold(static_cast<std::uint64_t>(p.graveyard.size()));
            fold(static_cast<std::uint64_t>(p.gy_size_at_turn_start));
        }
        // The OPPONENT's hand/life are folded here only for the non-active player's hand; our own
        // hand is the directional axis below.
        if (pi != me)
        {
            fold(static_cast<std::uint64_t>(p.hand.size()));
            std::uint64_t acc = 0;                       // order-insensitive, as for the graveyard
            for (const Card& c : p.hand) { acc += c.m_name_hash; }
            fold(acc);
        }
    }
    n.exact     = e;
    n.life_self = s.players[me].life;
    n.life_opp  = s.players[opp].life;

    // ---- our hand: directional (superset dominates) -------------------------------------------
    n.hand.reserve(s.players[me].hand.size());
    for (const Card& c : s.players[me].hand)
    {
        // A staged copy is a DIFFERENT resource from a plain one (it expires), so its expiry rides
        // the element hash and a staged card can only ever match another with the same expiry.
        std::uint64_t h = c.m_name_hash;
        if (c.m_is_staged) { h = Mix(h ^ 0x57A6E0ull, static_cast<std::uint64_t>(c.m_staged_expiry)); }
        n.hand.push_back(h);
    }
    std::sort(n.hand.begin(), n.hand.end());

    // ---- battlefield --------------------------------------------------------------------------
    // Attachment wiring is CROSS-permanent state (which body carries the Aura decides combat), so
    // it cannot be expressed per permanent. On a board with ANY attachment every permanent folds
    // its stable copy id plus its outgoing links -- which makes each permanent unique and collapses
    // the board to exact match. That is the fail-closed answer and it mirrors BuildSimKey's rule.
    bool wired = false;
    for (const Permanent& p : s.battlefield)
    {
        if (p.aura_attached_to != 0 || p.equipped_to != 0 || p.islandize_target != 0)
        { wired = true; break; }
    }

    std::vector<DomPerm> mine, others;
    for (const Permanent& p : s.battlefield)
    {
        DomPerm dp;
        std::uint64_t m = Mix(0xB1F1ull, p.card.m_name_hash);
        auto mfold = [&m](std::uint64_t v) { m = Mix(m, v); };
        mfold(static_cast<std::uint64_t>(p.controller_index));
        mfold(static_cast<std::uint64_t>(p.owner_index));
        // Token-ness is read by Lathliss's "nontoken Dragon" gate, so a token copy and a real one
        // are NOT interchangeable.
        mfold(p.is_token ? 1u : 0u);
        // Figure's activated forms persist across turns. Base P/T, creature types and the
        // independently retained flying/first-strike grants must match exactly across states.
        if (const CardDefinition* fd = CardDatabase::Instance().LookupCached(p.card);
            fd != nullptr && fd->params.figure_two_cost.has_value())
        {
            mfold(static_cast<std::uint64_t>(p.card.m_power.value_or(0)));
            mfold(p.card.m_keyword_mask);
            for (std::size_t i = 0; i < p.card.m_subtypes.size(); ++i)
            { mfold(p.card.m_subtypes.IdAt(i)); }
        }
        // Trench Gorger's ETB-set base P/T (Sea Creatures I6), the same shape.
        if (const CardDefinition* gd = CardDatabase::Instance().LookupCached(p.card);
            gd != nullptr && gd->params.etb_exile_library_lands_set_base_pt)
        {
            mfold(static_cast<std::uint64_t>(p.card.m_power.value_or(0)));
            mfold(static_cast<std::uint64_t>(p.card.m_toughness.value_or(0)));
        }
        // Once-per-turn / obligation flags. All but is_token reset at the untap that just ran for
        // OUR permanents, so they are constant across siblings there; the opponent's are not, and
        // either way they are future-determining, so they match exactly.
        mfold(p.echo_resolved ? 1u : 0u);
        mfold(p.colored_cast_lifegain_used_this_turn ? 1u : 0u);
        mfold(p.loyalty_activated_this_turn ? 1u : 0u);
        mfold(p.storage_hold_this_turn ? 1u : 0u);
        mfold(static_cast<std::uint64_t>(p.garth_chosen_mask));
        // Chosen creature type (Urza's Incubator): decides WHICH spells this permanent discounts, so
        // two differently-choosing copies are not interchangeable. A deck-constant today (see the
        // BuildSimKey note), folded so a future searched choice cannot merge them. Nonzero only for
        // a type-choosing permanent -> every other deck's key is unchanged.
        if (p.chosen_subtype_id != 0) { mfold(0xC7BEull); mfold(static_cast<std::uint64_t>(p.chosen_subtype_id)); }
        // Rick's chosen keyword pair (which keywords every Human has) and Brutal Cathar's linked
        // exile (WHICH opponent creature returns when it leaves): per-object, exact-match, and
        // NOT until-EOT. Nonzero-gated -> every other deck's key is unchanged.
        if (p.chosen_keyword_mask != 0) { mfold(0xC4057ull); mfold(static_cast<std::uint64_t>(p.chosen_keyword_mask)); }
        // Stuffy Doll's chosen player (who its reflection hits): per-object, exact-match. >= 0-gated.
        if (p.chosen_player >= 0) { mfold(0xD011ull); mfold(static_cast<std::uint64_t>(p.chosen_player)); }
        // P15: Karn +1's "until your next turn" animation survives cleanup -- EXACT-MATCH, folded when set.
        if (p.mv_animated_p0 || p.mv_animated_p1) { mfold(0xCA2Eull); mfold((p.mv_animated_p0 ? 1u : 0u) | (p.mv_animated_p1 ? 2u : 0u)); }
        if (p.tez_animated_44) { mfold(0x7E2A4ull); }   // Tezzeret -2: permanent animation (EXACT-MATCH, set-gated)
        // Gorgons: MONSTROUS (Keepsake Gorgon / Hythonia) -- persistent, EXACT-MATCH (a monstrous Gorgon has no second
        // monstrosity; neither side dominates the other in general), folded when set.
        if (p.monstrous) { mfold(0x30A57E05ull); }
        // Gorgons: Vraska +1's deterrent (walker_dmg_destroys) -- survives cleanup, lasts until her controller's next
        // turn, EXACT-MATCH (a deterrent walker is not simply better: it is only read by the opponent's attacks). Set-gated.
        if (p.walker_dmg_destroys) { mfold(0x7A5CDE7Eull); }
        // Gorgons: Sisters' blocking requirement (until EOT; AtCleanBoundary refuses it, so this only fires mid-turn):
        // EXACT-MATCH on WHICH attacker it must block, folded when set.
        if (p.must_block_source != 0) { mfold(0x5B10C000ull); mfold(static_cast<std::uint64_t>(static_cast<std::uint32_t>(p.must_block_source))); }
        // Gorgons: Xathrid's PETRIFY (indefinite; a petrified creature can neither attack nor activate, yet still blocks
        // and keeps its statics -- neither side dominates in general) and its counter: EXACT-MATCH, folded when set.
        if (p.petrified) { mfold(0x9E7A1F1Eull); }
        if (p.petrification_counters != 0) { mfold(0x9E7AC000ull | p.petrification_counters); }
        if (p.linked_exile_number != 0) { mfold(0x11E7Eull); mfold(static_cast<std::uint64_t>(p.linked_exile_number)); }
        if (!p.lens_imprinted_land.empty())
        { mfold(0x1E45ull); mfold(std::hash<std::string>{}(p.lens_imprinted_land.str())); }
        // Fresh-hold exemption (MTG_ETB_TREASURE_SPEND): an exempt fresh Treasure pays THIS turn and
        // a held one does not, while both read "sick" on the axis below -- so they must MATCH
        // exactly rather than compare. Set only on the ETB / Larcenist Treasures and cleared at the
        // untap, so every other deck's key is unchanged.
        if (p.fresh_hold_exempt) { mfold(0xF4E5ull); }
        // Soulbond partner (Silverblade Paladin, CR 702.46b): an EXACT-MATCH field, not an axis.
        // WHICH creature is paired decides who double-strikes for the rest of the game, and no
        // direction can be declared over it (pairing the bigger body is better now, but the pair
        // persists and the partner may be outgrown). Unlike temp_double_strike this is NOT until-EOT
        // state, so it is deliberately absent from AtCleanBoundary -- it legitimately survives
        // cleanup and must be COMPARED rather than refused. Nonzero-gated: every deck without
        // soulbond keeps its exact prior key.
        if (p.paired_with != 0) { mfold(0x50B0Dull); mfold(static_cast<std::uint64_t>(p.paired_with)); }
        // WK-D1 Dauntless Bodyguard's chosen creature (Permanent::guard_chosen): the soulbond classification -- an
        // EXACT-MATCH link, not until-EOT (it survives cleanup), so COMPARED, never refused. Nonzero-gated.
        if (p.guard_chosen != 0) { mfold(0x6A2Dull); mfold(static_cast<std::uint64_t>(p.guard_chosen)); }
        // EXERT (CR 701.38, Basri, Tomorrow's Champion): "it doesn't untap during your next untap
        // step". Takes the soulbond classification directly above, for the same reason -- it is an
        // EXACT-MATCH field and NOT until-EOT state, so like paired_with it is deliberately absent
        // from AtCleanBoundary (it legitimately survives cleanup, being consumed by the NEXT untap
        // step) and must be COMPARED rather than refused. Not an axis either: "is exerted" is a
        // liability, but an exerted creature has already bought something with the tap, so no
        // direction can be declared. Nonzero-gated -> every deck with no exert source is unchanged.
        if (p.skip_next_untap) { mfold(0xE7E27ull); }
        // Colossification's responded-to ETB tap (Permanent::etb_tap_pending): the body will be
        // tapped at phase end and cannot attack, so it is NOT fungible with an unflagged twin.
        // Exact-match, gated on set -> every deck without the param keeps its exact key.
        if (p.etb_tap_pending) { mfold(0xC0105ull); }
        // Lizard Blades: an attached reconfigure piece is NOT a creature (it cannot attack, and it is
        // not a host). Derived from equipped_to (folded with the wiring below), but folded on its own
        // too, exact-match, so the comparator never leans on the wiring fold to separate a creature
        // piece from an attached one. Set only on such a piece -> every other deck's key is unchanged.
        if (!p.card.IsCreature() && p.card.HasKeyword(Keyword::Reconfigure)) { mfold(0x2EC0Full); }
        // Nykthos Paragon's "Do this only once each turn" (PER PERMANENT). An EXACT-MATCH field, the
        // colored_cast_lifegain_used_this_turn classification directly above the axes -- but folded
        // GATED ON SET rather than unconditionally, so every deck without a Paragon keeps its exact
        // prior key (an unconditional mfold would re-hash every permanent in every deck and move
        // ground truth for a field no other deck can set). Future-determining: an unused copy can
        // still put the next gain's whole amount on every creature we control; a spent one cannot
        // even trigger. Not an axis -- "unused" is better, but it is only better in combination with
        // a gain still to come this turn, so no direction survives on its own.
        if (p.lifegain_counters_used_this_turn) { mfold(0x9A8A6ull); }
        if (p.storied_draw_used_this_turn)      { mfold(0x57091ull); }
        if (p.enduring_noncreature)             { mfold(0xE1DC0ull); }   // Enduring Innocence (noncreature return)
        // Stromkirk Condemned's "activate only once each turn" (Vampires A2): exact-match, gated on SET.
        if (p.once_per_turn_used)               { mfold(0x0CE7Aull); }
        // P18 Monument to Endurance's modes chosen this turn: exact-match, gated on SET.
        if (p.MonumentModesChosen() != 0)       { mfold(0x30A00ull + static_cast<std::uint64_t>(p.MonumentModesChosen())); }
        if (p.cant_regen_this_turn)             { mfold(0x2E6ECA47ull); }   // P9 (Jaya), set-gated
        // Scythecat Cub's "second time this turn" bits: exact-match, gated on SET (the same shape).
        if (p.landfall_resolved_once)           { mfold(0x5C7C1ull); }
        if (p.landfall_resolved_twice)          { mfold(0x5C7C2ull); }
        // Moraug's per-turn attack count: exact-match, gated on nonzero (it changes the creature's power).
        if (p.AttacksThisTurn() != 0)           { mfold(0xA77C0ull + static_cast<std::uint64_t>(p.AttacksThisTurn())); }
        // Vanishing's time counters (Keldon Marauders): exact-match, gated on nonzero (see the 328 -> 336 note).
        if (p.time_counters != 0)               { mfold(0x7133Eull); mfold(static_cast<std::uint64_t>(p.time_counters)); }
        if (wired)
        {
            mfold(0xA77Aull);
            mfold(static_cast<std::uint64_t>(p.card.m_number));
            mfold(static_cast<std::uint64_t>(p.aura_attached_to));
            mfold(static_cast<std::uint64_t>(p.equipped_to));
            mfold(static_cast<std::uint64_t>(p.islandize_target));
        }

        // Directional axes. Sum the generic counter vector by type first (a permanent may carry
        // several entries of one type).
        std::array<std::int64_t, static_cast<std::size_t>(DomAxis::_Count)> raw{};
        raw[static_cast<std::size_t>(DomAxis::ChargeCounters)]  = p.charge_counters;
        raw[static_cast<std::size_t>(DomAxis::StorageCounters)] = p.storage_counters;
        raw[static_cast<std::size_t>(DomAxis::VerseCounters)]   = p.verse_counters;
        raw[static_cast<std::size_t>(DomAxis::LoreCounters)]    = p.lore_counters;   // Sagas (0 elsewhere)
        raw[static_cast<std::size_t>(DomAxis::AgeCounters)]     = p.age_counters;
        raw[static_cast<std::size_t>(DomAxis::SporeCounters)]   = p.spore_counters;
        raw[static_cast<std::size_t>(DomAxis::FadeCounters)]    = p.fade_counters;
        raw[static_cast<std::size_t>(DomAxis::QuestCounters)]   = p.quest_counters;
        raw[static_cast<std::size_t>(DomAxis::HoneCounters)]     = p.hone_counters;
        raw[static_cast<std::size_t>(DomAxis::OilCounters)]      = p.oil_counters;    // Migloz (0 elsewhere)
        raw[static_cast<std::size_t>(DomAxis::Loyalty)]         = p.loyalty;
        for (const Counter& c : p.counters)
        {
            switch (c.type)
            {
                case Counter::Type::PlusOnePlusOne:
                    raw[static_cast<std::size_t>(DomAxis::PlusOnePlusOne)]   += c.count; break;
                case Counter::Type::MinusOneMinusOne:
                    raw[static_cast<std::size_t>(DomAxis::MinusOneMinusOne)] += c.count; break;
                case Counter::Type::Loyalty:
                    raw[static_cast<std::size_t>(DomAxis::LoyaltyCounter)]   += c.count; break;
                case Counter::Type::Poison:
                    raw[static_cast<std::size_t>(DomAxis::PoisonCounter)]    += c.count; break;
                case Counter::Type::Depletion:
                    raw[static_cast<std::size_t>(DomAxis::DepletionCounter)] += c.count; break;
                // No default: adding a Counter::Type must not compile until it is dispositioned
                // here AND given a direction in DominanceAxisDirection.
            }
        }
        // P21 BRAID OF FIRE'S AGE COUNTERS: MORE DOMINATES FEWER, for a cumulative upkeep that ADDS mana
        // (CardParams::cumulative_upkeep_add_mana), on that permanent only -- a SOUND DOMINANCE FOLD, so engine-side and
        // always on (no lever). The deck-wide AgeCounters direction stays the provider's (EqualRequired by default:
        // War-Riders' counters are a cost or fuel by deck), and it is overridden for EVERY such permanent whatever its
        // count, so the count never enters its match key (two Braids pair on the vector alone).
        //
        // PROOF, within this comparator's own premise (goldfish rules, the top of this file: the opponent never acts).
        // Take A and B equal except that one Braid carries a > b age counters. Every future of B is available to A:
        //   (1) the counters' only reader is Braid's own cumulative upkeep: +1 counter, then PAY (add one {R} per counter
        //       to the pool) or sacrifice. Paying is optional in both, and declining is the same sacrifice in both.
        //   (2) A's payment adds a - b more {R} than B's. Mana is never a liability in this engine: no mana burn, the
        //       unspent pool empties without penalty at the step's end (E34; Kruphix, God of Horizons keeps it as {C},
        //       still more), and a player may always spend only what B would (each window offers Hold, a cast spends
        //       exactly its cost). So A replays B's line and lets the surplus lapse.
        //   (3) Every other reader in the pool is monotone in A's favour: proliferate (Bloated Contaminator; Karn's
        //       Bastion, W1-6) chooses its permanents, so A's extra counters only add options; Doubling Season doubles
        //       both; our own Sin, Unending Cataclysm harvests a CHOSEN subset (searched), so more counters = a bigger
        //       Sin, never worse; Paradox Haze's extra steps re-run the same payment (E35).
        //   (4) Nothing in the pool rewards FEWER age counters (cards.json scanned for "age counter", counter removal or
        //       movement, "number of counters", unspent mana and mana burn, 2026-12-25).
        // DUEL CAVEAT (outside this file's premise, disclosed): an OPPOSING Sin, Unending Cataclysm (Sea Creatures) may
        // harvest our Braid's counters to grow, so in a duel more counters can be worse. That is the same caveat every
        // existing MoreDominates counter axis already carries (+1/+1, storage, spore, ...), because the comparator as a
        // whole is goldfish-scoped; EOT dominance is not enabled in shipped play.
        DomDir age_dir = dir[static_cast<std::size_t>(DomAxis::AgeCounters)];
        if (age_dir != DomDir::MoreDominates)
        {
            if (const CardDefinition* ad = CardDatabase::Instance().LookupCached(p.card);
                ad != nullptr && !ad->params.cumulative_upkeep_add_mana.empty())
            { age_dir = DomDir::MoreDominates; }
        }
        for (std::size_t i = 0; i < raw.size(); ++i)
        {
            const DomDir di = (i == static_cast<std::size_t>(DomAxis::AgeCounters)) ? age_dir : dir[i];
            switch (di)
            {
                case DomDir::MoreDominates:
                    dp.v[i] =  static_cast<std::int32_t>(raw[i]); break;
                case DomDir::FewerDominates:
                    dp.v[i] = -static_cast<std::int32_t>(raw[i]); break;
                case DomDir::EqualRequired:
                    // Not a comparable axis for this deck -> an exact-match field instead.
                    //
                    // AXES ADDED AFTER THE ORIGINAL SET FOLD ONLY WHEN NONZERO. The folds are
                    // unconditional for the historical axes, so every permanent in every deck
                    // contributes (0xE00+i, 0) for each EqualRequired axis it does not use. That
                    // makes the match hash depend on the SET of axes: appending one would re-hash
                    // every permanent in every deck, changing dominance grouping and therefore
                    // play -- for decks that cannot even reach the new axis. Skipping the zero
                    // keeps their key byte-identical while still separating Saga states, which are
                    // the only ones where LoreCounters is nonzero.
                    //
                    // NOT MEASURED, and deliberately so: this key is only built on the dominance
                    // path, which is not enabled in shipped play (see
                    // docs/design/dominance-prune... -- EOT dominance was NOT adopted), so adding
                    // the axis unconditionally was verified to leave smoke byte-identical. The
                    // guard is here so that turning dominance ON later does not silently rebaseline
                    // every deck. Give any future EqualRequired axis the same treatment.
                    if (i == static_cast<std::size_t>(DomAxis::LoreCounters) && raw[i] == 0)
                    { break; }
                    mfold(0xE00ull + i);
                    mfold(static_cast<std::uint64_t>(raw[i]));
                    break;
            }
        }
        // Engine-owned axes: untapped dominates tapped, un-sick dominates summoning-sick. Both are
        // monotone under the rules rather than per deck (an untapped permanent can do everything a
        // tapped one can and more, including banking a storage counter at cleanup), so neither is
        // provider-overridable. Stored negated: fewer dominates.
        dp.v[kVecTapped] = p.tapped            ? -1 : 0;
        dp.v[kVecSick]   = p.entered_this_turn ? -1 : 0;

        dp.match = m;
        (p.controller_index == me ? mine : others).push_back(dp);
    }

    auto group = [](std::vector<DomPerm>& in, std::vector<DomGroup>& out)
    {
        std::sort(in.begin(), in.end(), [](const DomPerm& a, const DomPerm& b)
                  { return a.match != b.match ? a.match < b.match : a.v < b.v; });
        for (const DomPerm& dp : in)
        {
            if (out.empty() || out.back().match != dp.match) { out.push_back({dp.match, {}}); }
            out.back().members.push_back(dp.v);   // already ascending within the group
        }
    };
    group(mine, n.ours);
    group(others, n.theirs);

    n.comparable = true;
    return n;
}

}   // namespace dominance
