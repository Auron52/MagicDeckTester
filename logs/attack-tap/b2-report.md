# B2: narrowing the payment refine's untapper rule to free untappers (2026-12-25)

Branch `wip/attack-tap-b2-20261225` (from `84b7734ad`). This is a play change. GT has not been accepted and nothing
has landed. The parent session batches it.

## Verdict

- **The fold is exact as a payment dominance.** The refined board dominates the engine's board on mana. In the 15
  decks with no Lodge it changes nothing: their digests are byte-identical. In the three Wirewood Lodge decks it
  helps: **97 games faster and 1 slower out of 9,000 paired games**. Every deck nets below zero:
  - Elves: -0.0053 ± 0.0014
  - Selesnya Lifegain: -0.0110 ± 0.0019
  - Wellwisher Elves: -0.0157 ± 0.0023
- Search units fall by 2-8% on those decks.
- **The adoption bar is NOT fully met.** Elves gi=2050 (seed 9352051) is 4 -> 5 at play settings. It stays 4 -> 5 at
  `--depth 8/10/12/16 --budget-ms 0`. Per CLAUDE.md every slower game must recover at d8 b0, and this one does not.
  - I localised it, but have not root-caused it. See "The slower game".
  - The dominance itself is not violated. The downstream T2-root search is not monotone in its input. Fed a board that
    dominates on mana, that search rates the winning line worse.

## 1. The claim, checked against the code

**Where it lives.** The rule is `ManaOracle.cpp` `RefinePaymentImpl` / `consider`. It used to read:

```cpp
if (no_trade ? !CoversBoards(c, post, true, nullptr) : !ReachesByTapping(c, post)) reject;
```

`no_trade = pre.deck_has_mana_untapper` is a deck-wide stamp in `GoldFishRunner::StampDeckTraits`. It comes from the
params `etb_untap_lands`, `untap_x_mana_sources`, `mana_requires_land_subtype`, `untap_creature_cost` (Lodge),
`untap_target_creature_cost` (Staff), `soulbond_grants_untap_self_cost` (Galvanic Alchemist) and `untap_pump_cost`
(Seedcradle Witch).

**What the rules give us.**
- Activated abilities may be activated and their costs paid at any time we hold priority.
- Mana abilities may be activated while paying a cost.
- Floating mana empties at the end of each step and phase.

Let the engine's payment leave `E` = source R tapped plus Y floating, where Y is what R's tap made. Let the candidate
leave `C` = R untapped and no Y. (The rest of the board is identical: the candidate taps a subset of the engine's
sources.)

- **Any continuation of E that never untaps R.** C taps R first and is then at E. This is the existing non-untapper
  argument (`ReachesByTapping`).
- **A continuation of E that untaps R with an ability whose only effect is the untap, paying a cost M.** The result is
  E' = R up, Y floating, M spent. C is R up with M unspent. So **C ≥ E' if and only if M covers Y colour by colour, for
  every legal M**.
  - Only the cost's *flat coloured pips* are guaranteed. A generic pip can be paid with {C}. A hybrid, Phyrexian,
    twobrid, snow or X pip can be paid some other way.
  - Repeated untaps follow by induction. Each untap of R must pay its own M, and each M covers one Y.
- **Mana that empties between steps.** E's Y can only lose value. C is unaffected.
- **A float that a later cost in the same step needs.** C re-makes it by tapping R: `ReachesByTapping` is still
  required.
- **Scaling sources (Archdruid, Priest).** The Y that matters is the yield R floated *now*. R's later, larger yield is
  available to both boards, because R is up in both after the untap. A one-Elf Archdruid (yield {G}) is therefore
  covered by Lodge's {G}, and a three-Elf Archdruid (yield {G}{G}{G}) is not. Worked through: E taps the Archdruid
  for 3, Lodge pays {G} to untap it, and E ends with {G}{G} more than C. That is a real loss, so the rule is kept.
- **Sources producing 2+ mana, any colour, {C}, wild or snow.** A G-only cover never covers them, so the rule is kept.
- **Land vs creature untappers.** I deliberately ignore the target filter (Lodge: Elf only; Arbor Elf: Forest; Cloud:
  lands). The deck's cover is the per-colour **min over every untapper**, whatever it can target. This is conservative,
  and it gives up foldable cases such as a released Wirewood Lodge ({C}). Filter-aware covers would be a separate
  extension. They need care around animated or changeling lands (Mutavault becomes an Elf).
