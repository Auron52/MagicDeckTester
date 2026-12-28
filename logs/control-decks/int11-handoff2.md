# int11 integrator handoff 2 (2026-12-28)

The second integrator stopped at ~260K context, at the coordinator's request. Read `logs/control-decks/int11-integration.md`
(the full record, sections 2.14 / 2.15 are new) and `logs/control-decks/int11-handoff.md` (the first handoff) first.

## Done (wip/ctl-int11, worktree `.claude/worktrees/ctl-int11`)

* `1a89b4635` Delver bit-field CHECK binds fixed (`static_cast<bool>`); USER self-prune ruling applied:
  `MTG_EDICT_SELF_PRUNE` and `MTG_VESS_SELF_PRUNE` default ON (`=0` re-offers); tests (8rack, discardld_c/d), the
  cards.json Liliana of the Veil bracket and comments updated. 8 Rack's self-target DISCARD (8R-4) left OFFERED.
* `b870662de` = wip/duel-basics-order 0fabdfc48, a clean cherry-pick (order-only basics rule; KeepBestBasic ->
  BestBasicFirst; FrontBasicLeads / BasicDominatesLandDrop deleted; no caller of the old names left).
* `8ec5b278d` the integration record: sec. 2.14 (USER ruling, verbatim) and 2.15 (basics-order).
* `fba917540` (committed by ANOTHER session, not me) cards.json: Dig Through Time's unparsed `Delve` keyword dropped.
* Before int11e, I syntax-checked all 439 remaining TUs (`g++ -fsyntax-only` with the build's flags and a private PCH):
  0 failures. Tool: `build/scratch/int11/syncheck.py` (+ `mkpch.sh`, PCH in `build/scratch/int11/pch/`).
* The uncommitted test fixes listed below are committed as WIP in the commit that carries this file.

## Builds

* int11d (tree bc4a6ba88): build=1, the Delver bit-field bind (the only compile error).
* int11e (tree 8ec5b278d, burst4): **build=0** (09:47-10:58 UTC). Its own test run was useless: cards.json threw
  "Unknown keyword: Delve" (fixed in fba917540), and the run was SIGTERMed at 11:10.
  Rerun on the SAME int11e binary with the fixed cards.json (box_lane, 1 slot): `build/scratch/int11/t_int11e.out`:
  **6169 cases, 6158 pass, 11 fail (20 assertions)**. The int11e binary is at
  `build/wt/ctl-int11/Release/mtg` (also used by the worktree's `build/Release/`). It has NOT been copied to
  `build/scratch/land1228/bin/mtg` yet (not green).

## The 11 failing cases (t_int11e.out) -- diagnosis and state

All are in phase-2 tests that had never been built (the deck agents did no builds). Fixes 1-9 are TEST edits,
committed as WIP with this file and NOT yet compiled. Each needs one rebuild to confirm.

1. `kicker: inert for every card without a kicker` (test_kicker_additional_cost.cpp:211): census 9 vs 8; the ninth
   kicker card is Tourach, Dread Cantor (discardld). FIX: census 9 plus a comment line. (test edit)
2. `DLD-c deck traits ...` (test_ctl_discardld_c.cpp:445): ZoneReadsOf(Liliana Vess) = 3 (graveyard|hand). This is
   correct merged behaviour: under hiddenhand's MTG_DUEL_HIDDEN_HAND (default ON), the +1's opposing discard reads the
   hand (oppdiscard::IsOpponentDiscardCard covers loyalty discards). FIX: check the graveyard bit, and the hand bit ==
   DuelHiddenHandOn(). (test edit)
3-5. `Gorgons keys: ... monstrous / petrified (or the counter) / the deterrent bit` (monstrosity:394, petrify:386,
   visara_vraska_gaze:484): the tests compared `DomSnap::exact`, but per-permanent fields fold into the permanent's
   MATCH key (dominance::Build's mfold), never into `exact`. The code is right (Dominance.h:1917-1925 folds all three).
   FIX: `CHECK_FALSE(dominance::Covers(sa, sb)); CHECK_FALSE(dominance::Covers(sb, sa));`. (test edits)
6. `Gorgons Hythonia ...` (monstrosity:356): 4 actions vs 2. The test board also holds a Keepsake Gorgon (7) whose
   targeted Monstrosity (Elves, Ulamog) is on the same menu. FIX: filter to `sac_source_id == 5` (Hythonia) for both
   the 2-action and the 1-action reads. (test edit; inferred from EmitMonstrosityVariants, not run)
7. `Gorgons Sisters {G} ...` (sisters:242): the "broke" state taps only the Forests, but our own untapped Llanowar
   Elves (40) still makes {G}. FIX: tap #40 too. (test edit)
8-9. **Duel linked exile (Parallax Wave) -- TOP PRIORITY (they gate the set7 small-set review)**:
   `a stale link cannot return a second copy of a visible card` (test_duel.cpp:1376-1377) and `the combat window's
   park in the Wave's state returns the attacker when the Wave leaves` (test_duel.cpp:1458-1476).
   ROOT CAUSE: Gorgons b23579387 (Reaper hexproof answer) added a block at the top of `duel::Project`
   (DuelChannel.cpp, before the E10 exile filter): a projection card parked in OUR exile LINKED to one of our sources
   whose real card the view STILL shows on the other side's battlefield is DROPPED (and the source's links
   restamped). The reason: the Wave exile did nothing (CR 608.2b, its target became hexproof), so the owner-side park
   is stale. Test 8 asserted the old representation (the stale link kept, guarded at return so there is still one
   copy). Test 9 projected the Wave owner from a snapshot taken BEFORE the attacker's side applied the exile, so the new
   rule (correctly, for that input) dropped the park.
   In the real flow (DuelRunner.cpp ~2628 ApplyResponses parks; the active side applies FadeExilePermanent in its own
   state; the owner's next Project reads that side's END-of-turn view, where the attacker is gone), the drop fires only
   when the exile really did nothing, and the outcome (exactly one copy) is the same either way.
   FIX taken (test edits, NOT yet compiled): test 8 now expects `g.linked.empty()` and the card not in exile, still one
   copy after the Wave leaves; test 9 projects from `Fresh()` (the attacker's side AFTER the exile) instead of the
   pre-exile `x`. Engine unchanged. If the next build shows them still failing, read Project's new block
   (`OwnLinked` + `v.perms` scan + `RestampFadeExileLinks`) against `test_gorgons_reaper.cpp` "no stale park"
   (line ~565), which asserts the drop.
   **Open question for the coordinator/USER: is the test-side change acceptable, or should the drop be narrowed?**
   My default: the test-side change (the engine behaviour is the Gorgons author's deliberate fix and matches the
   real flow).
10-11. **Gorgons Reaper duel crossing** (test_gorgons_reaper.cpp:424-439 and :465): `r.duel_reaper_scries` stays 0.
   DIAGNOSIS SO FAR (code reading): `ResolveDeathScryWatchers` (SpellEffects.h ~83980) skips every permanent with
   `def_absent`, and a duel PROJECTION is def_absent unless `CrossSideCard` admits it (DuelChannel.cpp:757,
   `q.def_absent = !cross && twin == nullptr`). Reaper's keys (`any_other_creature_dies_scry`,
   `activate_self_deathtouch_cost`, `activate_self_hexproof_cost`) are in neither kWatch nor kInert of
   `DuelCrossSideFromJson` (CardDatabase.cpp ~194), so the projected Reaper never counts: that explains :424.
   It is the SAME on origin/wip/ctl-gorgons (never built there), so it is a Gorgons defect, not a merge loss.
   :465 (the co-dying projected Reaper, the LKI path, which does NOT check def_absent) is NOT explained yet: hence the
   debug harness below.
   CANDIDATE FIXES (not applied): (a) add `any_other_creature_dies_scry` to kWatch and the two activation costs to
   kInert (the WP6 route: the projection keeps its definition; activated abilities never run on a projection), or
   (b) in the watcher, skip `def_absent` only for non-projections. (a) is the designed route; check that nothing else
   reads a def-bearing projected Reaper wrongly (its activations, the duel response menus).

## The debug harness (my own probe)

`build/scratch/int11/dbg/` : `reaper_dbg.cpp` (a copy of test_gorgons_reaper.cpp plus a `DBG reaper` case that prints
the projected Reaper's def_absent / controller / def / scry param, then `duel_reaper_scries` after a co-destroy
and after a single destroy), `main.cpp`, `build.sh` (rebuilds the private PCH, compiles the one TU, links against
`build/wt/ctl-int11/Release/libmtg-core.a`, runs `-tc="DBG*" -s`). Marker: `build/scratch/int11/dbg/DONE` ("rc=N");
output `build/scratch/int11/dbg/out.txt`. RESULT: see the section appended below (if empty, read out.txt).

## Remaining, in order

1. Fix 10-11 (Reaper): pick (a) or (b) above using the harness output; the engine change is in Gorgons' code.
2. Rebuild ONLY via `bash build/scratch/duel/stage3_stack/burst4.sh /workspaces/MagicDeckTester/.claude/worktrees/ctl-int11 int11f test`
   (`nohup setsid`; marker `build/scratch/duel/stage3_stack/burst_int11f.DONE`; wait with a run_in_background
   `while [ ! -f marker ]; do sleep 60; done`). Don't edit the tree while it is queued or building. A g++ -fsyntax-only
   of the edited TUs first is cheap (`syncheck.py` with a one-line TU list; rebuild the PCH via mkpch.sh first
   since headers changed).
3. If green (build=0 test=0, or only failures proven pre-existing on int10 964e04b20): copy the binary to
   `build/scratch/land1228/bin/mtg`, renaming any old one to `mtg.int11c` first. Append int11d/int11e/int11f to
   integration doc section 4 (section 4 also still lacks the int11c row: build=0 test=0, 5991/5991, tree 3de00cadc),
   and fixes 1-11 to section 5 (per source branch: delver, discardld, gorgons, indestructible/cards4 = none).
4. Push wip/ctl-int11. wip/ctl-int11b on origin = defc0cb84 (the first handoff). It is NOT an ancestor of ctl-int11, so
   leave it unless the coordinator says otherwise.
5. Do NOT write or run smoke/regression jobs, and do NOT run games (CHANGED PLAN, USER 2026-12-28: CPU priority is the
   5-deck small set; landing on control-mode is HELD).

## USER rulings (verbatim)

* "I don't think we need to target outselves in any of those decks, so we probably should prune them." (covers
  Liliana of the Veil -2/-6, Liliana Vess +1, Consuming Vapors' self target; 8 Rack's discard 8R-4 NOT included)
* "Mulligans must be taken into account when modelling the opponent's hand; revealed cards must be tracked."
  (MTG_DUEL_NC_KEEPCOND default ON)
* "Ideally if we do some CPU work it would be on a combined branch. (at the end)"
* "there is little to no reason to handle these separately when it comes to the CPU. Inference yes, we want to do as
  much as we can in parallel, but we only have one CPU."
* "what we are optimizing for here is not the same as goldfishing. We should be optimizing for win% not win turn."
* "against burn we should be using basics whenever possible. (as long as it doesn't mess up our mana)"
* "Prunes can definitely remove lines if the data shows them to be safe and I agree with the ruling."
* "the main focus for the deck agents should be on inference work. I'm not expecting that much CPU work at this point,
  since that competes with a lot of other things."
* CHANGED PLAN (USER 2026-12-28, as relayed): CPU priority is the 5-deck small set (Enchanted Evening, Stompy, Merfolk,
  Unpredictable Cyclone, Midrange Burn); landing on control-mode is HELD.

## Rules recap

Builds only via burst4.sh. No raw cmake, no `timeout`, no `cd X && ...`, no pgrep -f / pkill -f, no `rm` on variable
paths. git with `-c gc.auto=0 -c maintenance.auto=false`; no merge commits; push only wip/* branches. Don't touch
references/ or the primary checkout's uncommitted files. logs/ is gitignored: `git add -f`.

## Debug harness result
`build/scratch/int11/dbg/out.txt` (rc=0): the projected Reaper in the opponent's state is
`def_absent=1 ctrl=1 active=0 def=0 scry=-1 creature=1 name="Reaper of the Wilds (opp)"`; co-destroy -> scries=0;
single destroy -> scries=0.
**Conclusion: a def-less projection is RENAMED with an " (opp)" suffix, so `LookupCached` finds NO definition.** That
kills both the battlefield path (def_absent skip, and no def anyway) and the LKI path (`DeathScryLkiScope::Note` looks up
by name -> nullptr -> not recorded). So candidate (b) cannot work. The fix is (a): make Reaper a cross-side card
(`DuelCrossSideFromJson`: `any_other_creature_dies_scry` in kWatch, `activate_self_deathtouch_cost` and
`activate_self_hexproof_cost` in kInert, or an explicit `CrossSideCard` term), so the projection keeps its real name and
definition. Then confirm with the same harness (`bash build/scratch/int11/dbg/build.sh` under box_lane, after a
burst rebuild of libmtg-core.a, or via the full int11f burst). Also check that a def-bearing projected Reaper does not
offer its activations in the other side's state (the "projection's controller never acts there" premise).
