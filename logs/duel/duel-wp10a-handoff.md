# WP10a handoff (duel generalised non-active-side windows, infrastructure only)

Agent for parent session 9343bb0f, 2026-12-08 ~18:30 UTC. Handed off at ~347K context, at the coordinator's request.
Worktree `.claude/worktrees/duel-wp10a`, branch `wip/duel-wp10a`. It was created from local `wip/duel-wp9` 003f7a3e4,
which is WP9 WIP on top of wip/duel-cand10 5fa2a0456. **Not pushed yet.** Scratch: `build/scratch/duel/wp10a/`.

Scope: 10a ONLY. The menus are empty by default, so every duel must stay byte-identical to the WP9 binary. Any
difference is a defect to explain. 10b (EE's menu), 10c (opponents' menus) and 10d (counters) fill the menus later.

## 1. State

Commit **`fd67d6be8`** "WP10a WIP: ..." holds all the code and the units. A syntax-only compile of every touched TU
passed (`build/scratch/duel/wp10a/syncheck.out`). There is no full build yet, and no units, identity or push.

Files in the commit:

* `src/core/DuelResponseHooks.h`: `duelhook::Window`, `WindowSite`, `WindowFn`, `t_window`, `RefindAttackers`.
* `src/core/GameEngine.{h,cpp}`: four of the window sites, plus a public `ResolveStackForDuelWindow`.
* `src/ai/Combat.cpp`: the after-blockers site (`AfterBlockersWindow`). `InitBlocks` now tolerates a declared blocker
  that has gone. Rampage is skipped on a declared forced plan.
* `src/ai/Blocking.{h,cpp}`: `ctrlblock::ForceDeclaredPlan` / `ForcedPlanDeclared`. They force a declaration that was
  already made, without re-checking its legality.
* `src/core/ControlInject.{h,cpp}`: `ctrlinject::MoveCounteredSpell`, factored out of `OnSpellResolving`. It is a pure
  refactor, shared with the after-cast window.
* `src/ai/duel/DuelResponse.h` (new): `duelresp::Option`, `MenuCtx`, `CounterCtx`, `Responder`.
* `src/ai/duel/DuelBase.h`: `DuelBase<Base> : public Base, public duelresp::Responder`. Every duel provider therefore
  carries the empty menus.
* `src/duel/DuelChannel.{h,cpp}`:
  * `ResolveRestOfCombat`: `SearchFovCombat`'s continuation, extracted with no behaviour change.
  * `ResolveDeclaredCombat`.
  * `SearchResponse` and `RespSearchResult`.
* `src/duel/DuelRunner.cpp`:
  * new `RespCtx` fields;
  * `GenericWindow`;
  * `ApplyResponses` runs `owner_ops`;
  * `FovForecast` takes the owner ops plus `resolve_stack_first`;
  * turn-loop install and uninstall of the hook;
  * the `MTG_DUEL_WINDOW_PROBE` diagnostic.
* `test/unit/test_duel_wp10a.cpp` (new; registered in `CMakeLists.txt`): 8 test cases (see section 3, step 2).

## 2. Design

### 2.1 Window sites

The engine opens a window by calling `duelhook::t_window(state, site)`. The hook is null everywhere except on a duel
side's thread during its real turn, and only while the responder named at least one window. A `true` return means the
active state changed. The executor then drops its committed line (`DropCommittedLineForCtrlInject`).

