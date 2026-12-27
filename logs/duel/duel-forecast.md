# Duel development forecast: Unpredictable Cyclone's forecast read "burn=0 atk=0" (2026-12-27)

Branch `wip/duel-forecast`, based on `origin/wip/ctl-int9` 18efb911a. Owner: the duel forecast fix agent (set6 review).

## The defect

In set6 `CEN__Cyclone__EE__00`, EE's forecast of Unpredictable Cyclone read `burn=0 atk=0` on every round. So EE valued
holding an answer at zero, and at round 3 it spent Oblivion Ring on its own Utopia Sprawl and lost.

## Root cause: a library reader's forecast decks the forecaster at the first notional draw

**Census (probe_ctlint5 `batch.err`, every `[duel-dev]` line).** Cyclone's forecast was `turns=1` in 66 of its 74
forecasts. Only 8 ran the 3 requested turns. Every other deck's forecast ran 3 turns, unless it killed first.

**Mechanism (E8, library on the wire).**
- Unpredictable Cyclone reads the opponent's library: Ulamog, the Ceaseless Hunger has `attack_exile_defender_top`, so
  `ReadsOpponentLibrary` is true. Its views therefore carry the opponent's library (`HiddenLibrary`), and its state
  holds `opponent_library_dealt = true`. That flag is sticky.
- The development forecast projects X's public view onto a copy of Cyclone's state:
  `MakeForecast: Project(st0, xv)`. The view `xv = Snapshot(X.st)` had `has_library == false`, so `Project` emptied
  `players[1].library`.
- In the forecast's first turn, X's notional draw (`EndOfTurnDrawHead1`) found the library "dealt" and empty. It set
  `opponent_decked`, so `OpponentHasLost` was true.
- The forecast stopped after one turn, recorded as a win for Cyclone. Worse, inside the forecast every Cyclone search
  saw every line win that turn, so it developed nothing: no burn, no attacker.
- The FoV scorer (`with_lib`) and the end-step sync (`CarryProjectedLibrary`) had been fixed for exactly this hazard
  before. The development forecast had not.

**Trace evidence.** A diagnostic duel run as a unit test, with the set6 configuration and `MTG_DUEL_FC_TRACE=1`,
reproduced the probe line for line: `[duel-dev] ... round=1 by=A life=20 turns=1 [burn=0 atk=0 perms=2]`. Every
Cyclone forecast sample ended turn 0 with the same line:

```
[fc-trace] ... sample=0 turn 0 casts=[] ... x_lost=1(life=20 decked=1 effect=0)
```

All 8 samples of a round's K=8 joint forecast show it.

## What EE's round-3 root saw (the consumers)

The forecast is read in three places:
1. `LookaheadOpponentCombat` (DuelChannel.cpp). This is the main consumer. Inside the side's rollouts, at each notional
   opponent turn `k`, it applies forecast turn `k`'s burn, its casts (develop) and its attack. Beyond the forecast's
   end, only the opponent's current board attacks.
2. The DuelHold walk, `hold::Walk`: our reactions to forecast events.
3. FovForecast's copy, `x_fc`.

There is no separate "SWL" or "plateau" consumer in the code.

At EE's round-3 root, Cyclone's forecast had one turn. In that turn Cyclone cast nothing, burned 0 and had no combat,
because it had already "won" by decking. So the lookahead's k=1 read added nothing. For k>=2 the lookahead was beyond
the forecast, and Cyclone had no creature on board, so nothing attacked either. Every EE line therefore saw Cyclone
do nothing for the whole horizon. Holding Oblivion Ring was worth exactly 0, and spending it on Utopia Sprawl cost
nothing visible.

The new `[fc-read]` diagnostic (`MTG_DUEL_FC_TRACE`) prints, per root, how many reads the lookahead made within and
beyond the forecast, how many extra turns it applied, its burn, and its non-damage losses.

## Owed item: does the forecast cast a known expensive card?

Yes. Test: "a known castable Craterhoof Behemoth is cast in the forecast and its attack recorded". Stompy had 8
Forests, 3 Llanowar Elves and a known Craterhoof in hand. Its forecast casts Craterhoof in turn 1 and records 4
attackers, and the forecast ends there because that attack is lethal. Nothing about expensive known cards is missing.
The Cyclone failure was the deck-out, not the casting.

