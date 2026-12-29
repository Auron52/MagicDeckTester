# s7fix-ce: Cyclone vs Enchanted Evening review fixes (set7)

Branch `wip/s7fix-ce` off `origin/wip/ctl-int12` 46c9f370f (int12d). Inference only: no build, no engine run, no unit-test
run. `g++ -fsyntax-only` (int11 compile_commands flags, script `build/scratch/s7fix-ce/syntax.sh`) rc=0 on
`src/ai/AIEngine.cpp`, `src/ai/duel/OpponentResponses.cpp`, `test/unit/test_s7fix_ce.cpp` (NcK.h through them).
Source review: `logs/duel/set7-review/Cyclone-EE.md`. Traces are from int11g; every mechanism re-checked on int12 code.

Commits: f1cdfafd9 (code + units), then this log + `docs/design/duel-counter-hold-value.md`.

| item | class | default | lever |
|---|---|---|---|
| 1 land-only candidate missing from the NC-K vote | completeness fix (budget re-pricing only) | ON | `MTG_NCK_LAND_TWIN` |
| 1 rest (pass beats land-only on one world) | already covered by vote group (`MTG_NCK_RESCORE_NW`) / in-model; no fold (not provably sound) | - | - |
| 2 Remand on cheap enchantments, Opalescence tie | design `docs/design/duel-counter-hold-value.md` | - | (proposed `MTG_DUEL_WINDOW_HELD_COUNTER`, OFF) |
| 3 Calming Verse sweeps own board | no defect found in code; valuation + cast-order observation | - | - |
| 4 second counter on an already-countered spell | sound fold | ON (human exempt) | `MTG_EXCH_REDUNDANT_COUNTER_FOLD` |
| 5 redundant Cyclone cycle / life before Cyclone | analysed; no clear defect | - | - |

## Item 1: free land drops lost in the K=8 vote

**Mechanism.** The NC-K vote (`AIEngine.cpp` ~5440-6100) offers as candidates each world's own proposal, `<pass>`, and the
budget-staged completeness rounds. A land-only plan ("play this land, cast nothing") is a candidate only when some world
PROPOSES it. When every world proposes "land + spells", the vote compares those against `<pass>` with no land-only option
between them: S7__Cyclone__EE__01 r4 seq 48 candidates were {Tarn+crack+Brainsurge+Curator} (bound-dropped),
{Tarn+crack+Curator} `T7 T7 nw T6 T6 T6 T6 T6`, `<pass>` `T8 T8 T8 T7 T8 T7 T7 T8` (played: no land at all). Whenever
the casts lose to pass on noise, the land is lost with them.

**Fix (f1cdfafd9).** `nck::LandOnlyTwin` (`src/ai/NcK.h:499`): for each world's proposal whose root plan plays a
search-decided land, build the same land drop with no casts (land, fetch target, MDFC face, from-top / from-gy flags,
`rad_mode` entry pin, `land_exchange_pin`, float-city legend keep), and add it as a candidate (`AIEngine.cpp:5545-5557`,
right after `<pass>`), with `nck::LandTwinLine` as its line for the unscored-winner path. Skipped when the proposal is
already land-only (same key) or plays no / a heuristic land. Each world scores the twin under the root FilterScope like
any other candidate; `EnumeratePlansWithLand` already emits the per-land idle baseline, so the twin is findable in every
world.

**Class.** Completeness: the candidate was missing from a finite-budget vote. It adds candidates, removes none, and the
idle pass is untouched. It is not a "land is free" fold: the twin must win its samples. Cost: up to one extra
candidate per distinct land in the K proposals; it shares the budget-staged scoring, so a tight budget re-prices
rather than drops it. Default ON (completeness, not a heuristic); `MTG_NCK_LAND_TWIN=0` restores int12.

**Why no fold "land-only >= pass".** It is not provably sound in this model: a fetch shuffles away a top set by LTP or a
Curator scry (EE__Cyclone__00 r5 seq 57: Tarn T11 vs pass T8 in world 1 after LTP set the top), EE + Opalescence makes
lands creatures that a sweep kills, Calming Verse's untapped-land clause depends on lands in play, Brainstorm put-backs
and discard want lands in hand, and fetch/shock life matters against Burn. So it stays a vote decision. EE's
`MTG_EE_LANDDROP_P2` (remove the idle pass while a land is held) stays OFF: it conflicts with the hard rule and is the
USER's call. A Cyclone P1 arm would need an A/B first.

