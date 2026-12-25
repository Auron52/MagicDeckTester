# Enchanted Evening: why it loses the stage-3 duel census

Census: `build/scratch/duel/stage3_stack` (head a7036f467, base arm `CEN__<A>__<B>__<deal>`, 10 deals x 2 seats per pair).
EE plays d5 b20, 100 ms turn budget, NC on with `nc_known`, K=8. Every finding below is read from the census traces
(`trace/*_duel.json`) and `batch.err` (`[duel-dev]`, `[duel-resp]`, `[nc-k]`, `[duel-msg]` lines). Card text is from
`src/cards/data/cards.json` in `.claude/worktrees/duel-stage3-final`. No source was edited.

## 1. Counts

| matchup (both seats) | EE wins | EE losses | structural (a) | defect (b), decisive | grey |
|---|---|---|---|---|---|
| vs Stompy | 1/20 | 19 | 16 | 2 | 1 |
| vs MBurn | 1/20 | 19 | 19 | 0 | 0 |
| vs Merfolk | 6/20 | 14 | 8 | 3 | 3 |
| **total** | 8/60 | **52** | **43** | **5** | **4** |

(The brief said 39 Stompy+MBurn losses; the traces hold 38.) "Grey" = three games where a defect is present but a
correct line probably still loses (Stompy__EE__00, EE__Merfolk__04, Merfolk__EE__04), and one long game I could not
settle (EE__Merfolk__06).

Fixing every defect below would move roughly Stompy 1 -> 3, Merfolk 6 -> 9, MBurn unchanged, on these 60 deals.
EE's poor record against these three decks is mostly structural at this list and these settings, but the defects are
real and they all sit on the same axis: **getting Parallax Wave + Opalescence assembled with enough counters, on time.**

Supporting fact: on every opponent turn that began with Wave + Opalescence on EE's side against Stompy, Merfolk or Cyclone,
EE took no damage in 33 of 34 such turns (the exception, Merfolk__EE__04, had a Wave with no counters left), and every one of
those games except Merfolk__EE__04 was a win. Once the lock is in place, play is right. The losses come before that point.

### Defect tally (games in which the defect is part of the losing line)

