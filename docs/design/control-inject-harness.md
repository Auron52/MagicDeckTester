# Control-effect injection harness (control-scoring mode, stage 1)

The interface spec for the `ctrl_inject` / `ctrl_record` batch fields. It is written so that a driver
(the gauntlet baseline table, the per-(effect, round) delay table, the clairvoyant target sweeps) can be
built from this page alone. Design context: `docs/design/control-scoring-mode.md` (sections 4, 5.6, 5.7,
7 stage 1, 7.5, 8). Code: `src/core/ControlInject.{h,cpp}`, hooks in `src/core/GameEngine.cpp`, the job
fields in `src/runner/BatchRunner.cpp`, the tax in `src/ai/ManaPayment.cpp` (`CtrlInjectSpellTax`), three
`GameState` bytes (`ctrl_skipped_turns`, `ctrl_tax_all`, `ctrl_tax_split`). Tests:
`test/unit/test_control_inject.cpp`.

## 1. What it does

A batch job may carry a schedule of CONTROL EFFECTS. Each one disrupts the GOLDFISHING deck (the deck the
job plays; in the control mode, a gauntlet deck) as if the passive opponent (the control deck) had cast a
control spell: destroy, exile, exile-until, bounce, tap down, discard, tax, life gain, counter (hard / to
hand / to library top), or take the goldfisher's whole turn (skip). The goldfisher's search is never told
in advance. After an effect changes anything, the real game drops its committed line and re-searches from
the disrupted state, so the goldfisher re-plans as a real player would. Effects apply in the REAL game only,
never in a mulligan / bottoming trial or a rollout (those run on the same engine with `m_in_rollout` set,
`AIEngine::InRolloutForCtrlInject`).

**Default off.** A job without `ctrl_inject` and without `ctrl_record` reaches none of the hooks, prints
nothing, and plays byte-identically (section 9).

## 2. Job fields

| field | type | default | meaning |
|---|---|---|---|
| `ctrl_inject` | string | `""` | the effect schedule (grammar in section 4). A parse error aborts the manifest with `ctrl_inject: "<effect>": <why>`. |
| `ctrl_record` | bool | `false` | print one `[ctrl-game]` line per game: the damage curve, the kill kind (section 6.2). Effects need not be present: `ctrl_record` alone is how the no-control BASELINE table is recorded. |
| `ctrl_block` | string | absent | BLOCKING (design 5.6.1): `"none"` or `"rule"`. The passive opponent's creatures (our `body` effects, and anything the gauntlet gives us) may block the goldfisher's attackers, with that policy; `"none"` declares no block (the unblocked reference with the bodies present). Absent = no game ever blocks (Q11). Arms the harness by itself, so the real game logs every declaration (`phase: "block"`, 6.1). |
| `ctrl_attack` | string | `"hold"` | with `ctrl_block` only: the goldfisher's attack policy. `"hold"` (Q10 (b)): an attacker that would die to a block for nothing stays home unless the attack is wide enough (`ctrlblock::HoldBackAttacker`); `"all"` (Q10 (a)): attack with everything, the upper bound. |
| `max_turns` | int | 8 | the horizon. The mapping horizon is 15 (Q5 ruling); 15 is tested (section 9). An unwon game's `.wins` turn is `-1`; score it as `max_turns + 1`. |

Every other job field works as usual (`deck`, `profile`, `games`, `seed`, `game_index`, `depth`,
`budget_ms`, `ignore_play_profile`, ...). Give every arm its own job `name`: `--resume` and the `.wins`
file key on the name.

Run the batch exactly as any other: `build/Release/mtg --batch <manifest> --threads N --game-log-dir <dir>
[--resume]` (small runs through `scripts/box_lane.sh --slots 2 -- ...`). Per-game kill turns land in
`<dir>/<job>.wins` (`<gi> <wt> <digest>` per line, `wt <= 0` = unwon). The effect log and the per-game
records go to the batch's STDERR, one line each, prefixed `[ctrl-inject] ` / `[ctrl-game] ` and followed by
one JSON object. Redirect stderr to a file and filter on the prefix.

**Pairing.** Arms of one gauntlet deck that share `seed` and `game_index` play the same shuffles, so game
`gi` of an arm is paired with game `gi` of the base arm: their draws agree up to the first effect. The
delay of one game is `wt(arm) - wt(base)` (unwon = `max_turns + 1`).

## 3. Timing: rounds, and who acts when

Rounds are the engine's ROUNDS (`GameState::turn_number`, the unit of every reported win turn; extra turns
and free turns do not advance it). The control player is taken to be ON THE PLAY in every round: its turn
of round t comes before the goldfisher's turn of round t. So, for an effect of round t:

| kind | applies | in real-Magic terms |
|---|---|---|
| `destroy`, `exile`, `exile_until`, `bounce`, `discard`, `life`, `skip`, `tax` (start / end) | at the START of the goldfisher's turn of round t, after the round counter advances and before its untap step | a sorcery / main-phase effect on the control player's turn t |
| `exile_until` returns | the same point of round `ret`, BEFORE that round's new effects | the source leaving at the control player's upkeep of round `ret` (Parallax Wave fading out) |
| `tap` | after the goldfisher's untap step of round t, before its upkeep | Rishadan Port / Icy Manipulator at its upkeep: the permanent is unusable that turn |
| `counter`, `counter_to_hand`, `counter_to_top` | as a goldfisher spell of round t is about to resolve | a counterspell cast in response (the control player waits until the spell is on top, so the spell's cast triggers have already resolved) |
| a board kind with `at=combat` / `at=start+combat` | (also) at the goldfisher's BEGINNING OF COMBAT, before attackers are declared, in EVERY goldfisher turn of round t (extra turns included) | an instant-speed exile after a haste creature resolved (the Wave + Opalescence loop, S10) |
| `zero_toughness` | in force from the start of round t to the end of R2: what is there dies at the start point, and anything matching that enters later dies at once | Enchanted Evening + Opalescence (S11) |
| `wave` | enters at the start point of round t; its counter comes off at each later round's start point (the control player's upkeep); it exiles at the start point AND at the beginning of combat of every goldfisher turn while it lives | Parallax Wave alone (S9) |
| `body` | enters at the start point of round t, leaves at the start point of round R2 + 1 (unless the replay killed it: it stays dead) | a creature of ours: an Opalescence-animated enchantment (design 5.6.1 step 2) |
| `block` | the goldfisher's FIRST combat of round t in the real game | the clairvoyant block choice: the defender declares candidate i |

The hooks run only at the first turn of each new round (never inside a goldfisher extra turn or a free
turn of the same round). A counter of round t can hit a spell in any goldfisher turn of round t, including
an extra turn.

An effect whose round is never reached (the game was won earlier) does nothing and prints nothing.

## 4. Grammar

    spec     := effect { ';' effect }               whitespace around fields is ignored
    effect   := kind ':' rounds { ':' field }
    rounds   := R | R '-' R2                         1 <= R <= R2; a range repeats the effect every round
    field    := class | selector | amount | 'ret=' R

* **class** (which objects are candidates): `perm` (any permanent; the default for board kinds), `land`,
  `creature`, `nonland`, `artifact`, `enchantment`, `noncreature`, `card` (any card / spell; the default
  for `discard` and the counters). A creature is `IsCreature()` or an animated permanent.