**The other instances.**
* EE__Cyclone__00 r4 seq 44 (pass `T7 T10 T8 T10 T10 nw nw T11` vs Tarn `T8 T10 T10 T10 T11 nw nw nw`) and seq 48
  world 2: the deciding cells are no-win; int12 already re-scores deciding no-win cells at 4x budget
  (`MTG_NCK_RESCORE_NW`, **already fixed by vote**, refined by ee).
* EE Forest cases (Cyclone__EE__00 seq 86 world 3 T15 vs T14; EE__Cyclone__00 seq 91 world 7 T10 vs T9, seq 98
  world 1 T13 vs T12): pure pass vs land-only, one world one turn. In-model reasons exist (Opalescence-animated lands,
  Verse); otherwise budget noise. This is the P2 domain (USER's).
* Cyclone__EE__00 seq 62: two CAST plans (with / without Lounge) one turn apart on two worlds; noise between distinct
  plans, not a tie, not a land-only gap.

**Repro (combined build, `MTG_NCK_TRACE=1`).** S7__Cyclone__EE__01 r4 seq 48: the cand list must contain a
`land=Scalding Tarn...` candidate (no casts). Also look at EE__Cyclone__00 r4 seq 44, Cyclone__EE__00 seq 86,
EE__Cyclone__00 seq 91/98 (new land twin candidates where proposals were land+casts).

**Units.** `test/unit/test_s7fix_ce.cpp` case 1: twin key `land=Scalding Tarn` from Tarn + Curator `#tap1`; fetch target
and rad_mode carried; no twin for no-land / heuristic-land / already-land-only plans; `LandTwinLine` shape.

## Item 2: Cyclone Remands cheap enchantments; pass and Remand tie on Opalescence

**Mechanism.** The window scorer `FovForecast` (`src/duel/DuelRunner.cpp` ~5090-5220) plays the rest of the active
side's turn (`PlayOutFrom`) and then the forecast turns, with **no response windows inside** (its comment at 5090). A
held counter can therefore never be cast inside the leaf, and `FovScore` does not price cards in hand. Remand replaces
itself, so spending it on anything with any tempo effect is >= holding it: Sprawl keys Cyclone__EE__01 seq 68
`8/0/14/-5/3002/169/-63 -> 8/0/16/-11/8000/281/-79`; Cyclone__EE__02 seq 42 `...1981/3002/124/-73 ->
...1982/4000/116/-54`; EE__Cyclone__01 seq 85 `0/0/9/2004/-5004/-65/-78 -> 0/0/10/2998/-4000/-28/-60`. The window
cannot see "hold it for the Opalescence / Wave later this turn".

Opalescence seq 107: all seven keys equal (`6/0/12/4/-3/59/14`). Checked that the counter IS applied (`finalize` ->
`MoveCounteredSpell`; the continuation does not push the countered spell), so the futures converge: EE re-casts
Opalescence next turn and the loop ends in the same position at the forecast end. Pass wins ties, which is the
conservative outcome; no clear defect.

**Fix.** Design `docs/design/duel-counter-hold-value.md`: option A, a responder counter playout policy at the active
side's later casts inside the leaf's current-turn continuation (a permitted beyond-search greedy, like W3-HOLD H4),
lever OFF until a held-out A/B. Ties to `duel-hold-vs-deploy.md` H4.

**Repro.** S7__Cyclone__EE__01 seq 107 with `MTG_FOV_DUMP=1`: confirm the two candidates' end states are equal
(convergence) and not a scoring defect. Seq 68 and Cyclone__EE__02 seq 42 are unchanged by this branch.

## Item 3: Calming Verse sweeps EE's own board (Cyclone__EE__00 seq 115-117)

**Mechanism.** `ResolveCalmingVerse` (`SpellEffects.h:29800`): with VK it taps all lands into the float first. An
uncracked fetchland has no mana ability, stays untapped, and so clause 2 (destroy the controller's own enchantments when
they control an untapped land) fires: the literal rules, correct. The chosen plan (cand 0: Heath#53, Verse>VK, Wave,
Heath#56 left uncracked) scored `T13 T15 nw T15 T13 T14 nw T12`; the crack-both-first plan (cand 4)
`T13 T15 nw T15 T13 T15 nw T12`. Cand 0 won on world 5 by one turn.

* **Not an executor reorder.** Both the executor and the rollout rank-sort casts by the USER-adopted EE duel cast order
  (Parallax Wave rank 100 before Calming Verse 130; `AIEngine.cpp` "Reorder by CastOrderRank", lockstep), so the scored
  line was Wave-then-Verse too. The `[fd]` label prints plan order, not executed order (display gap only).
* **Valuation blind spot.** Losing its own Wave, two Sprawls and Wild Growth did not move EE's win turn in the sampled
  worlds; Cyclone's instant-speed answers are not seen by EE's own-turn model. This is the win% objective theme
  (`duel-horizon-and-win-probability.md`), not a local defect.
* **Not a fold.** Cracking both fetches before Verse is not provably dominant (VK's pre-float colour rule; library
  thinning order), so no prune.
* **Observation for the USER-owned cast order (measurement, not a proposal to adopt):** Verse ranks after enchantments
  cast in the same plan, so a plan that casts Wave and Verse together always sweeps the fresh Wave when a land is left
  untapped. Measuring a "Verse before same-turn enchantments" order is cheap if the USER wants it.

**Repro.** S7__Cyclone__EE__00 seq 115-117 (`MTG_NCK_TRACE=1`): with land twins the cand set may change; check cand 0 vs
cand 4 scores.

## Item 4: second counter on a spell the responder's own counter already targets (EE__Cyclone__01 r6 seq 85-86)

**Mechanism.** `opresp::ExchangeMenu` (`OpponentResponses.cpp` ~5049) offered every hand counter at every live spell
object, including object 0 while the responder's own unanswered Remand #12 already targeted it. Countering a spell that
the same player's identical counter will counter anyway does nothing more (if the first counter is itself countered,
the second could be cast THEN, at the deeper node; the exchange's stacking waves make that line reachable).

**Fix (f1cdfafd9).** `RedundantSameCounter` (`OpponentResponses.cpp:5062`): skip a Hard / Remand / LibraryTop counter at
target T when a live stack item controlled by the same holder, with the SAME card definition, already targets T. Human
sides are exempt (the viewer shows the full menu). Hooked at 5113 after the existing prunes.

**Class.** Sound fold, default ON (`MTG_EXCH_REDUNDANT_COUNTER_FOLD=0` off). Same definition only, so a Counterspell
behind a Remand (different outcomes: graveyard vs hand) is still offered. The deferred line (cast it after the first is
countered) stays at the deeper node, so nothing becomes unfindable.

**Repro.** S7__EE__Cyclone__01 r6 seq 85-86: the exchange line must no longer contain a second
`[Y: Remand -> Exploration]`; only one Remand is spent.

**Units.** `test_s7fix_ce.cpp` case 2: folded with Remand#12 on Exploration; offered when human, when the first copy is
gone, and when the first item is a Counterspell; with {Exploration, Brainstorm(Y), Counterspell(X -> 1), Remand(Y -> 2)}
Remand at 0 is offered and at 2 folded.

## Item 5: minor items

* **Redundant Cyclone cycle bottoms a scried Ulamog (EE__Cyclone__00 seq 150).** The decision was unanimous
  (`nc-k T13 agree0=8 proposed=1 cands=1`), so no vote was involved. The Curator scry trigger resolves before the
  enchantment walk, and the walk bottomed Ulamog/Emrakul while casting a second Cyclone with one already out. Needs a
  replay to tell a scry-choice defect from a legitimate line (the second Cyclone is a hedge against removal); no clear
  defect from the trace. Repro: seq 150 with the scry decision logged.
* **Life paid to Wraith / shocks before a Cyclone.** The objective issue: the win-turn leaf does not price life until it
  matters (DR death-turn key and life levers already exist in int12). No code.

## Not covered

Pitched Force of Vigor at EE's end step: the deferred "no end-step digit in the own-turn search" design
(`duel-own-turn-search-gaps-eot-and-added-permanents.md`), skipped per the brief.

## Single-game repros the combined build must confirm

1. S7__Cyclone__EE__01 r4 seq 48: a land-only `land=Scalding Tarn` candidate in the vote (`MTG_NCK_TRACE=1`).
2. S7__EE__Cyclone__01 r6 seq 85-86: one Remand, not two, on Exploration.
3. S7__Cyclone__EE__01 seq 107: `MTG_FOV_DUMP=1`, equal end states (convergence).
4. S7__Cyclone__EE__00 seq 115-117 and EE__Cyclone__00 seq 44/91/98, Cyclone__EE__00 seq 86: vote tables with the land
   twins.
