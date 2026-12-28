# Duel root key: the scored line must be the played line (duel-rootkey, 2026-12-28)

Branch `wip/duel-rootkey` (base `origin/wip/ctl-int10` d49baa564); fix commit ed0e622d9.
Validation build: local branch `wip/duel-rootkey-fh` (NOT pushed) = ed0e622d9 + the fetch-hold commit 722c8b7c4
cherry-picked (clean; the census decision exists only with the held Tarn). Burst `rootkey`: **build=0, unit 5961/5961**.
Binary `build/scratch/rootkey/bin/mtg.rk`.

**USER direction (2026-12-28, via the coordinator): "Ideally if we do some CPU work it would be on a combined branch.
(at the end)".** So no replay was run here: the two queued replay arms were cancelled before the lane admitted them.
Everything below is code reading + the existing fetch-hold trace. The replays to run on the combined branch are listed
at the end.

## The suspicion (logs/duel/duel-fetchhold.md on wip/duel-fetchhold)

Census MBurn vs Unpredictable Cyclone seed 1, round 2, Cyclone at 13 vs Burn, `MTG_DUEL_WINPROB=1` + fetch hold: the WP
plateau vote picks `{land=Scalding Tarn}` (held, no digs; 0.0067 on all 8 samples, same as the pass), but the executed
turn cycles Street Wraith twice (4 life), cracks the Tarn and cycles Cyclone. Cyclone dies a round sooner.

## Finding: CONFIRMED. The root key merges a plan with its dig twin, and the plateau vote plays a variant it did not score

Evidence (`build/scratch/fetchhold/wpon/batch.err` lines 1357-1365, fhwp binary; trace `..._gi7091_B.txt`):

1. The decision is the WP plateau path (`[nc-k] proposed=0`, then `[wp-k] ... pick=6 changed=0`): no sample's full-line
   search found a win, so `AIEngine` runs `SolveWithLookahead` on each of the K=8 samples and groups each sample's
   scored root candidates (`nck::t_wp_sink`) by `nck::RootKey`.
2. `changed=0` means the picked key equals sample 0's own answer, so the played plan is `plan0`, sample 0's committed plan.
   Its key is `land=Scalding Tarn` (no actions).
