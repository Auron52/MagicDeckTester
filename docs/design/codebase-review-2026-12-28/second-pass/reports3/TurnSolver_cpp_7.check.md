# Check of TurnSolver_cpp_7x.md and TurnSolver_cpp_7y.md

Method: read the cited code in the snapshot, grepped the tree, read deck lists from the primary checkout. Nothing was built or run, so
no bug here has a reproduced game. `TS` = `src/ai/TurnSolver.cpp`, `SE.h` = `src/core/SpellEffects.h`.

**Five corrections change what should be done:**
- **7x-1:** the proposed helper is the wrong fix. It would apply token doublers, which the rules do not allow here.
- **7x-8:** the out-of-bounds risk is refuted. The chooser can only return options built from the live board.
- **7y-1:** the proposed gate would stop counting an occurrence that breakpoint numbering depends on.
- **7y-2:** the limit is real but narrower than the title. It applies only to a look made inside another look's continuation.
- **7y-4:** `SacOutletLive` is not a drop-in check for ordinary outlets.

| id | verdict | in one line |
|---|---|---|
| 7x-1 | corrected | Real modelling gap, no live effect found in Slivers; use a different fix |
| 7x-2 | confirmed | Three gates plus Needle Drop skip the drop list; more silent gates exist nearby |
| 7x-3 | corrected | `back()` is unsafe, but the wrong-answer case is narrower than stated |
| 7x-4 | confirmed | `apply_vial` runs only the legend rule; latent |
| 7x-5 | confirmed | Five copies; `Finish` order is harmless |
| 7x-6 | confirmed | 15 arming sites, line numbers exact |
| 7x-7 | confirmed | Loose locals, three fills |
| 7x-8 | corrected | Duplication real, bug refuted |
| 7x-9 | confirmed | Nine sites, line numbers exact |
| 7x-10 | corrected | Third draw block is not the same; the other parts checked hold |
| 7x-11 | confirmed | Nine scans; cost unmeasured, as the report says |
| 7x-12 | confirmed | The quoted comments are stale |
| 7y-1 | corrected | Gate and stale reason are real; the replacement condition is wrong |
| 7y-2 | corrected | Nested looks only |
| 7y-3 | corrected | Both sites real; the echo skip needs more conditions, AnimateLand can be worse |
| 7y-4 | corrected | Pay-first order is real; one named helper does not fit |
| 7y-5 | confirmed | Five filters in a row |
| 7y-6 | confirmed | Three cycle bodies; only the chain skips staged cards |
| 7y-7 | corrected | Table is fair, but row 5 is not a leftover restriction |
| 7y-8 | confirmed | Including the two `a.sac_source_id` uses |
| 7y-9 | confirmed | Third Garth copy runs only with the lever off |
| 7y-10 | confirmed | A cast without `def` is dropped when a Medallion is present; latent |
| 7y-11 | confirmed | Items checked hold; three not checked |

## Details: 7x

**7x-1.** TS:93055-93057 copies `perm`, sets number 0, pushes, and does nothing else. `is_token` stays false and no enter trigger fires.
- **Reach is smaller than stated.** `cards.json` says Hibernation Sliver's bounce ability is "not modelled", so the bounce half of (a) cannot
  happen in `decks/Slivers`. That list has no sacrifice outlet either. I found no live effect there; call it latent.
- **The proposed helper is wrong.** `CreateTokenCopyOfCard` (SE.h:13434) doubles through `DoublerShift`. A copy of a permanent spell becomes
  a token as it resolves and is not "created" (CR 608.3f), so Doubling Season must not double it. The helper also does not fire the copy's own
  enter trigger, which a resolving copy should get.
- **Better change.** Keep the loop. Set `is_token = true` and `m_number = state.next_token_number++`, then call `FireEtbWatchers` and
  `FireOwnEtbTriggers` on the new slot. `perm` is a local, so reallocation is not a problem. Read the rules skill first.

**7x-2.** The gates at TS:91153, 91169, 91186 and 90772 do not push to `g_enum_drop_names`; TS:90670 and 91319 do. The counter's readers are the
diagnostics the report names. The Aura-host gate (90768) and the awaken gate (90783) return with no report at all, so the helper should cover them.
The cast-cap path never increments the counter or calls the slot probe. A shared helper would add both, and the slot probe is not only a label:
check its readers before calling autonomous play identical.

**7x-3.** The pointer is used for two things: to exclude the creature itself, and for the label text.
- Staunch Crewmate has no `etb_dig_requires_subtypes`, so only its label could be wrong.
- Acclaimed Contender counts itself only if the permanent at the back is not another Knight. If it is a Knight token, the answer is still "yes".

**7x-4.** `apply_vial` (TS:89013-89120) has none of the drains. `FireOwnEtbTriggers` drains look-top itself (SE.h:18694). A scan of the 13 Vial
lists for bounce, exile-until and look-top parameters found only Risen Reef among creatures.

**7x-5.** `Finish` (TS:86741) reads `sink->size()` from its own pointer and the state, never the sink stack. Counting declarations gives 14 `ContPinFrame`, not 13.

**7x-8.** The three sites (92677, 93660, 94075) do use the index unchecked. The only chooser for real play (`src/main.cpp:9245`, ordinary path at the end) enumerates options
from the live board and returns `opts[chosen].targets`. An out-of-range saved choice falls back to the default option there. A stale recorded
choice therefore picks a different legal target; it cannot index outside the vector. What is left is an optional tidy-up, low priority.

**7x-10.**
- **Draw blocks.** 92425 and 92750 match. 93203 also handles draw-X, and it does not write `g_apply_logger`. One helper would need a logging
  argument, or it could log a draw twice.
