# Keep Mana -- the main-2 Eldrazi deferral (USER: adopt) + the Growth Chamber bank rule (brief)

USER rulings, verbatim, binding:
- 2026-12-04: *"We could try just putting the Eldrazi and Eldrazi search in main 2 all of the time or exactly when
  Omnath might need it, but I guess even that has some potential issue with Omnath + Simic Growth Chamber. Still
  potentially a solid way to handle this without any significant increase in the search cost."*
- 2026-12-05: *"I think we should be doing the main 2 thing I mentioned since Omnath likes to be able to attack with
  power."* (the decision: adopt the deferral; WHICH variant -- A "all of the time" or B "exactly when Omnath might
  need it" -- is for the parent to put to the USER with your data)
- 2026-12-05: *"Arguably we could even put the untappers in main 2."* (Awakening, Wilderness Reclamation: their
  effects fire at an upkeep / our end step, so a post-combat cast loses nothing on the turn and its mana can pump
  Omnath first)
- 2026-12-05, on the pre-combat Omnath bank: *"Simic Growth Chamber is the only difficult one because the blue will be
  wasted. If we need the mana for later and don't have lethal we should keep it up. Otherwise we can tap."* (so
  Breeding Pool and every other {G} source bank as {G}; Chamber banks only when the attack is lethal or its mana is
  not needed later this turn)
- 2026-12-05: *"So, to be clear reducing its cost by reducing the cost of search is a great thing, because it helps
  everywhere. What I don't want to do are changes that only impact the performance before the mulligan profile."*
  (no mulligan / bottom-trial-only work here)