3. A plan with no recorded line takes the uncommitted executor path. There the end-of-main dig loop
   (`AIEngine::UseSurplusLandAbilities`) runs unless the plan's `dig_choice == 0`. No breakpoint re-solve happened
   before it (the plan has no actions), so the `dig_choice` it read was `plan0`'s. The loop ran (DISCARD Street Wraith x2,
   then the post-dig re-solve: the second `[wp-k]` block, Tarn already on the battlefield). So `plan0.dig_choice` was 2
   (the dig BASE: the provider's gate decides) or -1, not 0.
4. Under `MTG_DIG_SEARCHED_CHOICE` (default ON) every root plan of a deck with a dig source gets a no-dig twin (0) beside
   the base (2), with the same land and actions (`AppendDigSiblings`). `RootKey` ignored `dig_choice`, so base and twin
   are ONE key. The plateau table recorded, per sample, the key's **best** record (`if (v > cell.v)`): the twin's
   survival (0.0067 = dies one notional turn later). Sample 0's own `SolveWithLookahead` broke the equal-WpValue tie
   (same death turn on sample 0, so the same leaf `tb`) on `plan.value`, keeping the first-enumerated plan, which is the base.
   So the vote **scored the twin on every sample and played the base.** The re-solve after the digs measured 0.0042 for
   every option (survival lost).
5. A second, independent defect in the same table: when the vote CHANGES the key (`changed=1`), the played plan was
   `kplan[c]` = the FIRST sample-0 record under the key, not the record whose value was scored.

The alternative the fetch-hold doc asked to rule out (the executor reading a re-solve's `dig_choice`, `eom = rs_last`)
does not apply here: there was no re-solve before the dig loop.

### The K-vote path (wins found) has the same flaw in a milder form

`cline[c]` = the line from the first sample whose filtered search returned key c. Each sample's filtered search returns
the best variant under the key for THAT sample, so a candidate's per-sample values are a clairvoyant choice of every axis
the key omits. The played line is one sample's variant. A committed line replays its recorded digs, so the played line is
at least a scored line (on one sample), but the aggregate over-rates the candidate.

## Plan fields RootKey omitted, and which change the played line

Kept before the fix: land name, fetch target, land face, and for each action its kind, card, X, Aura/enchant target
(library cards by name), tutor target (this includes burn targets `@burn/...`), plus `legend_keep_turn`,
`upkeep_legend_keep_choice`, `upkeep_may_draw_choice`.

| class | fields | can change the played line? | fix |
|---|---|---|---|
| searched dig | `Plan::dig_choice` (2 base / 0 twin / 1 dig-while-affordable) | **yes: the census game** | added (token LAST: ` dig` / ` digaff`) |
| cast/activation axes, decided from visible info | `alt_cost`(+`alt_lifegain`), `evoke`, `emerge`, `adventure`, `bestow`, `awaken`, `kicked`/`kick_count`, `face_down`, `free_cast`, `cast_from_top`, `land_from_top`/`land_from_gy` (action and plan), `sacrifice_land`, `discard_lands`, `ability_mode`, `loyalty_ability`, `player_target`, `devour_count`, `splice_count`/`splice_pack`, `replicate_count`, `phyrexian_life`, `twobrid_colored`, `convoke_green/other`, `delve_count`, `sac_victim_id`, `sac_source_id`, `sac_count`, `soulfire_own_targets`, `draw_target`, `browbeat_flip`, `trick_redirect`, `attach_equip_id`, `chosen_float_color`, `modal` (mask + targets) | yes (e.g. Fireblast alt vs hard cast, Vines kicked or not, Skewer spectacle, a modal spell's mode) | added, each only off its default |
| plan-level root choices | `early_ondemand_crack`, `tapmode_choice`, `freshmode_choice` (payment mode; default-off axes) | yes, when the axis exists | added, only off default |
| post-reveal resolution pins | `ponder_choice`, `putback_choice`, `scry_choice`, `etbdig_choice`, `look_top_pins`, `dredge_pins`, `Action::ponder_keep`, `scry_pin`, ... | no: in the real game the blind chooser re-decides them at resolution (`blindsearch::DrawChooser/OutcomeChooser`) | correctly left out (they would split keys per sample) |
| continuation | `breakpoint_actions`, `bp_*` | no: re-solved after the draw under NC | left out (as designed) |
| later-window pins | `discard_choice`, `vial_charge_choice`, `sweep_choice`, `le_fire_choice`, `echo_choice`, combat_* / attack_* / upkeep_* / eot_* / next_* choices | **partly**: on the uncommitted path the executor installs them, but they are decided in later windows on information the root does not have, often as rank indices into a sample's own option list | left out; see open question 2 |
| metadata / derived | `value`, `land_tie_key`, `dig_group`, `bp_self`, `hand_index`, `eval`, `cost`, `ritual_float`, human_* | no | left out |

The reverse check (fields included that should not split): none found. `upkeep_may_draw_choice` is a later-window pin,
but it is decided from visible information, so it does not split by sample.

## Fix (ed0e622d9, lever `MTG_NCK_KEY_AXES`, default ON; =0 is the old key and the old table, byte-identical)

* `nck::RootKey` appends the root-axis tokens above, only off their default, so an ordinary plan's key string is unchanged.
  The dig token goes LAST, so a base's key is exactly its twin's key + ` dig`. The pure idle pass stays `<pass>` (the
  "do nothing more" candidate that the vote always adds), and its dig base becomes `<pass> dig`, a separate candidate.
* `nck::WpTable` (the plateau table, moved out of AIEngine so it can be tested): the key's played plan is the sample-0
  record that set its value. A no-dig twin that was FOLDED on a sample (DigFoldMemo: the base did not dig there, so the
  twin's line is the base's and was never recorded) takes the base's value on that sample, so a fold that only removed a
  duplicate cannot leave the twin unmeasured.
* The K-vote filter needs no change: `Admit` runs before the apply, so with a twin-only filter the base is never applied
  and the fold never declines the twin.
* Trace only: `[wp-k]     rec k=0 ... dig= grp= ...` and `[wp-k]   played dig=...` under `MTG_DUEL_WINPROB_TRACE`;
  `[nc-k]   cand ... dig=` under `MTG_NCK_TRACE`.

What it changes: duel K>1 sides only (`RootKey` runs only with an active root filter or in the WP plateau; both are duel
NC paths). Goldfish is unaffected by construction: no goldfish path evaluates `RootKey`, and the AIEngine edit is inside
the WP plateau branch. Not spot-checked, per the USER direction above. Because it changes the candidate set the vote
compares (more candidates where a dig source or another axis exists, plus duplicate scoring when a base does not dig),
**it is a play change and needs its A/B**. The pass is never removed.

Expected effect on the census decision (by reading): the keys become `land=Scalding Tarn dig` (the base: digs on every
sample, so its mean is below 0.0067), `land=Scalding Tarn` (the twin: 0.0067) and `<pass>` (0.0067). own0 is the base
key, whose mean is lower, so the "own0 keeps an equal mean" rule does not apply. The pick is the twin (first of the
equal 0.0067 keys in sample-0 order; with the develop-first order the land drop is listed before the pass). The played
plan is then the twin: the Tarn is held, nothing is cycled, and Cyclone stays at 13. This is the fetch-hold doc's fix4-like
survival (it lasted to r4) with the land on the battlefield.

## Unit tests

`test/unit/test_duel_rootkey.cpp`, 4 cases / 47 assertions:
* the dig axis splits keys, the base key = twin key + " dig", and `<pass>` vs `<pass> dig`;
* the filter admits only the twin for the twin's key;
* the other axes split keys, while post-reveal pins, the continuation and derived fields do not;
* `WpTable` plays the scored record and fills a folded twin; `WpPick` then picks the twin.

They fail with `MTG_NCK_KEY_AXES=0` (19 of 34 assertions; run standalone), so they have power. Full suite on the validation
build: 5961/5961.

## Verdict table

| game | decision | verdict |
|---|---|---|
| MBurn-Cyclone 1 (Cyclone, r2) | played: the dig base (2x Wraith + crack, 13 -> 8) although the twin (held Tarn, no digs) was what got scored | **defect confirmed** (code + existing trace); with the fix the twin is played (by reading). REPLAY OWED on the combined branch |
| the other 5 fetch-hold diverging games | not replayed (USER direction) | REPLAY OWED |

## Replays / validation to run on the combined branch (at the end)

All of these go through the lane with `--threads 2`. Template: `build/scratch/rootkey/run_arm.sh <arm> <bin> <tree> [env] -- <jobs>`.
Jobs: `CEN__MBurn__Cyclone__01 CEN__MBurn__Cyclone__00 CEN__Cyclone__MBurn__00 CEN__Cyclone__MBurn__01
CEN__Cyclone__Merfolk__01 CEN__MBurn__EE__00`.
1. `wp1_ax0`: `MTG_NCK_TRACE=1 MTG_DUEL_WINPROB_TRACE=1 MTG_DUEL_WINPROB=1 MTG_NCK_KEY_AXES=0`. Check: the census r2
   `[wp-k] played dig=2` / `rec ... dig=2` vs `dig=0` under one key.
2. `wp1_ax1`: the same without `MTG_NCK_KEY_AXES=0`. Expect: census r2 played `dig=0`, no Wraith cycles, Cyclone at 13.
3. `wp0_ax0` / `wp0_ax1`: WP off. The `[nc-k] cand ... dig=` lines show where the K vote's candidates split.
4. For every changed decision: an inference verdict (USER X-3b). Then the held-out A/B below.

## A/B (written, NOT run)

`build/scratch/bigq/jobs/2049a-rootkey_off.job.pending` and `2049b-rootkey_on.job.pending`: 120 jobs each (fetchhold_on's
manifest, names FH__ -> RK__). Both arms run `MTG_DUEL_WINPROB=1`; the off arm adds `MTG_NCK_KEY_AXES=0`. Arm dirs are
`build/scratch/bigq/rootkey_{off,on}/`, report `python3 build/scratch/bigq/rootkey_on/report.py`. **Before queuing, swap
in the combined-branch binary** (noted in the job headers).

## Open questions (defaults taken)

1. The A/B runs with WP on in both arms. Default: yes, because the plateau table is where the played and scored lines
   diverge. A WP-off pair would isolate the K-vote half (where the candidate set grows).
2. Later-window pins (the cleanup discard, the vial, the sweep, the combat / upkeep pins) still ride the played plan from
   one sample on the uncommitted path. They are often rank indices into that sample's option list, decided on information
   the root does not have. Default: not changed here; a separate check should see whether the real game re-decides them or
   applies a pin computed for another sample.
3. Within one sample, an exact tie between the dig base and its twin goes to the base (enumeration order; `plan.value` is
   equal). Under the WP value a self-inflicted life loss that does not move the death turn is invisible, so an exact tie
   at the vote (`own0` keeps an equal mean) can still play the digging base. Default: leave it as the K = 1 rule. The
   USER's "do nothing more" and basics-vs-Burn rulings may argue for a no-dig-first order on exact ties (a provider order).
