# Line payer: the PREPAY_FLOAT_POOL gap (2026-12-24)

Branch `wip/line-payer-float-20261224` (from `c111592e7`). Scratch: `build/scratch/line-payer-float/`. All arms
`MTG_PGO=0`. Binaries: `mtg.c8` (the adoption batch, step 1c) and `mtg.f1` (this change).

## 1. What the whole-turn float prepay finds that the line payer missed

niv `--seed 8500105 --game-index 104`, reproduced on c8 at play settings and at `--depth 8 --budget-ms 0`: drop 223
(default) T4, drop 255 (PREPAY_FLOAT_POOL down) T5, both settings.

The games split at **T3**. Board: Sulfur Falls, Ferrous Lake, a fresh Cascade Bluffs, an unsick Generator Servant #12;
the line cracks #12 (`{C}{C}`, haste-tagged), then Tandem Lookout `{2}{U}`, then Generator Servant #13 `{1}{R}`. All five
mana sources are needed (the two tagged `{C}`, Falls, Lake fed, Bluffs fed or `{C}`).

* Drop 223: the whole-turn prepay pays the batch from one pool; each creature takes one tagged `{C}` first
  (`TakeHasteFloatForCreatureSpell`) and the rest of each bill takes the untagged mana, so **both** creatures are hasty.
  Lookout and Servant #13 attack (4 damage), the paired Lookout draws two: Niv-Mizzet, Parun and Spirebluff Canal.
  T4 Niv-Mizzet, the Firemind wins.
* Drop 255: the prepay declines (a float is present) and the casts pay one at a time. Lookout takes one tagged `{C}`,
  then its `{1}` drains the second off the float (the payer spends floating mana first). Servant #13 **pays**, but
  arrives without haste: one attacker (2 damage), one card drawn, and the kill slips to T5. The line backtracker never
  ran: nothing was dropped.

So the joint allocation is not a payability question at all: it is **which cast the haste-tagged `{C}` goes to**. Two
things were missing from the line payer:

1. **The haste demand.** A creature cast that could take a tagged unit, finds none, while an earlier cast of the same
   apply still saw one, is a strand of the line exactly as a drop is ("crack the Servant, two hasty creatures" is the
   line); the backtracker had no trigger for it and no notion of "this cast must take a tagged `{C}`".
2. **The SET ASIDE move erased the tag.** The generic enumeration (`GenEnum::Next`) can set a floating `{C}` aside, but
   the tag is a subset count of `floating_mana.colorless` (`floating_haste_c`), and the payer clamps it to the `{C}`
   it can see (`ClampHasteFloat`). Setting a `{C}` aside lowered `colorless` and left the tag count, so the payer's
   clamp dropped the tag of the unit off the pool; restoring the `{C}` restored plain mana. The payment that keeps a
   tagged unit for a later creature ("Lookout off Falls > Bluffs RR and the Lake; the second tagged `{C}` stays") was
   not expressible.

This is the "setting aside restricted float" gap step 0 flagged, in the one form the deck lists hold: Generator Servant
is the only card that makes tagged mana (`sac_for_mana_grants_haste`), and NivMizzetCombo the only deck that plays it.

## 2. The fix (`MTG_LINE_PAYER_HASTE`, DEFAULT ON under `MTG_LINE_PAYER`; `=0` disables)

Both pieces live in the line payer's own code (`src/ai/LinePayProbe.cpp`); no oracle code, no per-pattern generator.