## Second defect found on the way: extra turns took a round's place

`PlayForecast` recorded each `RunDuelTurn` as the next round. The real duel (E11) takes an extra turn at once, in the
same round, before the other side's turn. So when the forecast cast Emrakul, the Aeons Torn (its cast trigger gives an
extra turn), Emrakul's attack landed one round late, and one forecast round was lost. This showed in the gi 7091
forecast trace: Emrakul cast with `extra_pending=1`.

## The fixes (all modelling corrections, DEFAULT ON, each behind an `EnvOn` lever)

| Lever | What it does |
|---|---|
| `MTG_DUEL_FC_LIBRARY` | `ForecastViewLibrary` (DuelRunner.cpp): when the forecast side Y reads the opponent's library, the forecaster's view `xv` carries a `HiddenLibrary` determinisation of X's library (the same E8 rule as the views a reader always receives). Applied at both forecast sites: RunDuel and the split X-side site in DuelSplit.inc. |
| `MTG_DUEL_FC_EXTRA_TURNS` | `ForecastTurn::extra`: extra turns that Y takes right after a forecast turn are recorded in that round's entry, not as the next round. The lookahead applies them in the same notional round. They are never nested, are not reacted to by the hold walk, and are not H5-replayed. At most 4 per round. |
| `MTG_DUEL_FC_ALT_LOSS` | `ForecastTurn::opp_alt_loss`: a non-damage loss in a forecast turn (deck-out, alternate win) is applied by the lookahead as our loss, unless something we did that turn struck the forecast (`rx.struck`) or we cannot lose now. Before, the lookahead read only damage, so a forecast that ended in our deck-out read as "nothing happened". |

These are general rules, with no deck-specific code. Whether they apply is decided by the card data: a library reader
(any deck with `attack_exile_defender_top`, a mill effect, and so on), an extra-turn source, or an alternate win.
In the small set, only Unpredictable Cyclone triggers them. EE, Stompy Surprise, Merfolk and Midrange Burn neither
read libraries nor take extra turns, so their forecasts are unchanged.

## Tests (test/unit/test_duel_forecast_threat.cpp)

1. Craterhoof known in hand: cast, with its attack recorded (the owed item above).
2. Unpredictable Cyclone's forecast from its kept hand (gi 7091, its real configuration) plays all 3 requested turns.
3. Library reader: without the library in the view the forecast decks X at turn 1 (`opp_alt_loss`), the defect.
   With `ForecastViewLibrary` it plays 3 turns with no alt loss. The view library has X's library size.
4. Extra turn: Cyclone on the battlefield, a known Street Wraith, and a library of Emrakul plus Islands. Round 1 casts
   Emrakul; its extra turn (Emrakul attacking) is `f[0].extra[0]`; the forecast still covers 3 rounds.
5. Lookahead: in a hand-built forecast whose extra turn has a 15/15 attacking, the hook takes 15 in the first notional
   turn (`dev_extra == 1`). An `opp_alt_loss` turn makes the hook report our loss (`dev_alt_loss == 1`).
6. Diagnostic duel (skipped unless `MTG_FC_DIAG_DUEL` is set): the set6 duel with traces, used for the evidence above.

**Full suite after the parity fix (burst fcast7, 5b99a70c8): 5887/5887 pass.** Before it (burst fcast6): 5887 test cases, 5886 pass, **1 fails**: "Duel human side over the split: same questions, same
public opponent, same digests, same game as in-process", pair Unpredictable Cyclone (A, scripted human) vs Enchanted
Evening (B), seed 22, both `act` values. Baseline (fcast0, the same tree without the fix): 5881/5881 pass.

**Why it fails: a split gap that this fix exposes, not a forecast defect.** The evidence:
- Bisect: with `MTG_DUEL_FC_LIBRARY=0` the test passes. With `MTG_DUEL_FC_EXTRA_TURNS=0` or `MTG_DUEL_FC_ALT_LOSS=0`
  it still fails. So it is the library fix alone, that is, Cyclone forecasts that are now real.
