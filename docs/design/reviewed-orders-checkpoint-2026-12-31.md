# Reviewed cast orders: checkpoint (Claude, 2026-12-31)

Continues `handoff-mana-redesign-to-claude-2026-12-31.md`. Read this first after a compaction.

## STATUS 2027-01-02, 09:50 UTC (newest)

The batch below landed as `e4143cbed`. The larger mana check on it (7 decks x 40 games, seed 7320001) found these, all fixed on
`wip/cantrips-order-20270101`:
- **Gemstone Mine paid without losing a counter** (rules bug from the Shrines landing `3f673a2e2`, `MTG_PAY_SPARE_COUNTER`):
  92 Wild Pair ORACLE-GAPs. Every list with the Mine is affected.
- **Lotus Bloom was never cracked early by the line payer**: 33 Wild Pair drops.
- **Cipher, Hidden Strings:** two Strings plus a cast were missing from the menu (14 ENUM-GAP); the Strings did not move ahead when
  the aggregate called the given order payable; and the order was chosen before a Simic Growth Chamber played by the plan had
  landed (21 order drops in 80 games). All under the exception the USER approved on 2026-12-24.
- Checker only: the host of a mid-turn land Aura kept apart from its twins; other cast orders tried for a bounce land before an untap.

After the fixes, Wild Pair and Buyback (seed 7320001) and Cipher (7310001) show 0 drops and 0 gaps; Cipher 7320001 keeps 4 drops.
Full unit suite 6374 / 6374. Searched averages against `e4143cbed`: Cipher standard 1,500 games 16 faster / 6 slower (-0.0067),
2HG 750 games 9 / 5 (-0.0053); Wild Pair standard 20 / 14 (-0.0047), 2HG 14 / 7 (-0.0120); Storage Lands unchanged.

Landing tiers (11:30 UTC): 884 jobs unchanged, 0 play-drift in 1,176 references, 3 distinct slower searched games, all recovering at
d8 b1000. Ground truth moved for Cipher, Wild Pair, Grozoth, Storage Lands and Dragonstorm.

**Suspend Lotus Bloom at once** (`62522c2e1`). A free suspend tied with holding the card, and the hold was often played. It now scores 1 on
the real decision's own menu only. Scored everywhere it also reordered the short continuation lists of Worldfire's Ponder, Brainstorm
and hold-Bolt rules, and Worldfire seed 20310618 gi 617 became unfindable at any budget. Searched, faster / slower: Wild Pair standard
42 / 2 (-0.0267, 1,500 games), 2HG 35 / 2 (-0.0440, 750); Worldfire 18 / 2 (-0.0170, 1,000), 2HG 22 / 2 (-0.0400, 500); Storage Lands
7 / 3 and 2 / 1; Dragonstorm and Shadowborn Apostle unchanged but for one faster game. All 12 slower games recover (one only at budget 0).

**Left, all low value:**
- Cipher seed 7320032 gi 31 T6 (4 drops): a continuation puts Wild Growth on the Island that its own Growth Chamber then returns.
- Flicker seed 7320024 gi 23 T7 (4 gaps, one board): the engine's payment is better than any the checker finds.
- Firebreathing seed 7320035 gi 34 T5: a Myriad Landscape activation dropped beside Extraplanar Lens.
- Panglacial Ramp seed 7310007 gi 6 T4 (double Mirari's Wake gap) and seed 7320023 gi 22 T5 (continuation differs).

## STATUS 2027-01-02, 08:20 UTC

**Landing batch** (branch `wip/cantrips-order-20270101`, on `6776e24ec`): smoke + regression run and accepted for the 14 decks
that moved, 966 scenarios pass. All 37 slower searched games are explained (36 recover at d8 b1000; Firebreathing 2HG s2002
game 15 is T7 on the old engine too). Searched averages per game: Firebreathing -0.023 standard (25 faster / 11 slower) and
+0.029 2HG (4 / 6, 70 games), Creature Giving +0.001 (21 / 20) and -0.044 2HG (2 / 0), Keep Mana -0.005, Selesnya -0.002,
Walls -0.002.

**One reference looked broken and was the checker's fault.** Wellwisher Elves s9 gi8 T4 recorded Joraga Warcaller kicked x6.
The engine now also offers x7 (16 mana, exactly payable: a mana fix of this batch), and `find_plan` compared only "kicked",
not the count, so it replayed x7. It now matches the recorded count (`test/viewer_protocol_check_unit.py`).

**Next:** full unit suite on the landed tree; the larger mana check on Buyback, Cipher, Curses, Firebreathing, Flicker,
Panglacial Ramp, Wild Pair (40 games each); then Cipher's 2 ORACLE-GAP flags (seed 7310010 gi 9 T7), Panglacial's Mirari's Wake
gap (seed 7310007 gi 6 T4) and the mana census.

## STATUS 2027-01-02, 04:50 UTC

**TABLED by the USER (2027-01-02): Cantrips, Gods and Coin Flip.** Other agents are working on those decks' search cost;
*"it might be best to table your work on those decks until they are finished."* No changes, runs or default flips on
them from this work stream until then. To resume Cantrips afterwards:
- `MTG_CANTRIPS_FULL_ORDER` is the USER-approved order of 2026-12-27, still default off. Before their performance work it
  measured 126 faster / 98 slower (-0.0155) over 2,000 standard games and 89 / 67 (-0.0240) over 1,000 2HG; 125 of the
  165 slower games recover at d8 b1000. Remeasure on the engine their work produces, then set the default.
- Why game 277 (seed 20130278) loses a turn: not the order. Opt on T2 puts Steam Vents on the bottom, because a held
  Izzet Boilerworks counts as the next land drop although it enters tapped, so Guttersnipe misses T3. A prototype keep-rule
  amendment, `MTG_CANTRIPS_TEMPO_LAND` (default off, not measured beyond that game, which it wins on T5), is on branch
  `wip/cantrips-tempo-land-20270102`. It changes the USER's buckets, so its default is the USER's decision.

**Done since 01-01 21:40:**
- **Pyroclasm is never cast by the computer in Firebreathing and Giants** (`MTG_BLANK_SWEEP_SKIP`, default on): standard
  2,000 games 94 faster / 25 slower (-0.0375), 2HG 1,000 games 84 / 22 (-0.0740), Giants unchanged. Of the 67 slower games
  64 recover with more budget; 1133, 2HG 685 and 2HG 772 end the same with the setting off.
- Lens bonus net of its own bill (`MTG_LENS_BONUS_SPENT`) stays on; last counted Elf off the scaling dork: 4 faster / 0 slower.
- Interplanar Beacon pays per cast; the hidden-library attack response no longer aborts a batch.
- Hidden Strings breaks a tie between equal lands by the colour still needed (`MTG_UNTAP_TIE_COLOURS`, spells only).

**Next:** smoke + regression on this branch, `gtaudit.py`, accept, land through the queue; then more mana work on the decks with
the new bottoming and no keep table, without the three tabled ones: Buyback, Cipher, Curses, Firebreathing, Flicker,
Panglacial Ramp, Planeswalkers, Triple Triad, Wild Pair.

## STATUS 2027-01-01, 21:40 UTC

Branch `wip/cantrips-order-20270101`, worktree `orders-birds-charm-20270101`. Scratch and run logs:
`build/scratch/claude-20261231/` (`STATUS.md` there is the running log).

**Cantrips, the USER-approved order** (`MTG_CANTRIPS_FULL_ORDER`, still default off): standard 2,000 games 126 faster /
98 slower, mean -0.0155 (se .0091); 2HG 1,000 games 89 / 67, mean -0.0240 (se .0147); d0 mean -0.0425. At d8 b1000, 117 of
the first 150 slower games recover. The rest look like library luck (game 1646: the free Gitaxian Probe before Preordain
on turn 1, and worse cards follow). The judge is the no-foresight comparison (`ctnc.sh`), which needs the fix below.
Then: default ON, accept GT, report.

**No-foresight mode crashed on Cantrips.** `TurnSolver::ReshuffleAvgChoosePlan` opened no search horizon, so the first
mid-main draw had nothing to continue under. Fix written in `patch53.py` (not applied while the g51 build runs).

**Mana checker.** Fixed in this tree: Crop Rotation's land pays for a later cast, surge X sizing (Storage Lands 36 -> 0),
growth of scaled dorks past the flat credit (Wellwisher 4 -> 1), Marwyn's growth in the payment walk and the tap order.
`patch53.py` adds: Nature's Lore / Three Visits finding a shock land credits its mana (Keep Mana, Last Stand).
Elves' 6 remaining ENUM-GAP flags are smaller-X twins of Genesis Wave lines the menu already holds: not worth work.
Open: Selesnya Lifegain, 3 APPLY-DROP-ORDER in 40 games. The deck has its own provider with no cast order, so its casts ran in
hand order. 13 goldfish decks are in that state; drafts for all of them, with results, await the user's review in
`docs/design/cast-order-drafts-2027-01-02.md` (branch `wip/order-drafts-20270102`). With the drafts the check finds none.

**Deferred, suite-wide stock-take (USER 2027-01-01):** "At some point we should take stock of where we are across the
suite, but we'll wait a few days for some of the other agents to start finishing up their work. Only a few decks remain
to land at this point." Not before the other agents' decks have landed. Useful inputs: the full mana census (light,
others, heavy) on one binary, and each deck's cast-order, keep-table and value-leaf state. Same 22 light decks, same
games, for the before/after: ENUM-GAP 153 -> 145 -> 96, APPLY-DROP 59 -> 29 -> 1, APPLY-DROP-ORDER 23 -> 37 -> 11
(before the 2026-12-27 landing, after it, with the cast orders; the 2027-01-01 fixes are not in the last figure).
Missing mulligan tables and value leaves are EXPECTED then (USER 2027-01-01): "There will be some where mulligan tables
and value-leaf entries are missing to start. Other agents will be working on that after everything else is landed." So
list them as missing and do not generate them from this work stream. No need to land play changes from here first (USER):
"It isn't crucial that your changes land before they generate. We can always regenerate in the future if there is notable
drift."

