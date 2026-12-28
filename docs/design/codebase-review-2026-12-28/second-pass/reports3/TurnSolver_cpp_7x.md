# TurnSolver.cpp 88110-94520: the parts of `ApplyPlanDirectBody` the first reviewer did not read

`TS` = `src/ai/TurnSolver.cpp`, `SE.h` = `src/core/SpellEffects.h`, in `build/scratch/review2/tree`. READ = seen in the code,
COUNTED = script output, INFERRED = reasoning. Nothing was built or run, so no finding has a reproduced game. Known items in
`TurnSolver_cpp_7.md` and `merged-*.md` are not repeated; new sites of known patterns are in item 12.

**Main result.** Four small rules or state bugs (1-4), of which only the first is reachable with a current decklist as far as I
checked. The rest is repetition: the same continuation, arming, copy-identity and human-target code is written out 5 to 15 times,
and the copies have started to differ. The breakpoint logic itself (`bp_searched_plan`) is careful, and I found no lost line in it.

## Findings

### TurnSolver_cpp_7x-1. Replicate copies are not marked as tokens, share number 0 and fire no enter triggers (bug)
- **Evidence (READ).** TS:93050-93060 makes each copy with `Permanent token = perm; token.card.m_number = 0;
  state.battlefield.push_back(token);`. `perm` is the local the cast creature was built from (92774). `is_token` stays false,
  `FireEtbWatchers` is not called, and token doublers are not applied.
- **What the code should do.** `CreateTokenCopyOfCard` (SE.h, used by `ResolveSquadCopies`, SE.h:5912) does all of it: a fresh
  `next_token_number`, `is_token = true`, `DoublerShift`, `FireEtbWatchers`. Squad, twenty lines above (92907), already uses it.
- **Effect.** (a) A copy that dies or is bounced is filed as a real card. (b) All copies share number 0, so code that finds a
  permanent by number cannot tell them apart, and several readers skip number 0 (SE.h:16762, 26589). (c) "Whenever another
  creature enters" never sees them.
- **Reach.** `Hatchery Sliver` is the only replicate card in `cards.json`, and it is in `decks/Slivers` (4 copies), next to Aether Vial and
  Hibernation Sliver. No Sliver in that list has an enter watcher, so (a) and (b) are the live parts. Size of the effect on games unknown.
- **Change.** Replace the three lines by `CreateTokenCopyOfCard(state, me, <card>)`. Take the `Card` by value first, because
  the battlefield vector reallocates. The helper does not copy `temp_haste`; that is right, since the copies were not cast with that mana.
  With a doubler one payment then makes two tokens, so `made` must keep counting payments.
- **Also check** the display label `"replicate xN"` (93063) and the attack projection at TS:55889, which counts k copies.
- **Play:** can change Slivers games. Test as a play change with the Slivers references. **Size** about 4 lines. **Risk** low-medium. **Effort** S.

### TurnSolver_cpp_7x-2. Three refused casts never reach the drop recorder that labels menu entries (bug, viewer)
- **Evidence (READ).** `apply_one` refuses a declared cast in several places. The unpaid path (91311-91323) does four things: play report,
  `++g_dropped_cast_count`, `g_enum_drop_names->push_back(name)`, slot probe. The cast-cap path (90660-90671) also writes
  `g_enum_drop_names`. Three gates in between do only the report and the probe: Phyrexian life (91153-91166), Toxic Deluge life
  (91169-91181), no creature to sacrifice (91186-91198). The Needle Drop gate (90772-90780) does only the report.
- **Effect.** `ApplyHumanMenuProof` (TS:34905) collects `g_enum_drop_names` to label a plan `would_drop`. An ordering that loses its
  sacrifice victim or its life for Phyrexian mana is offered without the label. The comment at 91313 describes this same blind spot
  for unpaid casts. COUNTED: the counter is otherwise read only by diagnostics (149492, 161006, 161172, 161462) and restored on rewind.
