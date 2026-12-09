# WP10b handoff (Enchanted Evening's duel response menu, R2-13)

Agent for parent session 9343bb0f, 2026-12-08 ~23:30 UTC. I stopped at the parent's request at about 322K context.
Worktree `.claude/worktrees/duel-wp10b`, branch `wip/duel-wp10b`, based on wip/duel-wp10a 92b0f2127. **Not pushed.**
Scratch: `build/scratch/duel/wp10b/`.

## 1. Done (commits on wip/duel-wp10b)

* `f22efeff8`: the EE menu (`src/ai/duel/EnchantedEveningDuel.{h,cpp}`) plus the driver changes in `src/duel/DuelRunner.cpp`.
* `2aaf08d2d`: unit tests `test/unit/test_duel_wp10b.cpp` (7 cases), registered in CMakeLists.txt.
* `811c0251e`: the blink unit checks that the returned projection keeps its P/T (3/3 Presence).
* (this handoff commit)

A syntax-only compile passed for all three TUs (`build/scratch/duel/wp10b/syncheck.py <files>`, run in the lane).
**There is no full build yet, and no units, identity, A/B, READY, push or doc note.**

## 2. EE menu: implemented (EnchantedEveningDuel.cpp, "WP10b" block comment)

The menu restricts and orders only. The driver searches `{pass} + menu`; pass is always offered and wins ties.

`DuelResponseWindows`:
* AfterCast and AfterBlockers, when we have a Parallax Wave with counters or a Sterling Grove.
* AfterAttackers, when we have a Wave with counters.

AfterCast, by spell shape:
1. **The spell targets only our permanents.** The Wave exiles every target, so the spell has no legal target and goes
   to the graveyard (`Counter::Graveyard`). Two forms are offered:
   * exile only, with the cards linked to the Wave;
   * BLINK: the Wave then exiles itself, so everything returns at once and the Wave comes back with 5 counters.

   Grove shroud enablers (`WaveSelfTargetEnablers`) are exiled first. If the Grove is a target, a sacrifice is also
   offered: one option per tutor candidate (`RankedTutorCandidates`, USER rulings 15/16 prune). The Grove's {1} lands
   come from `GrovePayLands`, which uses LiveCanPay's view.
2. **The spell targets only the active side's creatures** (a pump or an Aura). The Wave exiles them, with the
   Graveyard route. On Y's side the counters are decremented and each card is parked linked (`ParkLinked`), as the
   combat Wave does.
3. **The spell has no target and is a sweeper** (`MassThreat` from the card params: damage_all_creatures,
   x_damage_each_creature_and_player, damage_opp_creatures_mv_cast, destroy_all_enchantments). The Wave saves only
   the threatened permanents, most valuable first (`DefenderPermanentValue`), as many as the counters cover. A
   threatened Grove can be sacrificed alone, or sacrificed with the Wave saving the rest.

Spells whose targets the response would make only partly illegal are skipped. The reason: the engine's targets are
battlefield indices, and an exile shifts them.

AfterBlockers: our blockers that the attacker would kill (power against lethal toughness, or deathtouch) are exiled by
the Wave, and the attacker stays blocked. A threatened blocking Grove can be sacrificed. No blink is offered here,
because the damage code re-finds blockers by card number.

AfterAttackers: up to 3 non-attacking lords whose removal changes an attacker's power or toughness. The Wave exiles
them before blocks.

Driver (DuelRunner.cpp):
* `owner_ops_at`: ApplyResponses runs the owner ops interleaved with the combat Wave's `wave_ex` in the real order.
* The Wave sync: `gw_synced` / `gw_mark`, `WaveLeft`, `LiveWavesR`, `SyncWaveProjections`.
  * The first searched generic window writes the live counts onto Y's Wave projections.
  * `LiveWavesR` is then used in CombatResponse, the Annihilator hook, and GenericWindow's after-attackers
    continuation. `RespLeafWaves` reads the synced count too.
  * Until a sync happens, every count is computed exactly as before (identity).
* FovForecast's pay copy carries `owner_ops_at`.

## 3. Not done or out of scope (state these in the report, with the defaults taken)

* **Responding to an ETB trigger** (Shriekmaw, Fury, Acidic Slime, Foundation Breaker) or **an activation**
  (Pyrohemia, firebreathing): there is no window for these. WP10a opens only five sites. A trigger window would be
  shared infrastructure. Default: not done; raise as a question.
* **Mana dorks**: no option to Wave an opposing mana creature. There is no useful window (it would need the upkeep),
  and USER ruling 17 rules out spending counters on opponent creatures outside the loop. Default: not offered.
* **Force of Vigor**: the end-step pitch and the declare-attackers and cycle casts already exist (the Force windows,
  `EndStepResponse`). WP10b adds nothing for FoV. Default: nothing more.
* **Blink after blockers**: not offered (see the AfterBlockers note in section 2).
* WP9b (wip/duel-wp9b, WaveLoopNeed) is NOT touched.
* `test_duel_wp10a`'s "menus empty by default" case uses EE on an empty state. It should still pass, since the mask is
  0 and the menu is empty there.

## 4. Running jobs

* **UPDATE 2026-12-09:** the build FINISHED cleanly (`build1.log`: `[505/505] ... >>> done`, 0 errors) at 811c0251e (same src as the handoff commit). Nothing of mine is running. Start at step 1's freeze copy, then step 2 (units).