## Background
`docs/design/keepmana-provider.md` section 2 (the deferral: `MTG_KEEPMANA_M2_DEFER` = A, `MTG_KEEPMANA_M2_DEFER_OMNATH`
= B, both default OFF; `KeepManaProvider` in `src/ai/DecisionProviders.cpp`, `RestrictedSecondMainLive` /
`RestrictedSecondMainAdmits`; its loss list (1)-(5); its 120-game A/B: A -1 game-turn per shape at +0-17% units, B no
move at +5-12%). The bank: `PerformPreCombatGreenBank` / `BankFoldFace` / `BankFoldTapAll` in `src/ai/ManaPayment.cpp`
(~18750-18930). Today: with no main 2 coming it banks every free {G} source (Chamber's {U} wasted, Pool as {G}); with
a main 2 coming (`uses_second_main` or human / claude-play) only pure-{G} lands -- Pool AND Chamber held, no lethal
check. The deferral's restricted main does NOT count as "main 2 coming", so under A/B Chamber is banked and its {U}
lost (loss (1)).

## Task
0. **Untappers in the deferral set (USER, above)**: add a per-job lever (default OFF) that extends the deferred set
   to the untappers, defined generically (a permanent spell whose every effect is a trigger at an upkeep / end step
   or later, with no ETB and nothing that reads this turn's main-1 or combat: params such as `end_step_untap_lands`,
   `each_upkeep_untap_all`). Argue soundness against single-main play the same way section 2 of the provider doc does
   for the Eldrazi (what can still be lost: the mana that empties between phases).
1. **The Chamber rule, generically** (no card names: a land whose single tap makes 2+ mana including a non-{G} part
   that would empty). Before combat: every {G} source banks as {G} (Breeding Pool included, also when a main 2 is
   coming -- the USER's ruling replaces the pure-{G}-only restriction there; note the claude-play seed 77015 Kruphix
   case it re-opens in the write-up). A Chamber-like land banks only if (a) the bank makes the attack lethal (goldfish:
   our attackers' total damage incl. Omnath's pump >= the opponent's life / the team's in 2HG), or (b) nothing after
   combat this turn needs its mana. Define (b) minimally and say exactly what it is, e.g.: a post-combat main is
   coming (real main 2, human / claude-play, or a deferral turn's restricted main with a deferred action in hand / an
   untapped Eye) AND an action it would offer is payable with the held land and not without its extra mana. Keep it a
   provider/fold-level rule consistent in executor and rollout (one function, both paths). The bank fold's soundness
   comment must be updated honestly: holding Chamber is a heuristic restriction the USER ruled, not a dominance.
2. Unit cases (lethal -> bank; deferred Eldrazi needing the mana -> hold; nothing later -> bank; Pool -> bank).
3. **Measure**, ONE pooled batch, held-out seeds (not 2002/3003/95001/96001/91001/61001-68001/81001-83001), 150
   games per shape per arm, standard d3 b10 + d5 b20 + 2HG d5 b20: arms base (no deferral; Chamber rule in -- it only
   bites when a main 2 is coming, so base should match the pre-change binary: check it) / A / B (both with the Chamber
   rule), plus A+U and B+U (the untapper extension on top) -- five arms; reduce to 120 games per shape if the cost
   needs it. Report paired avg win turn (unwon = 9), faster/slower, units/game per shape, and every slower game at
   `--depth 8 --budget-ms 0` (both arms). Do NOT flip a default; the parent puts A vs B to the USER.
4. Validate: `mtg-test` (build its target), `test/scenarios.sh`, smoke (`MTG_PGO=0`; known pre-existing movers vs GT:
   the 4 Gods rows + Cyclone d5 s1001; list any other mover and say why -- e.g. a suite deck with an Omnath-like pump
   or a Chamber-like land under `uses_second_main`).

## Setup
- New worktree `.claude/worktrees/keepmana-m2` (under the repo, NEVER /tmp) on a NEW local branch `keepmana-m2` from
  `d68a60d8d` (branch keepmana-search after the lever deletion). LOCAL; NEVER push (subagents never push). A sibling
  agent works on `keepmana-search` (general search-cost folds in TurnSolver); stay out of that code -- your area is
  KeepManaProvider + the bank in ManaPayment.cpp. Build `MTG_BUILD_JOBS=N ./build.sh`. Scratch:
  `/workspaces/MagicDeckTester2/build/scratch/kmm2/`. Write-up: `docs/design/keepmana-m2-defer.md` (and update
  `keepmana-provider.md` section 2 where it changes). Do not edit the ledger.
- Read first: `CLAUDE.md`, `.claude/skills/coding-conventions.md`, `.claude/skills/mtg-rules.md` (mana pool emptying,
  Omnath). Large files: grep + line ranges only.

## CPU: USER cap 6 threads for the whole session
You have **core 0** now (`taskset -c 0`); the parent will message you when **cores 4 and 5** join (then `taskset -c
0,4,5`, `--threads 3`, `MTG_BUILD_JOBS=3`). Do the code + unit cases first. Pool arms into ONE `mtg --batch`; `setsid
nohup ... &` + a DONE marker; wait with a `run_in_background` waiter on the marker ONLY. Never `pkill -f`; no
`timeout`; no `cd` in compound commands; no `rm -rf`.

## Context rule
At ~250K context: finish the step, commit WIP if consistent, write `logs/keepmana/m2-handoff.md` in the keepmana
worktree (commits, what remains in order, every USER quote above VERBATIM, running jobs + DONE markers, measurements)
and stop with a short report naming it. 400K is the never-exceed limit.

## Report (short)
The Chamber rule as built (exact predicate); tests; the A/B table (base / A / B) with slower-game attribution; smoke
movers; the USER decision (A vs B, with or without the untappers) stated plainly.

## Addendum (parent, 2026-12-05) -- USER: *"We just need to find a way to avoid heavy cost there, and in theory that
should be possible if we are smart about it."*
Root-cause the variants' +5-17% units first (a second searched root / rollout frame re-solving the rest of the turn?).
Target shape: no extra searched frame -- ONE main-phase plan (the same plan space as single-main play) whose deferred
actions are tagged to execute after combat; its evaluation (executor and rollout alike) runs main-1 actions -> bank
-> combat with Omnath pumped by the unspent green -> the deferred tail from the retained pool + untapped sources. Same
branching as base, so ~base cost. Kozilek's draws still open the full menu behind it; no greedy pick (the tail is part
of the searched plan); "do nothing more" stays offered. If infeasible, say why and take the cheapest correct
alternative. Goal: units at or below base.