- **An untap that does more than untap.** Seedcradle Witch's +3/+3 would be activated anyway, so the untap comes free.
  It counts 0. Free untappers also count 0: Cloud of Faeries and Peregrine Drake ETBs, Arbor Elf and Voyaging
  Satyr taps, and Reality Spasm's X.
- **Lodge's burst model (MTG_UNTAP_BURST).** One Lodge tap = the best tapped *scaled* Elf's yield minus the {G} feed.
  For a released flat Elf that is 0 net. For an Elf tapped on both boards it is symmetric. No exception is needed.

**"Free", precisely.** An untapper is free for a source when the coloured pips its untap is guaranteed to spend do
not cover, colour by colour, the units that source's tap floated. The rule now applies per released source and per
face:

- `UntapCoverAdmits`: the face is regular, not fed, gains nothing, and moves nothing except its own tapped flag and
  coloured units, each colour within the cover. Life, energy, poison and opponent life must not move, nor {C}, wild,
  snow units or the haste {C}.
- A candidate is accepted under `no_trade` when it covers the float outright (the old test), **or** when
  `ReachesByTapping` re-makes the engine's float using only admitted faces.

**Where `no_trade` is KEPT:**

- Any deck with a free untapper: cover 0. That is EDF (Cloud/Drake), Hinata (Spasm), Green Stompy, Triple Triad,
  Jumbo Cactuar (Arbor Elf/Satyr), and Accomplished Alchemist (Arbor Elf, Witch, Staff {3}).
- Any released source whose floated units exceed the cover. Under Lodge that is a 2+-Elf Archdruid or Priest, Birds
  (any colour), and any {C} source including the Lodge itself.
- The default-off `MTG_PAY_REFINE_NOTRADE_BOUND` is now skipped when a cover applies, because its premise no longer
  holds there.

## 2. Implementation (`5e20d2d7b`)

- `GameState::deck_untap_cover`, a uint16 holding 3 bits per colour.
  - It sits in the 4-byte hole after `battlefield_at_combat`. sizeof is still 1984 (measured with gdb `ptype /o`).
  - It is a deck constant with nothing to fold (Dominance.h log entry).
  - Helpers `UntapCoverAt`, `UntapCoverMin` and `UntapCoverOfCost` are in GameState.h.
- `StampDeckTraits` computes it as the min over untappers. The Triple Triad reachable-opponent merge takes the min of
  both sides. **Crab Umbra** (`untap_enchanted_cost`) now joins the untapper stamp. It was missing, but only
  Accomplished Alchemist runs it and that deck was already stamped, so play is unchanged.
- `ManaOracle.cpp`:
  - `UntapCoverAdmits`
  - a `cover` parameter on `ReachesByTapping`
  - the narrowed acceptance in `consider`
  - the cover in the refine memo key
  - the NOTRADE_BOUND guard
- `MTG_PAY_REFINE_UNTAP_COVER` is a heurarm slot read through `EnvOn(..., true)`. It is **default ON**; `=0` restores
  the full rule. Like `MTG_SHADES_RITUAL_WASTE_FOLD`, it is "a slot so the play-change A/B pools both arms". If you
  want no lever at all, deleting it is a three-line change.
- Unit tests, in `test/unit/test_pay_refine.cpp`:
  - **The stamp.** No untapper -> 0. Lodge -> {G}. Galvanic -> {U}. Lodge beside Arbor Elf, Cloud, Satyr, Witch or
    Staff -> 0.
  - **The Wellwisher shape.** Two Forests spent, Archdruid (three Elves), Llanowar up, Imperious Perfect, and plan
    traits casting an Elf so the scaler taps last.
    - The greedy over-tap is pinned.
    - With a free untapper (cover 0) Llanowar stays tapped.
    - Under the Lodge cover, Archdruid alone pays and Llanowar is untapped with 0 float. That is exactly what a deck
      with no untapper does.
    - With `MTG_PAY_REFINE_UNTAP_COVER=0` the slot restores the old rule.
  - **Cover exceeded.** Birds pays {W} and the Archdruid is released. With no untapper this trades. With a free
    untapper it never trades. Under the Lodge it trades only with one Elf (yield {G}), never with three.

## 3. Validation