- **Change.** One lambda `refuse_cast(reason)` doing all four steps, called at each gate; `reason` stays lazy behind `PlayDropReasonWanted()`.
- **Play:** autonomous play should be identical. Menu labels, and any filter on them, can change for the viewer. **Size** about -25 lines.
  **Risk** low. **Effort** S.

### TurnSolver_cpp_7x-3. The enter-dig uses "the last permanent", which the code above says is not safe (bug, latent)
- **Evidence (READ).** TS:92944-92948 passes `&state.battlefield.back()` as the entering creature. The comment at 92882 says "The enter watchers may
  append a token before this creature's own ETB resolves ... Find the cast instance rather than assuming it is still the last battlefield
  entry", and the loop there does that. By 92946 the watchers, the own-enter triggers and six drains have run.
- **Effect.** `PerformEtbDig` (SpellEffects.cpp:1494) uses the pointer to exclude the creature itself from "control another <subtype>". With a
  token at the back, Acclaimed Contender counts itself. If the drains emptied the board, `back()` is undefined.
- **It has drifted from its copy.** The Aether Vial route (89088-89095) checks the slot, passes null when the entrant is gone, and
  reads the *entered* definition. The cast route reads the *printed* `def`, so a copy creature entering as a digger would not dig.
- **Reach.** Two cards have `etb_dig_count`: Acclaimed Contender (Knights) and Staunch Crewmate (Pirates). I found no sequence in those lists that
  appends a token at that moment, so treat it as latent.
- **Change.** Share one helper `DigForEntrant(state, me, number)` between the two routes, looking the entrant up by number.
- **Play:** none expected in current lists. **Size** about -5 lines. **Risk** low. **Effort** S.

### TurnSolver_cpp_7x-4. A creature put by Aether Vial skips the end-of-entry steps a cast creature gets (bug, latent)
- **Evidence (READ).** After its enter triggers the creature branch runs `drain_etb_free_casts`, `DrainPendingSelfBounces`,
  `DrainPendingZeroToughness`, `DrainPendingLookTop`, `DrainPendingSagaEnters`, `DropOfHoneyStateCheck`, the legend rule and
  `DrainPendingEtbBounces` (92928-92976). The noncreature branch repeats the list (94221-94230, 94313-94317). `apply_vial` (89013-89120) runs only
  the legend rule. A pending item then waits for the next cast in the plan, or for the turn-start safety net (TS:100335-100340), after combat.
- **Reach.** I checked the 13 decks holding Aether Vial against the relevant parameters. Risen Reef (Landfall Elementals) is covered, because
  `FireOwnEtbTriggers` drains the look-top queue itself (SE.h:18694). I found no Vial creature in those lists that needs the others. A new list could.
- **Change.** `FinishEntry(state, legend_check)` holding the ordered steps, called from all three places. Keep `EtbBounces` after the legend rule.
- **Play:** none expected for current lists. **Size** about -15 lines. **Risk** low; the order is load-bearing. **Effort** S.

### TurnSolver_cpp_7x-5. The inline breakpoint continuation is pasted five times here (refactor)
- **Evidence (READ).** The same steps (push sink, `PassiveBpEventScope`, `bp_searched_plan(site, extra)`, preparation,
  `ContPinFrame`, searched land, pre-casts, plan, activations, pop sink, `Finish`) are at:

  | Lines | Site | Difference |
  |---|---|---|
  | 92209-92221 | 0 | sets `apply_section = "cont0"` |
  | 93327-93343 | 1 | none |
  | 93928-93947 | 2 | merges leftovers before the plan; may truncate after |
  | 94016-94027 | 0 | none |
  | 94271-94291 | 6 | inside a `CantripOrderScope`; `Finish` runs **before** the pop, the others after; `"cont6"` |

  COUNTED: 12 `PassiveBpEventScope` objects and 13 `ContPinFrame` in the whole function. The other sites are in the colleague's half.