* **Build, queued.** `flock BOX.lock env -C <wt> ./build.sh release -- --target mtg mtg-test`.
  * PID **2444703**; log `build/scratch/duel/wp10b/build1.log`.
  * It waits on BOX.lock behind the wp9b A/B (`build/scratch/duel/wp9b/ab_sweepties`: 500/900 at 23:25 UTC; marker
    DONE or STOPPED in that directory).
  * Do not cancel it.
  * Background waiters from this agent (`kill -0` loops) die with it. A new agent must arm its own:
    `while kill -0 2444703; do sleep 30; done`.

## 5. Remaining, in order

1. **When the build is done** (`>>> done` in build1.log): copy `build/Release/mtg` and `mtg-test` (the worktree's
   `build/` symlink points into `build/wt/duel-wp10b`) to `build/scratch/duel/wp10b/bin/`.
   * If the compile fails: fix it, then rebuild in the lane:
     `bash scripts/box_lane.sh --slots 2 -- env -C <wt> ./build.sh release -- --target mtg mtg-test`.
2. **Units.** First `-tc="Duel WP10b*"`, then the full run, both via
   `bash scripts/box_lane.sh --slots 2 -- env -C <wt> build/scratch/.../bin/mtg-test`. Expect 4598 + 7 cases.
   Cases most likely to need fixing:
   * The Grove test reads `library.RawAt(0)` as the top card, and expects the tutor to put "Enchanted Evening" there.
   * The lord test expects exactly 1 option (Lord of Atlantis pumping Silvergill Adept).
   * The Pyroclasm test expects the label "Parallax Wave exiles Sterling Grove, Exploration". The enabler comes
     first, then Exploration.
   * The blink test expects the returned projection to keep toughness 3.
3. **Identity, goldfish and control** (23 jobs): `wp9/identity/manifest.json` with
   `--cards-json build/scratch/duel/base9/cards.json`. Compare the `.wins` against `wp9/identity/new`; they must be
   byte-identical. Copy the pattern from `wp10a/ident.sh` part A. Run under BOX.lock.
4. **Duel A/B.** `bash build/scratch/duel/wp10b/ab.sh new build/scratch/duel/wp10b/bin/mtg`; it is written already.
   * It runs the 900 W9__ jobs under BOX.lock and writes `ab_new/paired_vs_wp9.txt` with
     `build/scratch/duel/wp1/pair_se.py`.
   * The old arm is `wp9/ab/new`: WP10a's default duels are byte-identical to it.
   * EE CPU cost = sum of `a_cpu_ms` new / old, from the `[duel]` lines.
5. **Attribution.** Replay the flips with the duel log on. Pattern: `wp9/replay/{mkmanifest.py,run.sh,attribute.py}`,
   with old = the WP10a binary `wp10a/bin/mtg` and new = the wp10b binary. The `window <name>: <label>` lines show
   which menu item was taken. If the A/B measures down, root-cause the losses; do not just disable.
6. **READY.** `build/scratch/duel/wp10b/READY.txt` in WP10a's format: binary, sha256, commit, src_tree
   (`git rev-parse HEAD:src`), cards, manifest, workdir, units, identity.
7. **Push and doc note.** `git -C <wt> push -u origin wip/duel-wp10b` (own branch ONLY). Add a doc note on the WP10 row
   of `docs/design/duel-audit-round2.md` (10b DONE + numbers), commit and push.
8. **Final report.**
   * Per-deck table with se, gains/losses, attribution, EE CPU.
   * Commits, the READY path, open questions (section 3).
   * Always state: EE's goal is >50% overall, ~60% vs creature decks; the opponents have keep tables and EE has none.

## 6. USER rulings that bind (verbatim)

* USER ruling 7: Parallax Wave + Opalescence at the OPPONENT's end step (deck default). Original: *"The default for
  Parallax Wave and Opalescence in this deck should be to exile all opponent creatures. Then when Enchanted Evening
  drops all of the opponent permanents are creatures. This means that they should all be exiled."*
* USER ruling 17 (2026-11-25): *"No, we don't want to spend them until the combo is active again."* (No loop means the
  sweep spends no counters.)
* Q2 (2026-12-06): *"I'm not sure what this means, but if you have an instant speed sweep then sure. If it is Sorcery
  speed you cast it in your main phase."*
* A17: *"We can leave it as-is for now. Potential prune in the future, but it is fine for now."* (FoV pitch priced in
  the window.)
* A4: *"Yes, they should both act as duel decks, which means that technically Mill should be able to counterspell or
  kill things. We should work to make that work well."*
* Rulings 15/16: the Grove/tutor prune (`MTG_EE_USER_PRUNE`, default ON). The Grove response reuses it through
  `RankedTutorCandidates`.
* CLAUDE.md:
  * NO GREEDY: *"Only heuristics in the provider are allowed to interfere with the search and there just to prune
    options."*
  * DO NOTHING MORE: *"it must always be able to do nothing to end the phase."*
  * Completeness: *"everything should be findable at unlimited or large budgets."*
* Anchor: EE's goal is >50% overall, ~60% vs creature decks; the opponents have keep tables and EE has none.
* Branch rules:
  * Push only wip/duel-wp10b; never phase-1-2-deck-analyzer, main or feature/control-mode.
  * Rebase only.
  * No timeouts, no `pgrep -f`, no `cd X &&`.
  * One big job under BOX.lock; small jobs in `scripts/box_lane.sh --slots 2`.

## 7. Measurements

None yet.
