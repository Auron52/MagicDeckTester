# duel-cand11-fix handoff (agent #8 -> #9, parent session 9343bb0f; 2026-12-12 ~06:55 UTC)

Read first: `logs/duel/duel-cand11-fix-handoff-8.md` (agent #7), then CLAUDE.md.
Worktree `.claude/worktrees/duel-cand11-fix7`, branch **wip/duel-cand11-fix7** (base 9d6a640e9 = the landing; on
feature/control-mode the landing is 3ac4da4a9 + handoff 4c7a64c5a, SAME src tree 4e256807c). **Rebase onto
origin/feature/control-mode before the final push** (coordinator), but NOT while `build_arms.sh` / `gates/chain.sh`
below are still building in the cloned build dir (a rebase rewrites working files and their mtimes).
Scratch: `build/scratch/duel/c11fix7/` (= `$S` below).

## 1. The mechanism (NAMED) -- it is the lookahead's pre-attack loop sweep, and that sweep is the FAITHFUL model

### Evidence
* **D1** (`$S/d1`, binD1 = landing + scratch toggles), the 17 AS ->opp flip keys, 1 thread each:
  * `df` (= landing) reproduces AS on 17/17 (digests == c11fix6/rep/as2).
  * `nola` (MTG_DIAG_NO_LA_SWEEP=1: skip the pre-attack `PerformWaveOpalSweep` in `LookaheadOpponentCombat`)
    **recovers 10/17** (9 byte-identical to LAND = binland, merfolkturns e073 a win with another digest):
    antilife e002_g07, e028_g17; boars e002_g11, e012_g19, e022_g09n, e055_g14n; creature_giving e068_g05n;
    elementals e004_g15; merfolkturns e058_g14n, e073_g12.
  * Not recovered (7): elementals e000_g15, e021_g08, e072_g01; merfolkturns e002_g18n; pd e002_g10n, e025_g16,
    e038_g19. Their first divergence is an EE decision at T1/T2 before any sweep can matter (elementals e000: T1
    Windswept Heath fetch target, EE life 19 vs 17; pd e025: T2 Oblivion Ring vs Idyllic Tutor->Wave). With the
    pre-attack sweep off, the only search-side difference left vs binland is M2 (the Wave release in
    PerformWaveOpalSweep) in rollouts; NOT isolated (an M2 toggle is a SpellEffects.h edit = ~3 h full rebuild).
* **D2** (`$S/d2`, MTG_DIAG_LA_NEEDWAVE=1: the pre-attack call only while we control a Wave with a counter) on the
  10 recovered keys: **10/10 byte-identical to df** (lost). So the type-static refresh / 0-0 / orphaned-Aura SBA side
  effect at the top of PerformWaveOpalSweep (Opalescence out, no Wave) is NOT the mechanism; the real loop sweep is.
* **Root decisions** (`$S/firstwhy.py <key>`; [fd] root options, df vs nola):
  * boars e012_g19 T2: df  Grove+WG **win T7**, Tutor+WG "no better than T7" (tie, Grove first) -> Grove (lost R6);
    nola Tutor+WG **T8**, Grove+WG **T9** -> Tutor->Opalescence (won R8).
  * boars e002_g11 T3: df Enchanted Evening **T6** (v=101) -> EE (died R4 to a Decimator of the Provinces burst);
    nola Parallax Wave **T6**, Enchanted Evening **T9** -> Wave (won R6).
  * creature_giving e068_g05n T3: df Enchanted Evening **T6**, Opalescence T7 -> EE (lost R8, Wave never cast after
    EE+Opalescence killed the lands); nola Opalescence T7 -> won R10.
  * antilife e002_g07 T2: df Wild Growth **T7** first, Tutor+WG T8 -> WG; nola Tutor+WG T7 -> Tutor (won R6).
* **D3** (`$S/d3`, binD3 = landing + HEX + toggles + scratch MTG_DIAG_LA_DUMP=<real turn>: one `[ladump]` line per
  projected opponent turn of EE's lookahead for forecasts made at that turn; aggregate: `python3 $S/d3/agg.py <key>`).
  Projected opponent turns that START with Opalescence + a Wave with >= 1 counter (the loop is live):
  | key (turn)            | arm  | n     | avg dmg to EE | EE dies | opp creatures in -> out |
  |-----------------------|------|-------|---------------|---------|-------------------------|
  | boars e012_g19 (T2)   | df   | 13933 | 0.08          | 473     | 0.98 -> 0.05            |
  | boars e012_g19 (T2)   | nola |  6421 | 4.10          | 5200    | 2.13 -> 2.07            |
  | boars e002_g11 (T3)   | df   |   454 | 0.00          | 0       | 1.43 -> 0.00            |
  | boars e002_g11 (T3)   | nola |   571 | 0.63          | 0       | 1.21 -> 0.84            |
  | creature_giving (T3)  | df   |   770 | 1.05          | 41      | 1.08 -> 0.28            |
  | creature_giving (T3)  | nola |  1031 | 0.63          | 44      | 1.01 -> 0.85            |
  Turns without the loop live (Wave only, Opal only, neither) are the same in both arms (e.g. gi12 "wave":
  52412 vs 53479, 75% deaths in both).

### The mechanism, stated
The projection without the pre-attack sweep (binland's, = nola) lets the opponent attack ONCE MORE on the turn the
loop goes live: the loop's last piece is cast in OUR turn, the rollout has no sweep at our end step, so the opponent's
creatures that were already there attack before the opponent's end-step sweep. In gi12 that phantom attack kills EE in
5200 of 6421 projected loop-live turns. The REAL duel never allows it (always-sweep: our own end-step SweepWindow and
the opponent's first window -- draw step / after cast / ETB / begin combat -- sweep before any attack), so the landing's
pre-attack lookahead sweep is the faithful model and binland's projection was a pessimistic modelling defect.
That pessimism happened to protect EE: it made "assemble the loop LATE against a grown board" lines look deadly, so the
search preferred lines that land the Wave / Tutor->Opalescence early. With the faithful projection those lines tie or
lose on the projected win turn (T7 vs T7, T6 vs T6) and the search takes fragile all-in lines (Sterling Grove, Enchanted
Evening, Wild Growth first). What then loses the real game is the PRE-LOOP turns: the single-determinisation forecast
(DuelRunner MakeForecast: one playout of a determinised hidden hand) under-predicts bursts (Decimator of the Provinces,
Herald of Ilharg's counter damage, Ilharg puts), the Wave spends its counters answering them and fades before
Opalescence arrives (gi12 R5: "counters left 0", everything returned R5, dead R6).
So: **no defect in the pre-attack sweep; the defect it exposed is forecast optimism before the loop is live.** The
principled fix is the USER's own "rollouts under uncertainty" (several determinisations of the opponent's hidden hand,
the lookahead scored against them), not a return to the phantom attack. That is a design change (search cost x N per
forecast) for the USER/parent to schedule; it is NOT implemented.

## 2. What is committed (this commit, see `git log`)
* **HEX disposition applied**: `MTG_DUEL_HEX_SEARCH` deleted; `PrepareDuelState` sets `s.duel_hex_search = true`
  unconditionally (DuelChannel.cpp); GameState.h comment updated (comment-only). Reasons: it gated a modelling
  capability, not a narrowing ("Delete, don't lever."); it reads only a PUBLIC Hexcatcher. It can move only duels
  whose other side shows a Vodalian Hexcatcher: in the 21-deck set only **Merfolk** (60 duels) has one.
* `logs/duel/duel-cand11-fix7-nl.patch`: the NL measurement arm (delete the lookahead pre-attack sweep call). NOT
  adopted, NOT committed to src: per section 1 it reintroduces a known-unfaithful phantom attack. It is measured only
  so the USER sees what the pessimism is worth.
* The scratch diag toggles (MTG_DIAG_NO_LA_SWEEP / MTG_DIAG_LA_NEEDWAVE / MTG_DIAG_LA_DUMP) are NOT in src (only in
  `$S/diag_toggles.patch` and the scratch binaries binD1 / binD3).

## 3. Running jobs (all launched with setsid, ppid 1; own experiments)
* `$S/build_arms.sh` PID **3762706**: builds in the cloned build dir `build/wt/duel-cand11-fx7` (ninja -j1, lane 1 slot):
  binHX (= worktree src: landing + HEX) then binNL (swaps DuelChannel.cpp to `$S/DuelChannel.cpp.nl`, builds, then
  RESTORES `$S/DuelChannel.cpp.hex`). Markers `$S/binHX/DONE`, `$S/binNL/DONE` (rc=..), `$S/arms.DONE`. **Do not
  commit or rebase the worktree until arms.DONE exists** (the src file is temporarily the NL version mid-chain);
  afterwards verify `git -C <wt> diff` shows only the HEX hunks.
* `$S/gates/chain.sh` PID **3762993**: waits for arms.DONE, then (lane) ninja `mtg mtg-test` in the clone dir,
  `gates/units.log` (+ units.DONE rc), identity: binHX on wp9/identity (goldfish/control 23) vs `nc/landid`
  -> `gates/identity_result.txt`; `gates/mtg_vs_binHX.txt` (cmp of the rebuilt mtg vs binHX, expect rc=0).
  Markers `gates/build.DONE`, `units.DONE`, `id.DONE`, `ALL.DONE`. PASS = build rc=0, units rc=0 (last line of
  units.log all-pass), identity `compared=23 identical=23 changed=[]`. A clean `./build.sh` is not run: the clone-dir
  build is codegen-equivalent (GameState.h change is comment-only; it has no __LINE__/assert users) -- say so when
  reporting, or run a clean `./build.sh` in the lane if the parent wants it.
* `$S/ab/ab.sh` PID **3762874** = THE POOLED A/B, already launched: waits for arms.DONE, then queues on
  `flock /workspaces/MagicDeckTester/build/scratch/control-mode/BOX.lock` (held by the nck A/B, PID 3607437:
  1060/2398 duels at 06:55 UTC, est. lock free ~19:00-21:00 UTC Dec 12). Inside ONE lock hold:
  * **LD** = landing baseline `c11fix6/land/bin/mtg` on `$S/ab/LD.json` (1257 duels = c11fix5's 21-deck NC set) and
    **NL** = binNL on `$S/ab/NL.json` (same 1257 keys) run SIDE BY SIDE, `--threads $(nproc)` each, MTG_RSS_CAP_GB=20
    each (their tails overlap; ~14 GB RSS each expected; the budgets are unit-based so oversubscription does not move
    play -- D1 1-thread digests == the 24-thread A/B);
  * **HX** = binHX on `$S/ab/HX.json` (the 60 Merfolk duels; every other duel is identical to LD by construction)
    starts when LD finishes, cap 12.
  * Per-arm resumable retry loop `$S/ab/arm.sh` (out `$S/ab/<TAG>/`, markers `<TAG>/DONE | <TAG>/STOPPED`,
    `<TAG>/loop.log`); overall `$S/ab/ab.log`, `$S/ab/ALL.DONE`.
  * (The handoff-8 brief named `ab/FX.json`; it was replaced by NL.json + HX.json, same keys.)
  * Report: `python3 $S/ab/pair8.py NL LD` and `python3 $S/ab/pair8.py HX LD` (ALL / non-burn / burn, per deck n,
    base%, new%, d pp, se, flips, identical, cpu ratio; flip list).
  * Waiter: `while [ ! -f $S/ab/ALL.DONE ] && kill -0 3762874 2>/dev/null; do sleep 60; done` (run_in_background;
    never pgrep -f). Check the `[batch] heartbeat` lines in `<TAG>/batch.err.iter1` in the first 10 min after lock.

## 4. Remaining, in order
1. Wait for `gates/ALL.DONE`; on PASS, rebase wip/duel-cand11-fix7 onto origin/feature/control-mode (after arms.DONE;
   src tree identical, so trivial), push the wip branch (wip/* is free; NEVER feature/control-mode or
   phase-1-2-deck-analyzer). On FAIL, fix and re-run the gates.
2. When the A/B lands: report HX vs LD on Merfolk (HEX effect) and NL vs LD on all 21 decks (what the old pessimism
   is worth). NL is a measurement, not a candidate: whatever it shows, the recommendation is to keep the faithful
   pre-attack sweep and fix forecast optimism (rollouts under uncertainty) -- that is a USER-owned design decision
   with numbers, surfaced, never settled by an agent.
3. Optional, if wanted: isolate M2 on the 7 unrecovered keys (SpellEffects.h toggle -> ~3 h rebuild; or put the
   toggle in a .cpp-only path).
4. Delete scratch binaries only via the normal cleanup; references/ untouched throughout.

## 5. Notes for the parent
* The lane was head-of-line blocked 04:48-06:15 UTC by a telepathy `mtg-test` job (`--slots 2 --cap-gb 12` needs
  26 GB MemAvailable; the nck run leaves ~25.8). D2 and D3 therefore ran DIRECTLY (2 and 1x2 threads, MTG_RSS_CAP_GB=4).
* Measurements so far: AS vs binland (agent #6) ALL 41.2 -> 42.2% (+1.0 pp, se 0.7; 40 ->EE / 27 ->opp).
  D1/D2/D3 as above. No new A/B numbers yet.

## USER rulings (VERBATIM, from the brief)
* "Always sweep makes sense for any opponent creatures."
* "Delete, don't lever."
* "Yes, we shouldn't read the opponent's hand. We should, however, know how many cards they have and do some rollouts under uncertainty."
* "We do need the duel-viewer to act the same as normal play."
* Q4 (EE should be at least even, probably better): "...landing Parallax Wave on T3 isn't too unusual and by T4 would be pretty common. Almost no creature deck can win through an early parallax wave that is followed up properly. (either by Opalescence or by Enchanted Evening shenanigans."
* (handoff-8) "Duel keep policy: We can leave this for now. I just want to make sure the play is sensible. The keep will be based on the play once we've generated a profile."
* (handoff-8) "If I gave you an order you should try to figure out why it doesn't work and maybe suggest alternatives."
* (handoff-8) "removing the macro is not an option; it was a diagnostic"
* No greedy pick inside the search window; pass is always offered (except the USER's always-sweep prune vs creatures);
  completeness at large budget.
