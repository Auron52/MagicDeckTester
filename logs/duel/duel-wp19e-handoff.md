# wp19e handoff (WP19e: Unexpectedly Absent in the CL duel + Heliod counter target), 2026-12-06

Branch `wip/duel-wp19e` (worktree `.claude/worktrees/duel-wp19e`, based on origin/wip/duel-wp18b 78d71772f, which
holds WP19d). Scratch: `build/scratch/duel/wp19e/`. Briefs: `logs/duel/audit2/WP_BRIEF.md` + `PROVIDER_LANE.md`
(primary checkout). Handed off at ~200K context because the chain is queued behind BOX.lock for hours.

## Done
- Commit 74d0cba36 (pushed): R2-37 / USER Q3.
  * `CritterLifegainDuel`: OffersTuckRemovalCast true (opposing target) in a REAL duel only; TuckRemovalX appends
    {1, min(owner library size, max payable X)} to the engine's {0}. Goldfish / mulligan rollouts: base prune.
  * TurnSolver CollectActions tuck branch: calls TuckRemovalX (signature now takes max_affordable), dedupes X, and
    emits one variant per IDENTITY CLASS (same name + LegendCopiesInterchangeable) of opposing nonland permanents the
    spell can target, pinned on `enchant_target`. Gate before it: a tuck card passes with an opposing NONCREATURE
    nonland target (EE's Wave / Enchanted Evening).
  * Shared `TuckTargetIndex` (SpellEffects.h): executor (AIEngine) + rollout read the pin; legacy pick now checks
    SpellCanTargetPermanent (hexproof / Grove shroud).
  * Shared `TuckPermanentIntoLibrary` (SpellEffects.h) replaces the two inline tuck bodies (EffectHandler, rollout):
    token/spawn ceases, card goes min(X, size) deep, attachments fall off, FireLeavesBattlefieldTriggers (a tucked Wave
    or its projection returns its exiles), devotion / type statics / reconfigure refresh, revolt armed.
  * Duel channel: new `MsgKind::Tuck` (amount = position in the projected library); owner applies it with
    TuckPermanentIntoLibrary (+ Unearth check + aura sweep). `ReadsOpponentLibrary` now includes `tuck_to_library`, so
    CL's duel state holds EE's determinised library (real size) -- the old "approximated: exiled" crossing is gone.
  * Units: `test/unit/test_duel_wp19e.cpp` (4 cases, 84 assertions) PASS; `*uel*,*WP18*,*WP19*` 63 cases PASS;
    `*uck*,*bsent*,*ritter*,*ngels*,*ithkin*,*eliod*,*inear*,*ounce*` 238 cases PASS.
- Audit doc rows R2-37 / R2-64 / new WP19e row updated (this commit), A/B numbers still owed.

## NOT done (report to parent)
- Heliod's per-life-gain-event +1/+1 COUNTER target (rest of R2-64): needs an engine plan-level axis (Plan field +
  GameState scripted pin + variant fan + keys; the attack_reanimate_choice pattern is ~60 sites in TurnSolver.cpp).
  Out of the provider lane; engine chain.
- Instant-speed casts on EE's turn: need the R2-14 / WP10c response windows. Own-turn main-phase casts only.
- Known limit: CL's search cannot value X (EE's redraw of a top-tucked card is outside CL's state model), so it will
  tend to the cheapest X; the X axis is offered but its value is only realised through mana left over.
- Angels / Kithkin / Kitty / Heliod Combo / Martyr / Mill / White Knights also hold Unexpectedly Absent. Goldfish
  autonomous play never casts it (prune unchanged); human-play changes: leave triggers on a tuck, legality check,
  cast offered vs an opposing noncreature permanent. No reference replay was run for these.

## Running jobs
- Chain `build/scratch/duel/wp19e/chain.sh`, PID 1589018 (log `chain.log`): build (DONE, EXIT 0) -> frozen
  `wp19e/bin/mtg` -> units (PASS) -> goldfish identity (`wp19e/ident/{base,new}`, base = `duel/wp18b/bin/mtg`, set =
  wp18b's gf.json + gf_Angels) -> A/B new arm `wp19e/ab` (150 base8 CL jobs, WP19e binary) -> A/B mid arm `wp19e/abmid`
  (same 150 jobs, wp18b binary: isolates WP19e from WP19d). Each stage under BOX.lock (queued behind wp18a's A/B etc.).
  Markers: `wp19e/CHAIN.DONE` / `wp19e/CHAIN.STOPPED` (reason inside); per arm `ab/DONE|STOPPED`, `abmid/DONE|STOPPED`.
  NOTHING WAKES AN AGENT when it finishes.

## Remaining, in order
1. When CHAIN.DONE exists: `bash build/scratch/duel/wp19e/analyze.sh` (identity verdict; pair_se vs base8 and vs
   abmid; moved jobs; tuck lines in the logs).
2. Check replays of the moved games (game logs in `wp19e/ab/` vs `wp19e/abmid/`): did CL cast Unexpectedly Absent,
   which target / X, did the TUCK cross (log line "tuck #N ... <pos>").
3. Fill the A/B numbers into docs/design/duel-audit-round2.md (R2-37 row, WP19e row); commit; push wip/duel-wp19e.

## USER rulings (verbatim)
- Q3: "Yes, enable it." (reading: Unexpectedly Absent cast in the CL duel class vs every opposing nonland permanent, X
  searched over {0, 1, library size}; goldfish doctrine unchanged).
- Goldfish doctrine 2026-08-14: "Unexpectedly Absent we can just not cast for now".
- Ruling 1: "We will have to work on removing and editing prunes for the purposes of 1v1 play, likely in a separate
  provider, but with some code in common."
- Ruling 4: "I suspect there are a lot of these kind of limitations in the engine or in card implementations that do
  not work well in 1v1. We should analyze and fix all of them."

## Measurements so far
Units only (above). No A/B yet.

## Codex closeout, 2026-12-07 ~01:45 UTC
* `wp19e/CHAIN.DONE`; units from the prior run passed. The first identity script's "0 jobs" was an error from a
  depth-limited value-play call. The corrected `ident2` rerun finished `rc=0` in both arms; all 24
  `(played, avg, digest, units)` rows are exactly equal.
* Paired 150 Critter duels against WP18b: EE 44/150 (29.3%) -> 40/150 (26.7%), delta -2.7 pp,
  paired SE 2.8 pp, 7 flips to EE and 11 to Critter. No tuck cast/channel message in the new arm.
* Four selected moved games replayed with duel logs (`replay4/DONE`): all four winner flips reproduced;
  none cast Unexpectedly Absent or sent a TUCK message. This sample does not establish a benefit from
  enabling the cast; the code is retained per USER Q3. The detailed cause of search divergence was not isolated.
* Audit rows updated and pushed in `4e8cbc78d`. Heliod counter-target choice and casts on EE's turn remain
  separate engine-chain work as above.
