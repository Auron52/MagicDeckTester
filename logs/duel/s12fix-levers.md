# s12fix-levers: set-11 lever amendments (FIX-QUEUE #42-#47)

Branch `wip/s12fix-levers`, from `wip/ctl-int13kg` (f8edbcf556). Source: `logs/duel/set11-review/AB-analysis-2.md`
and `ab2/*.md`. Evidence: `build/scratch/duel/set11/trace/*_duel.json` (job names below are the set-11 A/B jobs).
No build, no games (brief); all touched TUs passed a `-fsyntax-only` check through the small-job lane. Unit tests:
`test/unit/test_s12fix_levers.cpp` (registered in CMakeLists.txt); they have been written but not run yet.

Every set-11 lever keeps its flag and its default (OFF). The two targeting fixes in #47 are ranking and legality fixes, so
they are DEFAULT ON with their own `=0` escape. The #42 rule is a new flag and is DEFAULT OFF, as the brief asked, because
it is a USER question.

---

## #43 cIW (MTG_DUEL_CYC_INSTANT_WINDOW): Cyclone creature cycle deferred past a window that cannot cast the hit

* **Mechanism.** `CycloneInstantWindowFacts` (src/ai/DecisionProviders.cpp ~44130) treated "the end step offers the same
  cycle" (E4) as the reason to drop the main-phase cycle. The end-step window's walk DECLINES a hit whose cast needs
  unsupported free-cast triggers (both Ulamogs: `opresp::FreeCastUnsupported`). So when the walk may stop on an Ulamog,
  the deferred cycle loses that hit, and a main-phase walk would have cast it.
* **Shape chosen: narrow E4, do not widen E1.** Widening the win-now exception (E1) would still defer every non-lethal
  walk that can stop on an Ulamog, so it would stay lossy. E4 is the premise that is false here. Narrowing it is exact:
  the end step is only an equivalent route when it can cast whatever the walk can hit.
* **Change.** `opresp::WalkHitOffTurnCastable` (OpponentResponses.cpp:3517) exposes the window's own refusal test, and
  `instwin::WalkHitEndStepCastable` wraps it. The new `CycWalkEndStepUncastable` (DecisionProviders.cpp:44121) is a walk
  stop predicate. For a creature cycler, if `WalkHitChance(..., CycWalkEndStepUncastable) > 0`, then
  `end_step_offers = false` (line 44144), so the main-phase cycle stays in the menu. Known or castable first hits are
  handled as before.
* **Flag / default.** Unchanged: `MTG_DUEL_CYC_INSTANT_WINDOW`, OFF.
* **Test.** Test case "#43": `WalkHitEndStepCastable` is false for both Ulamogs and true for Emrakul and Street Wraith. An
  unknown library with a reachable Ulamog keeps the Curator cycle, a known Street Wraith on top defers it, and a library
  with no Ulamog defers it.
* **Repro.** AB__cIW__Stompy__Cyclone__00, r6 seq78 (then 88/91). Expected: the main-phase Curator cycle stays in the
  menu, and the walk can cast Ulamog in the main phase.
* **Side note (not fixed).** At seq78 the worlds expected a T7 win. The search's end-step model may allow a cast that the
  real window refuses. If so, that is a forecast or window-model mismatch worth a separate look.

## #44 cPH (MTG_DUEL_PONDER_HINT / MTG_DUEL_CHOOSER_BUCKETS): Ponder hint distrusted

* **Mechanism.** `PonderHintVerdict` forced a keep or shuffle from the look alone. It ignored (a) a live answer that the
  mulligan put on the bottom, which a shuffle recovers, and (b) an opposing clock that is short enough that the hint's
  long-game ordering no longer applies.
* **Change.** `CycPonderHintDistrusted(s, me, looked)` (DecisionProviders.cpp:44223). `PonderHintVerdict` returns -1
  (no verdict, so the searched choice stands) when either of these holds:
  (b) 2 x the opposing creatures' summed combat power >= our life, which means projected lethal within about 2 turns
  from the board;
  (a) an opposing creature exists, there is no live Toxic Deluge (`pay_x_life_all_creatures_minus_x`) in hand or in
  the look, and a Deluge sits in the known-bottom range (`min(n, max(KnownBottom, BottomPlaced))`).
  Both consumers of the hint pick this up.
* **Flag / default.** Unchanged: `MTG_DUEL_PONDER_HINT` and `MTG_DUEL_CHOOSER_BUCKETS`, both OFF.
* **Test.** Test case "#44": a bottomed Deluge facing Priest and Llanowar is distrusted (verdict -1). It is not
  distrusted with a Deluge in hand, with no opposing creature, or with nothing bottomed. Craterhoof against 10 life
  triggers the clock clause.
* **Repro.** AB__cPH__Stompy__Cyclone__00, r3 seq29. Expected: no hint, so the searched shuffle stands.

## #45 bMK (MTG_DUEL_MBURN_MUSTKILL): must-kill list amendments

