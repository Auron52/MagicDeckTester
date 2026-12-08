# WP10c handoff (duel: opponents' response menus on EE's turn, R2-14)

Agent for parent session 9343bb0f, 2026-12-08 ~23:25 UTC. Handed off at ~320K context, at the coordinator's request.
Worktree `.claude/worktrees/duel-wp10c`, branch `wip/duel-wp10c`. It was created from wip/duel-wp10a 92b0f2127.
**Not pushed.** Scratch: `build/scratch/duel/wp10c/`.

## 1. Done

* **`1680e4062`** "WP10c WIP: opponents' response menus ..." holds all the code and units (HEAD:src `7d32a541329c9f02ae9188f99beb5f73d0016d0d`).
  Syntax-only compiles of `OpponentResponses.cpp`, `DuelRunner.cpp`, `MerfolkDuel.cpp` and `test_duel_wp10c.cpp` are clean (`syncheck*.sh`).
  There is NO full build, NO units run, NO identity check and NO A/B yet.
* The handoff file itself is committed on top. It changes nothing under `src/`.

### Files
* `src/ai/duel/OpponentResponses.{h,cpp}` (new, `namespace opresp`): `Windows(own)` and `Menu(MenuCtx, out)`, card-driven.
  The header holds the full design and the list of prunes.
* `src/ai/duel/DuelBase.h`: `DuelResponseWindows` and `DuelResponseMenu` overrides call opresp. So every duel deck gets them.
  EE's class overrides both in WP10b. In this branch EE holds none of the cards, so EE's mask is 0 and its menu is empty.
* `src/duel/DuelRunner.cpp`, minimal shared edits:
  * `RespCtx::added_perms` and `probe_added_perms`. `apply_pair` records new controller-1 projections. They are appended to
    `X.given.perms` before the turn's Diff, and to the scorer's `xg` in FovForecast. So a Vial-put blocker that dies, or a
    Soulstoke put that is sacrificed, crosses to Y.
  * `RespCtx::x_window_dmg` and `x_view_life`. This closes the WP10a one-way-life item: X's life lost to Y's resolve is booked to
    `X.dmg_in` when `life_taken_only`, and `GameOverCheck` reads `x_view_life - x_window_dmg <= 0` for such an X.
  * Per-side `gw_windows`, `gw_taken`, `gw_scored`, `gw_cpu_us`, and a stderr diagnostic line
    `[duel-gw] job= side= windows= taken= scored= cpu_ms=`. No result field changes.
* `CMakeLists.txt`: `OpponentResponses.cpp`; `test/unit/test_duel_wp10c.cpp` (10 cases: one per card and per window, plus the firebreathing case).

## 2. Menu items

