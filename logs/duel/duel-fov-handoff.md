# Duel FoV: window close on X's turn + K determinisations (2026-12-06, agent 6)

Worktree `.claude/worktrees/duel-fov`, branch `wip/duel-fov` (own branch; NEVER phase-1-2-deck-analyzer).
Scratch `build/scratch/duel-fov/w12` (chains), `w12/e104b` (e104 dumps per arm), `ab12i` (interleaved 60-job A/B),
`ab12b` / `ab12_poolcpu` (ordered runs, same digests), compare `tools/ab12_compare.py ab8_base ab8_new ab12i`.

## Done
* 0d4c6ee47 manifest `fov_window_close` ee|opp, `fov_window_k` 1..16 (CRN seeds `FovDetSeed`, per-key sum), unit tests.
* 07eec824e opp: Project X's closing board into Y's state before the leaf (the first build missed it).
* 085d561f3 pooled side-thread CPU accounting (a_cpu_ms was cumulative across duels since MTG_DUEL_THREAD_POOL).
* Audit section 10 (results, CPU, e104 analysis). Defaults unchanged. Ut 30/30; goldfish 5d33f0fcbd81094b units 1567080.

## Remaining (USER decisions, audit 10.4): adopt opp+k4?; replace the per-key SUM by a tally / capped clock before
any K adoption (giants e159 flip via the 1000 sentinel). No running jobs.

---

# Duel FoV: forecast Cyclone player root cause (2026-12-06 ~00:30 UTC, agent 5)

Worktree `.claude/worktrees/duel-fov`, branch `wip/duel-fov` (own branch; NEVER phase-1-2-deck-analyzer).
Scratch `build/scratch/duel-fov/w11` (e104 with MTG_FOV_DUMP=1 MTG_FOV_DUMP_LOG=1).

## Done
* Audit section 9: the forecast X holds Street Wraith on turn 5 as a SETUP (Brainsurge puts Curator on top; it chains
  Curator + Wraith on turn 6, which the 2-turn forecast never reaches); the leaf (DefenderLeaf) is board-only; and in
  every cast candidate EE's single-shuffle forecast draws Oblivion Ring and removes the Cyclone anyway. Checks 1-3
  (hand, cycle offered, replacement in copies) are negative. No forecast defect, no play change.
* New diagnostic MTG_FOV_DUMP_LOG=1 (log only; DuelRunner.cpp FovForecast).

## Remaining (USER decisions, audit 9): end the forecast on X's turn; K determinisations. No running jobs.

---

# Duel FoV race ties + forecast length: handoff (2026-12-05 ~23:15 UTC, agent 4)

Worktree `.claude/worktrees/duel-fov`, branch `wip/duel-fov` (own branch: push directly; NEVER phase-1-2-deck-analyzer).
Scratch `build/scratch/duel-fov/w9` (A/B), `w9d` (root-cause dumps), `w10` (default-flip verify).

## Done
* f4ba23d10: manifest `fov_window_turns` (1..10, default 2), `fov_ties` race|full, `MTG_FOV_DUMP` / `MTG_FOV_FC_MS`
  diagnostics, unit test for race ties. Ut pass; goldfish 5d33f0fcbd81094b units 1567080 (= base).
* Root cause (audit section 8.1-8.3): e104's Cyclone WAS a candidate; every candidate tied on all race keys and the
  cast won on the LIFE key (2 life of Street Wraith in one forecast); at 20 / 100 ms forecasts all 12 tie -> pass.
  Mill: all 12 casts beat pass on the board key by Hedron Crab, target-independent (EE's forecast casts Calming Verse
  only with one Force fewer).
* Pooled A/B `ab9` (15 window duels x 3 arms + 6 identity): table in audit 8.4. Default chosen: race ties ON, 2 turns.

## Remaining
None of the brief. Default-flip verified (w10): ut 28/28, e104 + e010 default = race-ties arm digests, goldfish
5d33f0fcbd81094b units 1567080. t3dump confirmed 8.4 (all 11 casts tie exactly at 3 turns; Steam Vents pair is first
in canonical order). Open for the USER (audit 8.5): multi-determinisation window scoring (K x CPU); the opponent's
forecast turn not cycling through the Cyclone. No running jobs.

---

# Duel FoV windows: handoff (2026-12-05 ~19:45 UTC, agent 3)

Worktree `.claude/worktrees/duel-fov`, branch `wip/duel-fov` (own branch: push directly, no push queue, NEVER push
phase-1-2-deck-analyzer). Parent session 9343bb0f. Scratch: `build/scratch/duel-fov/w8/`.

## Done
* Rebased onto origin/wip/duel-s1 (e11b46567; 53655a951 dropped as patch-equal to 4a91dc8d3): 445beb86f (audit),
  502f8efde (windows), FovForecast uses PrepareForecastThread + model budget. Ut 28/28; goldfish 5d33f0fcbd81094b
  units 1567080 = base (frozen 1d0cbc749c9f binary, `gf_s1base`) = rebased (`gf_w8r`).
* b79751ae7 (pushed, force-with-lease): whole-position scorer (both sides forward, SearchPitch's evaluation, pitch
  memo), sound BoardsEqual identity fold, FovForecastMs pricing. Ut 28/28. CI run 47560423208.
* Doc section 7.1-7.3 drafted in docs/design/duel-fov-audit.md (uncommitted until the A/B lands); 7.4 (A/B) to write.

## Probe numbers (b100, `w8/probe_r` before, `w8/probe_b` after)
* before: critter e161 4 windows 18 ms total; mill e010 1 window 115 s (cast Island+Ruin Crab, pitched FoV).
* unpriced whole-position (`probe_a`): critter windows 0.8-43 s (EE forecast turns ~5 s); mill 35 s / 30 s.
* priced (`probe_b`): critter 1.2 / 0.4 / 14 s (1 fold), cast Heliod at declare attackers; mill 14 s (10 s = the
  pitch search at EE's own budget) / 7.7 s, passes at declare attackers, casts Island+Island at the end step.

## Running (all lane, 2 slots)
* `w8/base_chain.sh` -> `ab8_base` (s1base binary, b100 manifest `w8/ab8_manifest.json`), then `w8/old_chain.sh`
  -> `ab8_old` (w8r = rebased old scorer), DONE marker `w8/old_chain.DONE`.
* `w8/new_chain.sh` -> `gf_w8b` + `ab8_new` (w8b = b79751ae7), DONE marker `w8/new_chain.DONE`.
* Compare: `python3 build/scratch/duel-fov/tools/ab_compare2.py build/scratch/duel-fov/ab8_base build/scratch/duel-fov/ab8_new`
  (and ab8_old vs ab8_new for CPU per window before/after).

## Remaining
None of the brief. Section 7.4 / 7.5 written (34794ed08). Open USER questions: audit doc 7.5. No running jobs.