**Next:** b51 (tests, recheck) -> b52 (six-deck A/B, then d8 replays) -> apply `patch53.py`, rebuild -> Cantrips
no-foresight run, Keep Mana / Last Stand A/B -> flip Cantrips, one smoke + regression tier, accept, land through the queue.

## STATUS 2027-01-01, 20:00 UTC

- **Batches 3 + 4 LANDED 19:53 UTC (`fa7977054`).** Maze's End (Summit / Amulet rulings, spare lands pay its activation), Worldfire order ON,
  fill mode, and the helper-engine leak fix (a helper engine switched the run's searched-play flag off part way through a game).
- **Cantrips:** the USER-approved order of 2026-12-27 (`cast-order-drafts-cantrips-pw-triple.md`) had never been built; the deck ran the
  generic cantrip-first order, which contradicts it (cantrips before Guttersnipe / Talrand / Fiery Inscription). The leak fix made that visible
  (std d5 17 faster / 36 slower). Built on `wip/cantrips-order-20270101` behind `MTG_CANTRIPS_FULL_ORDER` (default off while measuring).
  Ignore the 12-29 redraft `cantrips-order-review-2026-12-29.md`: it did not know of the approval.
- **Mana checker census with the reviewed orders** (23 decks x 40, seed 7310001, against 12-27): ENUM-GAP 145 -> 96, APPLY-DROP 29 -> 1,
  APPLY-DROP-ORDER 37 -> 11, DOMINATED-CREATURE 144 -> 151, DOMINATED-LIFE 92 -> 86, ORACLE-GAP 72 -> 62. Groups "others" and "heavy" are owed
  a rerun (the first crashed on Cantrips, an oracle defect now fixed; heavy needs ~36 GB alone).
- **The remaining ENUM-GAPs, by cause:**
  - Creature Giving (20): Crop Rotation's fetched untapped land now pays later casts in every gate and walk. 20 -> 0.
  - Storage Lands (36): Fall of the Titans. Its X at the surge price was sized as if the enabling spell were free, and a printed X had no
    surge-priced twin. Both fixed in `CollectActions`.
  - Elves / Wellwisher: growth of a Priest / Archdruid / Marwyn past the prefix the flat credit stages in selection order
    (`growth_uncredited`) now asks the payment walk.
  - Goblins (14): NOT a defect. Each line casts a body only to eat it for mana; the exact inert-fodder prune drops it as dominated.
  - Unpredictable Cyclone (8 + 8 orders): mostly lines that need a land drawn mid-line; the re-solve after the draw offers them.
  - Singles left: Boars, Keep Mana, Mirrorwing, Stuffy Doll, Beasts.

## USER ANSWERS 2027-01-01, ~05:10 UTC (Walls Birds, Maze's End Charm): both questions ANSWERED, do not re-ask

> 1. Honestly, Birds can go late in the deck and I'm not sure if there is an actual reason to have it early. We have no haste, so it
> cannot tap for mana. It may as well go last because it doesn't help Overgrown Battlement, but can be played by it. 2. I think that
> exception is potentially fine. I was trying to figure out if there was a clear exception case here. Maybe just that Archdruid's Charm
> does go before Sylvan Scrying if we control Gond Gate or Amulet of Vigor? The reason would be that it is going to be able to tap for
> mana, so it should match or beat even the best case for the other order which is playing the land off Sylvan Scrying.

Later the same hour, on Maze's End:

> Good point on Maze's End. We should only count it as being better than the Scrying first order if we have Amulet, because Gond Gate
> doesn't impact it. That Maze's End order should play lands after Guild Summit when possible.

Read as: a Charm that fetches Maze's End itself needs an Amulet (it is not a Gate). Lands after Summit: the search never offered that
position (Guild Summit was not counted as a land-entry watcher; 2HG 364 played Gond Gate before Summit on turn 3), fixed with
`deck_has_land_enter_draw` and `MazesEndProvider::LandEntrySpotsRule`.

The first cast-order batch LANDED 2027-01-01 06:10 UTC (`f3844bdbf`). This second batch is in worktree `orders-birds-charm-20270101`
(branch `wip/orders-birds-charm-20270101`), fresh games, old order -> new:

| Deck | Change (default ON) | Standard | 2HG |
|---|---|---|---|
| Walls | Birds of Paradise last | 2,000: 4.5980 -> 4.5925 (11 faster / 0 slower) | 1,000: 5.0520 -> 5.0470 (8 / 3) |
| Maze's End | full order + Charm rule + lands after Summit | 1,500: 5.3120 -> 5.3040 (28 / 16) | 750: 5.2200 -> 5.2187 (11 / 10) |

- Against Birds first, Birds last is level (standard 3 / 2 over 4,000, 2HG 1 / 0 over 2,000) and fixes 2HG 930. All slower Walls games tie at
  d8 b1000.
- Maze's End WITHOUT the two rules lost to the old order (25 / 45, 16 / 22): the rules are what make the order good. 25 of its 26 slower
  games tie at d8 b1000. "Whichever of Charm and Scrying pays" changed no game and is deleted.
- Charm's find is picked at resolution, so the rule reads the board: an Amulet, or a Gond Gate with a Maze's End already held (Charm then
  finds a Gate).
- Known rest: a two-land plan (Exploration out) moves only its last land after Summit.
- **Waiting on the USER:** may Amulet of Vigor wait until after Guild Summit when casting it first would stop Summit being paid before the
  land drop? 2HG 20080001 game 373 turn 4: Summit off three lands, Talon Gates (draws), Amulet off Talon Gates = turn 5; Amulet first =
  turn 6, also at d8 b0. Against the rules above: 2 / 0 standard, 2 / 0 2HG. `MTG_MAZE_AMULET_WAITS=1`, default OFF. Recommended.

## STATUS 2027-01-01, 02:55 UTC (newest; supersedes the "RESUME HERE" section where they differ)

Everything below is committed in the landing worktree `wip/reviewed-orders-land-20270101`; `tier --both` and the full unit run are going
(`logs/both-20270101.out`, `build27.log`). Then: per-game audit, accept GT, `check_gt_logs.py`, references check, one push-queue landing.

| Deck | Decision | Fresh games, old -> new |
|---|---|---|
| Walls | USER order, default ON | std 2,000: 4.5875 -> 4.5820 (15 faster / 4 slower); 2HG 1,000: 5.0470 -> 5.0440 (5 / 2) |
| Elves | USER list + Crossroads after the first mana creature + Visionary rule, default ON | std 2,000: 4.1765 -> 4.1645 (24 / 0); 2HG 1,000: 4.5110 -> 4.4890 (25 / 3) |
| Burn | own-creature targets for Blood and Blaze (searched, no flag); order unchanged | std 4,000: 4.3213 -> 4.3163 (20 / 0); 2HG 2,000: 5.7075 -> 5.6965 (22 / 0) |

- Slower games: Walls 5 of 6 and Elves 3 of 3 tie at d8 b1000 and d8 b0, as do the 25 games the plain Elves list had lost. Walls 2HG
  19760001 game 930 stays 6 against 5: turn 4 needs Jaddi Offshoot ahead of Birds of Paradise.
- **Waiting on the USER (both off behind `MTG_ORDER_PROPOSALS=1`, both recommended):** (1) Walls: a non-drawing defender ahead of Birds
  when nothing else pays (std 0 / 0, 2HG 1 / 0 against the new order); (2) Maze's End: Archdruid's Charm ahead of Sylvan Scrying when
  only that pays.

## RESUME HERE (2027-01-01, 01:45 UTC; newer than anything below it)

- **Landing worktree:** `.claude/worktrees/reviewed-orders-land-20270101`, branch `wip/reviewed-orders-land-20270101` (pushed; its last
  commit, a `fixup!`, is local). It is this branch rebased on shared `ff56655c5`. Engine `mtg-b18` built; 109/109 reviewed-order units.
  At landing: `git rebase --autosquash` folds the fixup. Later commits on `wip/reviewed-orders-20261231` (Walls / Elves variants) are NOT
  on it: cherry-pick the chosen ones, as plain defaults with the losing variants deleted.
- **The build14 tier is superseded. Do NOT accept it.** Smoke + regression run ONCE in the landing worktree, after the Walls and
  Elves games finish (do not wait for USER answers), then per-game audit, accept, `check_gt_logs.py`, references check, push queue.
- **Running** (scratch `build/scratch/claude-20261231/`, log in `STATUS.md`): `fulltest18` (full `mtg-test` build, landing worktree; then
  `scripts/unit_par.sh`), Walls `w0/w1/w3/w4` (2HG rows left), `ws.json` (15 shared Walls losses at d8), build20 then `w5` / `ws5`, Elves
  `x0/x1/x2` (start when the load drops; then `x0d8/x1d8/x2d8.json`, the 25 hard games at d8 b0, with `MTG_ELVES_XROADS_POS=N`),
  Firebreathing 584 at d8 b0 (`fb584_b14/b15`), `fbs14/fbs15`, `ts1` (Buyback d8 b0). Compare with `cmp.py DIR A B [DIRB]`.
- **Cleared:** Firebreathing order (2HG 26 / 6, standard 15 / 6, all 12 slower tie at d8 b1000); Kithkin (standard 17 / 0, 2HG 6 / 0);
  Minotaur (1 / 0, 4 / 0); Figure key in Creature Burn (0 / 0, 2 / 2, both slower tie at d8). Lens fix in Firebreathing 2HG 17 / 5, all
  five tie; standard 584 is 6 -> 7 at d8 b1000, d8 b0 pending.
- **Walls, standard 2,000 fresh games (19750001), `MTG_ORDER_PROPOSALS`:** old 4.5875; 0 reviewed 4.5890 (15 / 18); 1 conditional
  exception = reviewed (dropped); 3 Battlement last 4.5885 (16 / 18); **4 green last 4.5850 (20 / 15; 8 / 0 against reviewed)**.
  Shared losses (325, 610 traced): turn 3's Wall of Blossoms must come before Zenith, because its entry makes the ready Battlement
  pay for Zenith. 5 = green last, drawing walls may also fund (building).
- **Walls, the USER's newest wording (2027-01-01, verbatim):** "But I guess Arcades fetch earlier is better if we can afford it.
  So perhaps we take the arcades GSZ late only if we cannot afford it early." Coded (build21, `mtg-b21`): 6 = green last, Zenith after
  every defender, a Zenith for Arcades in Arcades' slot unless only the late slot pays; 7 = 6 but after the fewest defenders that
  pay; 8 = 6 and drawing walls may also fund a cast Arcades. Runs: `ws6-8` (15 shared losses, d8 b1000), then `w6-8` (fresh games).
- **Shared Walls losses at d8 b0:** 87, 325, 610, 987, 1205, 1329, 1478, 1792 stay slower under green last; the other 7 tie.
  Variant 5 (drawing walls may fund) recovers all but 987 and 1329. Variants 1 and 3 are dropped (2HG runs stopped).
- **Elves, Visionary: ANSWERED by the USER 2027-01-01 (verbatim; do not re-ask):** "For Visionary first I would say that this is
  suboptimal if it makes us tap a scaling elf to pay whereas a 1-mana elf would not. It is not particularly necessary in
  clairvoyant play. In non-clairvoyant play you would probably prefer visionary first, but only if it doesn't do the suboptimal
  line I mentioned here because it gives you more known options. Really what a human does it consider when the scaling elves need
  to be tapped and plans the order around that in the way I mentioned here. So if I had 2 1-mana elves, 1 Elvish Visonary, 2 land,
  a scaling elf and maybe another elf I would prefer to play the 1-mana elves first, followed by the visionary with the scaling elf
  to optimize the mana so we have the most left over for whatever we draw. We could just do it this way everywhere if we want it
  to be optimal." Test (CONFIRMED by the USER: "Yes, that is the correct test for my rule."): Visionary takes the earliest spot that
  still leaves the most mana after the line. decks/Elves plays LEAF-CROWNED Visionary (told to the USER); Elvish Visionary is only
  in the Wellwisher sideboard, unreachable. Count the leftover with the optional {G} draws declined. The unconditional hoist (the V arms of x0/x1/x2) is superseded.
- **Leaf-Crowned Visionary, the USER's refinement (2027-01-01, verbatim; supersedes the plain "most mana left" test for her):**
  "Good point on Leaf-Crowned Visionary. That is a little bit different because it depends on what we need more in the line. If we
  need mana then the critters should go first and if we need cards the Leaf-Crowned Visionary should and then we should pay for the
  trigger. I guess we can decide if we need mana by what else we are planning to drop in the line, but at some point those different
  lines will be searched. After all, one drops visionary and pays triggers for the 1-drops as they enter and the other does not pay
  the triggers. If the triggers are paid we need to put the 1-drops after." So: a plan that pays triggers casts her before the
  1-mana Elves; a plan that declines them uses the order that leaves the most mana.
- **BURN: ANSWERED, and the question was wrong (2027-01-01).** The USER: "I'm guessing it is some kind of adjustment to our
  targeting? If they both kill one creature we cannot cast the other, but then the plan isn't valid in the first place unless we
  choose a different target." "I don't get how the cast order comes into this beyond casting the less damage first." "what we target
  with them could need to be different." "The bigger issue within a line is ensuring blood or a follow-up spell can kill its target."
  "And that a creature survives long enough to absorb the damage, but still dies at the end." (On an earlier TURN they can see Blaze
  first with landfall; within a line either order deals the 3.) In 244 / 295 the T4 win is Blaze on their creature and Blood on OUR
  Swiftspear for prowess. The order exception is withdrawn and removed; do not ask again. Fix (landing worktree, committed, not
  pushed, build23): Blood's own-creature target is a searched variant (`BurnNamesOwnTarget`, `Action::enchant_target`), offered when
  another hand burn needs the opposing creature and a prowess attacker of ours survives. Scenario `burn_blood_own_swiftspear`. A
  completeness fix: no flag. 400 fresh games: every multi-creature board had one Blood kills alone, so joint kills were left alone.
- **Burn, the USER's follow-ups (2027-01-01, verbatim):** "Blood on our creature for Prowess and Blaze on their creature would do the
  same thing unless we don't have landfall." "In 1v1 my way around would be better because blood would not hit your face. With landfall
  it is likely worse, though not necessarily if you are low on life." then the correction "I meant without landfall." "It is likely
  worse." Read as a comparison with the OTHER split: Blaze on US and our Swiftspear, Blood on their creature. With landfall both give
  3 + two prowess triggers, but that split costs us 3 life, so the USER's way (Blood ours, Blaze theirs) is better in 1v1. Without
  landfall the USER's way deals 1 and the other split 3, so the USER's way is likely worse, unless we cannot spare the 1 life.
  TO DO after build23 passes: with one opposing creature, offer the own target only when it cannot survive to take both burns (landfall:
  toughness 2 or less; none: toughness 1; count a land drop still open as landfall). Full units on `da6774b36`: 6241 / 6241 pass.
- **Walls results so far:** variant 5: std 4.5810 (19 / 6), 2HG 5.0450 (6 / 4) against old 4.5875 / 5.0470; +23% CPU. Variants 6, 7, 8
  tie or match old on all 15 shared standard losses at d8 b1000; of 13 slower 2HG games, 12 tie, 930 is 6 (old 5). Full `w6-8` running.
- **Elves Visionary: implemented on this branch** (`MTG_ELVES_ORDER_VIS_FIRST`, default off): `MihailPayChoices::SourceFirst` pins,
  `DecisionProvider::PayDrawSourceGoesAheadOf`, source-first rows in the pay-draw fan; unit test in `test_elves.cpp`. build22 ->
  `mtg-b22`. Then run `x0/x1/x2.json` with `mtg-b22` (`MTG_ELVES_XROADS_POS=0/1/2`, `--game-log-dir x-games`; V arms = the rule), then
  `x?d8.json`.
- **Waiting on the USER:** only Maze's End: Archdruid's Charm before Sylvan Scrying when only that pays (recommended).
- **Default ON:** Kithkin, Merfolk, Minotaur, Zombies, Bruna, Beasts, Mill, Firebreathing, Buyback, plus Burn's landfall
  rule. **Default OFF:** Walls and Maze's End (each waits on the USER's answer about one exception, below), Worldfire.
