# s11fix-fcast: forecast quality in response windows (set11 review round 11)

Agent s11fix-fcast, 2027-01-01. Branch `wip/s11fix-fcast` off `origin/wip/s11fix-sb` (b1e93106d5 = int13j + vote fixes +
s11fix-burn + sb fixes). Inputs: s11fix-sb items 2, C, 5 (`git show origin/wip/s11fix-sb:logs/duel/s11fix-sb.md`),
logs/duel/set11-review/MBurn-Stompy.md and Cyclone-MBurn.md. Inference first: no build, no unit run. Syntax:
`logs/duel/s11fix-fcast-syntax.sh <tu>` (ctl-int13j's flags). One replay (F1, two jobs in one lane process) on the
int13j binary (= the set11 binary, `cmp` identical), scratch build/scratch/s11fix-fcast/F1/.

## Flags

| flag | default | kind |
|---|---|---|
| MTG_DUEL_FOV_MODEL_PRICE | **ON** | completeness (USER 12-31 "never shorter forecasts"): window forecasts search at the model budget; =0 = the old split price |
| MTG_DUEL_FC_EOT_WINDOW | **ON** | model completeness: the forecast side's searched end-step window in the development forecast (PlayForecast) |
| MTG_DUEL_FOV_EOT_WINDOW | **ON** | the same window in the window scorer's forecast games (FovForecast Y plies) |
| MTG_DUEL_FOV_LAST_PLY_WIN | **ON** | scoring bug fix: a responder win on the window forecast's LAST ply counts as a win (it scored as "neither") |
| MTG_DUEL_FC_EOT_TRACE | off | diagnostic: one `[fc-eot]` line per decided end-step point (site, turn, width, pick, keys, cpu_ms) |

## Item 1: starved forecasts in response windows -- FIXED (commit d97a5b59f2)

**Where the window's forecast budget came from.** Every generic window (GenericWindowY, the Force / Wave / counter steps,
the modal and active-side windows) scores its leaves with `FovForecast` (DuelRunner.cpp), whose two engine copies search
each decision of the forecast at `x_ms = FovForecastMs(r, xc.ModelBudgetMs())`, `y_ms = FovForecastMs(r, yc.ModelBudgetMs())`.
`FovForecastMs` was the "FORECAST PRICING" of duel-fov-audit.md 7.3: ONE decision's play budget split over the plies all
its forecasts play, `min(model, PlayBudgetMs / (fc_n x 2 x fov_turns))`, where `fc_n` is the window's leaf count
(`ex.CountLeaves`, set by each window just before its search; D4's `price_cfg` picks whose play budget). At the set11
shape (play 100, model 20, fov_turns 2): fc_n 2 -> 12 ms; fc_n 5 -> 5 ms; fc_n 6+ -> 4 ms and lower, floor 1. The
development forecast (PlayForecast) and every other scratch copy (SearchBoundary, the variant search) search
at the model budget, 20 ms. So a window's "hold it" branch, whose value lives in what the responder's copy does on its own
next turn, was scored by a copy with 1/5 to 3/5 of a main-phase forecast's search per decision, while the "use it now"
branch's value (the cast) was exact. R2 (s11fix-sb) showed the two windows of S11__MBurn__Stompy__00 at
`x_ms=y_ms=12` (A's r3 end step, 16 leaves) and `4`/`5` (B's r2 end step, 88 leaves).

**Fix.** `MTG_DUEL_FOV_MODEL_PRICE` (DEFAULT ON): `FovForecastMs` returns the side's model budget. Every leaf of every
window is still scored; each forecast decision now searches as much as a main-phase forecast's. `=0` restores the split
price (the A/B arm). `MTG_FOV_FC_MS` (the diagnostic override) still wins over both. The exchange's depth waves
(`ExchLeafFloorMs`) are unchanged: they admit deeper exchange plies, they do not price forecasts. Play change, completeness
(USER 12-31 "never shorter forecasts"), so default ON; not a prune.

**Measured (F1 = int13j with `MTG_FOV_FC_MS=20`, exactly the fix at set11's model budget 20 on both sides; baseline = R2
and the set11 batch, same binary).**

| window | leaves | old price | keys old -> F1 | window CPU old -> F1 |
|---|---|---|---|---|
| MBurn__Stompy__00 r2 B end step (Worldly Tutor) | 88 | 4-5 ms | pass `8/0/11/7/...` -> `8/0/9/40/...`; cast identical; same pick | 97.5 s -> 147.4 s (+51%) |
| MBurn__Stompy__00 r3 A end step (seq 39, Fireblast) | 16 | 12 ms | **identical** (all 16 leaves byte-identical) | 17.2 s -> 18.8 s (+10%) |
| Cyclone__MBurn__01 r5 B after-attackers + after-blockers (seq 62, Blaze) | 16 + 18 (+16 answer) | 8-12 ms | **identical** | 100.3 s -> 162.3 s (+62% raw; turn CPU ran +18-27% hotter in that run under lane contention, so ~+35-45%) |
| Cyclone__MBurn__01 r5 A after-cast (Remand) | 16 | 12 ms | identical | 12.0 s -> 20.9 s (+74% raw, ~+45%) |

(The MBurn__Stompy game's turn CPU matched R2 within +-10%, so its numbers need no correction.) **Verdict: the starved
price was NOT what decided seq 39 or seq 62** -- at the model budget both windows produce the same leaves and the same
keys; a forecast decision at 4-12 ms already finished the search it does at 20 ms on these boards (the per-leaf cost was
~1.1 s at 4, 5 and 12 ms alike). The defect behind both is item 3 below (plus item 2 for seq 62). The fix stays ON as
instructed (USER: forecasts are never shortened); its cost is +10% (2 leaves) to +51% (88 leaves) window CPU, and the
88-leaf window now takes ~147 s, past the 60 s per-move ceiling (USER 12-31). No sound share between the window's pass
branch and the main-phase forecast exists as things are built: the window's forecasts start from the window's own state
(the rest of X's turn, a K-determinisation of Y's library keyed to the window), the development forecast from the start
of X's turn with one determinisation per NC sample, so no game of one is a game of the other. See USER question 1.

## Item 2: forecast games never played the forecast side's end-step instants -- FIXED (commits d97a5b59f2, 50bdccf869)

**Mechanism (correcting s11fix-sb item 5's code read).** `RunDeferredOpponentEndStep` is not the gap: it is the passive
opponent's end-step HALF (discard, morph flips, delayed returns), and a forecast copy is never a duel real side, so
`RunTurnFrom`'s `opponent_turn` runs that half inline anyway. What the real duel has and no forecast had is the
NON-ACTIVE side's PRIORITY at the active side's end step: `duelhook::t_priority = &GenericWindow`, installed only on a
side's real turn (DuelRunner.cpp ~7860, DuelSplit.inc ~1593), where Stompy's Worldly Tutor (R2 line 470, `window end-step:
Worldly Tutor`) and Burn's end-step burn are cast. In PlayForecast Y's turns run back to back (`play_turn` ->
`RunDuelTurn`) with X notional, and in FovForecast both copies play with no priority hook, so Y's open mana at X's end step
did nothing. The copies' own searches do not plan for the point either: the W3-HOLD reaction walk needs a development
forecast (`ReactLive`), which a forecast copy never has.

**Fix (model completeness, DEFAULT ON).** `ForecastEndStepWindow` (DuelRunner.cpp): at the start of each forecast turn of Y
that follows an end step of X -- every regular turn of PlayForecast (`MTG_DUEL_FC_EOT_WINDOW`), and FovForecast's Y plies
after an X ply that reached X's end step (`MTG_DUEL_FOV_EOT_WINDOW`; x0 only when the scored window resumed before X's
end step and the H4 playout, lever off, did not already play it) -- Y's end-step menu is read with the reaction walk's own
EndStep point (`hold::ForecastEndStepWidth` / `ForecastEndStepTake`, DuelHold.cpp: a `Walk` with a one-rank pin; the menu
is the provider's DuelResponseMenu at Window::EndStep on a mirror of X, counters and multi-card pitches filtered as
there). The choice is SEARCHED the way the project's other end-of-turn decisions are (SearchBoundary: the fetch crack,
gifts, sweep windows): pass first, then each option, each applied to a COPY of Y's state and Y's next turn played on it by
a COPY of the forecast's engine (same settings, same determinised library), compared by BoundaryKey (alive, won,
DefenderLeaf, nonland mana value); exact ties keep the earlier candidate, so pass keeps every tie and doing nothing is
always a candidate. A taken option is applied to the forecast state and the point re-opens (re-priority) until pass
wins. An option's own resolution sub-choices take rank 0 = the provider's default (OwnerChoice 0; the window scorer's
leaf does the same). No nested window or forecast inside a candidate's playout. In PlayForecast the window runs inside
the turn's accounting, so end-step burn at X's face is that turn's `burn` and a flash creature is that turn's
development; in FovForecast it runs after the ply's `Project`, so its effects on X reach X through the ply's Diff.
Stated limits: an X permanent destroyed at the end step is not a ForecastEvent hit (the consumer's hit list records only
Y's casts in its turn); sub-choices are the provider default, not searched.
Not a greedy pick: every candidate (pass first) is played out and compared; the forecast games are opponent models whose
decisions are otherwise the copies' own searches. Empty menu (the common case: no instant, no open mana) = one menu read,
byte-identical play.

Tests (syntax-checked, unrun): test/unit/test_s11fix_fcast.cpp (width / pass / Brainstorm taken once / end-step Bolt
reaching the projection's life). test_duel_forecast_threat.cpp's Emrakul extra-turn case now pins the window off via
`DuelFcEotWindowForTest(0)` (its subject is the extra turn's round indexing; with the window the Wraith may be cycled at
X's end step, a real line in which Emrakul attacks inside round 1), plus a window-on run checking a round-1 Emrakul attack.
The parent must run the unit suite: other tests that play a forecast with open mana and an instant in Y's hand can move.

**CPU (not measurable without a build; estimate + how to measure).** A decided point costs `width` forecast turns of Y
(one per candidate; ~0.2-0.3 s each at model 20, e.g. R2 r3 B: dev_ms 7282 over 8 samples x 3 turns + the removal
alternatives). It opens only when Y ends a turn with open mana AND an instant-speed option, so Stompy (Worldly Tutor) and
Burn (held Bolt / Fireblast) pay it, EE / Merfolk rarely. Worst case, a Burn forecast whose every turn opens a width-3
point plays ~3x the turns (dev_ms up to ~3x in those rounds); typical should be far lower. In FovForecast each Y ply that
opens a point adds `width` Y turns to that leaf (~+25-70% per such leaf: a leaf is ~4 plies). Measure on the combined
build: `MTG_DUEL_FC_EOT_TRACE=1` (each point's width / pick / cpu_ms) and arms `MTG_DUEL_FC_EOT_WINDOW=0` /
`MTG_DUEL_FOV_EOT_WINDOW=0` for dev_ms / `[duel-gw] cpu_ms` (repros below).

## Item 3 (found here, the real cause of item 2 and half of item C): a win on the window forecast's last ply scored as no win -- FIXED

**Mechanism.** FovForecast's `won` key is "plies of the forecast left when the responder won (earlier = larger); else 0",
computed as `kPlies - ply` with `kPlies = |schedule| - 1`. The set11 schedule is "XYXY" (fov_turns 2, no closing X ply), so
y1 = ply 1 -> won 2, but y2 = ply 3 -> **won 0**, identical to "no win", and `outcome = won != 0 ? 2 : 1` leaves the leaf at
1 (neither). (A closing X ply has the same hole.) So every window's HOLD branch, whose kill naturally comes on the
responder's later turn, had its kills erased, while an act-now branch that kills a turn earlier kept its.

**Evidence (leaf-by-leaf, `build/scratch/s11fix-fcast/tools/leaves.py` over the FOV dumps).**
- S11__MBurn__Stompy__00 seq 39 (R2, A's r3 end-step window, 8 worlds x {pass, Fireblast the Archdruid}): the PASS branch
  kills Stompy on y2 in **4 of 8** worlds (Stompy at -2, -2, -2, 0) and leaves it at 1 in 3 more; the Fireblast branch
  (both Mountains gone, a dead hand) never kills (Stompy at 5-15). Recorded keys: pass `8/0/13/...` vs Fireblast
  `8/0/15/...` -- all 16 leaves "neither", so the DefenderLeaf tier decided. Correctly scored, pass = 4 wins (outcome 12)
  vs 0 (outcome 8): the window passes. **So item 2's end-step Fireblast is this bug, not a starved copy**, and
  `MTG_DUEL_EOT_SACBURN_DEFER` (s11fix-sb, OFF) is unnecessary for seq 39: with the fix the shot loses on the outcome key
  itself. (Whether the lever still buys anything elsewhere: no case is known; recommend not adopting it.)
- S11__Cyclone__MBurn__01 seq 62 (F1 at 20 ms = the set11 keys exactly, below): the PASS branch kills Cyclone on y2 in
  **all 8** worlds (read as `8/0`: eight "neither"); the 1+1 Blaze branch kills on y1 in 3 worlds (Burn's r6 deals exactly
  the 9 left after the Blaze's 1) and on y2 in the other 5. Fixed keys: pass 8 wins / won 8, Blaze 8 wins / won 11. Both win
  every world (equal on the win-probability key, USER 12-26), the Blaze still leads on speed alone. The other half of
  item C is item 2's gap in the window scorer: the pass branch never cast Burn's Bolt at Cyclone's END STEP (x0 reaches it;
  no priority there), which is exactly what the reviewer names as the better line. With MTG_DUEL_FOV_EOT_WINDOW the pass
  branch's y1 starts after an end-step Bolt (Cyclone 10 -> 7), so its r6 kills no longer need the Blaze's 1 damage. Whether
  that flips the decision needs the combined build (repro below).

**Fix.** `MTG_DUEL_FOV_LAST_PLY_WIN` (DEFAULT ON; =0 the old keys): `won = kPlies - ply + 1` (every win >= 1; each win's
value is one more than before, so the order among wins is unchanged and the last ply now counts). Scoring bug fix, a play
change for every window whose branches kill on the last ply; not a prune.

**Item C's landfall question (s11fix-sb question 3).** Not needed as a restriction: the starvation premise is refuted (the
copy DOES play the 3+3 landfall Blaze on y1 whenever its world draws a land: F1 worlds with 3 Mountains on y1 have no Blaze
left in hand and Cyclone at 1), and what hid the pass branch's value was items 3 and 2. If the combined build still casts
the 1+1 Blaze there, the remaining reason is speed-only (equal win counts), which the USER's win-% objective already ranks
below win probability -- a question about the `won` tie-break, not a landfall rule.

## Repros for the combined build (int13k-style binary, `MTG_PGO=0`, the set11 manifest job with `stop_after_round`)

Every fix here moves forecasts, so a game may diverge before the target round; the signature below is for the target
window if reached, else read the same window type in the round that has it.
1. **Item 3 (seq 39):** S11__MBurn__Stompy__00, stop_after_round 3, `MTG_FOV_DUMP=1`. Expect A's r3 end-step
   `[duel-resp] ... window end-step: pass` (no "Fireblast (sacrificing two Mountains) -> Elvish Archdruid"); pass leaves
   that kill on y2 now read keys `2/1/...` (won 1), Fireblast leaves `1/0/...`. Control `MTG_DUEL_FOV_LAST_PLY_WIN=0`:
   the shot returns (keys `8/0/13/...->8/0/15/...` as set11).
2. **Item C (seq 62):** S11__Cyclone__MBurn__01, stop_after_round 5, `MTG_FOV_DUMP=1 MTG_DUEL_FC_EOT_TRACE=1`. B's r5
   after-blockers window: pass keys carry wins (outcome 16 instead of 8), and `[fc-eot] site=fov ... pick>0` lines show the
   pass branch's end-step Bolt. Expected: pass (Blaze held for the r6 landfall) or, if the Blaze is still cast, equal win
   counts with the Blaze ahead on `won` only (then USER question 2).
3. **Item 2 (PlayForecast):** S11__Stompy__MBurn__00, stop_after_round 3, `MTG_DUEL_FC_EOT_TRACE=1 MTG_DUEL_FC_TRACE=1`.
   Expect `[fc-eot] site=fc` lines in Burn's forecasts of Stompy for the samples holding Worldly Tutor with a Forest open,
   picking the Tutor (the Hoof then drawn in that forecast turn); the CPU arm `MTG_DUEL_FC_EOT_WINDOW=0` for dev_ms.
4. Unit: test_s11fix_fcast.cpp (new), test_duel_forecast_threat.cpp (Emrakul case, window pinned off + a window-on
   check), test_duel_sweep_s1.cpp (forecast switch records; should be unaffected). Nothing here was compiled or run
   beyond `g++ -fsyntax-only` (all changed TUs RC=0).

## USER questions (defaults taken)

1. **Window forecast price (item 1).** At the model budget the measured windows gave identical decisions (3 of 4 windows
   byte-identical leaves) for +10% to +51% window CPU; the 88-leaf Stompy end-step window went 97 s -> 147 s, past the
   60 s ceiling. Keep the model price (your "never shorter forecasts") or restore the split price for windows?
   [Default taken: model price ON, per the ruling; `MTG_DUEL_FOV_MODEL_PRICE=0` restores the old price.]
2. **Speed tie-break among equal win counts (item C).** With item 3 fixed, seq 62's two lines both win all 8 worlds; the
   1+1 Blaze leads only because 3 worlds kill a turn sooner. Under win-% first (USER 12-26) is "faster" the right next
   key in a response window, or should an equal-win tie go to the line that keeps the card (the pass)?
   [Default: unchanged, `won` (speed) after outcome.]
3. **`MTG_DUEL_EOT_SACBURN_DEFER` (s11fix-sb, OFF).** Item 3 removes its case (seq 39); recommend NOT adopting it (leave OFF,
   or delete it once the combined build confirms seq 39 passes). [Default: OFF, unchanged.]