- `MTG_DUEL_FC_TRACE=1`: through round 6, every forecast EE made of Cyclone is the same in-process and over the split
  (same seeds, same casts and attackers, same number of forecasts). The `half5b` digests are the same too.
- `MTG_FOV_DUMP=1`: the first difference is EE's Force of Vigor window during Cyclone's turn 6. The scorer's
  continuation of X (Cyclone) differs. In-process, Cyclone's real hand gives [Brainsurge, Remand, Scalding Tarn] and
  Street Wraith is cast. Over the split, a sampled hand holds Emrakul, and Ulamog attacks. Over the split EE then casts
  Force of Vigor, and Cyclone loses. In-process, EE holds it, and Cyclone wins with an extra turn.
- The cause, in code:
  - The split's responder scores on `ScratchX` (DuelSplit.inc), a scratch import of X's public export whose hidden zones
    are SAMPLED. `MTG_DUEL_REAL_HIDDEN` exists as a diagnostic for exactly this difference.
  - In-process, in an `nc`-off duel, `FovForecast` scores on X's REAL state: hidden zones are re-keyed only
    `if (yc.nc)`.
  - The test's duel is `nc` off. Without the library fix, no Force of Vigor window was ever scored in this test
    (`MTG_FOV_DUMP` prints 0 lines). With it, EE plays differently from round 2, and the seed-22 game reaches one.
- **Fixed (successor, 2026-12-27): the split now carries X's real hidden state when nc is off.** Which direction was
  decided by what nc-off is documented to mean. `docs/design/duel-nc.md` section 1: *"`"nc": "off"` is the clairvoyant
  A/B arm"*. `duel-proc-split-plan.md`: *"With nc OFF the legacy joint search fetches the hand first (it reads X's hand
  by design)"*. And section 2.8: nc off = "cand11's determinisation, byte-identical", which pools the owner's REAL hand
  and library in their real order. So nc off is a deliberate full-information mode, and the in-process route is the
  reference. The Stone Brain rule (decklist plus revealed cards, Q-B5-6) is what nc ON implements, and nc-on play is
  untouched by this fix.
  - `ActiveExportOf` (DuelSplit.inc): an active side with nc OFF adds `"clairvoyant"` to every "active" export
    (RemotePeer::ExportX and the emulating LocalPeer's requests): its real hand, its library in order, and its real
    scalars (`AllScalarsOf` without the public masking: private pins, hand stamps, the stacked top).
  - `ScratchX`: a responder whose own nc is also off installs them (cards over the imported library, which keeps its
    public known-position metadata; a size mismatch is a ProtocolGap). The responder's probes then determinise exactly
    the state the in-process probes do.
  - An nc-on side never sends the field and an nc-on responder never reads it. Every batch duel (set6, the bigq A/Bs,
    the viewer's default) is nc on, and the in-process route is unchanged, so **no non-test game moves**. Only nc-off
    games over the split change, and those now match in-process.
  - Covered by the failing test itself (seed 22, both `act`), which needs no change of seeds or nc.

## Remaining gaps (documented, not fixed here)

- **Y's instant-speed actions on X's turn are not in the forecast.** Cyclone's real kill pattern is to cycle Street
  Wraith at the opponent's end step (OpponentResponses.cpp section 6). The Cyclone walk then casts Emrakul free, which
  gives an extra turn followed by Cyclone's normal turn: two 15-point attacks. The forecast plays only Y's own turns,
  so this pattern is forecast one round late (the cycling happens on Y's own turn instead).
- `ForecastAlt` sums of burn read the main turns only; an extra turn's burn is not in them (no deck in the set burns
  from an extra turn).
- Extra turns are not reacted to by the hold walk and are not H5-replayed (no counter counterfactual for them).

## Re-run verdicts

Lane re-run: the 16 set6 Cyclone games on `new_bin` with `MTG_DUEL_FC_TRACE=1`, output in
`build/scratch/fcast/rerun_new/`. Compared against the probe traces with `build/scratch/eeplay/tools/diverge.py`.

**What EE's round-3 root sees now (CEN__Cyclone__EE__00).**
- Before (base, `build/scratch/fcast/diag1`):
  `[duel-dev] ... round=3 by=B life=17 turns=1 [burn=0 atk=0 perms=3]`.
- After:
  `[duel-dev] ... round=3 by=B life=17 turns=3 [burn=0 atk=0 perms=3] [burn=0 atk=0 perms=4] [burn=0 atk=0 perms=8 extra=1:atk=2]`
  `[fc-read] ... round=3 by=B fc_turns=3 hook_calls=467171 reads=48714 beyond=418457 extra=38766 ... dev_added=193150 kills=58920`
- So the lookahead now plays Cyclone's development for 3 rounds. That includes the Emrakul extra turn (2 attackers in
  round 3), and 58,920 lookahead lines now die to it. Before, it was 0.

**Per game (verdicts):**
- CEN__Stompy__Cyclone__00 (digest changed; outcome unchanged: Stompy wins round 4, Cyclone ends at -3 instead of -8).
  The first change is at Stompy's turn 3, after Natural Order (which fetched Ghalta).
  - Old: cast Craterhoof Behemoth and attacked for 7.
  - New: cast Elderscale Wurm and did not attack; Craterhoof was kept for turn 4.
  - The reason: Stompy's forecast of Cyclone now shows an Emrakul extra turn with 2 attackers in round 3. Elderscale
    Wurm's floor at 7 life insures against that damage.
  - Verdict: **plausible but debatable.** It is defensive play for win%, and the game is won on turn 4 either way. One
    caveat: the lookahead's notional attack appears not to apply annihilator (`LookaheadOpponentCombatImpl` has no
    annihilator handling), so a real Emrakul attack would sacrifice the Wurm first. The Wurm's value against Emrakul is
    therefore likely overstated. This is a follow-up for the lookahead, not for the forecast.