* **The haste strand is a strand of the line.** The applier's cast site already knows whether a creature spell took a
  tagged `{C}` (`cast_haste_from_mana`); it now tells `CastPre` when a non-bestowed creature took none
  (`haste_missed`). `CastPre` marks the record a candidate when its bill could take a unit (a `{C}` or non-snow generic
  pip, the take's own condition) and none floats. `CastPost` on a PAID candidate in a live, restartable apply runs
  `HookA` when an earlier paid cast of the same apply still saw a tagged unit (otherwise there is nothing to re-choose).
  The backtracker is the same one, with one change at the line's last step: the stranded cast's demand is "take one
  tagged `{C}` (`TakeHasteFloatForCreatureSpell`, exactly as the cast site does), then pay the rest", so a path whose
  earlier payments leave no tagged unit fails there and the search backs up into the earlier casts' alternatives. A
  realised line restarts the apply with its payments pinned, through the same `Restart` / `PinPay` route as a drop; the
  pinned last step's board is the board after the take, which is what the re-apply's cast site produces.
* **SET ASIDE keeps the tag.** A `{C}` the enumeration sets aside is a tagged one first (the same mana plus the
  rider), and its tag is taken off and restored with it, so the payer's clamp cannot erase a tag it cannot see.

Everything else is unchanged: the NC guard (`R.fixed`, rule 1 + native before an event) applies to the haste strand as
to a drop; the caps re-price only under a finite budget (`CapsOn`); the walks are untouched (haste is not
payability). Since only Generator Servant makes tagged mana, every other deck is unchanged by construction (no
candidate can arise, and the set-aside's tag arithmetic is `min(k, 0) = 0`).

Counters: `hs_strands` / `hs_realised` on the `[linepay-live]` line, per context. Events go to
`$MTG_LINEPAY_PROBE_OUT` as `"ev":"H"`.

gi104 on f1 (one game each, `--seed 8500105 --game-index 104`):

| arm | play settings | d8 b0 |
|---|---|---|
| c8, drop 223 (default) | T4 | T4 |
| c8, drop 255 | T5 | T5 |
| f1, drop 223 | T4 | T4 |
| f1, drop 255 | **T4** | **T4** |

The real game's T3 apply (f1, drop 255): one haste strand, realised in 39 payer calls; the line found is Lookout off
`Sulfur Falls > Cascade Bluffs (RR)` and Ferrous Lake fed by one R (`pretap ... ; stash:C`: the second tagged `{C}`
set aside), leaving R and the tagged `{C}` for Servant #13. The search over that game: 43 strands, 14 realised.

## 3. Identity

| check | result |
|---|---|
| corpus (13 decks x 40, seed 7310001, lane, 2 threads): f1 `MTG_LINE_PAYER_HASTE=0` vs c8 default | **all 13 digests identical** |
| corpus: f1 default vs c8 default | 12 identical; niv's digest moves, same average (4.7750), units -0.002% |
| held-out ab5, 14 non-niv decks: f1 default (drop 223) vs c5 at the adopted set (`ab5.all`, = c8 default) | **all 14 digests identical** |
| held-out ab5, niv: f1 default vs `ab5.all` | digest moves; **0 faster, 0 slower**, avg 4.4675 both |
| unit suite (f1, Linux) | 5407 / 5409; the two failures (`test_edf_aura_payer_as_executed.cpp:111`, `test_ramp_filter_c_feed.cpp:117`) are the base branch's: Windows CI on `wip/line-payer-20261224` (`cfd73d981`, the adoption batch) fails the same two |
| new / changed cases | `Line payer haste: ...` (the gi104 board), the NC library-order case, and the three servant-haste-keep cases: 8 / 8 |

So the move fires only on NivMizzetCombo, and with the float prepay ON it changes no game outcome there either.

`test_servant_haste_keep` needed one change (CI caught it): its lever-off arm pinned the native payer's hole (a
Signet ahead of the Firemind drains the tagged `{C}{C}`), and the line payer now closes that hole on its own. The arm
pins the line payer off (as the four native-hole blocks of step 1c do), and a new case checks the line payer keeps the
Firemind's haste with the rung (`MTG_SERVANT_HASTE_KEEP`) off, in both worlds.

## 4. The PREPAY_FLOAT_POOL stand-down A/B (223 vs 255), f1, held-out ab5

Same set as the step-1c C table: 15 decks x 400, seed 8500001, play settings. Both arms f1 (the haste move on), run
in the small-job lane at 2 threads while the NC A/B held the big slot (niv as its own job, the 14 others pooled).

| deck | drop 223 | drop 255 | delta | faster | slower | units | digest |
|---|---|---|---|---|---|---|---|
| nivmizzetcombo | 4.4675 | 4.4675 | 0 | 1 (gi239 6->5) | 1 (gi220 4->5) | +0.77% | moved |
| maze_s_end | 5.3375 | 5.3375 | 0 | 0 | 0 | 0.00% | moved |
| 13 others | | | 0 | 0 | 0 | 0.00% | identical |
| ALL (6,000) | | | 0 | 1 | 1 | | |

**Every deck net 0.** gi104, step 1c's unrecovered game, is no longer slower (T4 in both arms).

Slower games at `--depth 8 --budget-ms 0` (f1, drop 255): **gi220 recovers** (T4, the same turn as drop 223 at play
settings; it also recovered in step 1c). 1 / 1.

CPU: work units are the comparable figure here (both arms ran in the lane beside a 32-thread NC run whose phase
changed between them, so wall and user seconds measure the neighbour, not the change: the 14-deck arms read 10,860 vs
5,069 user s with identical units). Niv, whose two arms ran back to back: units +0.77%, user s +2.2%. Step 1c's
32-thread measurement of the same rung stand-down read -2.3% (noise). The haste backtracks themselves are niv-only:
over gi104's game, 43 search strands (14 realised) and 1 real.

## 5. Adoption

The bar is met: every slower game recovers at d8 b0 and every deck's aggregate is net 0 on 6,000 held-out games.
`kDropAdopted` now includes `kDropFloatPool` (`MTG_LINE_PAYER_DROP` default 255), in its own commit. Identity of the
flip binary (f2): niv default digest == f1 at `MTG_LINE_PAYER_DROP=255`; full unit suite as f1 (5407 / 5409, the
same two base failures). This is a play change (niv and maze digests move): smoke / regression GT is the parent's.

What the rung still does after the flip: outside live frames (rollouts with `MTG_LINE_PAYER_ROLLOUT` off, walk
pass 1, an apply past its restart guard, NC play) the whole-turn prepay still counts the float exactly as before.

## 6. Notes for the next steps

* The native haste-keep rung (`MTG_SERVANT_HASTE_KEEP`, inventory row 9, verdict (b)) is now covered by the line
  payer inside live frames: its own unit board (Signet ahead of the Firemind) keeps the haste with the rung off. It is
  a candidate for a `MTG_LINE_PAYER_DROP` bit, measured like the others (not done here).
* The haste demand is only the stranded cast's ("take a tagged `{C}`"); a line whose earlier creature already took
  its unit keeps that take (it is in the recorded board). Restricted float of other kinds (creature-only, big-spell
  mana) is still not set aside by the enumeration; no measured game needs it.
* Scratch (regenerable): `build/scratch/line-payer-float/` (`n1.*` niv arms, `r1.d223.*` / `r2.d255.*` the 14-deck
  arms, `id1.*` / `id2.*` identity, `rec_n1.*` the d8 b0 recovery, `f1r.*` the gi104 repro with `"ev":"H"` events).