- **Tier (smoke + regression, build14) DONE**, NOT accepted. Copies in scratch: `tier-wins/`, `tier-manifest.json`,
  `tier-batch.log` (`gtaudit.py`, `bis.py`, `attrib.py` read those). `test/logs/{smoke,regression}` still hold the run.
- **Lens / Scepter imprint fix: VERIFIED.** Scenario passes on b15, fails on b14; both slower Firebreathing tier games (2HG
  s2002 30, std s3003 114) tie on b15 at d4 b0. Fresh seeds, b14 -> b15: Extra Turns std 600 34 faster / 11 slower (4.7767 ->
  4.7333), 2HG 300 20 / 0 (4.8367 -> 4.7633); Creatureless Burn std 1,000 3 / 4, 2HG 500 3 / 6. All 21 slower games tie at d8
  b1000. Units +12% Creatureless Burn, +18-23% Extra Turns; Extra Turns std CPU read +85% on a shared box: re-measure
  (instructions) and cut it if real. The viewer's menus were the same rows on one Lens and one Scepter board.
- **Inherited changes, PROVEN:** every changed game of a deck that is not ours, except Burn's and Cantrips d0 34 (the known
  `18845d766` flag), plays our tier on the 12-31 03:02 binary, which has no branch work. Inherited slower searched games: Cyclone
  4, Maze's End 4 (order OFF), Extra Turns 3, Gods 1. Report them; they are not from this branch.
- **Our slower searched tier games:**
  - Mill (game 2 in three rows): ties at d8 b1000 and d8 b0. Buyback (2): tie at d8 b1000; d8 b0 in `ts1.log`.
  - Minotaur d5 s2002 124: FIXED. A Ragemonger Vial put now goes before a Ragemonger cast (it makes the cast cheaper). The
    cast-first tie was the agent's extension of the USER's Kithkin rule. Needs a unit case; report it to the USER.
  - **Kithkin d5 s2002 107 and 121: FIXED (00:52 UTC), an engine bug, not the order.** `BuildSimKey` left out Figure of
    Destiny's level, so a board with the 2/2 Spirit shared cache entries with the printed 1/1 and the T4 4/4 kill was
    unfindable once the order changed which board was searched first. `FigureLevelKey` (TurnSolver.cpp) now feeds the sim
    key, `BoardSignature` and the plain-permanent fold. Affects Kithkin and Creature Burn only. Scenario
    `kithkin_figure_level_key` passes on `mtg-b17`, fails on `mtg-b15`; both games are back to 4. A completeness defect: no
    flag. Scenario files can now set `chosen_type` and `figure_form` on a permanent.
  - **Minotaur d5 s2002 124: FIXED** (a Ragemonger put goes before a Ragemonger cast); 5 on `mtg-b17`.
  - **Burn d5 s3003 244 and 295 (4 -> 5), smoke d0 605:** the two searched ones stay slower at d8 b0 under the USER's landfall
    rule. Lone opposing 2/2 after a land drop: Blood first kills it and Blaze has no target; Blaze first wins. The USER's
    rule STAYS ON. To measure and then ASK: after landfall, Blood first unless Blood alone kills the target. Built behind
    `MTG_ORDER_PROPOSALS=1`: both games return to 4 at the tier setting, d8 b1000 and d8 b0. Fresh seeds: standard
    4,000 and 2HG 2,000 games, 0 faster / 0 slower (60 games play differently). Put to the USER 2027-01-01, recommended.