| Window | File, function | Where |
|---|---|---|
| `BeginCombat` | `core/GameEngine.cpp`, `GameEngine::CombatPhase` | after `FireXenagosCombat`, before `DeclareAttackers` (CR 507) |
| `AfterAttackers` | `core/GameEngine.cpp`, the combat tail of `CombatPhase` | before the existing `t_combat_response` (Wave/FoV) window. After a change the engine re-finds the attackers by number (`RefindAttackers`) |
| `AfterBlockers` | `ai/Combat.cpp`, `ResolveCombatDamage` → static `AfterBlockersWindow` | after `InitBlocks` and rampage, before damage (CR 509.6). After a change: attackers re-found; the BlockCtx is rebuilt; the row of an attacker that left is dropped; a blocker that left stays in its row, so its attacker remains blocked (CR 509.1h / 506.4). The parameter was renamed `atk_idx_in`, with `atk_idx` an alias to the re-found list |
| `EndStep` | `core/GameEngine.cpp`, `RunTurnFrom` | after `EndStep` and the existing `t_end_step_response`, before cleanup |
| `AfterCast` | `core/GameEngine.cpp`, `GameEngine::ResolveStack` | for each popped Spell entry that is not a copy and is controlled by the active player, before the ctrlinject check (CR 117.4). If `site.countered` is set, the window has already moved the card and the entry is skipped (`continue`) |

`WindowSite` gives the window read-only fields plus one output:

* inputs: `window`, `atk_idx` (const pointer), `declared_n`, `exalted_bonus`, `blocks` (const pointer to rows of
  blocker card numbers), `spell` (const pointer);
* output: `bool countered`.

### 2.2 How the menus plug in

`duelresp::Responder` is in `src/ai/duel/DuelResponse.h`. `DuelBase` inherits it. The driver reaches it with
`dynamic_cast<const duelresp::Responder*>(cfg->provider)`. All defaults are empty or 0:

* `unsigned DuelResponseWindows(const GameState& own) const`: a `WindowBit` mask, read on Y's thread before X's turn.
  0 means the hook is not installed.
* `void DuelResponseMenu(const MenuCtx&, std::vector<Option>&) const`: Y's legal actions at one window. "Pass" is not
  listed; the driver always adds it.
* `void DuelCounterMenu(const CounterCtx&, std::vector<Option>&) const`: X's answers to one of Y's actions. Again
  "pass" is not listed. Only one level deep.

`Option` fields:

* `label`.
* `pay_active(GameState& active)`: the cast's effects in X's state.
* `resolve(GameState& active)`: the effect, skipped if countered.
* `pay(GameState& owner)`: Y's own state. It runs after the turn via `ApplyResponses` / `RespCtx::owner_ops`, and on
  the scorer's copy via `probe_owner_ops`.
* `Counter counter`: AfterCast only; one of `{None, Graveyard, Hand, LibraryTop}`.
* `answerable`.
* `counters_answered`: X's answer counters Y's action.

The closures must be pure: they run once per scored leaf and then once for real. After applying the closures the
driver runs `SbaKillDeadCreatures`.

`MenuCtx` carries:

* `window`;
* `active`: X's real state;
* `owner`: Y's state NOW, a copy of `Y.st` with this turn's earlier responses applied through `ApplyResponses`;
* `site`.

`CounterCtx` carries `window`, `active` (X's state with Y's `pay_active` applied), `answering` and `site`.

Turn-loop wiring in DuelRunner `RunDuel`:

* On Y's thread, after `ReadResources`: set `Y.resp.y_menu`, `x_menu`, `win_mask` and `owner = &Y.st`.
* If `win_mask != 0`: make the forecast copies (`y_st`, `y_ai`, `x_ai`), set `t_resp = &Y.resp` and
  `duelhook::t_window = &GenericWindow`.
* After X's turn, clear `t_window`.
* This does NOT depend on the manifest's `respond`. With 10c the opponents' menus work without manifest changes.

### 2.3 How a searched response reaches the leaf

`GenericWindow` (DuelRunner.cpp) goes through these steps in order:

1. It checks that the state is real and that the window is in the mask, then builds Y's menu. An empty menu returns
   false at once: nothing is copied or searched.