- CEN__Stompy__Cyclone__01: digest unchanged (0ddd46859f6a6374).
- CEN__Cyclone__EE__01: digest unchanged (332227c37108b4ca; Cyclone wins round 4), but the wall time is 5,696 s
  against the probe's 3,810 s (+50%).
- CEN__Cyclone__EE__00 (digest 43e32a43 -> a7bbf2b7; outcome unchanged: EE wins, now round 9 instead of round 7;
  wall 7,377 s vs 1,984 s = **3.72x**). EE's forecasts of Cyclone now carry the threat (round 4: `turns=1 [...
  extra=2:atk=1]`, Cyclone casts Emrakul and kills EE inside forecast round 1; round 6: 3 turns). The changed decisions:
  - **The key question: EE no longer Oblivion Rings its own Utopia Sprawl.** Round 3: Utopia Sprawl + Enchantress's
    Presence (before: Utopia Sprawl + Oblivion Ring on its own first Sprawl). Round 4, right after Cyclone resolved
    Unpredictable Cyclone on its round-3 turn: **Oblivion Ring exiles Unpredictable Cyclone**. Verdict: **fixed, a clear
    improvement** -- the answer is held until the threat appears and then spent on it.
  - Round 2 (EE): played Wooded Foothills and did nothing else (before: crack, then Enchantress's Presence). The fetch
    was cracked at Cyclone's end step. EE had 3 mana and no instant to hold, so skipping a free Presence is a tempo
    loss (it cost the round-3 Presence draws). Mechanism: the K = 8 aggregate (`[nc-k] T2 ... pick=1 changed=1
    nowin=12`; before `cands=1 agree0=8`). The value matrix (an `MTG_NCK_TRACE` replay of the same binary and seeds,
    `build/scratch/fcast/nck_ee00/err.txt`, stopped after the decision):
    ```
    cand 0 {Foothills, crack, Enchantress's Presence}   wt: 6 6 5 7 7 nw nw 6
    cand 1 {Foothills}                                  wt: 7 8 6 7 8 8 nw 8
    cand 2 {<pass>}                                     wt: 7 8 6 7 8 8 nw 8
    cand 3 {Foothills>Forest, Presence}                 wt: 6 7 5 7 7 nw nw 6
    cand 4 {Foothills, crack, Oblivion Ring}            wt: nw 8 6 8 8 nw nw 7
    cand 5 {Foothills>Forest, Oblivion Ring}            wt: nw 9 11 8 9 nw nw 8
    ```
    Sample 6 is lost whatever EE does. On sample 5 EVERY line that cracks the fetch is no-win and both lines that keep
    it win (T8); the cracking lines' scoring searches end almost at once (509 units against 14,427 for the pass), so
    their rollouts die early to the forecast attack. The fetch costs 1 life (18 -> 17): on sample 5 the forecast's
    Cyclone attack is lethal at 17 and not at 18. The aggregate ranks samples won first (7 against 6), so the idle land
    drop wins although Presence is about a turn faster on every other sample. So this is the win% objective (USER:
    "optimizing for win% not win turn") acting on a single sample out of 8, not a scoring defect. Verdict:
    **debatable, a K-noise concern**. The 1-life margin is real, but one sample decided it against a free development,
    and the real executor paid the life anyway (it cracked at Cyclone's end step). Two follow-ups, both outside the
    forecast: (a) a fetch kept for its life point should be cracked as late as is safe; inside the search the idle line
    seems never to crack before the forecast attack, while the real executor cracked at the end step before that
    attack, so the search valued a life point the executor did not keep. (b) K = 8 is coarse for a
    samples-won-first rule.
  - Round 2 (Cyclone): Brainstorm on Cyclone's turn 2 (before: land only). A response to the different EE board;
    neutral.
  - Round 7 (EE): cast Opalescence, which also animated Cyclone's second Unpredictable Cyclone (5/5), then attacked with
    the animated Oblivion Ring (3/3). Cyclone blocked it with the 5/5, the Ring died and the exiled Unpredictable
    Cyclone came back. Parallax Wave exiled both at the end step and EE won two rounds later, but attacking with the
    Ring gained no damage and freed the exiled threat. Verdict: **debatable, a follow-up for the attack/combat model**
    (it does not price an O-Ring's exile link), not for the forecast. The situation could not arise in the old game.
- CEN__Cyclone__Stompy__00: digest unchanged (342e4a36a0a36074); wall 547 s vs 395 s = 1.39x.
- CEN__Cyclone__Stompy__01: digest unchanged (e460a2f5e8c12469); wall 1,653 s vs 1,130 s = 1.46x.
- CEN__Cyclone__Merfolk__00: digest unchanged (f85833da7b5a7cf6); wall 696 s vs 461 s = 1.51x.
- CEN__Cyclone__Merfolk__01: digest unchanged (5e9cc0cd6ea9454c); wall 1,604 s vs 1,117 s = 1.44x.
- CEN__Cyclone__MBurn__00: digest unchanged (0a7fd2e801d6934b); wall 879 s vs 443 s = 1.99x.
- CEN__Cyclone__MBurn__01: digest unchanged (92934bf154a5edf6); wall 657 s vs 477 s = 1.38x.
- CEN__EE__Cyclone__01 (digest 0a8138dc -> 21750330; outcome unchanged: EE wins round 7, now at 20 life instead of
  17; wall 5,116 s vs 4,905 s = 1.04x). First change at EE's turn 3. Before, EE did nothing at all on turn 3 and held
  Plains and Opalescence until turn 5. Now it plays Plains + Opalescence on turn 3, keeps Windswept Heath uncracked on
  turn 4 (no life paid), and casts Enchanted Evening on turn 5. Verdict: **improvement**. The old idle turn 3 fits a
  forecast in which Cyclone decks itself, so EE saw no reason to develop.
- CEN__EE__Cyclone__00 (digest d710c471 -> 3abe8618; outcome unchanged: EE wins round 7, Cyclone at -2 instead of 0;
  wall 5,831 s vs 3,025 s = 1.93x). First change at EE's turn 3, after Cyclone resolved Unpredictable Cyclone. Before,
  EE spent Oblivion Ring on it at once. Now it casts Parallax Wave and keeps the Ring. On its next turn Cyclone cast
  Emrakul, the Aeons Torn (extra turn), and Wave's instant-speed exiles removed both Emrakul and Unpredictable Cyclone.
  Verdict: **plausible, neutral to better**: with a forecast that now shows Emrakul and extra turns, the instant-speed
  answer is the more flexible one. (The later Oblivion Ring on EE's turn 6 left no permanent, so it was most likely
  Remanded; it did not exile one of EE's own permanents.)
- CEN__Merfolk__Cyclone__00: digest unchanged (f611bfacd09c4091); wall 1,194 s vs 942 s = 1.27x.
- CEN__Merfolk__Cyclone__01: digest unchanged (27be17ae024f4573); wall 434 s vs 278 s = 1.56x.
- CEN__MBurn__Cyclone__00: digest unchanged (be4c74e4bda92452); wall 1,097 s vs 629 s = 1.74x.
- CEN__MBurn__Cyclone__01: digest unchanged (d71940fb31f80606); wall 328 s vs 202 s = 1.62x.

**Summary (all 16 done, `rerun_new/DONE` rc=0).** 4 games changed and 12 are byte-identical. No winner changed.
- Changed: Stompy__Cyclone__00 (plausible but debatable), Cyclone__EE__00 (the O-Ring defect is fixed; a debatable T2
  idle land drop from the win% objective on one sample; a debatable O-Ring attack under Opalescence, a combat-model
  follow-up), EE__Cyclone__00 (plausible, Wave over O-Ring), EE__Cyclone__01 (improvement: EE develops on turn 3).
- Every change traces to EE or Stompy now seeing Cyclone's real development (Emrakul, extra turns) instead of a
  forecast in which Cyclone decks itself. None shows the forecast itself misbehaving.

**Cost.** A Cyclone forecast now plays 3 real turns, with extra turns, times K=8 samples, plus lazy counterfactuals.
Before, it was one empty turn. Cyclone games are therefore slower. Wall ratio against the probe, game by game:
Cyclone-seat games 1.38x-1.99x (cpu 1.56x-2.41x), CEN__Cyclone__EE__00 3.72x (cpu 4.33x, a longer game), EE__Cyclone__01
1.04x, and the Stompy-seat games 0.78x and 0.63x. These ratios are CONFOUNDED: the probe ran inside a loaded 20-thread
batch and the re-run in a 2-slot lane, so the per-game wall and cpu are not comparable (two games came out faster). Read
them as "up to about 2x, 4x on one long game", not as a measurement.
The A/B will measure the wall ratio per pairing (`report.py` prints `wall tip/base`).

## A/B (bigq, handed to the parent)

`build/scratch/bigq/jobs/2041-forecast_base.job.pending` and `2042-forecast_tip.job.pending` (renamed by the parent from
`5x-forecast_*`), 98 jobs each, all nc on:
- Cyclone vs EE, Stompy, Merfolk and MBurn, 10 seeds each, both seats.
- EE-Stompy, Stompy-Merfolk and Merfolk-MBurn, 3 seeds each, both seats, as the no-change check.

Seeds are 98x0000 and held out (set6 used 95x/951x; eeplay used 97x). Both arms use the same binary. BASE sets the three
levers to 0, which reproduces 18efb911a play; the lane identity check is below. Report:
`python3 build/scratch/bigq/forecast_tip/report.py`.

**Identity check (lane, 2 slots, done):**
- Base = the 18efb911a tree with the diagnostics only (`build/scratch/fcast/bin`). Fix = `new_bin`, levers at their
  defaults.
- Non-Cyclone games: CEN__Stompy__MBurn__01 gives 8172f1babbd8e313 and CEN__MBurn__Stompy__01 gives 7a83bb9faec3da3f.
  Base, the fix and the set6 probe (3a65981e3) all match. So the lookahead refactor plays identically.
- Cyclone game, the fix with all three levers at 0: CEN__Cyclone__Stompy__00 gives 342e4a36a0a36074, the same as base
  and the probe. So the A/B's BASE arm (levers off) plays exactly as 18efb911a does.
- Base also reproduces the probe digest for CEN__Cyclone__EE__00 (43e32a43935cf02a). That makes the probe traces valid
  "before" traces for every set6 game.

**Re-check on the final binary (fcast7 = 5b99a70c8, sha256 30f8cd537a2b8ab7, lane 2 slots,
`build/scratch/fcast/ident7_off/`):** levers OFF, CEN__Stompy__MBurn__01 = 8172f1babbd8e313 and CEN__Cyclone__Stompy__00 =
342e4a36a0a36074, both equal to 18efb911a / the probe. This binary is now `mtg.kab` in both `bigq/forecast_base/` and
`bigq/forecast_tip/` (cards.json unchanged); the job files stay `.pending` for the parent to enable.