**IMPLEMENTED** (pass is always offered by the driver and wins ties; the menu only lists legal actions and prunes them):
1. **Aether Vial puts** (Merfolk, Spirits, Landfall Elementals). The creature's mana value must equal the Vial's charge counters.
   * Windows: after attackers (only if X attacked); after blockers (only a lord, only if Y blocked); end step.
   * `pay` (Y's state): taps the Vial, puts the creature, and runs its enter cascade (FireEtbWatchers, FireOwnEtbTriggers,
     ETB dig, legend rule).
   * `resolve` (X's state): adds the new projection from Y's Snapshot. Existing projections whose baked characteristics
     changed (a lord's pump) are replaced, then `RefreshTypeStatics` runs.
   * Two Vials at the same charge level are folded.
   **Incandescent Soulstoke** ({1}{R}, {T}, an Elemental creature): after attackers only. The projection carries
   `sac_at_end_step`, so it is sacrificed at X's end step and the sacrifice crosses back.
2. **Instant burn**: Lightning Bolt, Helix (+3 to `players[1]` in X's state), Shard Volley (sacrifice a land, tapped first),
   Searing Blood (3 to X's face if the creature died), Fireblast (alternative cost: two Mountains, tapped first; or the mana
   cost), Needle Drop (only a target dealt damage this turn; draws a card), Skullcrack (flags plus face), Boros Charm (the
   4-to-player mode only).
   * Face damage at the end step only.
   * A creature is a target only if the damage kills it. After blockers, a blocked attacker is also a target. In combat
     windows, only attackers are targets.
   * Identical targets are folded (LegendCopiesInterchangeable).
   * `pay` runs FireOnCastTriggers in Y's state (Y's own Eidolon).
3. **Pings.** Pyrohemia: k activations, k = 1..max red mana; after blockers and at the end step. Grim Lavamancer: {R}, {T},
   exiles the two oldest graveyard cards (a fold), 2 damage to any target; in the burn windows; not while summoning-sick.
4. **Firebreathing blockers** (Scourge of Valkas, Inferno of the Star Mounts): after blockers only. A lone blocker gets exactly
   the pump count that makes it lethal to its attacker. A shared block gets every count.

**REMAINING**, not done:
* Vial and Soulstoke puts of creatures whose enter trigger acts on the other side, or that copy: Skyclave Apparition, White Orchid
  Phantom, Fury, Foundation Breaker, Phantasmal Image. They are excluded via `PutUnsupported`. Their effects would have to run in X's state.
* Searing Blaze.
* Item (5) entirely:
  * end-step tutors and digs: Crop Rotation, Worldly / Enlightened Tutor, Call of the Wild, Brainstorm, Long-Term Plans,
    Street Wraith cycling into Cyclone;
  * combat tricks: Swords to Plowshares, Invigorate, Heliod's lifelink grant, Dina's sac pump, Unexpectedly Absent (instant, R2-37).
* Boros Charm's indestructible and double-strike modes.
* Counters belong to WP10d.

Which A/B decks are touched: burn, dragons, giants, modernrwburn, onedropburn, pd, merfolk, spirits and elementals.
**Untouched** (no implemented card in the list): antilife, breaching, creature_giving, critter, cyclone, stompy. Those six must
come out **byte-identical (ident = 60, delta 0)** in the A/B; that is the sanity check.

## 3. Running jobs

* **Chain** `build/scratch/duel/wp10c/chain.sh`: nohup PID **2444623**; log `chain.log`.
  * Steps:
    1. `flock BOX.lock ./build.sh release -- --target mtg mtg-test` (log `build2.log`; flock PID 2444626);
    2. freeze `bin/mtg`, `bin/mtg-test` and `bin/commit.txt`;
    3. `touch build.DONE` (or `build.FAILED`);
    4. `ab.sh`:
       * identity A: 23 goldfish/control jobs vs `wp10a/identity/gold`, written to `ab/identity_result.txt`;
       * the 900-duel A/B into `ab/new`;
       * `wp1/pair_se.py` new vs `wp9/ab/new/batch.err`, written to `ab/paired.txt`;
       * markers `ab.DONE` / `ab.STOPPED`.
  * At handoff the build was still QUEUED behind wp9b's two 900-duel batches (PIDs 2429167, 2435980) and another queued
    flock (2444703, probably WP10b). Do not cancel the chain.
  * Note: `bin/commit.txt` may read the handoff commit. Its src tree is the same as `1680e4062`.
* The monitors and waiters in my session end with me. **Re-arm one waiter on `build.DONE|build.FAILED`, then one on `ab.DONE|ab.STOPPED`.**

## 4. Remaining steps, in order

1. **Build.** If `build.FAILED`: read `build2.log`, fix, commit, then re-run `chain.sh` (it rebuilds incrementally under BOX.lock).
2. **Units**, in the lane while the A/B runs:
   `bash scripts/box_lane.sh --slots 2 -- env -C <wt> build/scratch/... bin/mtg-test -tc="Duel WP10c*"`, then the full
   suite, run from the worktree. Expect 4598 + 11 cases.
   * Watch the older duel unit tests that assert exact duel outcomes with decks holding Bolt or Vial. Their windows are now
     live, so a changed digest there is expected. Re-derive it, and say so; do not hide it.
   * If any WP10c unit fails, the fix changes src: rebuild and re-run the A/B.
3. **Identity A** (`ab/identity_result.txt`): must be 23/23 identical.
4. **A/B** (`ab/paired.txt`).
   * The six untouched decks must be identical.
   * Per deck: delta and se, gains and losses.
   * CPU per side: the `[duel-gw]` lines in `ab/new/batch.err` (cpu_ms is the responder's window-forecast CPU), and
     `a_cpu_ms` / `b_cpu_ms` on the `[duel]` lines vs `wp9/ab/new/batch.err`.
5. **Attribution.** Run `python3 replay/mkmanifest.py`, then `bash replay/replay.sh` (flipped jobs, duel log on; old = the
   WP10a binary, new = WP10c, under BOX.lock), then `python3 replay/attribute.py`. That lists, per flip, the opponent's
   taken windows (`[duel-resp] ... window <w>: <action>`) and the first differing round. Check that each taken action is
   legal and sensible.
6. **READY.** Write `build/scratch/duel/wp10c/READY.txt` mirroring `wp10a/READY.txt`:
   `binary=.../wp10c/bin/mtg`, `sha256=`, `commit=`, `src_tree=`, `cards=`, `manifest=`, `workdir=`, `units=`, `identity=`.
7. **Push** `git -C <wt> push -u origin wip/duel-wp10c`. Only that branch: never phase-1-2-deck-analyzer, main, or
   feature/control-mode.
8. **Doc note** on the WP10 row of `docs/design/duel-audit-round2.md` (line ~413): "10c DONE <hash>", listing the items
   implemented, what remains (section 2), the A/B numbers, and the one-way-life fix. Commit and push.
9. **Report.**
   * The per-deck table with se, gains/losses and attribution; the commits; the READY path; what is left of R2-14; open
     questions with their defaults.
   * Always state: EE's goal is >50% overall and ~60% vs creature decks; the opponents have keep tables and EE has none.
   * Expect EE to lose ground; that is correctness.

## 5. Design notes and open questions (defaults taken)

1. **End-step order.** Y's in-engine end-step window runs before X's own-end sweep, which WP9 runs in the driver after the turn.
   This is rules-correct: after Y's put resolves, the active player gets priority again and may still sweep (CR 117.3b). So
   "deploy after EE's sweep" is not a guarantee in the real game either. Default: keep the order. The window's scorer
   (FovForecast) does not model X's own-end sweep.
2. **The menu's simulation of `pay` runs on X's thread** (to learn taps and the new projection). Y's state carries its own
   provider (`m_provider`), so provider-dependent choices match. Thread-local scripted pins are not active at the combat and
   end-step windows; puts are not offered at after-cast.
3. **Burn at creatures is pruned to lethal targets** (or blocked attackers after blockers), and face burn to the end step.
   These are provider restrictions, documented in the header. Default ON.
4. **Lavamancer exiles the oldest two graveyard cards.** This is a fold: 1 Drop Burn reads only the graveyard count.
5. **ETB choices in Y's own state on a put** (Flamekin Harbinger's tutor, Metallic Mimic's type) take the engine's unpinned
   default. This is the same path the existing Vial executor takes without a pin. Flag it if the no-greedy review objects.

## 6. USER rulings that bind WP10 (verbatim, from the WP10a handoff)

* A4 (2026-12-06): "Yes, they should both act as duel decks, which means that technically Mill should be able to counterspell
  or kill things. We should work to make that work well."
* Q2 (2026-12-06): "I'm not sure what this means, but if you have an instant speed sweep then sure. If it is Sorcery speed you
  cast it in your main phase."
* A17 (FoV pitch priced in window): "We can leave it as-is for now. Potential prune in the future, but it is fine for now."
* A6 (duel cast orders): "Cast order is probably okay, though with counterspells we'll have to give it a double-check. It is
  trickier there just because sometimes you want to bait the counterspell. But casting cheaper stuff is somewhat reasonable in
  most of those cases and our orders tend to lean that way, so it might mostly be okay. The only exception perhaps would be
  crucial cards going early when they can wait a bit."
* Q4 (iv) (Forbidden Orchard): "As a side note, we probably should fix the Forbidden Orchard timing to actually match the card.
  One reason is that a typical play when you don't need the mana is to drop it on their turn."
* CLAUDE.md, DO NOTHING MORE (USER 2026-11-22): "This needs to stop reappearing. I say every time that it must always be able to
  do nothing to end the phase."
* CLAUDE.md, NO GREEDY (USER 2026-09-30): "Only heuristics in the provider are allowed to interfere with the search and there
  just to prune options."
* CLAUDE.md, completeness (USER 2026-10-06): "everything should be findable at unlimited or large budgets."
* Parent ruling on the WP10a Q2 (immediate loss): a player at 0 or less life loses at once (CR 704.5a). GameOverCheck covers a
  one-way-life X since WP10c.