| check | result |
|---|---|
| `mtg-test`, full | 5,418 / 5,420 on the first build. The 2 failures were my own new tests: the greedy did not over-tap without plan traits, and a refine does not fire on a single tap. Both tests were reworked, and the `payment:*` suite then passed 21/21 (854 assertions). |
| `test/scenarios.sh` | 797 / 797 PASS |
| Wellwisher scenario (`ww_priest_perfect`, d6 b20) | base: Llanowar + Archdruid tapped for Perfect, win T5 at -1. B2: Archdruid alone, Llanowar swings, win T5 at **-4**. This is the probe's result, now from a sound fold. |
| lever-off arm vs the real `84b7734ad` binary | 1,800 / 1,800 games identical (Lodge decks, first 600 seeds each) |
| thread invariance | 240 games (80 per Lodge deck, B2 arm): 1, 4 and 32 threads (the A/B) give identical per-game outcomes and identical digests. |
| NC (`MTG_NC_SEARCH=1`) | No crash, abort or error across the run. Per-deck results are below. |

### Held-out A/B

**Setup.**
- ONE pooled `mtg --batch` of 33,000 games on 32 threads, holding the bigrun lock, 17 min wall.
- Seed 9350001, disjoint from the measurement's 9250001 block and from every tier seed.
- Paired by seed and game index, at each deck's shipped play setting.
- The 18 mana-creature decks from the measurement's manifest.
- 500 games per arm, and 3,000 for the three Lodge decks, which are the only ones with a nonzero cover.

**Results.** Scoring: turns to win, with a no-win counted as 11. Scripts: `logs/attack-tap/b2_manifest.py` and
`b2_analyze.py`.

| deck | games/arm | base turns | b2 - base | se | faster | slower | CPU b2/base | units b2/base | digests equal |
|---|---|---|---|---|---|---|---|---|---|
| elves | 3000 | 4.1870 | **-0.0053** | 0.0014 | 17 | 1 | 0.956 | 0.967 | no |
| selesnyav2 | 3000 | 4.5733 | **-0.0110** | 0.0019 | 33 | 0 | 0.927 | 0.979 | no |
| wwelves | 3000 | 4.4813 | **-0.0157** | 0.0023 | 47 | 0 | 0.924 | 0.924 | no |
| alchemist, angels, antilife, boars, bruna, elementals, fivecolour, greenstompy, jumbo, melira, mirrorwing, morph, snow, stompy, walls | 500 each | - | 0 | 0 | 0 | 0 | 0.93-1.10 (noise) | 1.000 | **yes, all 15** |

Total: 97 faster and 1 slower, net -96 turns. The CPU ratios on the 15 byte-identical decks show this pooled batch's
CPU noise at about ±10%. The units column is the clean cost signal.

### NC sanity check (`MTG_NC_SEARCH=1`)

**Setup.** One pooled batch, 300 games per arm on the three Lodge decks, seed 9450001, at play settings, under the
lock. The 15 other decks have a zero cover, so the lever cannot fire there (their A/B digests were identical).

| deck | games/arm (paired) | base turns | b2 - base | se | faster | slower | CPU b2/base |
|---|---|---|---|---|---|---|---|
| elves | 299 | 4.2140 | -0.0033 | 0.0033 | 1 | 0 | (job not finished) |
| selesnyav2 | 300 | 4.5933 | +0.0000 | 0.0082 | 3 | 3 | 0.912 |
| wwelves | 300 | 4.5800 | -0.0167 | 0.0110 | 8 | 3 | 0.895 |

Total: 12 faster, 6 slower, net -6 turns. **Status at 19:25 UTC:** 1,798 of 1,800 games done. The last one is Elves
gi 90, **in both arms**: the same NC game is slow with and without the fold. Other Elves NC games took 34-50 minutes
each, and gi 97 finished 5/5 after more than an hour in both arms. So the tail predates B2. The batch is still
running (`run_checks.sh` PID 939758, `mtg` PID 939888, marker `build/scratch/attack-tap-b2/checks.DONE`, output
`nc.out` / `nc.err`).