2. For each answerable option, it builds X's answers.
3. It calls `duel::SearchResponse` (DuelChannel.cpp):
   * Candidates are pass (y=0) plus Y's options.
   * For each option y, X picks the answer that minimises Y's score, with pass as x=0.
   * Y picks the maximum.
   * Ties keep the earlier candidate, so PASS wins every tie for both sides.
   * RACE TIES (`fov_race_ties`): an option beats pass only when it improves the race keys.
   * K determinisations (`fov_k`), with common random numbers.
   * Every (y, x) leaf is scored; nothing is removed.
4. For each leaf, `apply_pair` runs in this order:
   * Y `pay_active`;
   * X `pay_active` and `resolve` (LIFO);
   * Y `resolve`, unless X countered it;
   * `SbaKillDeadCreatures`;
   * for an AfterCast counter, `MoveCounteredSpell`.
5. `cont` then runs the rest of the window:
   * BeginCombat: resume at `ResumeAt::Combat`. Approximation: begin-combat triggers fire again in the probe only.
   * AfterAttackers: `ResolveRestOfCombat` with Y's existing Wave / blocks decision, then Main2.
   * AfterBlockers: `ResolveDeclaredCombat`, which uses `ForceDeclaredPlan`, then Main2.
   * EndStep: `FovResumeAfter`, which gives Cleanup.
   * AfterCast: the spell is pushed back on the probe's stack (unless countered). `r.resolve_stack_first` makes
     `FovForecast` call `xe->ResolveStackForDuelWindow` before `PlayOutFrom`.
6. The leaf is scored by `FovForecast`, the Force windows' whole-position scorer. Before each score, the leaf's `pay`
   closures are put in `r.probe_owner_ops`. Seed: `FovSeed(r, s, 8+window, gw_windows)`. Price: `fc_n = leaves`.
7. The choice is applied to the real state the same way. Y's `pay` (and X's `pay`, if any) go into `r.owner_ops`, and
   `ApplyResponses` runs them in Y's state after the turn.
8. Logging: a `"window <name>: ..."` line in `r.lines` when `cfg.log` is set. The counters `gw_windows`, `gw_taken`,
   `gw_answered` and `gw_scored` are in `RespCtx`; they are not printed in `[duel-cost]`, to keep the output identical.

### 2.4 Where the forced pass option lives

* Pass is not a menu entry. It is index 0 of `SearchResponse`, for Y's choice and for X's answer, so it always exists
  and wins ties.
* Documented in `DuelResponse.h` (the header comment) and `DuelChannel.h` (the `SearchResponse` comment).
* Unit: "the generic response search -- pass is always offered and wins ties ...".

### 2.5 `MTG_DUEL_WINDOW_PROBE`