* **Mechanism.** The list (src/ai/duel/DeckPrunes.h) admitted only a LONE mana dork against <= 2 lands, so two dorks
  made both untargetable. It admitted a Parallax Wave with fade counters, which is a blink-dodger (see #47). The
  suspended Rift Bolt cast (`CastOffSuspend` and TurnSolver's `ChooseRealResolutionSuspendBurn`) used the all-legal
  list, so the filter never applied to it. That is how it hit Fyndhorn with 3 lands out.
* **Change.**
  * `BurnManaCreature` (DeckPrunes.h:433): any mana creature (ManaDork template or non-empty `produces`, not a land)
    is admitted while the opponent has <= 2 lands.
  * `BurnMustKillAdmitsNow` (:428): a Wave is admitted only with `fade_counters < 1`. Other list entries are
    unchanged. The Fireblast hold mustkill check (AggroPrunes.h:655) uses the same test.
  * `SuspendBurnCandidates` (SpellEffects.h:26533) is the all-legal list minus the must-kill refusals (when the
    provider restricts and the spell is not creature-only) and the blink-dodgers. It falls back to the full list if
    that leaves nothing. It is used by `CastOffSuspend` (SpellEffects.h:41060) and by both TurnSolver width sites
    (TurnSolver.cpp:137379/137390), so the search and the cast share one rank space.
* **Flag / default.** Unchanged: `MTG_DUEL_MBURN_MUSTKILL`, OFF. The suspend path only filters when a provider
  restricts (the MBurn lever on), so goldfish and lever-off play is unchanged.
* **Test.** Test case "#45": two elves on two Forests are both admitted and a third land ends it. A Wave with 0 fade
  counters is admitted and with 3 it is not. Silvergill is refused. With 3 lands + 2 Fyndhorn + Priest, the suspend menu
  is {face, Priest}, while the all-legal list is unchanged. A goldfish side gets the all-legal list.
* **Repro.**
  * AB__bMK__Stompy__MBurn__00, r3 seq25. Expected: the elf kill is admitted.
  * AB__bMK__MBurn__Stompy__01 seq31 and AB__bMK__Stompy__MBurn__01 seq23. Expected: the suspended Rift Bolt no longer
    hits Fyndhorn with 3 lands out.
  * AB__bMK__EE__MBurn__01 seq80. Expected: no burn at a Wave that still has fade counters.

## #46 cPB: split the arms; shuffle availability in put-back ordering

* **Split.** The flags were already separate heurarm slots (`DUEL_CYC_PB_BUCKETS`, `DUEL_DELUGE_PRESSURE`). The only
  coupling was the A/B arm spec (`build/scratch/duel/set11/mk_manifest.py`, arm `cPB` sets both). Proposed arms for the
  next A/B:
  * `cPBB`: {MTG_DUEL_CYC_PB_BUCKETS}
  * `cPBS`: {MTG_DUEL_CYC_PB_BUCKETS, MTG_DUEL_CYC_PB_SHUFFLE}
  * `cDLP`: {MTG_DUEL_DELUGE_PRESSURE}, on MBurn-heavy deals
* **Shuffle in the ordering (straightforward, so implemented).** Bucket tiers kept an Eldrazi (need 65) above Remand
  (20) even when a shuffle after the cantrip (`CantripReadiness::shuffle_after`, e.g. an uncracked fetch) re-randomises
  whatever goes back. With a shuffle reachable, putting an Eldrazi back costs nothing. The new
  `CyclonePbShuffleLive` (DecisionProviders.cpp:44745) checks the flag, the Cyclone bucket discard, and the provider's
  `DuelPutBackBuckets`. When it holds and `shuffle_after` is set, each Eldrazi's need drops to
  `kCycPbShuffleEldraziNeed = 12` (below Remand) at line 43331. `CantripOrderKey` gets a bit for it (cache key).
* **Flag / default.** New `MTG_DUEL_CYC_PB_SHUFFLE` (heurarm slot `DUEL_CYC_PB_SHUFFLE`), DEFAULT OFF. This is a
  put-back order, which is USER-owned.
* **Test.** Test case "#46": with the flag off, the Eldrazi need is above Remand. With it on and a fetch playable, the
  need is 12 and below Remand. After the land drop it reverts. It is never live on a goldfish side. The slot names are
  checked.
* **Repro.** AB__cPB__Stompy__Cyclone__01 r5 seq65, AB__cPB__Cyclone__Merfolk__00 r3 seq39, and
  AB__cPB__MBurn__Cyclone__01 r2 seq31. Expected (cPBS arm): with a fetch in hand, the put-back keeps Remand and sends
  the Eldrazi back.

## #42 end-step untap-use tie (NEW FLAG, DEFAULT OFF, USER question)

* **Mechanism.** At the opponent's end-step window, a deferred action that spends only what our untap restores (Vial
  put, a free or mana-only cycle, an own draw instant) tied pass on every race key. The race-tie demotion then kept
  pass. Log at AB__mVIAL__Cyclone__Merfolk__01 r5 seq69: "window end-step: pass ... race-tie kept pass keys
  8/0/16/0/8000/353/272 best-alt .../403/314".
* **Exact tie, defined.** The candidate is an acting option (act >= 0, no sub-choice) flagged `Option::untap_restored`.
  Its `FovScore::RaceLess` keys (outcome, won, tier, clock, clock2) equal pass's in both directions. It is not below
  pass in the full order. Pass must be the current best. Among such candidates, the best by full order is chosen.
  Nothing else changes: no other window, no other tie, and never an option that spends a card or life.
* **Change.** `Option::untap_restored` (DuelResponse.h), set in OpponentResponses.cpp at lines 824/873/899 (Vial puts),
  3604 (cycle with no life cost), and 3678 (own end-step draw instant, dk == 0). `RootRules::untap_use` and
  `exch::UntapUseTiePick` are at DuelExchange.cpp:985/996. DuelRunner.cpp:3572 arms the rule only at
  `duelhook::Window::EndStep`, reads the flag on the responder's side (`ScopedSideFlags`), and logs "end-step
  untap-use tie taken". `RespSearchResult::untap_tie` / `Result::untap_tie` count it.
* **Flag / default.** New `MTG_DUEL_ENDSTEP_USE_TIE` (heurarm slot `DUEL_ENDSTEP_USE_TIE`), DEFAULT OFF.
* **Test.** Test case "#42": a race-key tie with higher board is taken. Nothing is taken with no predicate, when best is
  not pass, when the candidate is below pass, or when it is better on a race key. An exact full tie is taken.
* **Repro.** AB__mVIAL__Cyclone__Merfolk__01 r5 seq69. Expected: Vial -> Vodalian Hexcatcher is taken. Also cIW
  Cyclone__Merfolk__01 r2 seq28 / r3 seq42 and Merfolk__Cyclone__01 r3 seq35.

## #47 targeting defects (DEFAULT ON, sound)

* **Fireblast at a blinking Wave.** Under Opalescence, an opponent's Parallax Wave with a fade counter can blink itself
  in response (no mana), so targeted burn fizzles (CR 608.2b) and the Wave comes back refreshed. The response window
  models this. The own-turn search resolved burn on the Wave projection without giving the opponent that free blink, so
  the Wave looked killable. (The roottrace "chosen" marker was ambiguous for same-description plans; the NC-K vote
  decided it.)
  * Fix: `BurnTargetBlinkDodges` (SpellEffects.h:26259) refuses an opposing creature or animated permanent with
    fade_counters >= 1 whose definition has `fade_exile_target_creature`, unless a card is exiled "until it leaves"
    under it (then forcing it to leave matters).
  * The filter applies in `FixedBurnCandidates` (single-target, non-human, pruned paths; line 26478) and in
    `SuspendBurnCandidates`. Searing Blaze keeps the target (it needs a creature target, and its player half still
    resolves).
  * Flag: `MTG_DUEL_BURN_BLINK_DODGE`, DEFAULT ON (`=0` restores).
* **Searing Blaze tie picked Silvergill over a lord.** The Multi branch listed creature pins in battlefield order, so
  three tied "win T5" plans resolved to the first one, Silvergill.
  * Fix: the pins are stable-sorted by the provider's `ThreatOrderTargets` (DuelBase declared tiers; the Merfolk lords
    tier above Silvergill) at SpellEffects.h:26376. This changes order only; nothing is removed.
  * Flag: `MTG_DUEL_BLAZE_THREAT_ORDER`, DEFAULT ON (`=0` restores). Goldfish providers are unaffected (identity order).