**The NC slower games.** Six games were slower under NC: selesnyav2 gi 84, 132, 175 and wwelves gi 118, 286, 291.
I replayed all six at `--depth 8 --budget-ms 0` (clairvoyant, the adoption bar's setting), and every one gives the
same turn in both arms (4/4, 4/4, 6/6, 4/4, 5/5, 5/5). So they recover. A replay at d8 b0 **with** NC was not run:
NC games at play settings already run up to 34 minutes each, and unbudgeted NC at d8 would cost far more. NC
search picks lines without seeing the library, so a game in it can swing either way for reasons unrelated to the
fold. The faster/slower split (12 vs 6) and the -0.0033 / 0 / -0.0167 deltas (elves / selesnyav2 / wwelves) are each within 1.5 se of zero.

### The slower game (Elves, gi=2050, seed 9352051)

**Recovery.** Base wins T4 and B2 wins T5. At `--depth 8 --budget-ms 0` it is the same: base 4, B2 5. It is also
4 vs 5 at d10, d12 and d16 b0, and with `MTG_VALUE_PROFILE=none`. **It does not recover.**

**What changes in play.** The mulligan and the opening hand are identical. The arms part at **T2**:
- Base casts Priest of Titania.
  - T3: Visionary + Visionary. The second Visionary's cast trigger pays {G} and draws Joraga Warcaller.
  - T4: Clancaller, Warcaller kicked twice, Concordant Crossroads, and a 21-damage swing.
- B2 casts Elvish Clancaller and wins T5.

**Localisation.** I used temporary diagnostics, since removed.
- Every cover-path acceptance in this game happens inside searches, on T3 and T4. None happens on T2 itself.
- **Turning the cover off for T3 only restores T4.** Off for T4 only does not.
- The three T3 acceptances are all the same shape: a {G}{G} first cast, where the engine paid Forest + Priest (one
  {G} floating) and the refine keeps the Forest untapped instead. Each happens while the line still has
  `g_line_unpaid_cost = {G}{G}{G}{G}` to pay (the two Visionaries).
- Both boards hold the same mana.
- Searches rooted at T3 and at T4 (scenarios with the real library top) find the T4 kill in both arms. So does a
  T2-rooted scenario with the true top three cards.
- Not the cause: each of `MTG_BP_PUT_IN_HAND=0`, `MTG_LINE_PAYER_MEMO=0`, `MTG_PAY_REFINE_MEMO=0`,
  `MTG_LINE_PAYER=0`, `MTG_LINE_PAYER_ROLLOUT=0`, `MTG_LINE_PAYER_ONECAST=0` and `MTG_PAY_REFINE_SCALED=0` (set
  on both arms) still leaves base 4, B2 5. So the line payer is not where the scoring differs.

**So the loss is a non-monotonicity in how the real game's T2-root search scores its T3 continuation.** That
continuation starts from (Forest up, nothing floating) rather than (Forest tapped, {G} floating), with a 4-pip line
still unpaid. Two candidates are worth checking next. Neither is proven:
- a rest-bound or playout check that credits a float differently from an untapped land mid-line (the line payer
  itself is ruled out above);
- the greedy playout beyond the horizon spending the untapped Forest differently from how it would have spent the float.

**Repro (both arms, about 1 s each):**

```
MTG_PAY_REFINE_UNTAP_COVER=<0|1> build/Release/mtg decks/Elves/Elves.cod --profile decks/Elves/Elves.profile.json \
  --games 1 --seed 9352051 --game-index 2050 --depth 8 --budget-ms 0 --ignore-play-profile --threads 1
```

## 4. Status for the parent

- Commits on `wip/attack-tap-b2-20261225` (pushed; not on the shared branch, no GT accepted): `5e20d2d7b` (code and
  tests), `ffaed426f` (report and scripts), `858e8a719` and later (report updates).
- Raw output is in `build/scratch/attack-tap-b2/`: `ab.*`, `bin84.*`, `nc.*`, `ncslow.*`, `ti1.*`, `ti4.*`, `slow.*`,
  `g2050/`.
- Windows CI for `858e8a719` (run 51829441062) was still running when this was written; its log is
  `build/scratch/attack-tap-b2/ci.log`.
- The scenario files for the slower game are `build/scratch/attack-tap-b2/g2050_t{2,3,3b,4}.json`.
- **Decision needed:** whether one unrecovered slower game against 97 faster blocks adoption. By the letter of
  CLAUDE.md it does. My recommendation is to root-cause the T2-root continuation first. The defect it points at is a
  downstream non-monotonicity, and the existing no-untapper refine is equally exposed to it in every other deck. Do
  not withdraw the fold.