- **Modal draw loop** (93709): stops on an empty library and never sets `player_lost_on_draw`. Confirmed.
- **Missing `RecordNoncombatDamageToPlayer`** at 92536 and 93697: confirmed. That helper also calls `MarkPlayerDealtDamage`, so replace the call rather than add to it.
- **The omission at 89513** is inside a block that needs `MTG_BP_DEV_SEQ_ALL`, which is default OFF. It cannot affect shipped play.

**7x-12.** 92841, 92939, 88181 and the "exactly ONE card" text are as quoted. All three flags default ON and are documented as `=0` reverts. They belong
under the standing question on old switches (`merged-dead-code.md:290`), as the report says.

## Details: 7y

**7y-1.** The gate `bp_seen == 0` is at TS:98265, 98261, 98239 and 98571. The executor that justified it is gone (AIEngine.cpp:5827-5830). An
activation opened by an inline continuation's own cast is therefore not reachable through site 9.
- **The proposed condition is unsafe.** Today an *untargeted first* occurrence is still counted. TS:98279-98293 says so, and `bp_seen_shadow` numbers node
  children on that basis (`site9-continuation-index-mismatch.md`). Opening only when targeted would stop that count and shift every later index,
  which is the bug that document fixed.
- **Use instead:** `bp_seen == 0 || plan.bp_all || BpChoiceAt(plan, bp_seen) >= 0`. Leave the shadow line alone: a base plan has no choice, so the targeted
  test means nothing there.
- **One more part is needed.** The wave walker only builds a variant for a later index if the occurrence is recorded in `g_bp_seen_latent`, as
  TS:98348 and 98717 do. Without that record the new gate never fires. The report does not mention this.
- 98571 is paired with `bp_seen == 1` at TS:98701, so it must change with it. Effort M is fair; more than 10 lines.

**7y-2.** `s_snow_look_depth` is raised only while a look's searched continuation is applied (TS:97036). Two looks that are both activations of
the main plan each run at depth 0, and a variant with `bp_at = 1` can use the second find. What is lost is the find of a look made *inside* the first
look's continuation. Main phase 2 may still use it.
- `snow-breakpoint-degeneracy.md` section C calls the cap deliberate, so the USER decides, with a measurement. The report says this too.
- The stale comments at TS:96982 and 97103 are confirmed.

**7y-3.**
- **AnimateLand** (TS:97424): confirmed. A payment that eats a creature fires death triggers (SE.h:55783), which can add a permanent and reallocate the
  vector, so `p` can dangle, not only name a neighbour. Neither Mutavault list has such a payer.
- **Echo** (TS:100731, AIEngine.cpp:2266): the `++i` is real. A skip needs the payment to remove an earlier permanent *and* the very next permanent to
  owe echo. Goblins has one Mogg War Marshal and one Stingscourger, so this is very rare.
- **The two worlds differ in the outcome.** The real game calls `ResolveEchoUpkeep` again at the start of main 1 (AIEngine.cpp:4811), so it resolves the
  skipped echo that turn, after the draw. The rollout leaves it for a later upkeep. The report gives only the second outcome.

**7y-4.** Every listed branch pays before any check. Pod also loses its life payment when `PerformPodActivate` returns false (SE.h:31247-31252).
- `SacOutletLive` (SE.h:30179) is documented as the test for *discard-cost* outlets: a baked victim that is gone means "do nothing". I did not
  establish that the ordinary outlet treats a missing victim that way, so using it could refuse activations that work today.
  For ordinary outlets, check only that the source is still there.
- "Only better" is an expectation, not a result: test it as a play change.

**7y-6.** Staged test at TS:94928; none at 96291 or 98924. No current list I scanned holds both a cycling card and an impulse or staging card, so the
drift is latent.

**7y-7.** The first four rows match the code. Row 5 (TS:95031) is not a restriction at that place: the comment explains why site 4 *does* continue a canon seed.
The open question is whether the other sites should still skip it.

**7y-8.** `src_id` differs from `a.sac_source_id` for a source cast in the same plan (`ResolveHandSourceActivation`, TurnSolver.h:1168).
TS:96939 and 97166 use the raw number. The first can lose the repeats of such a source.

**7y-9.** Garth at 97741 runs only when `!GarthOrderedEnabled()`; the default is ON (EngineFlags.h:2423) and the ranking document records it as adopted.
No file in `test`, `scripts` or `tools` sets it. `EngineFlags.h:2405` still says "DEFAULT OFF" (already in `merged-style.md:59`). Removing the
lever also touches ManaPayment.cpp:5280 and TS:57797, 57835, 80581, 80852, 81317.

**7y-10.** TS:101323 keeps only indices with a `def`, and the medallion list never holds one without, so such a cast is lost from every order, the identity order included.

**7y-11.** Checked and confirmed: direct life subtraction (TS:91330, 96553, AIEngine.cpp:8572), the three `LandPlayOptions` fills, the aura-swap log name, the chain's
recast by name, and the `.str()` lookup. The put-branch lookup now runs only after cheap tests pass, so its cost is small.
Not checked: the four repeated predicates, the site-9 gate item, and whether using `PayNoEvents` changes any current deck.

## Already reported
No finding duplicates an entry in `merged-*.md`. Related entries: `merged-bugs.md` row 9 (a different echo defect), `merged-style.md:28` (stale executor comments) and
`merged-refactor.md:232` (splitting this function).

## Not checked
The "Healthy" sections, the line-saving estimates, and the coverage claims beyond the counts above.