- **Running:** `p15` / `p17` / `p17p` (task `b44htyuc6`; logs `p*.log`, games `p-games15`, `p-games17`, `p-games17p`; compare with
  `cmp.py`): the Figure key before and after, orders old and new, the Burn exception. Also `im_b14` / `im_b15` Firebreathing rows (task `bbhw67u0a`; b15 also compares old and reviewed order; `im-games/`),
  `ts1` Buyback d8 b0 (task `bxhevbc9r`).
- Codex's Firebreathing d8 b0 replays were stopped (they played with the imprint bug); finished rows are kept.
- Scratch: `build/scratch/claude-20261231/` (`STATUS.md` = running log). Session timer `bb7bcab6` (2-hourly): delete it when
  the runs are reported. `.claude/worktrees/reviewed-orders-batch-20261231` is a partial checkout; leave it.

## Exceptions proposed to the USER (`MTG_ORDER_PROPOSALS=1`, 1,000 standard / 500 2HG, against the reviewed order)

- **Walls:** a new Overgrown Battlements goes after the other defenders, only when the reviewed order and the approved
  funding exceptions cannot pay for the line. 5 faster / 0 slower. Against the old order Walls becomes standard 15/6
  (4.5990 -> 4.5900), 2HG 4/3 (5.0900 -> 5.0880); it costs about 13% more instructions.
- **Maze's End:** Archdruid's Charm before Sylvan Scrying, only when that is what pays. 1 faster / 0 slower. Against the
  old order: standard 5/6 (5.3760 -> 5.3780), 2HG 2/2.

## Worldfire

**ON since 2027-01-01.** The order is level with the old one when the search cannot see the library: `wf/ncbig` (`MTG_NC_SEARCH=1
MTG_NC_K=4 MTG_NC_DEPTH=1`, fresh seeds, unfinished games counted as turn 9): standard 6,000 pairs 1,122 faster / 1,099 slower
(5.5252 -> 5.5153), 2HG 3,000 pairs 540 / 523 (5.6060 -> 5.5950); all 9,000: -0.0102 turns, se 0.0134. In clairvoyant play it is
slower (standard 4.2600 -> 4.3020, 2HG 4.3940 -> 4.3980) because the old order chose tutor-first or draw-first per game off the
known top cards. The tutor-first prototype (`MTG_WORLDFIRE_TUTOR_FIRST`) is deleted. Told the USER; `MTG_WORLDFIRE_FULL_ORDER=0`
turns it off.

## Firebreathing: evidence so far

- Disjoint holdout, shipped d5 b20, old -> reviewed: standard 1,000 games 77 faster / 5 slower, 5.948 -> 5.871;
  2HG 500 games 48 faster / 8 slower, 6.482 -> 6.398. Units -1.6% / -1.1%, CPU +6.3% / +3.3%.
- Pilot slower games (std 137, 281; 2HG 2, 121, 126): all five tie at d8 b1000.
- Holdout slower games, all d5 b200 and d8 b1000 pairs complete (13:45 UTC). Eleven of the 13 tie or gain at both
  settings (2HG 212 is faster at both). The other two are MIXED, not cleared:
  - 2HG 118: slower at d5 b200 (6 -> 7), ties at d8 b1000.
  - 2HG 400: ties at d5 b200, slower at d8 b1000 (6 -> 7).
- Exact d8 b0 ties: std 268, 710, 884; 2HG 33, 200 (and pilot std 137). Still open at d8 b0: std 529, 782; 2HG 118,
  143, 212, 400, 421, 448, plus the other four pilot games. 118 and 400 need their exact pair, or a trace of the first
  divergence, before the default is flipped.
- Running: PID 160338 (`holdout-slowers.json`, 28 threads, log `holdout-slowers.log`), PID 149633 (`deep-slowers.json`,
  2 threads). Both in `build/scratch/reviewed-firebreathing-20261231/`.
- Remaining: finish the pairs, flip `MTG_FIREBREATHING_FULL_ORDER` ON, smoke + regression GT, land.

## What each order does beyond its ranks

- **Vial decks:** a put sits one rank after its creature's cast (cast first on a tie).
- **Minotaur:** Sethron before Ragemonger only when `OrderPaysSequentially` pays the whole line that way.
- **Zombies:** Culling's selected fodder first; Fleshbag before Merchant only when its searched sacrifice has no black
  pip; a graveyard Gravecrawler after the line's first Zombie when none is out. Scenario
  `zombies_lord_return_recast_then_merchant` finds "Lord returns a Zombie, recast, Merchant" with the order ON and not
  with it OFF.
- **Bruna:** first Greaves early, further copies after the mana creatures. The USER asked for no grouped items, so the
  payload Auras got a fixed sequence chosen by the agent (Prodigious Growth, Mythic Proportions, Eldrazi Conscription,
  Indrik Umbra, Almost Perfect, Unflinching Courage, Steel of the Godhead, Detention Sphere): report it to the USER.
- **Walls:** non-drawing defenders ahead of Zenith, then ahead of Arcades, only when the reviewed order cannot pay.
- **Worldfire:** the tutors go before the draw spells only when a tutored piece drawn now lets Worldfire go off this
  turn, else after Overmaster. The upkeep Mystical Tutor cast already existed (`UpkeepTutorOptions`).
- **Mill, Maze's End:** ranks; the land drop's position is the search's own (`Plan::land_slot`). Maze's End swaps
  Exploration ahead of Guild Summit only when that is what pays. Fractured Sanity's cycling is not a ranked cast.

## Ten-deck holdout, 2026-12-31 (1,000 standard / 500 2HG per arm, play settings)

| Deck | Faster | Slower | State |
|---|---|---|---|
| Kithkin / Minotaur / Bruna / Beasts | 8 / 6 / 1 / 5 | 0 | pass |
| Merfolk / Zombies | 0 | 0 | pass (tied) |
| Mill | 46 | 15 | average better; slower games being replayed |
| Walls | 16 | 11 | average better; +27% instructions, from the funding check: now gated on a ready Battlement |
| Maze's End | 7 | 9 | tied within noise; two games still slower at d8 b1000 |
| Worldfire | 30 | 73 | LOSES. The engine searched both tutor-before-draw and draw-before-tutor; the reviewed rank fixes one. Four of the seven completed d8 b0 pairs stay slower. Prototype: `MTG_WORLDFIRE_TUTOR_FIRST=N` (tutors first when N or more pieces are missing). A USER decision once measured. |

### Findings from the slower games (2026-12-31, 16:15 UTC)

- **Mill passes.** Its one unrecovered game (std 964) is shuffle luck: Visions draws Tasha's only after exactly one fetch shuffle.
- **Walls** std 397 and 2HG 21 share one mechanism. With a ready Battlement on turn 3, the other defenders have to be
  cast before the new Battlements: lands pay Omens or Denial, whose entry raises the ready Battlement's output, which
  pays the new Battlements. PROPOSED exception, only when the reviewed order cannot pay (not approved).
- **Maze's End** 2HG 364: the winning line casts Archdruid's Charm before Sylvan Scrying. PROPOSED exception (not approved).
- Both proposals are measured with `MTG_ORDER_PROPOSALS=1` (default 0 = the reviewed orders).
- **Worldfire** is not mainly tutor timing: net turns over 1,000 standard games are +42 for the reviewed order, +40 with
  tutors first when two pieces are missing, +30 with tutors always first. Leaving draws and tutors unordered
  (`OrderOpaqueCastsByRank` off) recovers 28 of the 38 stubborn losses. Whether that choice is skill or a look at the
  shuffled library is being measured with `MTG_NC_SEARCH=1`.

## Next

1. Read the `p15` / `p17` / `p17p` comparison; replay its slower games at d8.
2. Burn amendment behind `MTG_ORDER_PROPOSALS`, paired check, then ask the USER.
3. Firebreathing old vs reviewed order on b15 (`im-games/`): slower games at d8.
4. Extra Turns CPU cost of the imprint fix, by instruction count.
5. Final build: unit case for the Ragemonger tie, `scripts/unit_par.sh`, all scenarios, references check. Then smoke + regression
   rows for every deck changed since build14 (Firebreathing, Extra Turns, Creatureless Burn, Minotaur, Kithkin), accept all,
   `check_gt_logs.py`, and land ONE batch through `scripts/push_queue.py`; watch CI in the background and report Windows.
6. Buyback's 20 slower holdout games (`bb2s.json`), Worldfire's large non-clairvoyant run (`wf/ncbig.json`, about 66
   thread-hours): both ready, not started.
7. Maybe later: a `LensImprintValueBonus` for Firebreathing, so ties and depth 0 prefer the imprint (Extra Turns has one).
8. USER answers of 2027-01-01 (verbatim at the end of this file): **Walls** and **Elves** variants to build and measure, **Bruna**
   approved as listed. Still open: the Maze's End exception; the Elves Visionary move (the USER answered only on Crossroads).
9. Closing report also names: Bruna's agent-chosen Aura sequence; the cast-before-put tie rule used for Merfolk and Minotaur
   (and the Ragemonger exception); Fractured Sanity cycling and Mutavault animation are not ranked casts.
10. Later: payer life (1v1-only default), PHANTOM folds (re-measure after the orders land).

## The USER's answers, verbatim (extracted from the Codex transcript)

### 12-29T13:21 

**Q:** Burn’s 2026-10-14 order is enabled, but its measured conditional amendment still awaits your review. Keep Searing Blood before Searing Blaze only when Blood alone cannot kill the target? The literal Blaze-first list caused unrecovered slower 2HG games; the conditional version met the reported adoption bar. 