* **selector** (which candidate; default `0`):
  * `<i>`: the i-th candidate (0-based). An index at or past the candidate count is a NO-OP, logged
    `applied: 0`, so a sweep over `i = 0 .. count-1` is exact. This is the clairvoyant target choice of
    Q3 / Q8: run one arm per index and keep the one with the largest delay.
  * `big`: creatures: the largest effective power; any other class: the highest mana value; ties: the
    first. Not allowed for counters (the round's later spells are unknown).
  * `mv>=N`: the first candidate whose mana value is at least N.
  * `name=<Card Name>`: the first candidate with exactly that name. Must be the LAST field (the name runs
    to the end of the effect and may contain `:`).
  * `all`: every candidate (a sweeper, Mind Twist, a lock on every spell).
  * `loop` (`exile` with class `creature` only): the Parallax Wave + Opalescence loop. Every creature the Wave can
    legally TARGET (section 12), whatever its power and whether it can attack. With `via=wave` it runs through the
    spec's own earlier `wave` (section 12).
* **amount**: a bare integer for `tax` and `life` (required); for every other kind a bare integer is an
  index selector.
* `ret=R`: `exile_until` only, required, `R > R2`.

**Kinds**

| kind | fields | |
|---|---|---|
| `skip` | none | the goldfisher takes no turn in the round(s) |
| `destroy` | class, selector | |
| `exile` | class, selector | for good |
| `exile_until` | class, selector, `ret=R` | |
| `bounce` | class, selector | to its owner's hand |
| `tap` | class, selector | candidates: UNTAPPED permanents |
| `discard` | class, selector | hand cards |
| `tax` | amount, optional `all` / `noncreature` / `creature` | `{amount}` more per spell |
| `life` | amount | the passive opponent gains `amount` |
| `counter` | class, selector | hard counter: graveyard |
| `counter_to_hand` | class, selector | Remand |
| `counter_to_top` | class, selector | Memory Lapse |
| `zero_toughness` | optional class (default `land`), optional `mv<=N` | a continuous lock: every matching goldfisher permanent is a 0/0 creature (section 12) |
| `wave` | optional `counters=N` (default 5) or `counters=inf`, `policy=greedy\|reserve1\|reserve2\|biggest` (default `greedy`), `ret=R` | a Parallax Wave with its own fade counters (section 12); ONE round (it enters then) |
| `body` | `P/T` (power 0..99, toughness 1..99), keywords (`flying`, `reach`, `first_strike`, `double_strike`, `deathtouch`, `lifelink`, `vigilance`, `trample`, `menace`, `indestructible`, `defender`, `hexproof`), `name=X` last | a creature of the PASSIVE OPPONENT (ours) named `Body: X P/T` (synthetic: no card definition or static of the real card applies), untapped, numbered from the opponent spawn range; `zero_toughness` never touches it (it locks the goldfisher's permanents only). Blocks only in a `ctrl_block` job |
| `block` | candidate index `i` (`block:R:i`, ONE round) | the real game's first combat of round R declares candidate i of `ctrlblock::EnumerateDeclarations` (canonical: no block first, then by the number of blockers; identical blockers folded; at most 64). An index past the count is ignored (the policy declares). Needs `ctrl_block` |

**`at=` (board kinds `destroy`, `exile`, `exile_until`, `bounce`; not `tap`):** `at=start` (the default: the turn's start
point only), `at=combat` (the beginning of combat only), `at=start+combat` (both). The combat point applies in
every goldfisher turn of the round, an extra turn included, so an index selector there can hit twice in a round.

**Aliases** (the prototype probe's arms read the same): `land:T[:i]`, `creature:T[:i]`, `nonland:T[:i]` =
`destroy:T:<class>:i`; `bigcrt:T` = `destroy:T:creature:big`; `sweep:T` = `destroy:T:creature:all`;
`discard:T:i` = `discard:T:card:i`; `bigdisc:T` = `discard:T:nonland:big`. **Changed from the prototype:**
a counter's bare integer is now a candidate INDEX; the prototype's `counter:T:m` (first spell of mana value
>= m) is now `counter:T:mv>=m`, and `counter:T` is the first spell of the round.

Examples:

    skip:3                                   the goldfisher loses its round-3 turn
    skip:4-6                                 a three-round lock
    destroy:3:creature:1                     the second targetable creature, round 3 (Doom Blade sweep: i = 0..count-1)
    exile_until:3:creature:all:ret=6         Parallax Wave on round 3 taking everything, fading at round 6
    tap:2-5:land:0                           Rishadan Port on the first untapped land, rounds 2..5
    tax:2-99:1:noncreature                   Thalia from round 2 on
    life:4:3                                 we gain 3 on round 4
    counter_to_hand:3:mv>=2                  Remand the first spell of mana value >= 2 on round 3
    counter_to_top:4:name=Lightning Bolt     Memory Lapse aimed at a Bolt on round 4
    land:3:0;land:4:0                        Stone Rain twice (prototype alias)
    exile:5-15:creature:all:at=start+combat  every creature, untargeted, at both points (a sweeper-like lock)
    exile:5-15:creature:loop:at=start+combat the Wave + Opalescence loop (S10): every legal Wave target, at both points
    wave:3:policy=reserve2;exile:5-15:creature:loop:at=start+combat:via=wave
                                             ...run through the replay's own Wave: no loop if reserve2 left it dead
    zero_toughness:6-15                      Enchanted Evening + Opalescence: no land of ours survives to tap (S11)
    zero_toughness:6-15:perm:mv<=0           ...and every mana-value-0 permanent too (tokens, MV-0 artifacts)
    wave:4:ret=9                             Parallax Wave alone from round 4, our real Wave leaving at round 9 (S9)
    wave:4:policy=reserve1                   ...never spending its last fade counter

## 5. Semantics of every kind

Candidates are always the GOLDFISHER's objects (its permanents, its non-staged hand, its spells); the passive
opponent's own permanents and spawns are never touched. Every board change goes through the engine's own
zone-change route, so the goldfisher's watchers see it as the rules require.

**Targeting.** A single-target selector (index, `big`, `mv>=`, `name=`) TARGETS: a permanent with shroud or
hexproof (`PermanentHasShroud`, `Keyword::Hexproof`; the control player is an opponent, CR 702.11b /
702.18a) is not a candidate. `all` does not target and takes them too; `loop` targets (section 12). Not modelled:
protection from a colour (the effect has no colour), ward (its cost is taken as paid), "can't be the target of"
riders other than hexproof / shroud.

* **destroy**: one simultaneous destroy event (`DestroyRemoveTogether` + `DestroyFireTogether`). An
  indestructible permanent stays (CR 702.12b; outcome `indestructible`). Umbra armor (CR 702.89a) applies:
  the Aura is destroyed instead and the creature's damage is removed (outcome `umbra armor: <Aura>
  destroyed instead`). An unearthed permanent is exiled instead (CR 702.84a). A token ceases to exist. A
  creature DIES: leave and dies triggers, persist / undying, "whenever a creature you control dies"
  watchers, graveyard-entry triggers. A noncreature LEAVES: its leave triggers (an Oblivion Ring returns its
  card), graveyard-entry triggers. Orphaned Auras go as a state-based action.
* **exile**: one permanent at a time through `ResolveCastTriggerTargets` (exile mode): the card goes to exile
  (a token ceases to exist), attachments fall off, leave triggers fire (no dies triggers), the type statics
  refresh, orphaned Auras go.
* **exile_until**: as `exile`; each exiled CARD is scheduled to return at the start of round `ret` (before the
  goldfisher's untap step, before that round's new effects). It returns through the shared battlefield put
  (`PutCardOntoBattlefield`): a NEW object (CR 400.7) under its owner, untapped, no counters, with its enter
  triggers firing again; a land fires landfall. It enters before the goldfisher's untap step, so that untap
  clears its entered-this-turn flag: under CR 302.6 it CAN attack in round `ret` (it has been under its
  controller's control since the goldfisher's turn began), exactly as a card returned during the control
  player's upkeep can. A token exiled this way never returns. If the card left exile some other way in
  between, the return is logged `applied: 0`, outcome `no longer in exile`. For Parallax Wave with `j`
  exiles on round 3 and fading 5, `ret = 9 - j` (design doc section 4.3a). Opalescence's self-exile loop
  (exiles for good) is `exile` instead.
* **bounce**: `ReturnPermanentToOwnersHand` (a token ceases to exist; an unearthed permanent is exiled
  instead; leave triggers; revolt armed), then orphaned Auras go.
* **tap**: the chosen untapped permanents become tapped after the untap step. No trigger; at most once per
  round per effect. In a skipped round it is logged as a no-op (`skipped: true`): there is no untap step.
* **discard**: the shared discard hook `DiscardCardFromHand` (madness exiles and offers its cast,
  resolution-time default; Curator of Mysteries' scry; a "shuffle into library instead" replacement), one card
  at a time in candidate order. A staged card (Light Up the Stage's exile) is not in the hand and is never a
  candidate. Hand cards are typed through the card database (a placeholder hand card has its real types).
* **life**: `OpponentGainsLife(goldfisher, amount)`: the passive opponent gains life the way every other
  opponent gain does, so the goldfisher's Tainted Remedy turns it into a loss, Screaming Nemesis's lockout or
  a "players can't gain life" static stops it. The gauntlet deck's search sees the new total from that
  round on, which is the USER's "force the engine to hit a higher life total" replay (design 5.6). The log
  carries `delta`, the life actually gained.
* **tax**: while round t is in `[R, R2]`, every goldfisher spell pays `{amount}` more generic (`all`), or
  only its noncreature (Thalia) / creature spells. Taxes add up. Priced in `EffectiveSpellCost` exactly where
  Thalia's tax is (three sites), so the goldfisher's search plans with it and the executor pays it. Known
  gap, shared with Thalia here: a spell cast without paying its mana cost (cascade, a free cast) is not
  taxed (CR 118.9d says it should be). Logged twice: `phase: "start"` at R, `phase: "end"` at R2 + 1. Limits:
  `all` <= 255, a class tax <= 15 in total.
* **skip**: the goldfisher's turn of round t does not happen: no untap, upkeep, draw, main, combat, end or
  cleanup step. The round still advances (so a game that was going to win on round t or later wins exactly
  one round later, the analytic check), and the passive opponent's side of the round still happens: its
  creatures scheduled for round t arrive (`MaterializeOpponentSpawns`, the untap step's site; without it
  Burn's Searing Blaze lost its creature target and the prototype's skip measured +2 in some games) and it
  takes its own turn of round t (its draw, its land, the free-turn lock check). Forbidden Orchard's Spirits do
  not appear (no Orchard was tapped). It is an opponent's EXTRA turn, not the goldfisher's: the
  goldfisher's turn count (`GameState::TurnSeq()`) does NOT advance (`ctrl_skipped_turns` is subtracted), so
  every "until the end of your next turn" / "this turn" / next-upkeep window stays open through the skipped
  round (Light Up the Stage's staged cards; the prototype lost them, design 8.3). Windows audited: staged /
  impulse expiries (`StagedCard::expiry_turn`, `m_staged_expiry`; all TurnSeq-based), exert ("doesn't untap
  during your next untap step": no untap step is consumed), suspend / fading / vanishing / Pact upkeeps (no
  upkeep happens), top-of-library intent (`top_stacked_turn`, TurnSeq-based), the same-turn stamps
  (m1_hand_turn and the rest: TurnSeq-based). Every one of them is keyed on TurnSeq or on a step that a
  skipped turn does not run.
  **Heuristic clocks** (2026-11-28): a heuristic that reads the round as a development clock reads
  `OwnRound(state)` (`src/core/OwnRound.h`: `turn_number - ctrl_skipped_turns`, which is `turn_number` in every
  game without a skip, so the change is byte-identical there). Converted: `ExpectedAttacks` and the Vial term in
  `TurnSolver.cpp`'s `EvalCard` (the greedy chooser: the playout beyond the horizon and the d0 runner of every
  deck), its two provider copies, and every provider rule keyed on the turn ("a turn-1 Vial", "ramp ranks high
  through turn 2", Gods' Magus before turn 4, Goblins' early / late turns, and the rest). Before that, a skip shifted
  every such rule a round. Unskipped round 2 and skipped round 3 then played the same board differently. The
  analytic skip check counted those as delays of 0 or +2 (Cyclone game 0: the depth-1 fit pass's rollouts said
  round 6 against round 8, so the root played Cascade Bluffs, not Myriad Landscape). Everything that IS the round
  stays on `turn_number`: the win turn, `max_turns`, the spawn and injection schedules, diagnostics.
  **What a skip still legitimately changes** (the analytic check's exceptions, section 9): the passive
  opponent's own turns keep their per-round schedule, and the skip moves the goldfisher's development one
  turn later against it. Its lands cost or gain it life (a fetch or shock, Seraph Sanctuary, which our Tainted
  Remedy turns into a loss). Our cards act on its turn: Mogis's upkeep damage, Burgeoning on its land drop
  (a Maze's End win there), Blistering Firecat's "each end step" sacrifice in its extra turn. It draws, which
  helps a mill kill. The base game may also end before a later opponent land is played. And the budgeted
  search reuses an earlier decision's subtrees within a game (the game-line cache and its siblings,
  `MTG_P17_ISOLATE` turns them off), which a skip makes unusable. So a skip can move the kill by 0 or +2 for a
  reason that is correct play.
* **counters**: the candidates are the goldfisher's SPELLS (never abilities, never the opponent's) that reach
  resolution through the executor's stack in that round, in resolution order; index i = the i-th of them
  (0-based), counting spells already countered. One counter effect takes at most one spell per round (`all`:
  every spell). Several counter effects in one round are tried in spec order; a spell is countered at most
  once. A spell that matches is moved and never resolves; its mana stays spent, and its cast triggers
  (storm, prowess, cascade) have already happened, as the rules have it (CR 603.2). Destination:
  * a copy ceases to exist (CR 707.10a);
  * a flashback spell is exiled whichever counter it is (CR 702.34a);
  * `counter`: its owner's graveyard (CR 701.6a) with graveyard-entry triggers, or the "shuffle into its
    library instead" replacement;
  * `counter_to_hand`: its owner's hand (`ReturnCounteredSpellToHand`, the engine's own Remand route);
  * `counter_to_top`: the top of its owner's library, as a KNOWN card (the owner saw it go there).
  The card moved is the PRINTED card: a "(Kicked)" face's base (CR 608.2m), an adventure spell's whole card
  (CR 715.4), an MDFC / face-down spell revealed (CR 708.9), unstaged. Mana value on the stack = the printed
  card's (kicker is not part of it, CR 202.3) plus X (CR 202.3e).
  "Can't be countered" (`cant_be_countered`, CR 101.2): an INDEX counter aimed at it is spent and does
  nothing (`applied: 0`, outcome `can't be countered`); an `mv>=` / `name=` / `all` counter skips it and
  keeps waiting. Split second is not modelled (no card in the pool has it).
  A counter that found no spell in its round is logged `applied: 0` at the start of the next round (or at
  the end of the game), with that round's spells as its candidate list.
  Not modelled: Remand's own draw for the CONTROL player (it lives in the control deck's game, design 5.7);
  a spell resolved outside the executor's stack (a Remand-rider cast's target, a cascade's free spell that
  resolves inside its parent's resolution) is not a candidate.

**proven_no_win.** The goldfisher's search may prove that no line wins through `max_turns` and end the game
early. While a benefit it cannot see is still due (an `exile_until` return, a tax with rounds left), the
executor ignores that proof and plays on.

## 6. Outputs

### 6.1 `[ctrl-inject]`: one line per effect application (whenever `ctrl_inject` is set)

    [ctrl-inject] {"job":"burn__ctr3","gi":4,"round":3,"effect":"counter:3:mv>=1","n":0,"kind":"counter",
                   "features":{...},"count":2,"candidates":["Lightning Bolt","Light Up the Stage"],
                   "what":["Light Up the Stage"],"mv":3,"applied":1,"outcome":["graveyard"]}

| key | meaning |
|---|---|
| `job`, `gi` | the job name and the GLOBAL game index (`game_index + k`) |
| `round` | the round it applied in |
| `effect`, `n` | the effect as written and its 0-based position in the spec |
| `kind` | the canonical kind name |
| `count` | the number of candidates (for a counter: spells reaching resolution this round so far, this one included; at a no-op: all of that round's spells) |
| `candidates` | their card names, in candidate order (index i = position i) |
| `what` | the names actually chosen |
| `applied` | how many were affected (left the battlefield, were tapped / discarded / countered; 1 for a skip, a tax start, a life gain that changed the total). `0` = a no-op |
| `outcome` | per chosen object: board `destroyed` / `indestructible` / `umbra armor: ...` / `gone`, or `left` / `stayed` / `token: ceases to exist`; counters `graveyard` / `hand` / `library top` / `exile (flashback)` / `copy: ceases to exist` / `can't be countered`; returns `returned` / `no longer in exile` |
| `phase` | `tax`: `start` / `end`; `exile_until`: `return` on the return line; `body`: `enter` / `leave`; `block`: every block declaration of the real game in a `ctrl_block` job |
| `count`, `total`, `chosen`, `pin`, `plan` | `block` lines (`effect: "block"`, `n: -1`, never counted into an effect's `applied`): `count` = candidate declarations a `block:R:i` pin can name (capped at 64), `total` = all legal declarations, `chosen` = the declared one's index (-1 if outside the capped list), `pin` = the pin read (-1 = none), `plan` = `"blocker>attacker"` pairs |
| `ret` | `exile_until`: the return round |
| `amount`, `delta`, `class`, `mv`, `skipped` | kind-specific (life asked / gained, the tax class, the countered spell's mana value, a no-op in a skipped round) |
| `features` | the goldfisher's state as the effect meets it (below) |

**`features`** (the opponent-state features of design section 7 stage 1, for the learned model of design E;
"the goldfisher" is the gauntlet deck being disrupted): `lands_bf` (lands it controls), `untapped_lands`,
`lands_hand`, `creatures` (creatures it controls), `nonland_perms`, `nonland_hand` (nonland cards in hand),
`hand` (hand size, staged cards excluded), `staged` (playable exiled cards), `library`,
`spells_this_round` (its spells that reached resolution this round so far; at a counter, the spell being
countered included), `spells_last_round` (its spell
count in the previous round; 0 after a skipped round), `opp_life` (the control deck's life). Board effects
are measured BEFORE the untap step, so `untapped_lands` is what the previous turn left untapped.

### 6.2 `[ctrl-game]`: one line per game (only with `ctrl_record: true`)

    [ctrl-game] {"job":"burn__base","gi":4,"wt":4,"kill":"life","through_life":true,"start_life":20,
                 "life_gain":0,"skipped":0,"free_turns":0,"rounds":[{"r":1,"life":17,"dmg":3,"life_gain":0,
                 "poison":0,"opp_library":46,"spells_cast":1,"spells":["Lightning Bolt"]}, ...]}

| key | meaning |
|---|---|
| `wt` | the game's result as the batch scores it (`-1` unwon, `-2` voided) |
| `kill` | how the passive opponent lost: `life`, `poison`, `decked`, `alt` (an "you win the game" effect, Maze's End), `other`, or `none` (unwon). `through_life` = `kill == "life"`: only those kills can be delayed by life gain (design 5.6) |
| `start_life` | the control deck's life at the start (20; 30 is 2HG, out of scope) |
| `life_gain` | the net life the `life` effects added over the game |
| `skipped`, `free_turns` | rounds skipped by `skip`; the engine's free turns (MTG_FREE_TURNS) |
| `kill_on_opp_turn` | the passive opponent lost during one of ITS OWN turns (a Maze's End win off Burgeoning on its land drop, Tainted Remedy turning its Sanctuary gain into the last point, Mogis at its upkeep) |
| `rounds[].opp_turn_life` | the net change of its life during its own turn(s) of that round (its lands' life payments and gains, our triggers on its turn); a skipped round is all opponent turn. Read by the report's skip check (`skip_explain`) |
| `rounds[]` | one entry per round reached, the state at the END of the round (after the opponent's turn; for the last round, the state when the game ended) |
| `rounds[].dmg` | the DAMAGE CURVE: life the goldfisher has taken from the control deck by then, net of the `life` effects so far: `start_life + life_gain(so far) - life`. Poison and decking are separate columns |
| `rounds[].spells` | its spells that reached resolution that round (the counter candidates of that round) |
| `rounds[].spells_cast` | `GameState::spells_cast_this_turn` at the end of its turn (every cast, including ones resolved outside the stack loop) |

The baseline table of design section 7.5 is a `ctrl_record: true` job with NO `ctrl_inject`, at
`max_turns: 15`, on the fixed held-out seeds. It is byte-identical to the plain job (recording changes no
play) and gives each game's kill turn, its kill kind and its damage curve.

## 7. Driver recipes

* **Single-effect delay table** `S[e, t, g]`: one job per (gauntlet deck, effect, round), all sharing the
  deck's seed and `game_index` with the base job; delay per game = `wt(arm) - wt(base)`.
* **Clairvoyant target** (Q3 / Q8), a board / hand effect on round T: run the index-0 arm first; its
  `[ctrl-inject]` line per game gives `count` and `candidates` at that moment (the game is identical to the
  base game up to round T, so the count is the base game's). Then run one arm per index `i = 1 ..
  max(count) - 1`. Per game g, the clairvoyant delay is the largest delay over the arms with `i <
  count(g)`; an arm with `i >= count(g)` is a no-op (`applied: 0`) and equals the base game. With a PRIOR
  effect in the schedule, the counts must come from that schedule's index-0 arm, not from the base.
* **Clairvoyant counter** on round T: the base job with `ctrl_record` lists, per game, the spells that
  reached resolution in round T (the `rounds` entry with `"r": T`, its `spells`). Arm `counter:T:i` counters
  the i-th of them; the game is identical to the base game up to that spell. Sweep `i = 0 .. len - 1`.
* **Life-gain screening** (design 5.6): from the base job's `[ctrl-game]` curve, a gain of L on round t is
  provably delay 0 when `dmg` at the kill round is >= `start_life + L` (the recorded line still wins on that
  round); otherwise run `life:t:L` to measure it. A `kill` other than `life` gets no delay from life gain.
* **Analytic skip check**: `skip:T` must give `wt(arm) = wt(base) + 1` for every game with `wt(base) >= T`, and
  `wt(arm) = wt(base)` for every game won before T (section 9 has the measured result).

## 8. Simplifications and limits (state them in any report built on this)

* The control player is always on the play; an instant on the goldfisher's turn is modelled only by the
  counters and `tap`. No blocking (design 5.6, out of scope).
* Board effects are aimed by fixed selectors; there is no in-game target heuristic beyond `big`. The searched
  / clairvoyant choice is a driver sweep over indices.
* 2HG is out of scope: the effects and the record read the first opposing head only.
* A counter reaches only spells that resolve through the executor's stack loop (`GameEngine::ResolveStack`).
* The tax misses free casts (as Thalia does here).
* Ward is taken as paid; protection from a colour is ignored (the effect is colourless).

## 9. Validation (2026-11-27)

All on the build of commit `84e204640` plus the spawn fix (section 10), Release, run in the small-job lane.

* **Unit tests** (`test/unit/test_control_inject.cpp`, 9 cases): the grammar, aliases and refusals; destroy
  through the dies cascade (Kitchen Finks persists back with a -1/-1 counter and its ETB fires; Ulamog is
  indestructible; a hexproof Slippery Bogle is no target but dies to `all`); umbra armor; exile_until return
  as a new untapped object, a token never returning; bounce, tap (once per round), discard by `name=` and
  `big`, life; tax by class through `EffectiveSpellCost`, summed and ended; counters by index / `mv>=` /
  `name=` into graveyard / hand / known library top; abilities and the opponent's spells are never
  candidates; flashback exiled, a copy gone, "can't be countered" (index spent, policy waits); a real
  `skip` turn through `GameEngine` (round +1, TurnSeq unchanged, no untap, no draw, the opponent's spawn
  arrives and its draw happens, a staged card still live next turn) against an unarmed control turn.
  The whole suite: 4342 / 4342 cases pass, on the final build.
* **Hook off = byte-identical.** `regression.sh --smoke --deck=burn,whiteknights,soldiers` (THREADS=2,
  MTG_PGO=0): 9 / 9 PASS against `test/regression_gt.txt` (`burn_smoke_d3_s1001 = 4.4400/66921a2e4aaff4ad`,
  `whiteknights_smoke_d3_s1001 = 4.1467/13fe195aa47a42c7`, the d0 / d5 cases, and Soldiers' three: the
  Thalia tax site), per-game audit play-changed 0. Run before and after the spawn refactor.
* **`ctrl_record` changes no play**: Burn and White Knights 200 games, base vs base + `ctrl_record`: the
  same digest (`04f54691da8c89e1`, `31314660b59aa8fa`).
* **Analytic `skip:3`** (200 paired games each, seed 7900001, d3 b10, `max_turns` 12, the probe's shape):
  mean delay Burn **+1.000** (prototype +1.12; seed 7900005 / gi 4 now 4 -> 5), White Knights +1.000,
  Stompy +1.000, Breaching +1.000, Dragons +0.995. 999 / 1000 games are exactly +1. The exception, Dragons
  gi 1 (5 -> 5), is the budgeted search finding a different line after the skip (base casts Dragon Tempest on
  round 4 and leaves the opponent at 1; the skip arm attacks for 7 and then 9), not a rules difference.
  `skip:3-5` at `max_turns` 15 on Burn (100 games): 98 exactly +3; gi 12 and 62 are +2 because the passive
  opponent loses life on its own turns in those games (gi 62: 12 -> 11 -> 10 over the skipped rounds), so the
  goldfisher needs one turn fewer. That is correct: the opponent's turns keep happening.
* **The skip check across the stage-1 table (2026-11-28)**: 65 decks at play settings, 20 games, skip2-5,
  `max_turns` 15. The first table gave 4310 / 4383 exact. Root-causing the 73 exceptions found a HARNESS
  DEFECT: heuristic round clocks (section 5 skip, "Heuristic clocks").
  * **The fix:** `OwnRound` in `ExpectedAttacks`, the Vial term, the two provider copies and 30 provider
    rules. The last of those is Gods' Golgari Grave-Troll admission (`8 - turn_number`), which the first
    conversion pass missed.
  * **The re-run of every skip arm** (`build/scratch/control-mode/skipcheck/rr2_skip`, one pooled batch, 4,383
    games; report `logs/control-mode/skipcheck-report.{txt,json}`) gives **4324 / 4383 exact (98.65%)**.
  * **16 exceptions are gone:** Cyclone 0, 13, 14; Gods 5, 16; Hinata 17, and 19 in all four arms; Landfall
    skip2 10; Merfolk Turns 10; Shadowborn 4. **2 are new**, both search variance: Hinata skip3 gi 18 (5 -> 7)
    and Merfolk Turns skip3 gi 1 (6 -> 8).
  * **The 59 that remain are tagged by the report's `skip_explain`:**
    * **opp-turn, 38.** The passive opponent's own turns account for the miss (record fields
      `kill_on_opp_turn`, `rounds[].opp_turn_life`): Anti-Lifegain 0 (Tainted Remedy on its Sanctuary gain),
      Burn, Mirrorwing and Red Elemental gi 12 (life it lost on its own turns; Burn's is its fetch), Sea 0 (Sanctuary), Maze's End 0, 2, 8, 14 and 19
      (a Maze's End win on its turn), Mill 13 (its draws), and others.
    * **other, 21.** Budgeted search variance: Cyclone 15 and 17, Gods 12, 13 and skip4 16, Hinata 11 and 18,
      Hydras 5, Landfall skip3 10, Maze's End 5, Merfolk Turns 1, Morph 17, Prevent Damage 9 and 11, Worldfire
      5 and 6.
      * Most of it is cross-decision search reuse, which a skip breaks. They are exact +1 under
        `MTG_P17_ISOLATE=1`: PD gi 11's base reuses its turn-1 search on turn 2, reaches depth 4 and verifies a
        T5 kill, while isolated base and arm both reach depth 1 on 10,038 units.
      * The rest is a b20 search missing a line. Gods gi 13 at b20 has the base pass with Magus castable on
        rounds 4-6 (9 against the arm's 8); at b80 and b320 the pair is exact, 8 and 9.
      * Morph gi 17 is Blistering Firecat's end-step sacrifice in the opponent's extra turn. That is an
        opponent-turn effect the life screen cannot see, so it is tagged other.
    * **untagged, 0.**
    * The tags need the baseline's record fields. Against a baseline ingested before them, the four Maze's End
      gi 19 misses (the base won on the opponent's turn) read as other, and the split is 34 / 25.
  * **Byte identity outside the skip arms:** smoke 255 / 255 PASS, configs changed 0, play-changed 0 (searched
    and d0), scenarios 678 / 678. A fresh baseline of the 28 decks with exceptions matches the stored one in
    560 / 560 per-game digests. Unit suite 4343 / 4343.
  * **Diagnostic variants** (`skipcheck/v_*`; `legacy_passive_opponent_lands`, `MTG_P17_ISOLATE`) separated the
    mechanisms. With lands off and isolation, 12 of the 16 residual games became exact. The rest are Mill 13
    and Morph 17 (correct play), Gods 13 (budget, above) and Anti-Lifegain skip5 0. That last one is an
    artefact of the variant: with its lands off, the base wins on round 4, before the skip.
* **Every kind ran in a real batch** (Burn and White Knights, 40 games each, with `ctrl_record`):
  `exile_until:3:creature:all:ret=5`, `tap:2-4:land:0`, `tax:2-4:1`, `life:3:5`, `counter_to_hand:3:mv>=1`,
  `counter_to_top:3:mv>=1`, `skip:3-4`, `discard:2:name=Lightning Bolt`, `bounce:3:creature:big`,
  `counter:3:0`, `counter:3:1`; their logs were read (returns at round 5 one line per card, tax start / end,
  life delta, the index-1 counter's no-op with the round's one spell as its candidate list).
* **`max_turns` 15**: Burn 100 games at 15 with and without `skip:3-5` (latest win round 11), no error.

## 10. Checkpoint

**Done** (branch `feature/control-mode`, local, not pushed):
* `84e204640` the feature: `src/core/ControlInject.{h,cpp}`, the hooks, the job fields, the tax, the
  `GameState` bytes, unit tests, the probe script on the new grammar.
* `c833f5e22` spawn arrival in a skipped round, the spawn unit check, this document.
* 2026-11-29 (stage 2): `d3578c677` the S9 / S10 / S11 kinds (section 12); unit 4353/4353; V2(a) smoke
  byte-identical, V2(b) 40/40 identical (section 11); branch pushed to `origin/feature/control-mode`.

**Remaining (not stage-1 engine work):** the gauntlet baseline table (a `ctrl_record` job per gauntlet deck at
`max_turns` 15 on fixed held-out seeds) and the delay-table / clairvoyant-sweep drivers (section 7); blocking
(design 5.6); a Remand / Memory Lapse control-player draw lives in the control deck's game (design 5.7).

**Commands**
* build: `./build.sh` (from the worktree); unit: `build/Release/mtg-test -tc='ctrl_inject*'`
* byte identity: `env -C <worktree> bash scripts/box_lane.sh --slots 2 -- env THREADS=2 MTG_PGO=0 bash
  test/regression.sh --smoke --deck=burn,whiteknights,soldiers`
* a probe: `python3 scripts/control_inject_probe.py make <manifest> --games 200 --seed 7900001`, then
  `scripts/box_lane.sh --slots 2 -- build/Release/mtg --batch <manifest> --threads 2 --game-log-dir <dir>
  2> <dir>/batch.err`, then `python3 scripts/control_inject_probe.py report <dir> <dir>/batch.err`.
* reproduce one game: `"seed": BASE + gi, "game_index": gi, "games": 1` (both, or the game differs), plus
  `--game-trace-dir <dir>` for its turn-by-turn trace.

### Drivers (stage 1, 2026-11-27): `scripts/control_gauntlet.py`

Tests: `python3 test/control_gauntlet_test.py` (parsers, baseline table, planner, delay / clairvoyant / interaction
math, skip check, report end to end; synthetic data, no engine).

* **Gauntlet** = every `test/regression_cases.sh` deck whose modes marker is not `goldfish: false` (65 on
  2026-11-27), each at its SHIPPED play setting: the regression tier's depth-5 row, emitted like the harness's d5
  rows (no `depth` key, so the profile's `value_play` block picks the depth; `budget_ms` = the row's budget).
* **Seeds:** `seed = 8100001 + gi`, `game_index = gi` (stage-2 report section 4: held out from every tier and from
  the probe's 7900001). A deck's seed set is a prefix `gi = 0..n-1`, so a table at n = 20 extends to 40 (the
  stage-2 parity split) by adding `gi = 20..39` only.
* `baseline make <dir> [--games 20] [--games-for k=N,..] [--max-wall-hours H --threads T]`: ONE manifest,
  `<key>__base` per deck (`ctrl_record`, `max_turns 15`, LPT weight = projected cost) plus `<key>__plain` twins
  for the `--identity` decks. The base job carries the CENSUS, five index-999 no-op effects every round
  (`destroy:1-15:land:999;destroy:1-15:creature:999;discard:1-15:card:999;tap:1-15:land:999;tap:1-15:creature:999`):
  a no-op changes nothing (`applied: 0`, no re-plan) and logs each round's candidate lists, which the clairvoyant
  sweep needs to size itself in the same pooled batch. **Verified inert:** 5 decks x 60 games, base (census +
  record) vs plain, 300 / 300 per-game digests identical.
* `baseline ingest <dir> [--out logs/control-mode/baseline]` -> `<key>.json` (`ctrl-baseline-v1`: per game `k`
  (null = unwon by 15), `wt`, `digest`, `otp`, `kill`, `alt`, `dmg[]` per round, `spells[]` per round, the census
  `cands{}` and `features[]` per round) and `summary.txt`. Stamp = invalidation keys: `decklist_sha256`, every
  play-read sibling artifact's sha256 (profile, value, keep table, buckets, ...; `.raw.json.gz` excluded),
  `src_tree` (+ `src_dirty`), `harness`, `seed_base`, `n`, `max_turns`, the depth actually played (`[play]` line),
  `budget_ms`, `play_digest` (the job digest). `baseline check` lists stale decks; `table make` refuses a stale one.
* `plan --what baseline|table [--games N] [--threads T] [--baseline-dir D]`: core-hours. Per-game cost = the
  baseline's measured cpu when it exists, else `test/suite_cost.json` (worst shape, upper bound; `--estimate`
  scales it by `test/job_cost.tsv` units). The table's game count is exact from the baseline (screening and
  sweep sizes included); disrupted games are priced at 2.5x a baseline game (`--arm-factor`; measured on the
  pilot, cost-weighted: Stompy 2.9, Burn 1.9, Dragons 1.6, White Knights 1.2, Breaching 1.0).
* `table make <dir> --baseline-dir D [--decks ..] [--games N] [--rounds 2-5] [--life-screen]`: per deck and round
  t: fixed-policy singles `land` (destroy land 0), `crt` (destroy creature big), `sweep`, `ctr` / `ctrhand` /
  `ctrtop` (the first spell of mana value >= 1, the probe's policy = the Q8 threshold at zero), `disc` (nonland
  big), `tax` (`tax:t-15:1`), `tapland` (land 0), `tapcrt` (creature big), `life3`, `life5`, `xu`
  (`exile_until` creature big, `ret = t + 2`), `xuall` (all creatures, `ret = t + 2`), `skip`; the CLAIRVOYANT
  sweep (Q3 / Q8) for land, crt, the three counters, disc, tapland, tapcrt: one job per candidate index, run only
  on the games that have that index (hand cards deduped by name; counter candidates from the base round's
  spells); and 20 joint stacking arms (section 8's plus mixed pairs). Screening: a game won before round t is not
  run (delay 0 exactly); `--life-screen` also zeroes the section 5.6 provable-zero life games. One job per arm,
  `skip_games` for the gaps, `seed = BASE + first gi`.
* `report <dir> [--out f] [--json f] [--rows f]`: S[e,t,g] fixed and clairvoyant with se, hit rate, unwon at 15,
  the interaction and increment terms (8.2), the analytic skip check, life gain split by deck class (creature
  share of nonland cards: < 0.40 burn, >= 0.55 creature; combo when most kills are not through life) with the
  race-flip share P(K < w <= K + D) at w = 4..8, the life-screen validation, and `--rows` = one JSON row per
  (deck, arm, game) with the delay and the `features` at application (the design-E training rows).
* Delay convention: `delay = K' - K`, unwon arm = 16 (`control_score.delay(..., censored="bound")`), an unwon base
  game = 0.

**Runs (2026-11-27, small-job lane, 2 threads; heartbeat 2/2 busy):**
* Baseline `build/scratch/control-mode/baseline1` -> `logs/control-mode/baseline/<key>.json` + `summary.txt`:
  65 decks x 20 games (the five probe decks 60), 1,800 games, 0.26 core-hours, 8 min wall, NOTHING dropped
  (`plan` projected 1.1 core-hours from suite_cost). Equal-weight mean kill round 4.574; no game unwon at 15, none
  past 12 (latest kill round 11, Beasts). Non-life kills: Maze's End alt 20/20, Mill decked 20/20, Accomplished
  Alchemist decked 12/20, Eldrazi Displacer Flicker decked 2/20.
* Pilot `build/scratch/control-mode/pilot1`: five probe decks x 60 games, rounds 2-5, every kind, clairvoyant +
  joint, no life screen. 4,564 jobs, 51,987 games, 2.56 core-hours, 78 min wall (`plan` said 0.65 h at the old
  1.3x arm factor; hence 2.5x). Report: `logs/control-mode/pilot-report.txt` (+ `.json`, `pilot-rows.jsonl` with
  the state features). Against section 8 (d3 b10, max_turns 12, 200 games; the pilot is at PLAY settings and
  horizon 15, 60 games), mean of the five decks: land 2/3/4 1.05 / 0.82 / 0.35 (probe 1.06 / 0.84 / 0.31); crt
  0.50 / 0.63 / 0.53 (0.52 / 0.58 / 0.53); sweep3/4 1.27 / 1.71 (1.26 / 1.76); counter 0.57 / 0.82 / 0.55 (0.54 /
  0.82 / 0.52); discard 0.40 / 0.37 / 0.22 (0.51 / 0.48 / 0.24). Interactions: land (3+4) +0.37 (probe +0.45),
  crt +0.13 (+0.13), counter +0.07 (+0.03), two counters in round 3 -0.39 (-0.38), sweep3 - crt3 +0.64 (+0.68).
  Clairvoyant vs fixed: discard 1.16 vs 0.40 on round 2 (the largest gap), counter 0.95 vs 0.82 on round 3
  (Stompy 1.52 vs 0.95), land and creature within 0.05. Skip check: 923 / 925 exact; the two are Burn gi 12
  (base 4, skip2 and skip3 also 4: the passive opponent's own life loss, as the section 9 skip:3-5 cases).
  Life-screen validation: of 897 games the 5.6 screen would zero, 895 measured 0; Stompy gi 29 measured +1
  at life3 rounds 2 and 3 (the budgeted re-search found a slower line), so the screen is NOT exact and stays
  off by default. Life gain (USER 5.6): Burn life3 +0.45-0.55, life5 +0.65-0.72 per round 2-4; the creature decks
  +0.13-0.18 / +0.19-0.27; race-flip share at w = 5: Burn 0.25-0.38, creature decks 0.11-0.26.

**Projected full table** (`logs/control-mode/plan-full-table-20.txt`, arm factor 2.5): 65 decks x 20 games,
rounds 2-5, every kind, clairvoyant + joint = 206,590 games, **107 core-hours = 4.4 h at 24 threads**; without
the clairvoyant sweeps 47 core-hours; about 2x either at 40 games (the stage-2 parity split). The largest shares:
Worldfire 23.0 core-hours (32,240 games: its counter sweeps run over many spells a round), Beasts 14.0, Hinata
8.6, Snow 6.3, Gods 6.1, Maze's End 4.9. Launch: `table make <dir> --baseline-dir logs/control-mode/baseline
--games 20`, then one `mtg --batch` under the box lock (a big run, not the lane).

## 11. `ctrl_log_cards` and the `[ctrl-sched]` schedule log (control-scoring stage 2, 2026-11-28)

The ENGINE side of stage 2 (`docs/design/control-mode-stage2-report.md` section 3). Code: `src/core/ControlSched.{h,cpp}`;
hooks in `src/core/GameEngine.cpp` (`ResolveStack`, `RunTurnFrom`'s step checkpoints and the opponent's turn),
`src/core/SpellEffects.h` (`ApplyPermAbility`, `FadeExilePermanent`), the job field in `src/runner/BatchRunner.cpp`.
Tests: `test/unit/test_control_sched.cpp` (`build/Release/mtg-test -tc='ctrl_sched*'`).

**Job field.** `"ctrl_log_cards": {"<card name>": ["<kind>", ...], ...}` (an object; each value must be an array,
else the manifest aborts). Only the NAMES reach the engine; the kinds are the driver's record. Absent (or `{}`) =
nothing is armed, every hook is one thread_local pointer compare, and play is byte-identical. Present = play is
STILL byte-identical: every hook only reads the state and writes stderr (validation below).

**Real game only.** A hook fires only on the GameState OBJECT the batch runner installed (an address compare),
with `g_real_resolution` set and no in-place tap speculation (`g_tap_speculating`). The search, rollouts and
mulligan / bottoming trials all run on copies, so none of them can log, whichever shared code path they take
(stronger than ctrl-inject's `InRolloutForCtrlInject`, which the GameEngine sites also check).

**The line** (one per event, stderr, prefix `[ctrl-sched] `):

    [ctrl-sched] job=<name> gi=<i> seed=<s> otp=<0|1> round=<turn_number> side=<own|opp> card=<name> num=<m_number> event=<resolve|enter|leave|activate> target=<self|opp|none> detail=<k:v,k:v,...>

* Card names are printed verbatim and may contain spaces; every other field has none. Parse with
  `^\[ctrl-sched\] job=(\S+) gi=(-?\d+) seed=(\d+) otp=([01]) round=(\d+) side=(own|opp) card=(.+?) num=(-?\d+) event=(\w+) target=(\w+) detail=(\S*)$`.
  `detail` is comma-separated `key:value`; a card name inside it has spaces and commas replaced by `_`.
* `gi` = the GLOBAL game index, `seed` = the game's seed (`job.seed + k`), `otp` = we are on the play.
* `round` = `GameState::turn_number` when the event happens (our turn and the opponent's turn after it share it;
  stage-2 report section 3 turns it into the gauntlet's injection turn).
* `side` = WHOSE TURN it happened on: `opp` = during the passive opponent's notional turn (the Wave + Opalescence
  sweep at its end step), else `own`. (Whose OBJECT is `detail.ctrl` / `target`.)
* `num` = the card's `m_number` (for `activate`, the source's).

| event | when | target | detail |
|---|---|---|---|
| `enter` | a listed permanent is on the battlefield and was not at the previous checkpoint | `none` | `ctrl:own\|opp` (its controller) |
| `leave` | a tracked listed permanent is gone | `none` | `ctrl:...,why:left,to:graveyard\|exile\|hand\|gone\|other` (`gone` = a token; `other` = library or elsewhere) |
| `leave` (game end) | after the game, once per listed permanent still on the battlefield | `none` | `ctrl:...,why:game_end` |
| `resolve` | a listed INSTANT or SORCERY stack entry resolving (`GameEngine::ResolveStack`; triggered / activated entries never) | `opp` if anything of the opponent's changed, else `self` if any of our permanents left, else `none` | `opp_left:N,own_left:N,opp_tapped:N,opp_hand:dN,opp_life:dN` (opponent permanents gone, ours gone, opponent permanents newly tapped, its hand / life change across the resolution) |
| `activate` (Parallax Wave) | each fade-counter exile, explicit or inside the opponent's-end-step loop, logged BEFORE the exile (the counter is already paid) | whose object it hit: `self` / `opp` | `ability:fade_exile,hit:<num>,hit_card:<name>,hit_ctrl:own\|opp,hit_self:0\|1,linked:0\|1,token:0\|1,fade_left:N` |
| `activate` (any other) | a listed permanent's `ApplyPermAbility` | as `resolve` | `ability:mode<PermAbilityMode int>,` + the `resolve` diff |

**Presence intervals.** `enter` / `leave` come from a DIFF of the listed permanents (by `m_number`) at checkpoints:
before and after every stack resolution, before every `resolve` / `activate` line (so lines are in game order),
after our upkeep, draw, each main phase, combat and cleanup, and around the opponent's turn. An interval is
`[enter.round, leave.round]`; every interval is CLOSED, by a real `leave` or by the `why:game_end` one, so the
schedule builder never has to infer the end (for an unwon game the game-end round is `max_turns`). Consequences:
* A flicker inside one checkpoint window (the Wave exiling ITSELF in its loop and returning at once, with the same
  `m_number`) shows as continuous presence plus its `activate ... hit_self:1` line, never as leave + enter. That is
  what the lock rules want (the Wave stays present).
* A permanent that enters and leaves inside one window (no listed case in Enchanted Evening) would not show.
* Order inside one checkpoint: leaves (by number), then enters (battlefield order).

**What it does not do.** No classification (the kinds are not read), no decision, no target choice. A
`target=self` event and a lone presence interval are the builder's to interpret (stage-2 report section 3).
Coverage of `activate`: `ApplyPermAbility` and the Wave's fade exile. Mana abilities, equip and other activation
routes that bypass `ApplyPermAbility` are not logged (none is a listed control card today).

**Validation (V2, 2026-11-29, build of `d3578c677`, 24 threads).**
* **V2(a), field absent:** `env MTG_PGO=0 THREADS=24 bash test/regression.sh --smoke` -> 255 passed, 0 failed; per-game
  audit `configs changed: 0`, `play-changed=0` at searched depth and d0 (byte-identical). The same run covers the
  S9 / S10 / S11 kinds of section 12, which are inert without `ctrl_inject`.
* **V2(b), field present:** 40 Enchanted Evening games (seed 8100001, gi 0, `max_turns` 15) as two jobs, without
  and with `ctrl_log_cards` (7 listed cards) -> per-game digests identical 40/40 (plain: 40/40 won, mean 6.775).
  364 `[ctrl-sched]` lines (resolve 22, enter 138, leave 138, activate 66); kept as
  `logs/control-mode/ee-sched-sample.txt`. Sanity against a `--game-trace-dir` trace of 2 games: every
  `CAST_SPELL` of Calming Verse (1) and Force of Vigor (2) has exactly one `event=resolve`, and a game with no
  cast has none.
* **Injection smoke of the section-12 kinds** (Goblins / Landfall / Stompy Surprise, 4 games per kind,
  `logs/control-mode/s9-s11-inject-smoke.txt`): every `phase` / `point` appears (wave enter / upkeep / exile at
  start and combat / leave / return; `zero_toughness` start / deaths; `exile ... at=start+combat` at both points).
  Landfall loses all 4 games under `zero_toughness:4-15` (a land-dependent deck under a land lock) and under the
  combat exile; plain games are all won.

## 12. Mid-turn and continuous effects: `at=combat`, `zero_toughness`, `wave` (stage 2, 2026-11-28)

Three USER rulings of 2026-11-28 on the stage-2 deck rules (stage-2 report section 11), verbatim:
* **S10:** *"Technically for S10 we should be able to exile the haste creatures as well."*
* **S11:** *"S11 Yes, the lands should not be able to tap."*
* **S9:** *"And, to be fair, even Parallax Wave on its own can exile at instant speed."* and, on how the Wave spends
  its counters, *"Right, the decision to exile or not is not completely obvious. The engine will need to make some
  value judgements or searched decisions."*

Code: `src/core/ControlInject.{h,cpp}` (`OnBeginCombat`, `RecomputeZt`, `WaveUpkeep`, `ApplyWave`), the combat hook
in `GameEngine::RunTurnFrom` (before `RunQueuedExtraCombats` / `CombatPhase`), `GameState::ctrl_zt` / `ctrl_zt_mv`,
`CtrlZeroToughnessSweep` in `src/core/SpellEffects.h` (called from `TypeStaticsSbaCheckpoint`) and the fetch gate in
`src/ai/LandPlay.cpp`. Tests: `test/unit/test_control_inject.cpp` (`-tc='ctrl_inject*'`). Every path is inert with no
`ctrl_inject` (`Armed()` false, `ctrl_zt == 0`), so play without the field is byte-identical (smoke, section 11 V2).

**The beginning-of-combat point (S10).** `OnBeginCombat` runs in the REAL game only (never a rollout / trial), after
main 1 and before attackers, in every goldfisher turn: each board effect with `at=combat` in its rounds applies
again, and each live `wave` spends counters. A change drops the committed line, so combat and main 2 are searched
afresh. Rules basis: under Opalescence the Wave is a creature whose fade ability is activated at instant speed; after
a haste creature resolves we get priority before combat and exile it. Its ETB triggers have already happened (the
unit test checks Keldon Champion's 3 damage); it never attacks.

**`zero_toughness` (S11).** While in force (rounds t..R2; the FIRST active one if several), a goldfisher permanent of
the class (default `land`) and, with `mv<=N`, of mana value <= N, that is not an Aura, is a 0/0 creature: it goes to
its owner's graveyard through the SBA route the moment it is on the battlefield. Rules basis: under Enchanted Evening
every permanent is an enchantment; Opalescence makes each other non-Aura enchantment a creature with P/T equal to its
mana value; a land is 0/0 and dies to CR 704.5f before any player gets priority. So it never taps for mana and a
fetchland is never cracked (`LandPlay.cpp`), it is NOT destroy (indestructible and regeneration do not save it),
landfall and its ETBs still trigger (it entered), and a "creature dies" watcher sees it (it died a creature; the
death goes through `OnCreatureDies`). The lock is a visible board state (`GameState::ctrl_zt`, set between turns like
the tax), so the goldfisher's SEARCH sees it too and plans without those lands; in both worlds the sweep runs at
every `TypeStaticsSbaCheckpoint` (after a land play, after resolutions). What died is logged once per turn as a
`[ctrl-inject]` line with `phase: "deaths"` (plus `phase: "start"` / `"end"` as the lock begins and ends).
Information for the USER (not modelled): (1) the MV-0 extension, `zero_toughness:<t>-<R2>:perm:mv<=0`, is the same rule
(tokens, Ornithopter and other mana-value-0 artifacts die too) and is available, but the S11 mapping uses the land
form per the ruling; (2) the lock's other half, every surviving creature becoming MV/MV, is not modelled; (3) an
anthem holding a permanent above 0 toughness is not modelled; (4) only the goldfisher's permanents die (the passive
opponent's lands are not touched).

**`wave` (S9).** A Parallax Wave the control player cast in round t (on the play, its turn precedes ours):
* It enters with `counters` fade counters (5; `inf` = unbounded, the Opalescence loop). At each later round's start
  point (the control player's upkeep) one comes off; with none left it is sacrificed. `ret=R` makes it leave at
  round R's start point if it is still there (the real game's Wave leaving first).
* At the start point of each goldfisher turn and at its beginning of combat, it exiles per its POLICY, one counter per
  exile, ONE creature at a time, re-ranked against the board that is left after each exile (2026-12-02, USER:
  *"Right, it makes sense then to prioritize both blocking and re-ranking, because Wave is the best control card we
  have in this mode."*).
  * **Candidates:** the goldfisher's creatures the Wave can TARGET (below) whose exile PREVENTS combat damage this
    turn. Prevented = the attack potential now minus the potential with that creature gone. The potential is the sum,
    over the creatures that attack this combat, of `CombatPowerOf` (lords, anthems, Auras, Equipment, animation,
    characteristic P/T), doubled for double strike. At the start point every creature without defender attacks (all
    untap and have been controlled since the turn began). At combat `CanAttackFull` decides: untapped, not summoning
    sick unless hasty from any source, a lord's grant included.
  * **What this credits.** A haste granter (Maelstrom Wanderer) is credited with the damage of every creature that
    loses haste with it. A lord is credited with the bonus it gives the others. After the granter goes, the creatures
    that relied on it prevent nothing and are no longer candidates. Ties: the creature's own combat power, then
    battlefield order. Identical creatures (`CastTriggerTargetFoldKey`) share one evaluation.
  * **Not credited:** a non-combat ability (an engine such as Niv-Mizzet or Heliod). It ranks by the combat damage it
    deals. The USER's *"creatures with nasty abilities are a real problem"* is only partly covered.
* **Legal Wave target** (`WaveTargetLegal`, also the loop's): the engine's own Wave predicate (`FadeExileTargetLegal`:
  a creature, no shroud, no hexproof against the control player) plus protection from everything (Progenitus;
  CR 702.16b). Checked 2026-12-02 against every gauntlet decklist: no gauntlet card has static protection from white,
  which would stop the white Wave's ability (CR 702.16b). Not modelled:
  * Spirit Mantle's protection from creatures (Auras). It would stop the LOOP, where Opalescence makes the Wave a
    creature, but not the Wave alone. The card data does not carry it, and adding a card parameter changes the
    card-data hash.
  * a protection granted in response (Mother of Runes, Bruna / Martyr).
  * ward: the cost is taken as paid. In an unbounded loop this means unlimited mana for ward.
* **Policies.** How many counters a point may spend:
  * `greedy`: every candidate while counters remain.
  * `reserve1` / `reserve2`: never the last 1 / 2 counters.
  * `biggest`: one exile per point.

  The three HOLDING policies follow the USER's 11-29 rule (S9, quoted in full in the stage-2 report):
  * *"some creatures (1/1s with no abilities that are not pumped or buffed as an example) are typically not worth the
    exile at all until Opalescence is online"*. A vanilla 1/1 is a creature TOKEN with no card definition and no
    keyword, printed 1/1 and still 1/1 in combat, with no counter, pump, Aura or Equipment. It is never a candidate
    for them. A 1/1 CARD is never taken for vanilla: its ability may be one the engine does not model (Mother of
    Runes). Under Opalescence the Wave is the loop, a separate effect, so for the `wave` kind Opalescence is never
    online.
  * *"The only exception would be to prevent lethal"*. While the attack potential in front of the Wave is at least
    the control player's life, a holding policy keeps exiling past its hold (and vanilla 1/1s become candidates),
    until the potential is below lethal or no counter is left.
  * Greedy keeps its meaning (the maximal-spend reference).
* Each exile line carries `candidates` (ranked, at the first pick), `potential` / `life` / `potential_after`, and
  per exile `prevented` and `why` (`rank` or `lethal`). `held_vanilla` counts the vanilla 1/1s held when nothing else
  was left. The policies' measured effect on the audit cells is in the stage-2 report, section 14.8.
* When it leaves, every card it exiled returns as a new object under its owner (the `exile_until` return route: ETBs
  fire again); a token ceased to exist and does not return.
* Policies (`policy=`): `greedy` (every candidate while counters remain; the default), `reserve1` / `reserve2` (never
  spend the last 1 / 2 counters, so the Wave lives one / two upkeeps longer and keeps what it already exiled away
  longer), `biggest` (at most one exile per application point, the largest attacker: spreads the counters over
  more turns). Why these four: they span the two trade-offs a Wave pilot actually makes, tempo now (greedy) against
  lifetime of the exiles (reserve) and against coverage of later turns (biggest). Holding counters back on some other
  rule (e.g. only for a lethal attacker) is a different policy and was not tried. The driver replays a Wave-alone
  game once per policy and scores each pair on its best arm (clairvoyant, as stage 1's target arms;
  `scripts/control_replay.py` `best_arm`); a real searched decision, the control deck's own search choosing each
  activation, belongs to stage 4 co-simulation.
* Logged in `[ctrl-inject]`: `phase` `enter` / `upkeep` (counters left) / `exile` (`point` start|combat,
  `counters_before`, `counters`, candidates, what, outcome) / `leave` (`why`: `ret` or `no fade counter: sacrificed`,
  `count` = cards due back); each return is the usual `phase: "return"` line.
* Not modelled: the Wave exiling the goldfisher's NON-attacking creatures for value (mana creatures), or the
  passive opponent's own creatures; a Wave that the goldfisher removes (the harness Wave is the opponent's and
  cannot be interacted with); counters our own control game spent on its Wave (the replay's Wave spends only its
  policy's).

**The loop (`exile:<t>-<R2>:creature:loop:at=start+combat[:via=wave]`, S10, 2026-12-02).** Replaces the untargeted
`exile:...:creature:all` mapping, which also took hexproof / shroud creatures (stage-2 report 14.7: auras, spirits,
beasts, bruna with Lightning Greaves).
* It exiles, for good, every goldfisher creature that is a legal Wave target (`WaveTargetLegal` above), at the turn
  start and at the beginning of combat. Power, summoning sickness and ability to attack do NOT matter: a 0-power
  Birds that an Aura swap would make an attacker, and a creature that cannot attack yet, go too. That is why
  `wave:R:counters=inf`, whose candidates must prevent damage, is not the loop.
* **`via=wave`** couples the loop to the spec's own EARLIER `wave` effect, the replay's Wave. Starting the loop takes
  a fade counter (the Wave exiles itself), so the loop runs only if that Wave is alive with a counter when the loop
  round starts (after its upkeep). With none, the loop line is a no-op (`applied: 0`, `why`). With no `wave` in the
  spec, the loop is a fresh Wave and runs. This closes the stage-2 S9 caveat: a policy that spent the Wave before
  Opalescence no longer gets the loop for free.
* **Starting the loop.** The Wave's leave trigger returns every card it had exiled as a new object (ETBs fire), and
  the loop then exiles them for good if it can target them. The Wave comes back with fresh counters (logged
  `phase: "loop"`).
* **While looping** the Wave neither fades nor spends by its policy. After the loop's last round it carries on as the
  Wave alone from fresh counters. Its `ret=` still ends it.
* The driver emits `via=wave` when the loop's Wave entered before the loop's round and no fresh Wave entered with it
  (`scripts/control_replay.py` `loop_wave_is_older`). Without it, a Wave entering under Opalescence has no `wave`
  effect of its own.
* Known gaps: the loop acts at two points only (stage-2 report 14.7, the TIMING class), and Spirit Mantle / ward as
  above.

## 13. Our permanents as objects: `perm`, `id=`, `src=` (control-mode v5 Q5, 2026-12-04)

USER default 2026-12-04 (Q5 of `logs/control-mode/defaults-2026-12-04.md`): *"Artifact/enchantment removal never
targets EE's enchantments -> **Model it** (a gap, not deliberate). Target choice: the permanent the removal's owner
would value most (EE's highest-value enchantment; ties by mana value)."* Before this, Enchanted Evening's permanents
existed in a gauntlet game only as `body` creatures (no Enchantment type, mana value 0) or not at all (`wave`,
`zero_toughness`, `exile_until` had no permanent), so Foundation Breaker, Acidic Slime, Curious Farm Animals,
Steelbane Hydra, Migloz, Archdruid's Charm and Reverent Silence never saw one.

**Grammar.**

    perm:R[-R2]:MV[:hexproof][:grove]:id=N[:name=X]    a NON-creature enchantment of ours, rounds R..R2
    body:...[:grove][:id=N][:src=G]...[:name=X]          (section 5.6.1 body, plus these fields)
    src=G      on wave / exile (loop) / exile_until / zero_toughness / tax / body
    G := group { '|' group }     group := id { ',' id }  -- every group required; any id of a group will do

* `perm` enters at the start point of round R under the passive opponent as `Ench: X` (synthetic name, so no card
  definition or static of the real card reaches the replay), type Enchantment, mana cost {MV}; it leaves at the start
  point of R2 + 1. A `body` WITH an `id=` is an **Enchantment** creature with mana cost {P} (Opalescence: P/T = mana
  value); a body without one (a pre-Q5 / `--no-ee-perms` schedule) stays the vanilla creature it was, and only `id=`
  permanents set `ctrl_perms`, so such a schedule replays exactly the pre-Q5 game.
* `id=N` is the control game's card number of the permanent (`[ctrl-sched]` `num`). A `perm` and a `body` with the
  same id are the same permanent in rounds where it is and is not animated.
* `hexproof` is Sterling Grove's shroud. It is in force while no Grove of ours (`grove`) has been removed or another
  Grove is on the battlefield; re-synced at every hook point.
* `src=` names the permanents an effect needs: `wave:4:src=30` (its Parallax Wave), the loop
  `src=<Waves>|<Opalescences>`, the land lock `src=<Enchanted Evenings>|<Opalescences>`, `exile_until:...:src=<O-Ring>`,
  a body `src=<the other Opalescences>`. A group holds unless the goldfisher removed one of its ids and none of the
  others is on the battlefield, so dropping every `perm`/`body` part (a "without permanent" row, a pre-Q5 spec) leaves
  the effects exactly as before.

**What a removal ends** (the harness notices at its next hook point: the start of a goldfisher turn and its beginning
of combat; `SyncOurPermanents`). A permanent with an `id=` that left the battlefield other than by the harness's own
leave was removed by the goldfisher (destroy, exile, bounce, Reverent Silence, combat damage to a body): its id is dead
for the rest of the replay, logged `phase: "removed"`, and a later `perm`/`body` of that id never enters (logged
`applied: 0`). Then, as the real cards would:
* **Parallax Wave**: the `wave` leaves (`phase: "leave"`, `why: "source removed"`); every card it exiled returns as a new
  object (its leave trigger). The loop through it stops.
* **Opalescence**: the loop and the land lock stop; every body whose `src=` it was stops being a creature (a plain
  enchantment, still a target; `phase: "deanimate"`) and is animated again if another Opalescence of its group enters.
* **Enchanted Evening**: the land lock stops. **The lock is the one effect that ends AT ONCE**, inside the turn and in the
  search: `GameState::ctrl_zt_src` holds the lock's source numbers and the engine's lock SBA (`CtrlZtMatchesCard`)
  requires them on the battlefield (`ctrlperm::ZtSourcesPresent`), so destroying EE in main 1 lets the land drop that
  follows stay. Everything else waits for the next hook point (a Wave destroyed in main 1 returns its cards at the
  beginning of combat; they are summoning sick either way).
* **Oblivion Ring** (an `exile_until` with `src=`): its card returns now.
* **Sterling Grove**: the others lose `hexproof`.
* A `tax` with `src=` ends (no tax piece in Enchanted Evening today).

**Target choice** (DecisionProvider, ORDER only; `ctrlperm::Value`). The harness writes a value tier per permanent of
ours into `GameState::ctrl_val_*` at each hook point: **3** a piece of a live lock or loop (Enchanted Evening,
Opalescence, the looping Wave), **2** the Wave of a live `wave`, an "until it leaves" source holding a card, a live tax
piece, **1** the Grove shielding another permanent, or the Opalescence animating a body; else **0**. Value = tier, then
mana value (a bigger Opalescence body is a bigger blocker); equal values keep the legal-set order. Readers, all inert at
`ctrl_perms == 0` (every goldfish game):
* `EtbOptionalDestroyTargetPick` (Foundation Breaker, Curious Farm Animals) and `EtbDestroyTargetPick` (Acidic Slime,
  Shriekmaw, and every `EtbExileNonlandTargetPick` default): the opponent permanent of highest value (was the first /
  the cheapest). These are resolution picks, as before this change.
* `CounterDestroyArtEnchTargets` (Steelbane Hydra, Migloz; base and the Hydras / Beasts overrides): a SEARCHED target
  axis, so it is only ORDERED (highest value first), never collapsed.
* Archdruid's Charm mode 3: `MazesEndProvider::OffersModalExileArtEnch` offers the mode while the opponent controls a
  targetable artifact or enchantment (its dominance premise, "every target is ours", fails then); every legal target
  stays a searched cast variant.
* Curious Farm Animals: `MartyrFarmPrunedNow` (the USER's sacrifice prune at 30+ life) does not prune while the
  opponent controls a targetable artifact or enchantment -- the prune assumed nothing to hit.
* Legality: an opponent's `hexproof` (Grove shroud) permanent is not a legal target of these removals
  (`CtrlOppUntargetable`, only consulted while `ctrl_perms != 0`).

**The schedule** (`scripts/control_replay.py`, default ON; `schedule --no-ee-perms` restores the pre-Q5 schedule for an
A/B; the schedule records `ee_perms`). `perm_card`: a non-Aura enchantment of mana value >= 1 that makes an effect (a
role: Wave, Opalescence, Enchanted Evening, Grove; an "until it leaves" exiler; a tax piece). It is a `perm` over its
presence intervals minus the rounds it is a `body`, split where the Grove's shroud changes (`perm_effects`); bodies get
`id=`, `grove` and `src=` (`body_effects(..., with_ids)`); each perm part joins the first other effect of its credited
round (`perm_merge`) and is a prefix level of its own only in a round with nothing else (kind `permanent`, source
`deck:ee_perm`).

**Simplifications (state them in any report).**
* ONE-WAY: the control game never sees the loss. Enchanted Evening's own game keeps its Wave, lock and bodies, so the
  replay does not re-cast, re-tutor or rebuild what was destroyed beyond what that game already did (a later copy of
  the same card is a different id and does enter).
* Inert enchantments (Exploration, Enchantress's Presence) and Auras (Utopia Sprawl, Wild Growth) are not materialised
  unless animated (a body), and Enchanted Evening's own lands, which are enchantments under it, are not objects at all:
  a removal that would have been spent on one is not modelled.
* Between hook points only the land lock reacts; a Grove destroyed in main 1 lifts its shroud at the beginning of combat.
* A perm entering does NOT trigger a re-search (a body still does), so a deck with no reader plays the perm-free
  key's game; this is the precondition of a PERM COPY screen (like section 5.6.1's body copy) that is NOT built yet.
* The search sees the land lock end and a destroyed blocker, but not a destroyed Wave's returns or a stopped loop (the
  goldfisher's search is never told the schedule): it values an activated removal (Steelbane, Migloz) on those only
  through the permanent itself.
* Unmodelled removal halves stay unmodelled (they have no parameters): Boseiju's channel, Unite the Coalition's destroy
  mode, Forsake the Worldly, Deconstruction Hammer, Reclamation Sage, Cathar Commando. Generic "target permanent"
  removal (Oblivion Ring, Skyclave Apparition, Detention Sphere, Ulamog, bounce) sees the perms through the shared
  `EtbDestroyTargetPick` order only where it already reads opponent permanents.

**Validation (2026-12-04, binary of 7dccce6f5, one pooled lane batch at 2 threads).**
* Goldfish identity: `build/scratch/ctrl-perf/goldfish_k3.json` (195 single-game jobs, no `ctrl_inject`) is
  digest-identical to the v4 baseline `gf_v4`: **195 / 195**.
* Old vs new schedule on FULL-schedule cells (`build/scratch/ctrl-v5-q5/meas2`: the EE schedule rebuilt from
  `build/scratch/control-mode/ee_games` with `--bodies` and with / without `--no-ee-perms`; per affected gauntlet deck
  15 EE games x 2 gauntlet seeds of the paired parity, headline Wave arm, ctrl_block rule / ctrl_attack hold; kill round,
  16 = no kill by 15):

  | deck | cells | kill old | kill new | delta | digests moved | cells with one of our permanents removed | cpu s old / new |
  |---|---|---|---|---|---|---|---|
  | antilife | 30 | 5.400 | 5.400 | 0 | 2 | 7 | 3 / 3 |
  | beasts | 30 | 11.000 | 10.933 | -0.067 | 7 | 11 | 431 / 949 |
  | elementals | 30 | 7.100 | 6.767 | -0.333 | 7 | 7 | 150 / 82 |
  | hydras | 30 | 9.133 | 9.133 | 0 | 4 | 9 | 195 / 209 |
  | martyr | 30 | 9.367 | 9.367 | 0 | 1 | 2 | 172 / 110 |
  | mazesend | 30 | 6.900 | 6.900 | 0 | 1 | 0 | 239 / 276 |
  | pd | 30 | 9.967 | 9.967 | 0 | 2 | 2 | 162 / 92 |
  | **all** | 210 | 8.410 | 8.352 | **-0.057** | 24 | 38 | |

  Removed (any cause, new arm): Sterling Grove 19, Opalescence 11, Oblivion Ring 7, Parallax Wave 7, Enchanted Evening 3;
  by object, 8 non-creature `perm`s (only a removal spell can take one: antilife 5, elementals 2, martyr 1) and 39
  bodies (a removal OR combat: beasts 14, hydras 13, elementals 5, antilife 3, pd 3, martyr 1). The Grove leads
  because under it every other permanent of ours is shrouded. Beasts' cpu doubled: Migloz's activation now has a
  target the search branches on. Schedule size: 400 -> 635 prefix levels over the 200 EE games (+59% cells) before
  any PERM COPY screen.