- **Why.** Forgetting one step is silent. The comment at 93935 records that the staged-draw copy had missed the shared pre-cast step.
- **Change.** `run_inline_continuation(site, origin, section, before_apply)` with an optional callback for the merge. `Finish` reads only the
  sink vector it was given, not the stack, so either order looks equivalent (READ, TS:86717-86756); keep the present order in the first step anyway.
  Destructor order matters: `ContPinFrame` now lives until the end of the block, so the helper's scope must end after the pop and `Finish`.
- **Play:** byte-identical. **Size** about -50 lines here. **Risk** low-medium. **Effort** M.

### TurnSolver_cpp_7x-6. Arming the deferred re-solve is a hand-written five-step sequence, 15 times (refactor)
- **Evidence (COUNTED).** `deferred_cantrip_resolve = true` is written at 15 places in the function: 92191, 92415, 92923, 93773, 93792, 93864, 94004,
  94297, 94640, 94674, 95959, 97546, 97763, 98425, 98782. Around it go `note_passive_deferred()`, the site pointer, the hand
  snapshot, a class flag, then sometimes `note_acq_nest_rearm()` and `live_d0_inline_arm()`.
- **Identical groups.** 92415, 92923, 93773 and 93864 are the same "acquisition" arming. 94004 and 94297 are the same "class flag, truncate if
  the node owns the site, note the asymmetry". 93792 differs on purpose: it clears the snapshot.
- **Change.** `arm_acquisition(def)` and `arm_deferred_class(def, site)`. Replace the three booleans `deferred_trick_armed`,
  `deferred_equip_armed`, `deferred_put_armed` by one site number with the precedence of `deferred_site_index` (88555).
- **Play:** byte-identical. **Size** about -25 lines. **Risk** low. **Effort** S for the first two helpers, M with the site number.

### TurnSolver_cpp_7x-7. The deferred land is held in about 14 loose locals plus a struct with the same fields (refactor)
- **Evidence (READ).** `karoo_deferred`, `karoo_land_name`, `karoo_fetch`, `karoo_from_top`, `karoo_exile_number`, `land_after_deferred`,
  `deferred_land_face`, `deferred_rad_mode`, `deferred_land_shock_pay`, `deferred_land_slot`, `deferred_watchers_seen`, `deferred_karoo_slot`,
  `deferred_karoo_every`, `karoo_slot_seen` (88672-88747). `ContSectionLand` (88712) carries the same name / fetch / face / rad / top / exile
  set for a continuation.
- They are filled by three near-copies (88894-88908, 88914-88920, 88927-88935). Then `bp_play_and_record_land` takes the same data as ten
  positional parameters (90176) and `PlayLandByName` as eight (88979).
- The names mislead: `karoo_deferred` is also true for an ordinary land with a searched position and for a human's positioned land.
- **Change.** `struct LandDropSpec { name, fetch, face, rad, top, exile }` with a `static From(const Plan&)`, used by the plan land, the
  continuation land, the record at 90194-90209 and `PlayLandByName`. Then `struct DeferredDrop { LandDropSpec land; ... }`. This is a good first
  piece of the frame split in TurnSolver_cpp_7-4.
- **Play:** byte-identical. **Size** about -40 lines, 80 touched. **Risk** low. **Effort** M.

### TurnSolver_cpp_7x-8. Human target picks are checked in some places and used raw in others (bug risk, refactor)
- **Evidence (COUNTED).** The target chooser is called 15 times between 91064 and 94376. Most sites check kind, bounds and
  legality. Three use the returned index with no bounds or legality check: burn on a creature (92678, then `battlefield[ci]` at 92686), creature
  exile (93661), pump (94076, then `battlefield[ti]` at 94081). The multi-target loop at 92574 checks bounds but not legality.
- **Effect.** The viewer normally sends legal choices, so this needs a stale or hand-edited choice (INFERRED). A recorded choice replayed on
  a board that has drifted is the likely source: it would write outside the vector instead of falling back to the default.