**USER:** I'm potentially okay with the condition, but does straight Blood first work?

### 12-29T13:21 

**Q:** For Burn’s complete order, should Eidolon be the turn’s last cast across both main phases? It currently ranks last only within its own main; a main-1 Eidolon can still ping a main-2 Light Up the Stage. 

**USER:** Implement and measure cross-main last (Recommended)

### 12-29T13:21 

**Q:** Burn currently allows any later main-2 cast after a main-2 Light Up the Stage. A narrower reading allowing only its exiled cards measured worse in every searched cell. Which rule should the fully reviewed order retain? 

**USER:** I would like us to look into why the narrower rule doesn't work as well. That seems off to me.

### 12-29T13:21 

**Q:** The enabled Dragons order has five agent-filled positions that the October record says you have not reviewed: Sol Ring → Mind Stone → Fire Diamond; Dragonspeaker Shaman before Urza’s Incubator; other Dragons cheapest first; Lightning Greaves after the Dragons; Lightning Bolt last. The full table is in docs/design/cast-order-drafts-2026-10-14/Dragons.md. Do you approve these positions as the complete Dragons order? 

**USER:** Let's discuss the full order, keeping in mind that we should be ordering dragons the same way as the dragonstorm heuristic does. In partcular Lathliss should be first Scourge second and the rest can go in whatever order. The rest is likely okay, but I would like to see the whole order altogether.

### 12-29T13:21 

**Q:** For Shadowborn Apostle, the user-reviewed order leaves one agent tie-break open: after the creatures, put Demonic Tutor before Diabolic Intent, then Profane Tutor’s suspend, then Lotus Bloom’s suspend. Do you approve that tail of the complete order? The full table is in docs/design/shadowborn-main-phase-and-cast-order-draft.md, section 2. 

**USER:** Approve this tail (Recommended)

### 12-29T13:21 

**Q:** Please review the complete proposed Mill order in `docs/design/mill-order-review-2026-12-29.md`. Does its full card order and its Crab/land, Visions, and Archive Trap exceptions match your intended play? You can approve it or name changes; I’ll keep it unreviewed until you respond. 

**USER:** I would skip having Visions of Beyond in two spots. One spot (late) should do the trick as that opens a breakpoint. Otherwise the cast order seems good, though I would like to see abilities in there as well.

### 12-29T13:21 

**Q:** For the current CMC Burn list, do you approve this proposed cast order: Calibrated Blast → Throes of Chaos → Kaboom! → Blast of Genius → Shadow of Mortality → Draco → Earthquake Dragon → Autochthon Wurm → Emrakul? The full draft is in docs/design/cmc-burn-order-review-2026-12-29.md. 

**USER:** Approve this order

### 12-29T13:21 

**Q:** If Blast of Genius is already payable before using the turn’s land drop, should the deck still play its land first or cast Blast first to see the three drawn cards? 

**USER:** In Goldfishing land first is always fine as long as we allow not playing it. In 1v1 and non-clairvoyant there could be issues with not doing the cantrips first, though I doubt this will apply to Blast of Genius. (more the 1 mana cantrips and such)

### 12-29T13:21 

**Q:** Maze’s End order draft: does this eight-card order look right? Amulet → Exploration → Burgeoning → Guild Summit → Sylvan Scrying → Archdruid’s Charm → Manabond → Gates Ablaze. The draft also puts Amulet or Summit before a Gate drop when already payable, and lets a tutor move before Summit if its land funds Summit. See docs/design/mazes-end-order-review-2026-12-29.md. 

**USER:** We should also add the land drop in there. Preferably after Guild Summit for the extra draw, but can be moved earlier to pay costs. Burgeoning can go later like Manabond. Maybe we should try in the Guild Summit -> Exploration order, but also allow for the other if it isn't playable otherwise. The reason would be that I would play Guild Summit first on a 3 mana board, then the land playing Exploration if this is an option because it gives us extra draws.

### 12-29T13:40 

**Q:** Here is the complete Dragons cast order, including the land drop: land → Sol Ring → Mind Stone → Fire Diamond → Dragon Tempest → Dragonspeaker Shaman → Urza’s Incubator → Lathliss → Scourge of Valkas → Atsushi → Glorybringer → Inferno of the Star Mounts → Utvara Hellkite → Lightning Greaves → Lightning Bolt. Lathliss and Scourge lead the Dragons, as you requested. Equipment attachment is a separate action. Is this full order approved? 

**USER:** Approve this full order

### 12-29T13:40 

**Q:** I updated Mill’s full action table in docs/design/mill-order-review-2026-12-29.md. It now has one late Visions slot, plus land drop, held-fetch activation, Oboro bounce, Fractured Sanity cycling, and the opponent-turn free Archive Trap window. Fetch and Oboro can move earlier when needed to fund a cast or preserve landfall. Does this revised order cover the abilities you wanted to review? 

**USER:** I would Fractured Sanity cycle before Visions, though I guess both open a breakpoint so this isn't a huge issue. Otherwise I approve the changes.

### 12-30T07:23 

**Q:** For Galadriel’s current goldfish list, do you approve this complete preferred order: Sol Ring → Galadriel of Lothlórien → land drop → Crackle with Power? The land may move earlier when it pays for Galadriel. Scry and land reveal choices remain searched. The full draft is in `docs/design/galadriel-order-review-2026-12-29.md`. 

**USER:** Approve this order (Recommended)

### 12-30T07:23 

**Q:** I drafted Buyback’s complete order in `docs/design/buyback-order-review-2026-12-29.md`: land → Birds → Exploration → Utopia Sprawl → Memory Crystal → Semblance Anvil → Brainstorm → Sprout Swarm → Whispers of the Muse → Capsize → Spell Burst. Funding and draw breakpoints may move an action earlier; fetch, bounce, imprint, buyback and convoke remain searched. Do you approve this as the preferred order, or which positions should change? 

**USER:** Exploration and Utopia Sprawl should be before Birds which has summoning sickness. The only spells that can potentially switch positions should be those two spells. For example, on Turn 1 with a couple of lands you want Exploration first, but later utopia sprawl might be castable from one land to another (so it costs net 0 mana) and we may not have a land to play with the extra land drop from exploration.

### 12-30T07:23 

**Q:** For Burn’s reviewed order, straight Searing Blood before Searing Blaze failed the measured 2HG net-turn bar (4 faster, 7 slower). The literal Blaze-first order had unrecovered slower games. The current conditional order puts Blood first only when Blood alone cannot kill the target, and it met the adoption bar. Do you approve that condition as the Burn order? 

**USER:** I'd like to understand the reasoning first. What lines require us to try one and the other. I don't like doing it just based on numbers which can be a matter of variance of impacted by engine bugs, but you should find actual examples to convince me of the need.

### 12-30T07:23 

**Q:** Shadowborn’s reviewed order says Culling always precedes Thrumming Stone. Two unlimited-depth games lose a turn because Stone was already payable, and Stone → Culling → Apostle rippled into a turn-four win. May I add that funding exception: keep Culling first when it is needed to pay for Stone, but allow Stone first when already payable? 

**USER:** Please dig in deeper. If this case is just clairvoyance then I don't care. A lot of this sort of case probably will be, since rippling any other spell throws away top 4s that don't have Shadowborn.

### 12-30T07:23 

**Q:** Please review Green Stompy’s complete order in `docs/design/green-stompy-order-review-2026-12-29.md`. Does the full 18-card sequence and its land, Elf, Greaves, Garruk, Ancient, and Bridge action timing match your intended play? 

**USER:** I'll push back on this for now. Can you either specify the order directly in here or give the full path to the file? Searching for it is a real pain.

### 12-30T07:23 

**Q:** Please review Treasure Hunt’s complete action order: Land’s Edge → Treasure Hunt → hand-cast Throes of Chaos → retrace Throes → cycle or sacrifice a draw land → activate Land’s Edge. The land drop keeps its reviewed hold-until-after-draw rule, and payable alternatives remain searchable. Does this match your intended order? The full draft is in `docs/design/treasure-hunt-order-review-2026-12-29.md`. 

**USER:** I would probably put Land's Edge after the draw spells but realistically the order of those doesn't matter that much because adding cards to your hand opens a breakpoint. So, in that case, it might be fine the way you have it. It could be the same with the land drop. It may not be an issue to stick it at the front because the breakpoint can reconsider. So overall this might be fine because breakpoints handle any trickiness.

### 12-30T07:23 

**Q:** Please review the complete Sea Creatures action order in `docs/design/sea-creatures-order-review-2026-12-29.md`. It keeps the existing Kraken-main-1 and full-main-2 rules, with Sol Ring → Wild Growth → Utopia Sprawl → Overgrowth → Worn Powerstone → Spawning Kraken → Kiora → Summon: Leviathan → Koma → Serpent → Sin → Hullbreaker → Brinelin → Trench Gorger → Lorthos → Whelming Wave. The land drop and fetch, Aura, Saga, attack, and exile decisions are included in the table. Do you approve it, or what should change? 

**USER:** I might try Sol Ring after Wild Growth and Utopia Sprawl since it cannot contribute to those costs, whereas the other way around it can. I feel like I answered a similar case, maybe even for this deck already?

### 12-30T07:23 

**Q:** Please review Treasure Hunt’s complete action order in `docs/design/treasure-hunt-order-review-2026-12-29.md`: Land’s Edge → Treasure Hunt → Throes of Chaos → Throes retrace → cycle/sacrifice a draw land → activate Land’s Edge. The land drop follows Treasure Hunt or Throes when either is payable without it, but may move earlier to fund a cast. Is this the order you want validated? 

**USER:** That is potentially fine if needed, but my understanding is that breakpoints largely address the ordering issue here. So we could always put the land first in the cast order and use it after the breakpoint if that is preferable. Realistically the sensible way is to draw first and play the land after, but the cast order doesn't seem to restrict this. (only a heuristic prune would I assume)