* **Test.** Test case "#47": a Wave with 4 fade counters beside Enchantress's Presence. Fireblast and the Rift Bolt
  suspend menu drop the Wave and keep the Presence and face, and Blaze keeps the Wave. With 0 fade counters, or an
  until-leaves exile, the Wave is kept. With a reversed-threat provider, Blaze's first creature pin follows that order,
  and the list size is unchanged.
* **Repro.**
  * AB__bMK__Merfolk__MBurn__01, r3 seq44. Expected: the lord comes first among the tied Blaze plans.
  * AB__bMK__EE__MBurn__01, r5 seq80. Expected: Fireblast goes face, or is held, never at the Wave (700030).

---

## USER questions (defaults taken; work not blocked)

1. **#42**: should an untap-restored end-step action win an exact race-key tie with pass? Default: OFF
   (`MTG_DUEL_ENDSTEP_USE_TIE`). Recommendation: A/B it on Cyclone/Merfolk deals, then decide.
2. **#46**: should the put-back order drop an Eldrazi below Remand when a shuffle is reachable? This is USER-owned and
   shipped OFF (`MTG_DUEL_CYC_PB_SHUFFLE`). Proposed A/B arms: cPBB / cPBS / cDLP.
3. **#45**: the must-kill list now admits any mana creature vs <= 2 lands, and a Wave only at 0 fade counters. The lever
   stays OFF.
4. **#43**: the fix narrows E4 (end-step equivalence) instead of widening E1 (win-now), because widening E1 stays lossy
   on non-lethal walks. The lever stays OFF.