| id | defect | games | decisive alone |
|---|---|---|---|
| D4 | Wave not deployed in time while facing on-board or publicly known lethal | 2 (EE__Merfolk__07; Stompy__EE__00, grey) | 1 |
| D2 | Wave counter reserve ignores an Opalescence in HAND (and the coming fading counter) | 1 (Merfolk__EE__01, jointly with D7), plus the suspected mechanism behind D4 in Stompy__EE__00 | 0 |
| D1 | No Wave response when the Wave itself is targeted (bounce or removal) | 2 (Merfolk__EE__05, EE__Merfolk__07) | 1 |
| D3 | Own turn: lock castable but a non-lock enchantment cast instead (NC-K scoring picks the line that wins in more samples, later) | 1 (Stompy__EE__09) | 1 |
| D5 | Fetch colour: Forest fetched when the hand needs a second W source | 1 (EE__Stompy__00), broad pattern | 1 |
| P  | NC info model: a card publicly put on top of the library loses its public mark when drawn | 1 (Stompy__EE__00, grey) | 0 |
| D7 | Counter tax (Hexcatcher's "unless pays {1}") not paid by cracking an uncracked fetchland | 1 (Merfolk__EE__01), suspected | 0 |
| D6 | Own-turn Wave exile of a non-threat, or a Grove cast that raises the loop's counter need | 2 contributing (the grey 04 pair) | 0 |

Top three by games: **D4 (2), D1 (2), D3 (1, decisive, with the clearest mechanism)**. D2, D5 and P have one game each.

## 2. Structural losses (a)

* **MBurn, 19/19 structural.** Burn kills at r3-r5 through face damage. EE has no lifegain, and the only things that
  matter against it are the Wave against Swiftspear / Incinerator and the EE + Opalescence land wipe, which needs 9
  mana. This is the USER's own reading: "The only way the deck is weak against burn is in taking face damage."
  **Contributing:** in 12 of the 19 losses, the life EE paid itself (fetch + Temple Garden shock) is larger than the
  margin it died by (EE__MBurn 00/01/02/05/06, MBurn__EE 00/01/02/05/06/08/09). One more turn rarely turns into a win
  here, so I count them as structural, but it is the lever to measure (fix F6).
* **Stompy, 16/19 structural.** Natural Order on T2-T3 into Craterhoof / Ghalta / Worldspine / Terastodon (Terastodon
  also destroys EE's lands), Sol Ring starts, and EE mulligans to 5 in 6 of the 19 losses. In 9 of the 19 the kept hand
  had no route to a Wave at all (no Wave, Idyllic Tutor or Sterling Grove). A Wave on T3-T4 is the only answer, and
  Natural Order answers it by putting a 15/15 or a Hoof onto the battlefield.
* **Merfolk, 8 structural + 3 grey.** Lord curve-outs (two Masters, Lord T2 into Master + Tide Shaper T3: 16-17 damage
  by r4), two-land or three-Opalescence keeps, and mulligans to 5. Kept hands with no Wave route: 6 of 14 losses, 2 of 6
  wins. **For information (keep policy is USER-owned and parked):** EE__Merfolk__00 and Merfolk__EE__00 kept 3x
  Opalescence after bottoming a land. EE beats Merfolk "well before turn 15" when the Wave lands by r3-r4 with Opal to
  follow. It loses when the Merfolk curve gets 16+ damage in by r4 before that happens.

## 3. Defects (b), with evidence

Seat notation: in `CEN__X__Y`, X is seat A. "rN" = round N. EE's turn and the opponent's turn in a round are ordered
by who is on the play.

### D4. Wave not cast while facing on-board or publicly known lethal (2 games)

**Stompy__EE__00** (EE on the play). EE r4: hand Enchanted Evening, Force of Vigor, Parallax Wave, Opalescence; mana
Temple Garden x2 + Forest + Wild Growth (WW available); life 14. Stompy board: Llanowar, 2x Fyndhorn, Archdruid. Stompy's
hand holds **Craterhoof Behemoth**, revealed by Worldly Tutor at r2 (REVEAL step: "Craterhoof Behemoth ... to top") and
drawn at Stompy's r3 draw. EE cast **Opalescence** (no non-Aura enchantment on board, so it does nothing this turn).
Stompy r4: Craterhoof, attack with Fyndhorn + Hoof, 17 damage, dead.
*Line that should be found:* Parallax Wave r4. In response to the Hoof's trigger or to attackers, exile the Hoof and
the attackers. Opalescence r5 then completes the lock on the turn the Opal-first line planned. Without the Hoof, Wave-first
reaches the lock on the same turn; with it, Wave-first is the only line that survives r4.
**Graded grey, not decisive:** Stompy's hand at r4 was Terastodon + Craterhoof with 8 mana available. A Wave r4 is
answered by Terastodon (Wave destroyed, so the exiled creatures return) and then the Hoof at r5. The clairvoyant replay
arm (`BNCOFF`, which diverges from r2 on) did cast the Wave at r4, and lost exactly that way: Terastodon r4, Craterhoof
r5, 55 damage.
*Why missed:* EE's own NC-K line (`seed=9500001 T4 agree0=5 proposed=1 cands=1`): 5 samples choose Opalescence
(projected win T8), 3 find no win, and **no sample proposes the Wave**. The 2 s turn-budget arm (`B2000`) is
byte-identical to the census game, so this is not budget. EE's forecast of Stompy's r4 is
`[atk=2 perms=8] [atk=4 perms=10]`: no Hoof in any sample. Two mechanisms:
1. **P (info model).** The Hoof was public: tutored to the top with a reveal (`SpellEffects.cpp:528` marks
   `m_public_known`). But Stompy's draw step takes it through `AttemptOneDrawIntoHand -> EnterHand(..., DrawStep)`, and
   `NotePublicEntry` (`HandEntry.h:258-270`) sends every non-public reason to `default: c.m_public_known = false`. So
   the drawn card loses its public mark and the determinizer (`DuelChannel.cpp:1735/1811`, keep only public or staged
   hand cards) resamples it. A player who watched Worldly Tutor knows the Hoof is in Stompy's hand.
2. **D2 (below), suspected.** With Opalescence only in hand, `WaveLoopNeed` returns 0, so the modelled Wave response
   on Stompy's turn spends every counter. Wave-first then shows a 0-counter Wave when Opal arrives, while Opal-first
   shows a fresh 5-counter Wave cast after it. That biases the search toward Opal-first even without the Hoof.

**EE__Merfolk__07** (EE on the play). EE r5: life 5. Hand: Calming Verse, Enchanted Evening, Force of Vigor, Plains,
Parallax Wave. Five lands after the land drop. Merfolk board: Kumena's Speaker 3/3, Vodalian Hexcatcher (lord), Tide
Shaper: 8+ power facing 5 life, and EE's own forecast says so (`[duel-dev] round=5 by=A life=5 turns=1 [atk=3]`). EE
paid 2 life for an untapped Temple Garden (5 -> 3) and cast **Enchanted Evening**. Merfolk r5: flashes a second
Hexcatcher, casts Sink into Stupor on Enchanted Evening, attacks for 9. Every EE response option scored as a loss
(`window after-cast: pass [options=29 ... keys 0/0/0/0...]`).
*Line that should be found:* Parallax Wave r5 (4 mana, {1} spare for a Hexcatcher tax), no Temple Garden shock.
Exile the three attackers, either on EE's own turn or in response on Merfolk's turn. If Merfolk bounces the Wave with
Sink into Stupor, the exiled creatures come back as new objects and cannot attack that turn. The second Hexcatcher
alone hits for 1-2. EE survives at 3-5 with the Wave in hand.
*Earlier in the same game (r4), a tutor-timing loss.* At r4 upkeep EE sacrificed Sterling Grove ({1}, paid with the
Forest) to put Parallax Wave on top and draw it. The Grove goes to the graveyard between the TURN and DRAW steps, and
the Forest is still tapped in main 1. That left 3 mana in main 1, so the Wave could not be cast at r4. EE played a Plains,
cast nothing, and went from 11 to 5. A sorcery-speed Grove activation at r3, in place of Enchantress's Presence, puts
the Wave on top a turn earlier and casts it with all four lands at r4. The duel trace does not record the upkeep
activation as a step; it is inferred from the graveyard and tapped-land state.
*Why missed (r5):* `[nc-k] seed=9500018 T5 agree0=8 proposed=0 cands=0`: every sample agreed on Enchanted Evening. A
Wave cast on EE's own turn and then answered by Sink needs either an own-turn exile or the D1 response, which does not
exist. So if the search's model of Merfolk includes the bounce, the Wave line also loses, and the tie went to Enchanted
Evening. **Not budget:** the 2 s turn-budget arm (`A2000`) still loses at r5. It diverges at r2 (Grove kept, O-Ring r4)
and casts Enchanted Evening at r5 again, at 1 life. The clairvoyant arm (`ANCOFF`) wins at r8, but it diverges from r2
on (a different line, Wave only at r6). It does not isolate the r5 decision, and clairvoyant wins are not regressions.

### D2. Wave counter reserve ignores an Opalescence in hand (1 game, +1 suspected)

`WaveLoopNeed` (`DuelChannel.cpp:1494-1519`) returns 0 unless an Opalescence is **on the battlefield**. It feeds
`BlockPrune::wave_loop_need` and the WP9b end-step refund. The loop needs (Groves + 1) counters at the moment it runs
(each Grove exiled first, then the Wave exiles itself and returns with five; `need = enablers + 1`). With Opal in hand
and castable next turn, the Wave must also survive EE's own fading upkeep, so it must end the opponent's turn with
(Groves + 2).

**Merfolk__EE__01.** EE cast Wave r3 with Opalescence in hand. Merfolk r4 attacks with four creatures; the response
exiles all four (`wave exiles Kumena's Speaker,Kumena's Speaker,Silvergill Adept,Tide Shaper (subsets=16, counters
left 1)`). EE r4 upkeep fading takes the last counter; Opal is cast on a 0-counter Wave, so no loop. EE was at 9-10
life. Exiling three of the four small attackers keeps 2 counters, which is 1 after fading: exactly the loop's need when
Opalescence lands r4.
Opalescence was then countered by a flashed Hexcatcher (`Vodalian Hexcatcher (flash; sacrificing itself) ->
Opalescence`), see D7. So this game needs D2 **and** D7 fixed.

Stompy__EE__09 also spent its Wave to 0 on Stompy's r7 with Opalescence in hand
(`wave exiles Worldspine Wurm,Elvish Archdruid (subsets=11, counters left 0)`). But the Grove cast at r6 had already
raised the need to 2, so the Wave needed 3 counters to last through EE's r8 fading. It had 2, so no reserve could
have saved that loop. That game is D3, not D2.

The same blind spot is the suspected reason Wave-first looked worse than Opal-first in Stompy__EE__00 (D4).

### D1. No Wave response when the Wave itself is targeted (2 games)

The WP10b response menu (`EnchantedEveningDuel.cpp` ~1081, documented at `EnchantedEveningDuel.h:267-330`) offers Wave
activations to save a creature target. It has no entry for "the Wave is being bounced or removed: spend its counters
now". Those counters are lost when it leaves, and the creatures it exiles come back as new objects, unable to attack
this turn.

**Merfolk__EE__05.** EE life 9, Wave on board (cast r3, 5 counters). Merfolk r4 main 1: Sink into Stupor targeting the
Wave (`"targets": "Parallax Wave (opp)"`). No `[duel-resp]` window appears for EE in round 4. The Wave is bounced and
Trickster + Mistbinder + Master attack for exactly 9. *Line:* in response to Sink, exile all three. They return when
the Wave leaves, summoning-sick, so there is no attack, and EE recasts the Wave r4. Not clairvoyant: the Sink is on the
stack, public.
**EE__Merfolk__07**: the same answer is needed for the Wave line (D4) to survive the Sink.
The mirror deal EE__Merfolk__05 (a win) had the same Sink-on-Wave. EE survived it only because it had exiled the Master
on its own turn beforehand.

### D3. Lock castable on EE's own turn, a non-lock enchantment cast instead (1 game)

**Stompy__EE__09.** EE r6: life 15. Hand: Calming Verse, Opalescence, Sterling Grove. Board: one Parallax Wave on **2
counters** (cast r5; 3 left after Stompy's r6 attack; EE's r6 fading took one). Lands Temple Garden, Forest (+ Wild Growth, + Utopia Sprawl), uncracked Windswept Heath: 5+ mana with WW.
Stompy: Llanowar, two Archdruids, Worldspine Wurm 15/15, 1 card in hand. EE cast **Sterling Grove**, keeping the Heath
uncracked. That adds a shroud source, so the loop now needs 3 counters instead of 2.
*Line:* Opalescence r6 (no Grove). Two counters is more than the loop's need of one (without a Grove), and the loop windows
exist both at EE's own end step and at the opponent's begin-combat (`own end step sweep window`, `window begin-combat:
Parallax Wave + Opalescence loop` in the EE__Merfolk__05 log). So Stompy's board is exiled for good before it attacks
again. That is the position EE won from in every other game where it reached it.
*Why missed (replay with `MTG_NCK_TRACE=1`, EE `seed=9500010 T6 agree0=1 proposed=2 cands=6 changed=1`):*
```
cand 0 {Sterling Grove}                 wt: nw 9 9 nw 9 10 10 10    <- picked
cand 1 {Opalescence}                    wt: nw nw nw 8 8 nw nw 8
cand 2 {<pass>}                         wt: nw nw nw nw 10 nw nw nw
cand 4 {Opalescence + Wave activation}  wt: nw nw nw 8 8 nw nw 8
```
(win turn per determinized sample; nw = no win inside the horizon). Opalescence wins **sooner** (T8) but in only 3 of 8
samples. The Grove wins later (T9-T10) in 6 of 8. The selection took the plan that wins in more samples. Two things are
wrong with that:
1. **The scorer never credits "locked, not yet winning".** The EE win is a kill with animated enchantments, so a
   lock that has not killed by the horizon scores `nw`, the same as losing. Per-sample search depth here is very
   shallow and uneven (`want_depth` 1, 4, 1, 1, 3, 5, 2, 1 across k=0..7 under the 100 ms turn budget). In the depth-1
   samples a T8 kill is barely in reach, so the immediate lock loses to a plan whose late win happens to fall inside
   the horizon.
2. **Why the Grove line wins in samples where Opalescence does not (k=1, 2, 5, 6) is unconfirmed.** My hypothesis:
   under Opalescence the Wave is a 4/4 creature, and in those samples Stompy's single hidden card fights or kills it on
   entry (Apex Altisaur) before the lookahead's sweep runs ("before its attack", `DuelChannel.cpp:2732-2742`). The real
   duel would loop in response to the enters trigger. With a Grove out, the Wave has shroud and survives. If so, the
   lookahead is pessimistic about Opalescence wherever the opponent has a targeted creature answer. Confirming it needs a
   per-sample trace of k=1 (`MTG_FD_TRACE`).
So this is a search/scoring defect (what NC-K aggregates, and the lookahead's sweep timing against enters-trigger
removal), not a missing option. Opalescence was a candidate.

### D5. Fetch colour: Forest when the hand needs a second W source (1 game, broad pattern)

**EE__Stompy__00.** r2: Wooded Foothills fetched a **Forest**, not Temple Garden, leaving one W source. Parallax Wave
(2WW) sat in hand r3-r4. Craterhoof killed at r5.
Pattern across all EE duels in the census: Windswept Heath fetched Forest 27 times, Plains 9, Temple Garden 11. In 23
of the Forest fetches EE was left with at most one W source, often with a WW card in hand. EE__Stompy__03 fetched Forest
with a free Plains available. The colour-need lever exists (`MTG_DUEL_COLOUR_NEED`, ORDER-only for EE, default OFF; see
`ColourNeed.h` and the USER rulings Q2/2b there on fetch colour vs life).

### P. A publicly known card is forgotten when drawn (1 game)

See D4 / Stompy__EE__00. Engine-side NC completeness: `NotePublicEntry` should keep `m_public_known` when the drawn card
was a known library top (`KnownTopRun() >= 1 && RawAt(0).m_public_known` just before `DrawTop`). The same applies to the
`Library::DrawN` route. In this census it hits only Worldly Tutor and Sterling Grove targets (Stompy's Worldly Tutor
revealed a Craterhoof in 10 EE games, but only in Stompy__EE__00 was it drawn before EE's decision). Every
tutor-to-top in the gauntlet (Worldly Tutor, Sterling Grove, Enlightened Tutor and others) has the same exposure.

### D7. Counter tax not paid by cracking a fetchland (1 game, suspected)

**Merfolk__EE__01** r4: EE played Wooded Foothills, did not crack it, and tapped its other four mana for Opalescence. A
Hexcatcher was flashed in and sacrificed: "counter unless its controller pays {1}". Cracking the Foothills with the
ability on the stack (Forest, untapped) would pay the {1}. EE did not pay. I have not confirmed whether the engine ever
offers a fetch crack inside an "unless pays" payment, or whether EE simply should have cracked it in main 1 (it was
free: a basic Forest). Either way this is a mana-planning gap; I am not proposing an engine change until that is checked.

### D6. Own-turn Wave exiles of non-threats; Grove raising the loop need (2 games contributing)

EE__Merfolk__04 r4 exiled a lone 1/1 Tide Shaper on EE's own turn. Merfolk__EE__04 r5 used an own-turn exile and cast
Sterling Grove, which raises the loop need by one. In both games EE died with a 0-counter Wave. In neither game was a
correct line clearly winning (Opalescence arrived late or never), so both are graded grey. This matches the known
sweep-2 item N5.

## 4. Proposed fixes

Each fix is either a provider ORDER / RESTRICT (heuristics live only in the provider; "do nothing more" stays offered
everywhere), or an engine completeness / information-model fix. None is adopted by this report. Each needs a held-out
A/B on the decks it touches, plus the d8 b0 recovery check where it narrows anything.

| fix | kind | targets | games |
|---|---|---|---|
| F1. WP10b menu: when the Wave itself is the target of a spell or ability (bounce, destroy, exile), offer "spend its counters on opposing creatures now", one entry per target subset in the same shape as the existing save subsets. Pass stays offered. | provider menu completeness (adds options) | D1 | 2 |
| F2. `WaveLoopNeed` / `wave_loop_need`: when Opalescence is in hand and castable by EE's next main phase (mana it will have, Groves counted), return the reserve the loop will need then: Groves + 1, + 1 for EE's fading upkeep. Use it in the response model, in the lookahead's LeafWave, and in the block prune. A reserve ORDERS which response subsets come first; it must not delete "spend everything" (a lethal attack still needs it). | provider/engine reserve, order-only | D2 (and the D4 bias) | 1 (+1) |
| F3. Keep `m_public_known` through a draw of a known library top (`AttemptOneDrawIntoHand` and the `Library::DrawN` route): pass a `KnownTopDraw` reason, or carry the mark across. | engine NC information-model fix | P (part of D4) | 1 |
| F4. NC-K / own-turn scoring for a lock (D3): when a candidate reaches the Wave + Opalescence lock with the loop live, score it as a lock (e.g. as a win at the horizon, or ahead of a later win in fewer turns), instead of `nw` when the kill falls beyond a shallow per-sample horizon. Then confirm or refute the enters-trigger hypothesis with an `MTG_FD_TRACE` of sample k=1. If it holds, let the lookahead's always-sweep also fire in response to an opponent enters-trigger that targets an animated Wave, as the real duel window does. | engine scoring / lookahead completeness | D3 | 1 |
| F4b. Provider order when the opponent's forecast is lethal, or a public card makes it lethal: Parallax Wave first. When the Wave is not in hand, a sorcery-speed Grove/Idyllic tutor for it ahead of Enchantress's Presence, so the Wave can be cast with the next turn's full mana (EE__Merfolk__07 r3/r4). ORDER only. Measure it after F1-F3. | provider order | D4 | 2 |
| F9. Duel trace: record an upkeep-window activation (Sterling Grove's tutor) as a step. Today it is visible only from graveyard and tapped-land state. | trace completeness | diagnostics | - |
| F5. Fetch colour: measure `MTG_DUEL_COLOUR_NEED` (order-only) for EE, which ranks a second W source first when the hand holds WW cards and has one W source. The USER rulings Q2/2b in `ColourNeed.h` on colour vs life apply. | existing provider lever, needs A/B | D5 | 1 |
| F6. Burn: measure the life-aware levers (`MTG_DUEL_LIFE_LEAF`, the colour-need order with a life term) on EE vs MBurn, and a provider order preferring an untapped basic over a Temple Garden shock when the shock is not needed this turn. | existing levers, A/B | Burn contributing | 12 contributing |
| F7. Check whether an "unless pays {X}" payment can use a fetch cracked in response, and whether EE cracks a free basic-fetch before tapping out into a known counter-tax deck. | investigate first | D7 | 1 |
| F8. Own-turn Wave exiles: order them after "hold" unless the target is a lord or a forecast attacker that matters. | provider order (known item N5) | D6 | 2 contributing |

Expected ceiling on these 60 deals: about +2 Stompy, +3 Merfolk, 0 MBurn. Watch variance: one census deal per
seat, so confirm on a separate seed set before reading a rate.

**Other side.** I did not find an opponent misplay that handed EE a loss, and none of the EE wins depended on one. The
Merfolk provider's Sink-on-Wave and Hexcatcher-on-Opal are correct play.

## 5. Replays

Run on the small-job lane (`scripts/box_lane.sh --slots 2 --cap-gb 7`), frozen PGO binary of `duel-stage3-final`,
`MTG_NCK_TRACE=1`. Output: `build/scratch/eecl/r1/{q1,q2}.err`, traces in `r1/trace/`.

* **Determinism:** the base replays of Stompy__EE__00, Stompy__EE__09, Merfolk__EE__01 and EE__Merfolk__07 reproduce
  the census winner, round and both side digests exactly.
* **Stompy__EE__00 `@B2000`** (EE turn budget 2 s): byte-identical to the census game, so not budget. **`@BNCOFF`**
  (EE clairvoyant): diverges from r2, casts the Wave at r4, and still loses r5 to Terastodon + Craterhoof. That game is
  graded grey.
* **EE__Merfolk__07 `@A2000`:** still loses at r5 (Enchanted Evening again, at 1 life), so not budget. **`@ANCOFF`:** wins
  at r8 on a line that diverges from r2. It is not a clean probe of the r5 decision, and clairvoyant wins are not
  regressions.
* **Stompy__EE__09:** EE's NC-K candidate table at T6 (in D3 above) shows that Opalescence was a candidate and lost the
  aggregation.

Note: in the census `batch.err`, the `[nc-k] seed=...` lines carry the SEARCHING side's seed (EE is always `95000xx`
in these jobs). A first pass of this report quoted the opponent's lines for Stompy__EE__00/09. They are corrected above.

## Appendix: the 52 losses

Columns: EE self-dmg = life EE paid itself (fetch, shock) on its own turn or end step; key casts = first round EE cast W(ave), O(palescence), E(nchanted Evening), P(resence), V(erse), R (O-Ring), G(rove). S = structural.

| job | opp | EE seat | EE play/draw | EE mulls | end | EE life | opp life | EE self-dmg | EE key casts (round) | opp spells in final round | class |
|---|---|---|---|---|---|---|---|---|---|---|---|
| CEN__EE__MBurn__00 | MBurn | A | draw | 0 | r4 | 0 | 17 | 2 | G2 P3 | Skewer the Critics,Skewer the Critics | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__01 | MBurn | A | play | 0 | r4 | -2 | 10 | 5 | W3 G4 O4 | Grim Lavamancer,Rift Bolt | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__02 | MBurn | A | draw | 2 | r4 | 0 | 20 | 3 | G2 | Magma Jet | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__03 | MBurn | A | play | 0 | r5 | 0 | 20 | 0 | G2 | Price of Progress,Fireblast,Chandra's Incinerator | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__04 | MBurn | A | draw | 0 | r4 | -2 | 11 | 2 | G2 P3 | Chain Lightning,Searing Blaze,Skewer the Critics | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__05 | MBurn | A | play | 0 | r3 | -2 | 19 | 3 | G3 | Chain Lightning,Skewer the Critics | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__06 | MBurn | A | draw | 0 | r4 | -2 | 19 | 5 | W3 | Fireblast | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__07 | MBurn | A | play | 0 | r3 | -1 | 17 | 1 |  | Lightning Bolt,Fireblast,Light Up the Stage,Skewer the Criti | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__MBurn__08 | MBurn | A | draw | 2 | r4 | -3 | 14 | 1 |  | Searing Blaze,Chain Lightning | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__EE__Merfolk__00 | Merfolk | A | draw | 1 | r4 | -2 | 20 | 0 | O3 | Silvergill Adept,Lord of Atlantis | S: 3x Opalescence keep after mull (bottomed a land); Merfolk curve, dead r4 |
| CEN__EE__Merfolk__01 | Merfolk | A | play | 0 | r4 | -8 | 18 | 4 | G2 | Silvergill Adept,Vodalian Hexcatcher | S: two lands + Sprawl through r4 (mana) |
| CEN__EE__Merfolk__02 | Merfolk | A | draw | 2 | r4 | -10 | 20 | 3 | G2 P3 | Cosi's Trickster,Merfolk Mistbinder | S: mull to 5; Lord T2, Master + Tide Shaper T3, 17 dmg r4 |
| CEN__EE__Merfolk__03 | Merfolk | A | play | 0 | r5 | -16 | 9 | 3 | P2 O3 | Silvergill Adept,Merfolk Mistbinder | S: Merfolk curve (2x Master); EE Opal alone r3 |
| CEN__EE__Merfolk__04 | Merfolk | A | draw | 0 | r6 | -1 | 19 | 7 | W3 G4 | Phantasmal Image | contributing, not decisive (D6): own-turn Wave exile of the lone 1/1 Tide Shaper r4; Wave at 0 counters when 6 damage kills from 5 at r6; no Opalescence ever drawn |
| CEN__EE__Merfolk__06 | Merfolk | A | draw | 0 | r8 | -8 | 6 | 0 | R3 G4 O5 | Master of the Pearl Trident | S/unclear: long game (r8); EE + Opal land wipe never castable in time with a winning board |
| CEN__EE__Merfolk__07 | Merfolk | A | play | 0 | r5 | -6 | 18 | 4 | G2 P3 E5 | Vodalian Hexcatcher,Sink into Stupor | D4 r4-r5 (r4 upkeep Grove tutor for the Wave spent the 4th mana, so no Wave r4; r5 Enchanted Evening, paying 2 life for Temple Garden, instead of Parallax Wave while 8-9 power faces 5 life) + D1 (Sink into Stupor then bounces the permanent; a Wave needs the D1 response to survive it) |
| CEN__EE__Stompy__00 | Stompy | A | draw | 1 | r5 | -3 | 20 | 2 | G2 | Priest of Titania,Craterhoof Behemoth | D5 fetch colour (Foothills r2 -> Forest, not Temple Garden): one W source, Wave stuck in hand r3-r4; Hoof kills r5 |
| CEN__EE__Stompy__01 | Stompy | A | play | 0 | r4 | -64 | 20 | 2 | R3 | Natural Order | S: 6-land + O-Ring keep; Natural Order T3 (Ghalta, Terastodon, Worldspine); dead r4 |
| CEN__EE__Stompy__02 | Stompy | A | draw | 2 | r4 | -7 | 20 | 0 | G2 P3 | Elvish Mystic | S: mull to 5; NO -> Ghalta + Hoof T3; EE on 3 mana |
| CEN__EE__Stompy__03 | Stompy | A | play | 0 | r3 | -5 | 14 | 3 | G2 | Elvish Mystic,Natural Order,Natural Order | S: double Natural Order T3, 22 dmg (also Heath->Forest with free Plains, D5-minor) |
| CEN__EE__Stompy__05 | Stompy | A | play | 0 | r5 | -3 | 20 | 8 | R3 P4 E5 | Priest of Titania,Elvish Archdruid | S: NO -> Vaultborn T3, NO -> Worldspine T4; O-Ring spent, no Wave |
| CEN__EE__Stompy__06 | Stompy | A | draw | 0 | r5 | -2 | 17 | 2 | G2 R3 P4 | Llanowar Elves,Call of the Wild | S: NO -> Hoof T3 (9); EE stuck on 3 lands with Wave in hand |
| CEN__EE__Stompy__07 | Stompy | A | play | 2 | r5 | -24 | 17 | 2 | P2 | Elvish Mystic | S: mull to 5; Terastodon destroys EE lands T3 |
| CEN__EE__Stompy__08 | Stompy | A | draw | 2 | r4 | -20 | 17 | 5 | G3 |  | S: mull to 5; Sol Ring + Natural Order T2 (Terastodon, Ghalta) |
| CEN__EE__Stompy__09 | Stompy | A | play | 0 | r7 | -163 | 44 | 1 | W4 P6 O7 | Fyndhorn Elves,Elvish Mystic,Ghalta, Stampede Tyrant,Natural | S: two Waves hold until r6; T4 Worldspine (11 mana); counters forced to 0 at r6 (exiling fewer = 19 dmg vs 13 life) |
| CEN__MBurn__EE__00 | MBurn | B | play | 0 | r3 | 0 | 17 | 1 | G2 | Lightning Bolt,Skewer the Critics | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__01 | MBurn | B | draw | 0 | r4 | -2 | 14 | 6 | P2 G3 | Price of Progress,Lightning Bolt | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__02 | MBurn | B | play | 2 | r4 | -1 | 20 | 2 | G2 P3 | Rift Bolt | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__03 | MBurn | B | draw | 0 | r6 | 0 | 20 | 0 | G2 W5 | Fireblast | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__04 | MBurn | B | play | 0 | r4 | -3 | 14 | 3 | G2 P3 | Price of Progress,Chain Lightning | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__05 | MBurn | B | draw | 0 | r4 | -1 | 19 | 3 | P2 R3 | Chain Lightning | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__06 | MBurn | B | play | 0 | r4 | 0 | 19 | 3 | W4 | Fireblast | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__07 | MBurn | B | draw | 0 | r4 | -2 | 16 | 1 | G2 | Fireblast,Light Up the Stage,Skewer the Critics,Skewer the C | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__08 | MBurn | B | play | 2 | r3 | -2 | 18 | 3 |  | Chain Lightning,Skewer the Critics | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__MBurn__EE__09 | MBurn | B | draw | 0 | r7 | -1 | 9 | 5 | G2 R3 W4 O6 | Searing Blaze,Searing Blaze | S: face damage (Burn kills r3-r5; no lifegain; EE + Opal land wipe needs 9 mana) |
| CEN__Merfolk__EE__00 | Merfolk | B | play | 1 | r5 | -19 | 16 | 0 | O3 | Merfolk Mistbinder | S: same 3x Opalescence keep; dead r5 |
| CEN__Merfolk__EE__01 | Merfolk | B | draw | 0 | r6 | -13 | 17 | 5 | W3 O4 |  | D2 r4 (Wave exiles 4, keeps 1 counter with Opalescence in hand; fading takes the last) + D7 (Opalescence countered by a flashed Hexcatcher; the {1} tax was payable only by cracking the uncracked Wooded Foothills) |
| CEN__Merfolk__EE__02 | Merfolk | B | play | 2 | r4 | -8 | 19 | 3 | G2 | Master of the Pearl Trident,Merfolk Mistbinder | S: mull to 5; two lands (mana) |
| CEN__Merfolk__EE__03 | Merfolk | B | draw | 0 | r4 | -7 | 17 | 4 | P2 O3 | Vodalian Hexcatcher | S: Merfolk curve (2x Master T2/T3) |
| CEN__Merfolk__EE__04 | Merfolk | B | play | 0 | r7 | -11 | 14 | 3 | W4 G5 O6 V7 | Phantasmal Image | contributing, not decisive: Wave spent 2 counters r4 and 1 on an own-turn exile r5, Grove cast r5; Opalescence only drawn r6, when the loop could not be fed anyway |
| CEN__Merfolk__EE__05 | Merfolk | B | draw | 0 | r4 | 0 | 18 | 3 | G2 W3 | Sink into Stupor | D1 r4: no Wave response to Sink into Stupor on the Wave (exiling the 3 attackers returns them summoning-sick); 9 dmg exactly lethal |
| CEN__Merfolk__EE__07 | Merfolk | B | draw | 0 | r4 | -8 | 14 | 2 | G2 P3 | Phantasmal Image | S: Lord T2, Hexcatcher + Tide Shaper T3, 16 dmg r4 |
| CEN__Stompy__EE__00 | Stompy | B | play | 1 | r4 | -3 | 20 | 2 | G3 O4 | Craterhoof Behemoth | grey: D4 r4 (Opalescence instead of Parallax Wave; no NC sample proposes the Wave) + P (Craterhoof public via Worldly Tutor r2, loses its public mark when drawn r3); but Stompy also held Terastodon with 8 mana, and the clairvoyant arm cast the Wave r4 and still lost |
| CEN__Stompy__EE__01 | Stompy | B | draw | 0 | r5 | -44 | 20 | 2 | R2 P3 |  | S: 6-land keep; NO T4 -> Ghalta/Terastodon/Worldspine |
| CEN__Stompy__EE__02 | Stompy | B | play | 2 | r4 | -5 | 14 | 0 | P2 G3 O4 | Natural Order | S: mull to 5; NO -> Hoof T3, NO T4; no Wave |
| CEN__Stompy__EE__03 | Stompy | B | draw | 0 | r4 | -14 | 17 | 6 | G2 E3 | Elvish Mystic,Natural Order | S: Enchanted Evening r3, Verse needed a turn more; NO T4 24 dmg |
| CEN__Stompy__EE__04 | Stompy | B | play | 1 | r5 | -4 | 11 | 2 | P2 O3 | Apex Altisaur,Worldly Tutor | S: Hoof T4; EE has Opal + Presence, no Wave |
| CEN__Stompy__EE__05 | Stompy | B | draw | 0 | r4 | -5 | 17 | 4 | R2 G3 | Natural Order | S: NO -> Ghalta T3, NO T4; no Wave reachable |
| CEN__Stompy__EE__06 | Stompy | B | play | 0 | r3 | -1 | 17 | 4 | G2 P3 | Natural Order | S: NO T3 16 dmg |
| CEN__Stompy__EE__07 | Stompy | B | draw | 2 | r4 | -1 | 20 | 2 | P2 | Elvish Mystic | S: mull to 5; dead r4 |
| CEN__Stompy__EE__08 | Stompy | B | play | 2 | r3 | -18 | 17 | 2 |  | Fyndhorn Elves,Worldly Tutor | S: mull to 5; 36 dmg r3 |
| CEN__Stompy__EE__09 | Stompy | B | draw | 0 | r8 | -74 | 17 | 3 | W3 P4 G6 O7 | Natural Order,Worldly Tutor | D3 r6 (Sterling Grove cast instead of Opalescence with the Wave on 2 counters, need 1: lock missed; NC-K picked the plan winning in more samples, later) |