### 12-30T07:23 

**Q:** White Knights’ approved Silverblade rank had no slower games in a disjoint 1,000-standard / 500-2HG check and was about 1% cheaper. The separate searched pair-now alternative produced exactly the same win turns as the rank arm, but used about 13% more CPU in standard and 17% more in 2HG. Should I leave that pair-search alternative off, or optimize and retest it before completing White Knights? 

**USER:** Can you explain pair search in more detail?

### 12-30T07:23 

**Q:** Burn’s straight Searing Blood → Searing Blaze order tied the conditional rule in two disjoint 1,000-standard / 500-2HG checks, with flat work and CPU; the old 1/1 regression seed also tied. Do you approve straight Blood-first as the reviewed Burn order? 

**USER:** If it worked better then let's approve it. The weird part is that your comment conflicts with the previous question.

### 12-30T07:23 

**Q:** For Galadriel’s current deck, do you approve this complete action order: Sol Ring → Galadriel of Lothlórien → land drop → Crackle with Power? The land may move earlier if needed to pay for a cast; scry and land reveal choices stay separate searched actions. The full draft is `docs/design/galadriel-order-review-2026-12-29.md`. 

**USER:** Approve this full order (Recommended)

### 12-30T07:23 

**Q:** On the current Burn source, straight Blood-first and conditional Blood-first tied every win turn across two disjoint paired sets (3,000 games total), with equal work and CPU. The older 1/1 loss from straight Blood-first did not reproduce. Which full-order rule do you approve? 

**USER:** Straight Blood-first whenever it has an opposing target

### 12-30T07:23 

**Q:** For Burn’s main-2 Light Up rule, should a hand spell count as “played off Light Up” when a land it exiled supplies the mana? In the matched 1,000-standard/500-2HG check, exiled-cards-only made one game in each format a turn slower, including at depth 8 with no budget limit: the exiled Mountain funded a held Skullcrack or Bolt. The broad reading allows those casts. 

**USER:** If we require the new lands mana then yes. It would essentially be when the cards drawn change what we are capable of and this mountain option does so iff we spend the mana.

### 12-30T07:23 

**Q:** For Burn’s complete order, do you approve unconditional Searing Blood before Searing Blaze or keep the conditional rule? Straight Blood first moved no win turn across two disjoint runs totaling 2,000 standard and 1,000 2HG pairs on the newer source. The conditional rule still protects the case where Blood alone kills the only opposing creature and strands Blaze; the older trial lost a turn there. 

**USER:** This is like the billionth question on this topic. I would prefer straight blood-first if there are no losses, but I'm getting majorly mixed signals about what happened.

### 12-30T07:23 

**Q:** Galadriel’s complete current-deck order is Sol Ring → Galadriel of Lothlórien → land drop → Crackle with Power. The land can move first when needed to pay for Galadriel; the land-entry scry and Galadriel reveal resolve when triggered. Do you approve this full order for implementation and validation? The draft is `docs/design/galadriel-order-review-2026-12-29.md`. 

**USER:** Another repeat, but yes this is fine.

### 12-30T07:23 

**Q:** Please review Treasure Hunt’s complete action order in `.claude/worktrees/whiteknights-pair-order/docs/design/treasure-hunt-order-review-2026-12-29.md`: Land’s Edge → Treasure Hunt → hand-cast Throes of Chaos → retrace Throes → cycle/sacrifice a draw land → activate Land’s Edge. The land drop stays after a payable draw spell, with an earlier funding fallback. Does this order match your intended play? 

**USER:** This was another repeat. Please look at my original answer.

### 12-30T09:21 

**Q:** Green Stompy order to review: land drop → Exploration → Wild Growth → Utopia Sprawl → Arbor Elf → Lightning Greaves → Garruk, Caller of Beasts → Forgotten Ancient → Kalonian Tusker → Kitchen Finks → Leatherback Baloth → Thrun, the Last Troll → Primordial Hydra → Gigantosaurus → Primalcrux → Silvos, Rogue Elemental → Indrik Stomphowler → Rancor → Overwhelming Stampede. Arbor Elf’s untap, Greaves equip, Garruk loyalty, and Mosswort Bridge activation are separate actions at their useful windows. Full draft: /workspaces/MagicDeckTester/.claude/worktrees/reviewed-rank-batch/docs/design/green-stompy-order-review-2026-12-29.md. Does this complete order match your intended play? 

**USER:** Approve this full order

### 12-30T09:21 

**Q:** Buyback order to review, revised from your correction: land drop → Exploration ↔ Utopia Sprawl (these two may switch as you described) → Birds of Paradise → Memory Crystal → Semblance Anvil → Brainstorm → Sprout Swarm → Whispers of the Muse → Capsize → Spell Burst. Fetch, bounce, imprint, buyback, and convoke remain searched. Full draft: /workspaces/MagicDeckTester/.claude/worktrees/reviewed-rank-batch/docs/design/buyback-order-review-2026-12-29.md. Is this the complete preferred order? 

**USER:** Approve this full order

### 12-30T09:21 

**Q:** Sea Creatures order to review, revised from your correction: land drop at its existing phase window → Wild Growth → Utopia Sprawl → Sol Ring → Overgrowth → Worn Powerstone → Spawning Kraken → Kiora Bests the Sea God → Summon: Leviathan → Koma, World-Eater → Serpent of Yawning Depths → Sin, Unending Cataclysm → Hullbreaker Horror → Brinelin, the Moon Kraken → Trench Gorger → Lorthos, the Tidemaker → Whelming Wave. The existing Kraken-main-1, full-main-2, land, fetch, Saga, attack, and exile choices still apply. Full draft: /workspaces/MagicDeckTester/.claude/worktrees/reviewed-rank-batch/docs/design/sea-creatures-order-review-2026-12-29.md. Is this the full order you want validated? 

**USER:** Approve this full order

### 12-30T11:21 

**Q:** Walls order to review: land drop → Birds of Paradise → Green Sun’s Zenith → Overgrown Battlement → Assault Formation → Arcades, the Strategist → Shield Sphere → Jaddi Offshoot → Perimeter Captain → Wall of Blossoms → Wall of Omens → Wall of Denial → Tree of Redemption. Land may move to fund a cast; Jaddi may precede a payable land drop. Zenith targets, Battlement taps, Formation grants and pump, and Tree’s life exchange remain separate choices. Full draft: /workspaces/MagicDeckTester/.claude/worktrees/cast-order-rules/docs/design/walls-order-review-2026-12-29.md. Does this full order match your intended play? 

**USER:** It seems pretty good except that Arcades should precede all walls except when necessary for castability. I would put GSZ just after Arcades in case it needs to get a wall. Assault Formation cast and pumps can go after all of the other cards, because you want to prioritize walls/defenders that will increase the scaling of Overgrown Battlement.

### 12-30T20:40 

**Q:** Please review Giants’ complete proposed action order: Mountain drop → Sol Ring → Pyroclasm → Stinkdrinker Daredevil → Hamletback Goliath → Sunrise Sovereign → Giant Harbinger → Inferno Titan → Tectonic Giant → Surtland Flinger → Borderland Behemoth → Lightning Greaves → Lightning Bolt → Fire Diamond. Greaves attachment and Giant Harbinger’s tutor choice stay separate searched actions; casts can move earlier when needed to pay for a line. Is this the order you want implemented and validated? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/maze-current-20261230/docs/design/cast-order-drafts-2026-10-14/Giants.md 

**USER:** We shouldn't arbitrarily say "casts can move earlier when needed to pay for a line". This should only be reserved for cases where they matter where we explicitly list the ones that can move and here there should be none that do. That is a crucial rule for cast orders. This list looks good otherwise.

### 12-30T20:40 

**Q:** Burn order decision, with a reproducible loss: a current-source scenario with one opposing 2/2 and no landfall wins on turn 3 with Blaze → Blood, but straight Blood-first finds no win; unpruned search restores it. The goldfish opponent spawns 2/2 and 3/3 creatures. Do you approve retaining the conditional rule: Blood before Blaze only when Blood’s chosen opposing target survives Blood’s 2 damage, Blaze before Blood otherwise? Full analysis: /workspaces/MagicDeckTester/.claude/worktrees/burn-blood-review-20261230/docs/design/burn-blood-landfall-review-2026-12-30.md 

**USER:** I want to hear first about how my recommendation for conditional rule (based on landfall) worked. My idea is to use the lower-damage spell first to increase survivability.

### 12-30T20:40 

**Q:** Please review Knights’ complete current-list action order: land drop → Worthy Knight → Acclaimed Contender (only if another Knight was already on board at main start) → Dauntless Bodyguard → Venerable Knight → Inspiring Veteran → Marshal of Zhalfir → Adeline → Benalish Marshal → Knight Exemplar → Haytham Kenway → Acclaimed Contender (if its gate was not already met) → Aether Vial. Vial puts follow their creature’s position and remain searched. Does this complete order match your intended play? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/whiteknights-pair-order/docs/design/knights-full-order-review-2026-12-29.md 

