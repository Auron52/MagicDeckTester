# Duel S1: implementation plan (sorcery-speed mirrored duel)

Status: IN PROGRESS (2026-12-04). Branch `wip/duel-s1` (off `feature/control-mode` at `4ffc3f4f8`), worktree
`.claude/worktrees/duel`. Spec: `docs/design/true-1v1-scoping.md` (branch `wip/true-1v1-scoping`, commit 521a731e5),
sections 2.3-2.7. This file turns its S1 row into files, classes, the driver loop, the channel and the manifest form,
and records every default taken while building it.

The USER, 2026-12-04, verbatim:

> "Please try your best to come up with good defaults. I'm not so set on any particular idea at this time. I'm
> treating this more as a prototype with the goal being to model the advantage in real play. Unfortunately you are
> absolutely right that control cards on the gauntlet decks side are undermodeled and this itself might be an issue.
> Possible true 1v1 will be the only real option and we may need to build it sooner rather than later even just to
> determine that."

## 1. Shape (what S1 is)

Two decks, A and B. Each keeps its OWN `GameState` in which it is player 0, played by its own `AIEngine` +
`GameEngine` exactly as in a goldfish game. In each state, player 1 is the other deck: its public permanents appear
as controller-1 PROJECTIONS and its life total is player 1's life. Nothing else of the other side is visible (no hand,
no library: hidden zones stay hidden by construction). The ~2,600 `active_player_index == 0` sites do not change.

One ROUND = A's turn then B's turn (A is the side on the play). Each turn is the engine's ordinary `RunTurn` in the
active side's state (untap, upkeep, draw, main 1, combat, main 2, end, cleanup, then the passive opponent's notional
turn, which is inert in a duel: see 3.3). Between turns the CHANNEL moves effects across.

## 2. Files and classes