- **Change.** `int PickOneTarget(state, def, default_index, legal)`, returning the default for anything invalid. It fits 11 of the 15 sites;
  the X-spell, divided-damage and the two player-only sites (94360, 94376, themselves identical) need their own form.
- **Play:** autonomous identical. A recorded illegal pick would now fall back, so replay the references. **Size** about -60 lines. **Effort** M.

### TurnSolver_cpp_7x-9. "The physical card this spell leaves behind" is built nine times (refactor)
- **Evidence (COUNTED).** `Card self = def.card;` + conditional `PreservePhysicalIdentityFrom` + `m_number = cast_number` at 93289, 94469, 94493,
  94504, 94514, 94525, 94541, 94549, 94563. Three of them set the number only under an old-behaviour switch (`SpellCopyIdOn`, `GszShuffleCopyIdOn`).
- The neighbouring comments record three separate bugs caused by a copy that kept number 0: the Zenith shuffle, duplicate numbers after an Eldrazi
  shuffle, and the walk-buyback return.
- **Change.** `resolved_cast_copy(bool keep_number = true)`, one lambda. Keep the switches: old references depend on them.
- **Play:** byte-identical. **Size** about -30 lines. **Risk** very low. **Effort** S.

### TurnSolver_cpp_7x-10. Smaller duplicates (refactor)
- **Draw, count, lose on empty, report, log:** 92425-92435, 92750-92763 and 93203-93221. One helper `DrawForSpell(n)`. The modal draw loop
  (93709-93715) does not follow it: it stops when the library is empty and never sets `player_lost_on_draw` (CR 104.3c). `Unite the Coalition`
  (Five Colour) is the only modal card. It needs an empty library, so it is rare. Compare the EffectHandler copy before changing it.
- **Noncombat damage to the opponent:** the fixed-target paths call `RecordNoncombatDamageToPlayer`; the autonomous X-spell path (92536-92539) and the
  modal path (93697-93700) call only `MarkPlayerDealtDamage`, so Chandra's Incinerator would not see that damage. No current list pairs them (Midrange
  Burn and Prevent Damage hold the readers; Crackle, Comet Storm, Fall of the Titans and Unite are in other decks). One helper `DealFaceDamage(player, amount)`
  would replace six copies (92536, 92569, 92604, 92689, 93697 and the per-head form at 92459).
- **Remand logging:** 92246-92270 and 92286-92313 build the same cost text and report the same draws.
- **First opponent creature:** the same loop is at 90728, 92639 and 93610. The target choice at 90740-90748 is made again at 92616-92654.
- **Latent-deviation record:** five copies of the `g_devseq_latent_*` updates (89497, 89513, 90023, 98348, 98717). Only the first three were read.
  They differ in whether they count as "hard" and whether they call `DvsNotePassLatent`: 89510-89515 does not, 89499 and 90025 do, although the comment
  at 90025 says "every latent record folds in". Confirm that the omission at 89513 is intended.
- **Collected Orchard taps:** 90267-90276 and 90281-90291 have the same body.
- **Play:** byte-identical except the two marked rule gaps. **Size** about -90 lines together. **Effort** S each.

### TurnSolver_cpp_7x-11. Nine separate scans of the plan's actions at the start of every apply (inefficiency)
- **Evidence (READ).** TS:88262-88281 calls `LineCastCostTotal`, `LineReducerCredit`, `LineKeepBound`, `LineNoncreatureMv` (conditional),
  `LineOpensUnseenCasts`, `LineHasteTakerCount`, `LineNoncreatureLeftCount`, the `LineSeqScope` constructor and `PlanTrailFlipsFor`, each given the
  same `payment_plan.actions`. A nested or continuation apply pays for its own set.
- **Change.** First count how often each result is non-zero per deck. If the scans show in a profile, compute one `LineSummary` in a single pass and let the
  scopes take fields from it. Plans are short, so the gain may be small; do not do this on reading alone.