**USER:** Acclaimed Contender is a bit messy. In clairvoyant play it would be fine just at the end. In non-clairvoyant play or in 1v1 you may want to ensure there are 1 (goldfish) or 2 (preferably so that with an opponent potentially holding removal the removal doesn't kill the trigger) Knights out first, but to play it before any others to ensure that we get the maximum choice. I'll let you decide how to make that work here, but I don't think we need two positions, it is more that the position is conditional on what we start with and what we cast. (noting that my condition is a bit different than yours) And yes, it should also go after Worthy Knight. Otherwise the order looks good.

### 12-30T20:40 

**Q:** Please review Beasts’ complete preferred action order: land drop → Wild Growth → Utopia Sprawl → Kaheera (only if Packleader is watching and Warchief can follow) → Krosan Warchief → Urza’s Incubator → Garruk’s Packleader → Kaheera (ordinary slot) → Herald of Ilharg → Garruk’s Harbinger → Bloated Contaminator → Migloz → Questing Beast → Elder Gargaroth → Thragtusk → Woodland Bellower → Cragplate Baloth → Garruk, Primal Hunter → Craterhoof Behemoth. Warchief can move ahead of Kaheera when needed to pay; land, Aura, Bellower, combat, and loyalty choices remain searched. Does this match your intended order? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/pd-reviewed-order/docs/design/beasts-order-review-2026-12-29.md 

**USER:** Urza's Incubator should go right after Utopia Sprawl because it reduces costs and doesn't benefit from the other spells. Otherwise this looks good.

### 12-30T20:40 

**Q:** Gods’ complete preferred order for the current deck: land → Faithless Looting → Careful Study → Magus of the Bazaar → Life from the Loam → Stinkweed Imp → Golgari Grave-Troll → Mystic Retrieval → Replenish → Kruphix → Karametra → Purphoros, God of the Forge → Phenax → Xenagos → Iroas → Nylea → Purphoros, Bronze-Blooded → Pharika → Athreos, God of Passage → Athreos, Shroud-Veiled → Keranos → Mogis → Klothys → Ephara. Dredge, flashback, Magus tap, Coliseum, Phenax, and other abilities stay separate; autonomous God hardcasts remain pruned through turn eight. Do you approve this full preferred order or want positions changed? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/pd-reviewed-order/docs/design/gods-order-review-2026-12-29.md 

**USER:** Yes, I guess it is reasonable to list all of them despite the fact that we prune the gods. (arguably Purphoros, God of the Forge could go earlier, but realistically it doesn't matter if we aren't actually casting them) Cards that actually matter are in a fine order, so I'll approve it.

### 12-31T11:16 

**Q:** Please review Minotaur’s complete current-list order: land → Ragemonger → Sethron → Gnarled Scarhide (creature) → Burning-Fist → Deathbellow Raider → Slaughter-Priest → Rageblood → Boros Reckoner → Neheb → Kragma Warcaller → Fanatic of Mogis → Gnarled Scarhide (bestowed) → Aether Vial. Active Vial puts follow their creature’s slot; Sethron’s pump and Priest’s sacrifice follow selected casts before combat. Should Sethron precede Ragemonger only when the entire selected line remains payable, gaining an extra token, or should Ragemonger always lead? Please name any other changes. Full draft: /workspaces/MagicDeckTester/.claude/worktrees/minotaur-order-draft-20261231/docs/design/minotaur-order-review-2026-12-31.md 

**USER:** Sethron first when fully payable (Recommended)

### 12-31T11:16 

**Q:** Please review Zombies’ complete proposed action order: Swamp → Dark Ritual → Culling the Weak → Undead Warchief → Blood Scrivener → Gravecrawler → Dread Wanderer → Diregraf Ghoul → Death Baron → Lord of the Undead → Cemetery Reaper → Lord of the Accursed → Gray Merchant of Asphodel → Fleshbag Marauder. Two explicit exceptions are proposed: cast selected fodder before Culling if none is on board; cast Fleshbag before Merchant only if our sacrifice preserves our other devotion and Fleshbag survives. Gravecrawler’s graveyard cast keeps its slot; Lord of the Undead’s return and Dread Wanderer’s return precede a relevant recast or Merchant, Lord of the Accursed’s menace precedes combat, and Cemetery Reaper’s token ability is late unless needed as fodder. Full path: /workspaces/MagicDeckTester/.claude/worktrees/zombies-order-draft-20261231/docs/design/zombies-order-review-2026-12-31.md. Which positions or exceptions would you change? 

**USER:** I suppose this is mostly okay, but we need to support later Gravecrawler cast from graveyard when we don't have a zombie until later in the line. (though I don't think this necessarily happens in goldfishing, Maybe the best would be early casts for culling fuel if needed and otherwise Gravecrawler just before Gray Merchant or Asphodel. (with a rare exception to put it after if we have no zombies and are casting from graveyard) Similarily the return abilities for Dread Wanderer or Lord of the Undead should go before Gray Merchant of Asphodel.

### 12-31T11:16 

**Q:** Please review Worldfire’s complete preferred action order: land drop → suspend Lotus Bloom → suspend Keldon Halberdier → Mystical Tutor → Personal Tutor → Brainstorm → Ponder → Preordain → Overmaster → Seething Song → suspend Rift Bolt on the go-off turn → Irencrag Feat → Worldfire → hardcast Rift Bolt → hardcast Keldon Halberdier → Memory Lapse. Each draw reopens planning; the existing Rift Bolt hold, tutor target, and Feat one-spell rules remain. Does this order match your intended play? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/whiteknights-pair-order/docs/design/worldfire-order-review-2026-12-29.md 

**USER:** It seems reasonable, but we should be able to cast Mystical Tutor in the upkeep as well. I'm not sure if we need to consider Mystical Tutor or Personal Tutor that are cast after the draw. Depending on the situation that order actually might be better... I think it depends on whether you are trying to draw to go off now or draw to set up next turn. If drawing to set up next turn you very well might want to ponder on a clean top 3 rather than being restricted in what we draw or prevented from shuffling. So I think we need a way of handling this particular case. On average I would say after is better because we know 100% that we want to draw that card but the other way gives us options to get other helpful cards and then toss stuff we don't want, but it really is the case that a line going off this turn would prefer to draw the tutored card immediately.

### 12-31T11:16 

**Q:** Your landfall-based Burn rule passed the controlled cases: with landfall, Blood → Blaze kills a lone 3/3; without landfall, Blaze → Blood kills a lone 2/2. It tied the current target-survival rule on all win turns in 1,000 standard and 500 2HG pairs, at essentially the same work. Should I adopt your landfall rule as the reviewed Blood/Blaze order? Full analysis: /workspaces/MagicDeckTester/.claude/worktrees/burn-blood-review-20261230/docs/design/burn-blood-landfall-review-2026-12-30.md 

**USER:** Adopt landfall rule (Recommended)

### 12-31T11:16 

**Q:** Please review Treefolk’s complete preferred action order: selected Generous Ent Forestcycling (when it finds this turn’s Forest) → Forest drop → Burgeoning → Scurry Oak → Treefolk Harbinger → Bosk Banneret → Leaf-Crowned Elder → Heartwood Storyteller → Dungrove Elder → Wickerbough Elder → Timber Protector → Dauntless Dourbark → cast Generous Ent → Great Oak Guardian. Banneret moves before Oak only when its discount is needed to pay the selected line; the land moves before cycling if needed to pay {1}. Harbinger’s tutor, Leaf-Crowned kinship, Wickerbough’s activation, Food, and Burgeoning’s opponent-turn land put remain separate choices. Does this full order match your intended play? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/treefolk-reviewed-draft-20261231/docs/design/treefolk-order-review-2026-12-31.md 

**USER:** Why would you put Scurry Oak before Banneret when Banneret cannot trigger evolve? I would just always put banneret first, We should also place the abilities like the one for food activations and Wickerbough Elder, but those can probably just go at the end of the cast list.

### 12-31T11:16 

**Q:** Please review Kithkin’s full proposed action order: land drop → Aether Vial → Metallic Mimic → Goldmeadow Stalwart → Figure of Destiny → Militia’s Pride → Cenn’s Heir → Knight of Meadowgrain → Wizened Cenn → Adaptive Automaton → Kinsbaile Borderguard → Unexpectedly Absent. Goldmeadow goes before a Vial put that would use its last revealable Kithkin; Vial puts otherwise follow their creature’s slot. Mutavault animation may precede Borderguard to add a counter. Vial charge, Figure levels, Pride’s combat payment, targets, and X remain separate choices. Does this match your intended play? Full draft: /workspaces/MagicDeckTester/.claude/worktrees/kithkin-reviewed-draft-20261231/docs/design/kithkin-order-review-2026-12-31.md 

**USER:** We should include the position of abilities like Figure's at the end of the list. I don't think we need to change any other order details for Goldmeadow Stalwart even in combination with Aether Vial since Goldmeadow Stalwart is the first Kithkin in the list. No other Kithkin is dropped before it as long as vial follows the creature order. I guess the only stipulation is that casts should go before Vial drops when there is a tie.

### 12-31T11:16 

**Q:** Correction to my earlier Treefolk review question: in passive goldfish, casting Heartwood Storyteller before Burgeoning can draw the opponent a land that later triggers Burgeoning. Please use this revised full order: selected Generous Ent Forestcycling → Forest drop → Scurry Oak → Treefolk Harbinger → Bosk Banneret → Heartwood Storyteller → Burgeoning → Leaf-Crowned Elder → Dungrove Elder → Wickerbough Elder → Timber Protector → Dauntless Dourbark → cast Generous Ent → Great Oak Guardian. Banneret may precede Oak only when needed to pay the selected line; the land may precede cycling when needed to pay {1}. Does this revised order match your intended goldfish play? Updated full draft: /workspaces/MagicDeckTester/.claude/worktrees/treefolk-reviewed-draft-20261231/docs/design/treefolk-order-review-2026-12-31.md 

**USER:** I think I'll pass on this one. It is too generically bad in 1v1 and not even that great in goldfishing. Let's leave it as-is if we can.

### 12-31T11:16 

**Q:** Please review Bruna’s complete preferred order for the current goldfish list: ordinary land drop → Wild Growth → Sol Ring → Glittering Wish / Open the Armory → Lightning Greaves → Birds of Paradise → Avacyn’s Pilgrim → Somberwald Sage → wished Troyan → Mother of Runes / Bruna / wished Linvala or Vexing Shusher → Arcanum Wings → other Auras or wished Detention Sphere → hand-cast Colossification last. Azorius Chancery follows casts that need the land it returns; Greaves equip, tutor targets, mana taps, Wings swap, and Bruna’s attack gather are separate actions. Exact table and full path: /workspaces/MagicDeckTester/.claude/worktrees/bruna-reviewed-draft-20261231/docs/design/cast-order-drafts-2026-10-14/Bruna-full-review-2026-12-31.md. Does this full order match your intended play, or which position should change? 

**USER:** I would put Glittering Wish and Open the Armory after Lightning Greaves and mana creatures. This should work because it opens a breakpoint. Lightning Greaves should go after the mana creatures iff it is a second or third copy. Note that each item should be separated from others. So when you write "Mother of Runes / Bruna / wished Linvala or Vexing Shusher" that makes me think you are grouping them which you should not be. Each should be on its own line so we don't break ties in a completely arbitrary manner like hand position. Other than those this seems fine.

### 12-31T11:16 

**Q:** Please review two named exceptions to your already-approved Beasts order. (1) When Herald of Ilharg and an ordinary-slot Kaheera are both selected, cast Herald before Kaheera so Herald gets two counters. (2) When Herald is already on the battlefield and Kaheera plus Garruk’s Packleader are selected, cast Kaheera before Packleader so Herald’s Packleader-cast trigger deals two extra damage to each opponent. The approved early Kaheera slot for Packleader → Warchief remains. Across 1,000 standard / 500 2HG paired games these exceptions made two games faster in each format and none slower versus the reviewed order; the sole remaining loss versus generic recovered at unlimited depth. Exact report: /workspaces/MagicDeckTester/.claude/worktrees/beasts-kaheera-reviewed-20261231/docs/design/beasts-order-review-2026-12-29.md. Do you approve these two exceptions? 

**USER:** Yes, we should put Herald of Ilharg early when we can and I also agree with making packleader bigger to get the extra trigger. Let's go with those changes.

### 12-31T11:16 

**Q:** Please review Merfolk’s complete proposed order: land drop → Aether Vial → Silvergill Adept → Spreading Seas → Cosi’s Trickster → Kumena’s Speaker → Tide Shaper → Vodalian Hexcatcher → Lord of Atlantis → Master of the Pearl Trident → Merfolk Mistbinder → Phantasmal Image → spell-face Sink into Stupor → late Waterlogged Grove sacrifice/draw. Vial charge and creature puts, Silvergill reveal, Image copy, Seas and kicked Shaper targets remain separate choices. Exact table and full path: /workspaces/MagicDeckTester/.claude/worktrees/merfolk-reviewed-draft-20261231/docs/design/merfolk-full-order-review-2026-12-31.md. Does this match your intended goldfish order, or which positions should change? 

**USER:** I would probably use the Vial puts in the same order as the casts (based on which creature it is) unless we are in 1v1 where you would want to hold them until either after blockers are declared if they impact combat or the end of the opponent's turn if they do not. (sometimes even in the later position if they do when facing counterspells) Overall this seems reasonable.

### 12-31T11:16 

**Q:** Walls’ reviewed order puts Green Sun’s Zenith before defenders. A controlled turn-three board with two lands and a ready Overgrown Battlement can cast Wall of Denial → Shield Sphere → Zenith for X=2, but Zenith first cannot pay the same three spells: the new defenders increase Battlement’s mana output. May I add this specific funding exception—move selected non-drawing defenders ahead of Zenith only when needed to pay the complete selected cast set? The full order and evidence are at /workspaces/MagicDeckTester/.claude/worktrees/walls-reviewed-20261231/docs/design/walls-order-review-2026-12-29.md. 

**USER:** Approve the specific funding exception

### 12-31T11:16 

**Q:** Please review Firebreathing’s complete preferred cast order: land drop → Extraplanar Lens → Braid of Fire → Wayfarer’s Bauble → Pyroclasm (if selected) → Akroma face-down morph → Skyship Stalker → Moltensteel Dragon → Inferno Titan → Inferno of the Star Mounts → Akroma hard cast → Temur Battle Rage → Lightning Bolt → Comet Storm. Akroma’s two modes are alternative positions for one card. Braid upkeep spends, Lens imprint, Bauble/Myriad activations, haste, face-up, firebreathing, and Rage’s target are included in the action table. Does this match your intended order? Full path: /workspaces/MagicDeckTester/.claude/worktrees/firebreathing-reviewed-draft-20261231/docs/design/firebreathing-order-review-2026-12-31.md. 

**USER:** Approve the full order

### 01-01T01:02 (2027, asked by Claude in the session)

**Q1 (Walls):** new Overgrown Battlements after the other defenders, only when the reviewed order cannot pay?
**Q2 (Maze's End):** Archdruid's Charm before Sylvan Scrying, only when that is what pays?
**Q3 (Elves):** Visionary right after Crossroads; Crossroads last unless a mana creature in the line can use the haste?
**Q4 (Bruna):** the agent-chosen positions: Glittering Wish, Open the Armory, Auroral Procession, Reborn Hope, Mother of Runes, Bruna,
Linvala, Vexing Shusher, Arcanum Wings, Prodigious Growth, Mythic Proportions, Eldrazi Conscription, Indrik Umbra, Almost
Perfect, Unflinching Courage, Steel of the Godhead, Detention Sphere, Colossification?

**USER:** 1. You have a point, but in that case aren't we better off just putting Battlement after the other defenders in general and maybe even moving all of the green defenders to the end of the creature list so they are easier to cast with the Battlement mana? 3. Okay, one possible position for Crossroads is likely just after our first mana creature. Then again, in reality the position is quite tricky because you might actually want to put it just before we need the mana from creatures with summoning sickness. 4. Okay, let's go with that.

(No answer to 2.)

### 01-01T01:43 (2027)

**Told:** green last is the best Walls order so far; the shared losses need Wall of Blossoms before Zenith; a fifth version lets the
drawing walls go ahead of Zenith when that is what pays.

**USER:** Yeah, I was actually thinking about Zenith last unless Zenith is searching Arcades. Though arguably Arcades fetch in either spot is the correct move.

## Second batch (Walls Birds last, Maze's End order ON): validation, 2027-01-01 09:35 UTC

- Full unit target 6,242 pass. Smoke + regression: only Walls and Maze's End moved. Searched rows: Maze's End 20 faster / 7 slower, Walls 0 / 0.
  All 7 slower games tie or beat the old order at d8 b1000. In s1041 game 131 both orders win on 5 at d8 b1000 while ground truth had 4:
  replaying at d8 b0 (`mz131.log`). Ground truth accepted.
- **Maze's End, known gap:** on a turn with an extra drop (Exploration), a multi-land plan still plays its first land before Guild Summit
  (holdout games 33 and 58), missing one Gate draw. Summit, then both lands, stays findable through the draw breakpoint.
- **Amulet of Vigor and Guild Summit: ANSWERED by the USER 2027-01-01 (verbatim; do not re-ask):** "Yes, it can wait in the case
  where the land enters untapped. In fact, we'll have to see which is more common but you could argue Amulet after Guild Summit is
  the more natural default order and then we could just switch them when required to pay." Built as Summit, then Amulet; the
  temporary `MTG_MAZE_AMULET_WAITS` flag is gone (below).
- **Buyback's 20 slower holdout games:** 19 tie at d8 b1000. Standard 612 stays 8 -> 9: turn 2 casts Brainstorm then Whispers of the Muse;
  the old order cast Whispers, Brainstorm, Windswept Heath (shuffle), Whispers. d8 b0 running (`bb612b0.log`); if it stays 9, bring the
  USER the example with a proposed exception.

## Third batch (branch `wip/maze-amulet-20270101`), 2027-01-01

- **Unfindable line, fixed (no flag, a completeness defect):** Amulet of Vigor, then a land that enters tapped (the Amulet untaps
  it), then a cast its mana pays for. No plan held it at any budget. `EnumeratePlansWithLand` now lists it (`untapper_first`), and an
  Amulet counts as a land position for a land that enters tapped (`TurnSolver::LandSlotCounts`). Scenario
  `mazesend_amulet_then_tapped_gate_pays_spell`: 5 -> 4.
- **Fresh seeds (standard 1,500 at 20090001, 2HG 750 at 20100001), against the landed order:** standard 23 faster / 9 slower (5.3147
  -> 5.3053), 2HG 9 / 3 (5.1653 -> 5.1560). "Amulet first, waits" and "Summit first" win on the same turn in all 2,250 games, so the
  simpler Summit first is the order.
- **Done (batch 4):** the payer tapped Maze's End for the Amulet's {1} with spare Gates untapped. Now Maze's End pays last while
  the other untapped lands cover the payment, the rest of the line and its own {3} (`MazeSpareLandsPay`): standard 2,000 games
  31 faster / 12 slower, 2HG 1,000 games 13 / 4, all slower games recover at d8 b1000.
  `test/scenarios/mazesend_amulet_spares_maze.json`.
- **Helper-engine leak (batch 4):** the small engines built inside a game (`AIEngine(DefaultProfile(), 0 or 1)`) set the run's
  `g_searched_play`, so a searched game went on as unsearched, a depth-0 game as searched, and later games of the same job too
  (Cantrips d0 s2002 gi 34: T6 fresh, T7 after gi 33). `AIEngine::Helper` leaves the switch alone.
- **Batch start-up:** the keep-table sweep fix (39.1 s -> 0.7 s for two tables, same digests;
  `docs/design/keeptable-cache-accumulation.md`).
- **Fill mode (USER: "That's a good idea if we can do it as well."):** `scripts/box_fill.sh`, `scripts/quiet_box.sh`,
  `src/runner/FillGate.h`. First use: Worldfire's large non-clairvoyant run (`wf/ncbig.log`) beside the Amulet measurement; as
  that run tapered from 26 cores to 9, the filler went from 0 to 20 in about a minute.