* A diagnostic read through `EnvOn("MTG_DUEL_WINDOW_PROBE")` (static const, in DuelRunner's turn loop). It is off by
  default.
* When on, `win_mask` is set to all five windows for every side whose provider is a Responder. The hook is then
  installed and every window opens, running `GenericWindow`'s open path (the `OwnerNow` copy, the menu call) with the
  deck menus, all empty in 10a.
* Why it exists: without it, an identity run only proves that an uninstalled hook is inert. With it, identity also
  proves the open-window path, the site plumbing and the extra engine copies are inert.
* After 10b/10c the flag opens windows the decks did not name. It is still only a diagnostic, never a lever.

## 3. Remaining steps, in order

1. **Build.** Queued under BOX.lock (section 4). When it finishes:
   * check `build1.log` for `>>> done`;
   * freeze the binary: `cp` the worktree's `build/Release/mtg` (a symlink into `build/wt/duel-wp10a/Release/`) to
     `build/scratch/duel/wp10a/bin/mtg`, and `mtg-test` to `bin/mtg-test`;
   * if the build failed, fix the error and rebuild in the lane:
     `bash scripts/box_lane.sh --slots 2 -- env -C .claude/worktrees/duel-wp10a ./build.sh release -- --target mtg mtg-test`.
2. **Units.** Run in the lane:
   `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 -- env -C <wt> build/Release/mtg-test`.
   * Expect the WP9 count plus 8 new cases.
   * First run `-tc="Duel WP10a*"` alone.
   * The cases to watch: the Stompy window-order test (asserts `after_atk>=1` within 4 turns, `after_blk==after_atk`,
     `begin==end==4`); after-blockers modes 0-3; after-cast `dest -1/0/1`; `SearchResponse` (scored counts 4/6/1);
     `ResolveDeclaredCombat`; the provider defaults; `RefindAttackers`.
   * If the Stompy test never attacks, raise the turn count; that is not a code defect.
3. **Identity.** `build/scratch/duel/wp10a/ident.sh` is written but has NOT been run. It needs `bin/mtg` and the WP9
   A/B's `wp9/ab/new` to be complete (that A/B holds BOX.lock now: `wp9/ab/loop.log`).
   * Launch: `nohup bash .../wp10a/ident.sh > .../wp10a/identity/ident.log 2>&1 &`.
   * Arm a waiter on `identity/ident.DONE` / `ident.STOPPED`.
   * It runs three parts:
     * **A.** Goldfish/control: the WP9 identity manifest (23 jobs) vs `wp9/identity/new` (`.wins`).
     * **B.** All 900 WP9 duels with `MTG_DUEL_WINDOW_PROBE=1` vs `wp9/ab/new`: `.wins` and the `[duel]` line result
       fields (winner, round, lives, digests, msgs, blocks, parity; units reported separately).
     * **C.** Every third duel with default settings vs `wp9/ab/new`.
   * Result: `identity/identity_result.txt`. Every compared item must be identical; explain any difference.
   * Caveat: the old arm is the WP9 binary that ran WP9's A/B (`wp9/bin/mtg`). When `build/scratch/duel/wp9/READY.txt`
     appears, compare its sha256 with that binary. If they differ (WP9 changed), rebase onto the final
     `origin/wip/duel-wp9` (BETWEEN builds only), rebuild, and recompare against results from the READY binary.
4. **READY.** Write `build/scratch/duel/wp10a/READY.txt` in the wp5d format: `binary=.../wp10a/bin/mtg`, `sha256=`,
   `commit=<hash> (wip/duel-wp10a, pushed)`, `src_tree=$(git rev-parse HEAD:src)`, `cards=`, `manifest=`, `workdir=`,
   `units=`, `identity=`.
5. **Push.** `git -C <wt> push -u origin wip/duel-wp10a`. Push ONLY that branch; never the shared or control branch.
6. **Doc note.** In `docs/design/duel-audit-round2.md`, append to the WP10 row:
   "**10a DONE** `<hash>` (infrastructure; menus empty; identity A/B/C ...)".
   * R2-13/14/15 stay open for 10b/10c/10d.
   * Commit and push.
   * Then the final report to the parent: hashes, design summary, units, identity, the READY path, open questions.

## 4. Running jobs

* **UPDATE:** the build FINISHED cleanly (`build1.log`: `[504/504] ... >>> done`, 0 errors) at the commit `fd67d6be8`. Step 1 is done except the freeze copy into `wp10a/bin/`; start at step 1's freeze, then step 2 (units).

* **Build:** queued at ~18:20 UTC as `flock BOX.lock env -C <wt> ./build.sh release -- --target mtg mtg-test`.
  * PID **2359965** (the flock).
  * Log `build/scratch/duel/wp10a/build1.log`, empty while queued.
  * Waiter: background task `bxrs4jxms` (a `kill -0` loop on that PID, then `tail build1.log`).
  * It queues behind WP9's A/B: about 265/900 duels done at 18:20, roughly 40 more minutes.
  * Do not cancel it.
* Nothing else of mine is running.

## 5. USER rulings that bind WP10 (verbatim)

* A4 (2026-12-06): "Yes, they should both act as duel decks, which means that technically Mill should be able to
  counterspell or kill things. We should work to make that work well." -> both sides duel; Mill's counters/removal must
  work well (counterspells need the response windows, WP10 a-d).
* Q2 (2026-12-06): "I'm not sure what this means, but if you have an instant speed sweep then sure. If it is Sorcery
  speed you cast it in your main phase." -> EE's sweep is Parallax Wave activations (instant speed): a searched
  sweep/hold at BOTH end steps; sorcery-speed sweepers stay main-phase only.
* A17 (FoV pitch priced in window): "We can leave it as-is for now. Potential prune in the future, but it is fine for
  now."
* A6 (duel cast orders): "Cast order is probably okay, though with counterspells we'll have to give it a double-check.
  It is trickier there just because sometimes you want to bait the counterspell. But casting cheaper stuff is somewhat
  reasonable in most of those cases and our orders tend to lean that way, so it might mostly be okay. The only exception
  perhaps would be crucial cards going early when they can wait a bit."
* Q4 (iv) (Forbidden Orchard): "As a side note, we probably should fix the Forbidden Orchard timing to actually match
  the card. One reason is that a typical play when you don't need the mana is to drop it on their turn."
* CLAUDE.md, DO NOTHING MORE (USER 2026-11-22): "This needs to stop reappearing. I say every time that it must always
  be able to do nothing to end the phase."
* CLAUDE.md, NO GREEDY (USER 2026-09-30): "Only heuristics in the provider are allowed to interfere with the search and
  there just to prune options."
* CLAUDE.md, completeness (USER 2026-10-06): "everything should be findable at unlimited or large budgets."

## 6. Open questions (defaults taken; none blocks 10a)

1. **The windows do not depend on the manifest `respond` flag.** Default: windows open whenever the side's duel
   provider names them. So 10c needs no manifest edits, and `respond` keeps gating only the existing Wave/FoV windows.
2. **Lethal face damage to the active side during its own turn.** After a response the driver runs only the creature
   SBA. Default: the game loss is read at the end of the turn, as with the existing windows. Before 10c ships face
   burn on EE's turn, add an immediate own-loss check (CR 704.5a).
3. **Scorer approximations.**
   * BeginCombat replays the whole combat phase in the probe, so begin-combat triggers fire twice there.
   * AfterCast resumes the phase at its start after resolving the stack.
   * Default: accepted, as the cycle window already does this. The real game is exact.
4. **No counter war.** A counter-response is one level deep; Y does not answer X's answer. Default: one level now;
   revisit in WP10d (counters).
5. **No identity fold across leaves in `SearchResponse`.** Default: none, because closures cannot be compared. It is a
   sound collapse for later; an `Option` identity key would enable it.
6. **The active side's own proactive instant-speed actions** (as opposed to answers) are not offered. Default: out of
   scope for WP10.
7. **CPU booking.** Forecast CPU is booked through `fov_cpu_*`. The window's on-thread CPU counts as X's turn.
   Default: accepted; the `[duel-cost]` line is unchanged for identity.

## 7. CLOSED (2026-12-08 ~22:15 UTC, second agent)

* SBA check added (parent ruling on Q2): `GameOverCheck` in DuelRunner.cpp after a taken response; `duelhook::t_turn_over`
  / `TurnOver()` stops the engine at the window site and each step boundary; the driver restores X's state at that
  moment and reads `Y.resp.x_dead`. Unit "a response that deals lethal damage ends the game at once".
* The window-order unit expected 4 end steps; Stompy wins in combat on turn 4 (no end step), so it now allows that.
* Identity (pre-rebase binary fd7e9f9d..., code = WP9 003f7a3e4 + WP10a): A 23/23, B 900/900 (+ [duel] lines, units),
  C 300/300, all identical (`build/scratch/duel/wp10a/identity/identity_result.txt`).
* Rebased onto final origin/wip/duel-wp9 bceab82fb (it carries the CI teardown fix 54960d6aa as c6a292266, so no
  separate cherry-pick). Rebuilt; units 4598/4598. READY at `build/scratch/duel/wp10a/READY.txt`.