| file | what |
|---|---|
| `src/duel/DuelChannel.h/.cpp` | `duel::PublicView` (snapshot of a side's public state), `duel::Project` (write a view into the other state as controller-1 projections), `duel::Diff` (what the active side did to the foreign part of its state, as `duel::Msg`s), `duel::Apply` (apply messages in the owner's state through `ctrlinject::ApplyOwnerOp`), `duel::RaceLeaf` and `duel::ScoreBlocks` (the defender's searched block declaration). Pure functions of states: unit-tested directly. |
| `src/duel/DuelRunner.h/.cpp` | `duel::SideConfig` / `duel::DuelConfig` / `duel::DuelResult`; `duel::RunDuel` (the driver loop). Each side runs on its OWN helper thread (`SideThread`), see 3.1. |
| `src/ai/Blocking.h/.cpp` | `ctrlblock::SetDuelBlockHook` + `ctrlblock::DuelForceScope`: in the duel's REAL state only, the defender's declaration comes from the hook. A null thread-local pointer compare everywhere else. |
| `src/core/GameEngine.h/.cpp` | `GameEngine::BeginDuelGame` (mulligan + opening-hand log + max_turns) and `GameEngine::RunDuelTurn` (one `RunTurn`); the `DuelForceScope` at the real combat's `ResolveCombatDamage`. Unused by goldfish. |
| `src/core/ControlInject.h/.cpp` | `ctrlinject::ApplyOwnerOp(GameState&, OwnerOp, numbers)`: the existing destroy / exile / bounce / tap appliers (`DoDestroy`, `ResolveCastTriggerTargets`, `ReturnPermanentToOwnersHand`) exposed for the channel. Not reached by goldfish or control replays. |
| `src/runner/BatchRunner.cpp` | the `"duel"` job block (3.6): parsed into `Job::duel`, run in place of `RunGame`. |
| `test/unit/test_duel.cpp` | channel ops, projections, combat between mirrored states, a full duel's determinism. |

## 3. Design decisions, concretely

### 3.1 Threads (isolation of thread-local state)
The engine keeps ~1,360 `thread_local`s (search caches, epochs, per-game counters, the per-job arms). A batch worker
switches deck only BETWEEN games; a duel would switch every half-turn on one thread, and any thread-local cache keyed
by something deck-local (card numbers, the turn) could leak across decks. So each side gets its OWN helper thread for
the whole duel: every engine call on a side's state (setup, mulligan, turns, applying messages, snapshots) runs on
that side's thread. The batch worker thread only orchestrates and blocks while a side runs, so a duel uses one core.
Strict hand-off (mutex + condition variable) makes it deterministic.

### 3.2 Projections (what each side's search sees)
* Before a side's turn, the other side's `PublicView` is written into its state: every permanent of the other side,
  re-created as a controller-1 permanent. Card number = `kDuelProjBase (700000) + owner's number`, so the id maps
  back exactly and never collides with deck cards (1..~75), tokens (1000+), pool cards (100000+), spawns (500000+).
* A NONLAND projection is a vanilla object with BAKED characteristics: name `"<name> (opp)"`, `def_absent = true`
  (no triggered, activated or static abilities: those run in the owner's state), types / colours / mana value
  copied, P/T = the owner's `CombatPowerOf` / `LethalToughness` (anthems and counters included), keywords and
  evasion copied from the owner's `EvasionOf` / keyword reads. So it blocks and is targeted with the right numbers.
* A LAND projection keeps its real name (as the passive opponent's lands already do), for landwalk and land targets.
* Tapped state is copied. Damage is not (it wears off at cleanup, and projections are refreshed between turns).
* Player 1's life (and poison) = the other side's.
* Cross-side static abilities (Enchanted Evening, Opalescence, anthems that read "all creatures"): NOT YET (S1
  follow-up, 6). Disclosed: under them a projection's baked type / P/T is the OWNER's view only.

### 3.3 The passive opponent is switched off in a duel state
After `SetupGame`: the pool opponent's library and hand are cleared, `opponent_library_dealt = false`,
`opponent_plays_lands = false`, no spawns (`PopulateOpponentSpawns` is not called). Its notional turn in `RunTurn` is
then inert. `own_death_live = true` so the executor and search see their own death (a side can now die).
`proven_no_win` is reset after every half-turn: a goldfish proof was made against a passive opponent.

### 3.4 The channel (two-way, diff based)
After a side's turn, the foreign part of its state is compared with the projection it was given:
| observed in the active side's state | message | applied in the owner's state as |
|---|---|---|
| player 1's life went down / up | `Life{delta}` | `players[0].life += delta` (damage and gain) |
| player 1's poison went up | `Poison{n}` | `players[0].poison += n` |
| a projection left the battlefield, found in player 1's graveyard | `Destroy{number}` | `ApplyOwnerOp(Destroy)` (indestructible / umbra respected; dies triggers fire there) |
| ... found in exile | `Exile{number}` | `ApplyOwnerOp(Exile)` |
| ... found in player 1's hand | `Bounce{number}` | `ApplyOwnerOp(Bounce)` |
| ... gone without a trace (a token) | `Destroy{number}` | as above (a token ceases to exist) |
| a projection became tapped | `Tap{number}` | `ApplyOwnerOp(Tap)` |
| a new controller-1 permanent (a gift: Forbidden Orchard spirit, ...) | `Gift{card}` | NOT YET: logged `unsupported` (6) |
| control changed, counters added, attachments | -- | NOT YET: logged `unsupported` (6) |
The active side's OWN life changes stay in its own state (it is authoritative for itself). Messages apply at the
start of the owner's next turn, before its untap step (sorcery speed: nothing could have responded earlier), then
the owner's search drops any committed line (`DropCommittedLineForCtrlInject`) and re-searches. Every message is
logged (`[duel-msg]`).

### 3.5 Combat
* The ATTACKER's state runs combat with `GameState::ctrl_block = Rule`: its own lookahead predicts the projected
  blockers with `ctrlblock::RulePlan` (an OPPONENT MODEL inside its lookahead, as in control mode) and its attack
  declaration keeps the standing attack exemption (the provider + `HoldBackAttacker`, unchanged from control mode).
* The DEFENDER's real declaration is SEARCHED (default 3 below): at the real combat, `DuelForceScope` asks the hook,
  which enumerates every distinct legal declaration (`ctrlblock::EnumerateDeclarations`; complete at budget 0,
  capped at `kEnumerateCap` under a finite budget, and the `RulePlan` declaration is always included), resolves the
  combat of each on a COPY of the attacker's state with the real combat code (`ResolveCombatDamage` with the plan
  forced: exact damage, deaths, lifelink, combat triggers), and scores each result with the defender's race leaf.
  The best is forced on the real combat. Ties go to the earlier candidate (no block first): deterministic.
* Deaths, life loss and lifelink then cross the channel like any other change.

### 3.6 The race leaf (the defender's score of a combat result)
Lexicographic, from the defender's side, on the state after combat (the defender moves next):
1. dead now: worst;
2. RACE: my clock `tMe` against theirs `tOpp`, both CHUMP-AWARE (fixed 2026-12-04, third agent): each turn the
   defending side of a race puts one creature in front of the biggest attacker it can legally block (fliers only by
   flying / reach); a blocker that survives that attacker stays, one that does not is used up. All creatures count
   as attackers (all untap). I win the race iff `tMe <= tOpp` (I attack first). A won race beats a lost one;
3. within a won race, a faster `tMe`, then a slower `tOpp`; within a lost race, a slower `tOpp`, then a faster `tMe`;
4. then the BOARD ((power + toughness) of mine - theirs), then life (mine - theirs).
   The first slice used a plain power race (`ceil(life / power)`) and `life + board` as one material number. It made
   a chump look free: at 20 life a 1/1 in front of a 5/5 "slowed their clock" from 3 turns to 4, while keeping the
   1/1 to chump later is worth exactly the same turn. The unit test "no chump at 20" caught it.
This is a LEAF evaluator, not a pick: every declaration is enumerated and resolved, and the leaf only scores
results (the no-greedy rule allows heuristics beyond the horizon). S1 follow-up (6): the leaf becomes the spec's
"opponent clock from its value sidecar on one seeded determinisation", and the declaration score a depth-1 search of
the defender's next turn.

### 3.7 Batch manifest (pooled under `mtg --batch`)
A duel is an ordinary job (side A = the job's own `deck` / `profile` / `depth` / `budget_ms` / `seed`) with a
`"duel"` block for side B:
```json
{"name": "duel_ee_stompy", "deck": "decks/Enchanted Evening/Enchanted Evening.txt", "games": 100, "seed": 7000,
 "depth": 3, "budget_ms": 10, "max_turns": 15,
 "duel": {"deck": "decks/Stompy Surprise/Stompy Surprise.txt", "seed": 9001, "depth": 3, "budget_ms": 10,
          "blocks": "searched", "channel": "full"}}
```
* Game i: A shuffles on `seed + i`, B on `duel.seed + i` (the pairing contract of the spec's section 3.1: each side's
  library and keeps are exactly its control-mode game's). A's on-the-play comes from its seed parity as in every
  goldfish game; B is forced to the OPPOSITE (the spec's parity rule). A pairing with matching parities is still run
  (B is forced) and flagged `parity=forced` in the `[duel]` line.
* `blocks`: `searched` (default), `rule` (the defender declares `RulePlan`: an A/B arm only, it is a greedy site),
  `none` (no blocks: the spec's arm A, "one-way").
* `channel`: `full` (default) or `damage` (only life crosses: the spec's projection-identity gate and arm A).
  `a_blocks` / `b_blocks` / `a_channel` / `b_channel` set one side (the side that DEFENDS with those blocks / whose
  effects cross with that channel).
* `a_life` / `b_life`: `real` (default) or `taken`: ONE-WAY LIFE. The other side sees this side's life as its
  starting life minus the damage it was dealt across the channel, and this side loses only to that (or to drawing
  from an empty library). Its own lifegain and life payments never reach the race: control mode's passive opponent.
* When a side's blocks are `none`, the attacker's state runs with `ctrl_block = 0`: its lookahead no longer predicts
  blockers (RulePlan) that will never come, exactly as in its goldfish game.
* `game_index` (B, optional): B's own game index for `SetupGame` (default: A's). `depth` / `budget_ms` (B): resolved
  from B's OWN profile like A's (omitted -> B's value_play), and `ignore_play_profile` is honoured.
* Each `[duel]` line also carries `a_cpu_ms` / `b_cpu_ms` (each side thread's CPU); the job's `cpu=` includes them.
* `profile` (optional in both): the deck's shipped profile, so each deck uses its own keep table (default 6).
* Result: `win_turns[i]` = A's winning ROUND, or -1 (B won, or unresolved at `max_turns`). Per game one stderr line
  `[duel] job= gi= a_seed= b_seed= a_play= winner=A|B|none round= a_life= b_life= a_digest= b_digest= msgs=` carries
  everything else. One pooled batch over every arm and deck (the "waves are a loop" rule); the heartbeat and the
  `SLOW-GAME` lines work unchanged.

## 4. Defaults taken (each can be overridden)
1. Blocks are SEARCHED by the defender (enumerate, resolve, score). The alternative, making `RulePlan` a standing
   exemption, ADDS a greedy site and is the USER's decision (open question Q1 of the scoping doc).
2. Each side sees its own library order (the repo's accepted clairvoyance) and never the opponent's hidden zones:
   structural, since they are not in its state.
3. The race leaf above for the block score in the first slice; the sidecar-based opponent clock on one seeded guess of
   its hidden hand comes next (6). Disclosed: a board-power race ignores burn, lifegain engines and evasion through
   blockers.
4. Each deck uses its shipped keep table (its `profile`); EE uses its default route.
5. Each side's own search is unchanged (turns-to-win against a passive opponent with projected blockers). The race
   objective for the side's whole search is S1 follow-up work (6).
6. Projections have no abilities (3.2); cross-side statics are a whitelist still to build.
7. A duel unresolved at `max_turns` (15) is "not won" for A, reported as `winner=none`.

## 5. Gates
* Goldfish byte-identical: the duel code is reached only through a `"duel"` job. Checked with the unit tests and a
  pooled goldfish identity batch (several decks, a few dozen games) on this binary vs the `feature/control-mode`
  binary: identical win turns and digests.
* Unit tests: every channel op, the projection round trip, searched blocks against hand-built boards, a full duel run
  twice with identical output (determinism).

## 6. S1 work remaining after the first slice (in order)
1. The sidecar race leaf (spec 2.4): the opponent's clock from its value sidecar (or horizon rollout) on one seeded
   determinisation of its hidden zones, and a race-aware objective for each side's own search (survive, then win).
2. Channel: counters, control change, gifts (`Gift`), discard / mill (needs the hidden-zone counts as placeholder
   cards), sacrifice-by-owner-choice effects (edicts).
3. Cross-side statics whitelist (per-deck grep of the 13 experiment decks): EE, Opalescence, Sterling Grove; anthems
   / taxes that read opponents' creatures.
4. Duel-mode switches for passive-opponent folds (`DamageReflection` life fold, `Dominance.h` opponent-board folds,
   the provider "opponent creatures never block / worth 0" premises): audit + a projection-identity test.
5. The projection-identity gate: with `channel: damage`, a duel reproduces each side's control-mode game.
6. A driver + scorer (`scripts/duel_compare.py`): pairs from the control-mode cache, win share per deck, paired test.
