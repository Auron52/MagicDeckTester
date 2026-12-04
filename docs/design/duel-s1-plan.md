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

USER rulings, 2026-12-04 ~12:55 UTC, verbatim:

On duel blocks (scoping Q1):
> "We should probably search blocks to an extent, but heuristically prune obvious cases."

So `SearchBlocks` stays the default and `RulePlan` is NOT a standing exemption. A provider-side block-option PRUNE for
obvious cases comes later (after the shared mulligan and the race-aware lookahead): it may restrict and order the
declarations, never collapse them to one unbranched option. It is measured against unpruned `SearchBlocks` (cost, and per-game
identity on the exp2 pairs): sound => default on; lossy => numbers to the USER. AMENDED by the USER, ~13:00 UTC,
verbatim (this replaces an earlier "no block always stays an option"):
> "There are some cases where blocking is obvious and we should prune the no block case as well. That doesn't always
> need to be available. Cases that make it trickier are when you have pumps and such. In those cases no block should
> always be available, but if the opponent has none of those and the block is safe we should do it."

Design default (the coordinator's, to be flagged to the USER): "no block" is pruned only when (a) the block is SAFE
(the blocker survives and nothing of the defender's is lost) and (b) no pump / combat trick can change it: the
defender holds none, and the attacker cannot have one -- judged on PUBLIC information only (the attacker's open mana
against every instant-speed pump / trick / flash in its decklist). Whenever a trick is possible, "no block" stays. A
heuristic (lossy) prune: measured against unpruned SearchBlocks on the exp2 pairs, numbers to the USER.

On what EE should do in real play (the anchor the duel's win rates are checked against):
> "it should beat most creature decks, except insane ones like Breaching Dragonstorm. I would expect an over 50% winrate
> at least against the decklists we currently have. Probably higher like 60% or so. Its weakness is decks that don't
> need a board beyond lands to win, have significant removal for enchantments or counterspells."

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

7. **INSTANT-SPEED RESPONSE WINDOW for the non-active side (named gap, 2026-12-04).** The USER, verbatim (~13:05 UTC):
> "EE might lose to Cyclone, particularly if it can land Emrakul off the first cycle. However, Force of Vigor seems quite
> good in that matchup as you can respond to the cycle."
   S1 cannot model this: the channel applies between turns only and there is no mid-turn re-solve, so EE can never cast
   Force of Vigor (pitch: exile a green card, instant) in RESPONSE to Cyclone's cycle trigger on Cyclone's own turn.
   Design sketch (S2's response window, scoping 2.4): (a) the ACTIVE side's engine raises a WINDOW at named points --
   a spell cast, a triggered ability put on the stack (Cyclone's cycle trigger), declare attackers, its end step --
   via a hook like `DuelForceScope` (null outside a duel), passing the public description of the stack object and the
   active state; (b) the driver hands the window to the OTHER side's thread, which projects the active side's public
   state (plus the stack object as a target), enumerates {pass} + every legal instant-speed response it can pay for
   (Force of Vigor's alternative cost included), resolves each on a copy and scores it with its race leaf (a searched
   1-ply decision; "pass" always offered); (c) the chosen response crosses back as owner-side messages applied in the
   active state BEFORE the stack object resolves (destroy the artifact / enchantment the trigger needs; a counter
   removes the object), and the active side's committed line is dropped (a mid-turn re-solve; L4 in the results
   doc). Cost: one enumeration per window per duel, cheap when the non-active side holds no instant (skip the window).
   Needs: a stack-object descriptor in the hook, the pitch cost in the response enumerator, and the Cyclone cycle
   trigger as a window point. Until then EE's Cyclone pairs are scored WITHOUT the response (disclosed).

8. **Vexing Devil's choice belongs to the defender in a duel (named item, 2026-12-04).** The USER, verbatim (~13:10 UTC):
> "Burn might be tough because there is no way to gain life. Those matchups are likely some of the worse ones, but
> should sometimes be winnable by locking down whatever creatures are out. As a side note this is a case where we need
> to let Vexing Devil through as a creature in the mid to late game."
   Today the Devil's controller's state decides with the passive model (`VexingDevilOpponentTakesDamage`, SpellEffects.h;
   USER-ruled 2026-11-17 for goldfish: take the 4 unless life is low). In a duel the choice is the OTHER side's: route it
   through a duel hook (null outside a duel, goldfish unchanged) to the defender's policy, read from public facts in the
   attacker's state (the defender's projections and life). Default per the USER: early take the 4; mid-to-late let it
   through. Proposed concrete "mid-to-late" (to flag to the USER): the defender lets it through when it has a lock piece
   or an answer to a 4/3 on its board (EE: Parallax Wave with a counter, Opalescence + a blocker of toughness >= 4 or
   power >= 3; the hook runs in the Devil's controller's state, which holds only EE's public board, so an answer in
   EE's hand is not seen unless the driver passes it across), OR round >= 4, OR taking 4 would put it at <= 8 life.
   A real searched agent would search the choice (no-greedy rule): this is a provider-style default until the
   response window (item 7) can search it.

9. **Shock lands and fetch targets in a duel (named item, 2026-12-04).** The USER, verbatim (~13:15 UTC):
   > "Burn is a case where the 'always get shockland' heuristic is often wrong. In that situation you often fetch basics or
   > have the land enter tapped if you don't need it this turn."
   (a) whenever own_death_live is true (the duel), shock pay vs tapped must be a SEARCHED option: prefer a generic
   DeckProvider default keyed on own_death_live (`SearchesShockLandPay()`, DecisionProvider.h:5548; Blood Sun opts in,
   EnchantedEveningProvider does not, so EE always pays the 2) over an EE-only override; if that changes any goldfish
   digest (own_death_live is also armed in goldfish for some decks: fetch/shock decks at life 1, Prevent Damage), scope it
   to the duel and say why; (b) in the duel the fetch target must offer a basic as well as Temple Garden
   (`FetchLandSearchPickWidth` / `LandSearchFetchPickOrder`, DecisionProvider.h ~4503-4531), and the fetch's own 1 life
   must be priced; (c) both only matter when the objective prices EE's life against the opponent's clock: the race
   lookahead (plan 7.2) does (burn's attackers hit EE in the lookahead; burn SPELLS do not -- the opponent model never
   casts, so vs a creature-light burn hand the life is still under-priced: a known gap). Acceptance test: vs burn, EE at
   low life with no need for the second colour this turn fetches a basic or plays Temple Garden tapped. EE runs 4 Temple
   Garden, 4 Windswept Heath, 4 Wooded Foothills.

## 7. Second slice (2026-12-04, fourth agent): shared mulligan, race-aware lookahead

### 7.1 Shared mulligan (L1; lossless)
A side's mulligan (keep decisions + bottoming playouts) is a pure function of (deck, profile + variants, depth,
budget, second main, arms / flags, starting life, seed, game index, forced play/draw, max_turns, work ceiling). The
batch builds that key per side (`Job::duel_mull_key_a`: the job's canonical spec minus every non-play key and the
duel block; side B: its resolved deck / profile / setting) and `RunDuel` computes the mulligan ONCE per key on a
FRESH helper thread, stores the post-mulligan state, a copy of the engine that took it, the digest logger and the
work meter, and copies them into every duel that names the same key. The side thread that plays the duel runs the
goldfish setup (cheap) but never the mulligan, hit or miss, and clears its per-game caches before the first turn, so
a duel that copies the mulligan is byte-identical to one that computed it, BY CONSTRUCTION. Against the first slice
(mulligan on the side's own thread) the one difference is that the duel's turns no longer inherit the bottoming
playouts' warm per-game caches (measured: section 7.3). Duel jobs carry `same_seed_inflight: 1`, so the scheduler
parks the other duels of an EE seed while its first one computes the mulligan (it never waits: it runs other work).
`"share_mulligan": false` restores the first slice's route. `[duel-cost] ... mull=computed|shared|own`.

### 7.2 Race-aware lookahead (plan 6.1; `"race": "on"`, default OFF)
Each side's search keeps its objective (earliest win; own death = no win, `own_death_live`). What changes is the
LOOKAHEAD: at every notional opponent turn inside it (GameEngine's rollout opponent turn and TurnSolver's
SimulateEndAndStartNextTurn, lockstep twins; never the real game, whose opponent attacks in its own state), a
thread-local hook (`core/DuelHooks.h`, null outside a duel side thread) runs `duel::LookaheadOpponentCombat`:
* the opponent's untap step (its projections untap);
* OPPONENT MODEL: every untapped projected creature with power > 0 and no defender attacks (S0's "attacks with
  everything"); its board does not grow (its hidden hand is not modelled; public information only);
* OUR blocks: the same procedure the side really uses as a defender (`SearchBlocks`: every legal declaration resolved
  by the real combat code and scored by the race leaf, complete when the side's budget is unlimited; or the rule /
  none per the side's `blocks`), so the lookahead predicts our own future declaration with our own policy, not a
  greedy guess;
* the combat runs on a MIRRORED scratch state (the opponent's projections as player 0's attackers, our public board
  baked as player 1's blockers) and is mapped back: our life, our creatures that died (destroyed in our state through
  `ctrlinject::ApplyOwnerOp`, so dies triggers fire), the opponent's dead attackers (removed), its lifelink, and its
  attackers TAPPED (they cannot block on our next turn: the race's real tempo).
A line that lets the projected board kill us before our kill round therefore scores as no win, and removal (the
Wave), blockers (Opalescence) and life gain against the opponent's attackers get their value. Soundness: no option is
removed and no decision is collapsed (completeness at unlimited budget holds; "do nothing" is untouched); what changes
is the OBJECTIVE's opponent model, so it is an approximation of the opponent, measured before adoption (default OFF).
Known gaps: the opponent never develops in our lookahead (new creatures, burn, pump); all lines that die are equal
(no "die later" tie-break); instant-speed Wave use in the opponent's combat is S2.
`[duel-cost] ... la=<opponent combats resolved>/<our declarations scored>`.

### 7.4 Block-option prune for obvious cases (NEXT; USER ruling 2026-12-04, section 1 above; not built yet)
Where: a provider-side filter over `ctrlblock::EnumerateDeclarations`' list inside `duel::SearchBlocks` (and so in the
race lookahead's own blocks), never a pick: it removes declarations, at least two stay unless only one is legal.
What it removes (the coordinator's default, to be flagged to the USER): for an attacker A and a blocker B of the
defender, the block "B blocks A" is SAFE when B survives A's damage (toughness > A's power, no deathtouch on A, A not a
reflector / no damage trigger) and kills or at least stops A, and nothing else of the defender's is lost by it. When a
SAFE block exists for A and NO TRICK IS POSSIBLE, every declaration leaving A unblocked is dropped. "No trick
possible" is PUBLIC information only: the attacker's decklist (open lists) holds no instant-speed pump / trick / flash
creature it could still have (cards not yet seen in public zones), OR its untapped mana cannot pay for any of them
(pitch costs count as payable), AND the defender holds none of its own that would make not blocking better. Whenever a
trick is possible, "no block" stays. A second, sound part: the cap at finite budget (kEnumerateCap = 64, fewest
blockers first) should be applied AFTER the prune, so the freed room goes to multi-blocks a big Opalescence board
needs. Gate: pooled re-run of the exp2 pairs with the prune on vs off (same binary): cost per duel, the share of
declarations removed, and per-game identity (a lossy prune changes games: count them, look at each that flips).