- **Play:** byte-identical. **Risk** low. **Effort** M.

### TurnSolver_cpp_7x-12. New sites of known patterns, and comments that are now wrong (docs, style)
- **Comments that would mislead a change** (the pattern of TurnSolver_cpp_7-6, but these state false facts, not only dead names):
  - 92841: "This site is the ROLLOUT, where g_play_sacrifice_chooser is always null, so the human prompt can never fire here". The real game now applies
    through this code, so the prompt can fire.
  - 92939: "no breakpoint/replay needed (the dug card is cast on a later turn)". The next comment (92948) says this was superseded and that
    the breakpoint is armed. Delete the first and keep only the recorded rejection of `MTG_ACQ_DIG`.
  - 94157-94206: 50 lines arguing that "exactly ONE card" reaches the call, with counts of `cards.json` that age with every new card. The call below it now also passes
    lens, scepter and anvil imprints, so the claim is out of date. Two lines are enough.
  - 88181: the note "searched Ponder disposition" sits on the Brainstorm line; it belongs to 88179.
  - 89881-89941: 61 lines of history before a four-line fallback. Move it to the design note and keep the rule: "a continuation the plan did not carry is EMPTY".
- **Volume (COUNTED):** 2,103 of the 5,637 lines read are whole-line comments, and 375 lines mention the executor, `EffectHandler`, "twin" or "lockstep".
- **Card name in code:** `"Innocent Blood"` is passed as a literal at 94388; use `def.card.m_name.str()` as the neighbours do.
- **Numbers as names:** `tapmode_choice` 2 to 8 select Worldfire payment scripts by bare number (88239-88247). An enum would do. `merged-bugs` and
  `merged-dead-code` already cover the scripts themselves.
- **Flags to add to the existing single question about old switches, not to delete on this evidence:** `MTG_CONDEMN_SEARCH` (88166),
  `MTG_CONDEMN_ALL_TURNS` (88158) and `MTG_BP_NODE_SHADOW` (89395). All default ON; no file in `test`, `scripts` or `tools` sets them; each is described in three or four
  documents. I did not read those documents closely enough to say whether the user closed them.

## Healthy, no action
- `bp_searched_plan` (89405-90171): a rank past the end, an empty list and a refused choice all end in the explicit EMPTY plan, so the idle pass is always there.
  The one `Solve` call (90130) carries its horizon permit and is limited to depth 0 or below.
- Searched pins are installed through scoped objects, and `-1` is documented for each.
- Replicate counts are a searched choice (TS:55874-55896). The greedy loop at 93052 runs only for the unpinned plain cast.
- Costs are paid in the right order for evoke, emerge, delve, Phyrexian mana and pitch, with the validity checks before any mana moves.

## Coverage
**Stretches the first reviewer did not read closely, in file order:** 88110-90340, 90700-91518, 91930-95065, 95285-96000, 96275-97752, 97806-98425,
98816-99200, 99290-100936, 101100-101345: about 11,270 lines. The first half by line count is the first 5,637.

- **Read here:** 88110-90340, 90700-91518, 91930-94520, all code lines. Comment blocks longer than about 260 characters were read only at their start,
  except the six quoted above. A wrong statement deep in a long comment would have been missed.
- **Left for the colleague:** from 94521 on. I looked at 94521-94575 only for item 9, and at the later line numbers in items 5, 6 and 10 only as search hits.
- **Checked outside the range:** `CreateTokenCopyOfCard`, `ResolveSquadCopies`, `PerformEtbDig`, `RecordNoncombatDamageToPlayer`, the replicate enumeration
  and `PassiveBpEventScope`. Deck membership comes from the primary checkout's `decks/`, main deck and sideboard not separated.
- **Not checked:** the EffectHandler and AIEngine copies of the same resolutions, line by line. No size, speed or play effect was measured.
