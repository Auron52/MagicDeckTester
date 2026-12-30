# dr-horizon: does the duel search treat "survived to the end of what we looked at" as a draw?

Branch `wip/dr-horizon` off `origin/wip/ctl-int13` 6509ff0033. This is inference plus existing logs only. No build,
no replay, and no code change.

USER question (2026-12-30, on logs/duel/s8fix-leaf.md "Open for the USER" item 2): *"I wonder if this means we aren't
playing the games out far enough? Are we just reaching a draw by hitting our turn limit? An actual draw should be very
very rare."*

## Short answer

1. **In the model, yes.** "Never dies" means one thing: the rollout reached the end of round 15 and neither side was
   dead. 15 is `max_turns`, which is both the duel's game cap and the search horizon. The survival key scores that
   exactly like "survives forever". The same top value also goes to every sample that has no measurement at all.
2. **In real games, the cap almost never binds.** Over 231 duel games (set7, set8, set9 and int12d), 1 hit the round-15
   cap and 0 ended in a real draw. That one game is the seq-38 game itself.
3. **The seq-38 board was a real lock, not a search-depth artifact.** But it is only a "draw" because of the 15-round
   cap. Under real rules, no cap, the lock ends by **decking**. EE was on the play, so Merfolk runs out of cards first,
   and EE wins at about round 54. So the s8fix-leaf framing, "a certain draw vs a likely loss", was wrong: under real
   rules that line was a certain slow win.
4. **The horizon does distort survival in two ways.**
   - Near the cap, "survive to the cap" costs only 3 to 5 turns of survival.
   - After the 3-turn development forecast, the opponent's notional turns add nothing: no new permanents and no burn.
   In int12_rep, 6.4% of the death-turn measurements read "alive at cap". Real games reach the cap 0.4% of the time.
5. **Recommendation:** treat "alive at the horizon" as *unknown*, not as maximal survival. Grade it with a cheap,
   rules-based projection at the horizon exit (fix shape A below). This is a valuation, so it is the USER's call (see
   the questions at the end). Not implemented: it changes the survival scale at five sites, and it is a USER-owned
   valuation.

---

## 1. What "never dies" is in the code

### The leaf keys (lower is better), `src/ai/TurnSolver.cpp` namespace leafeval

| key | line | meaning |
|---|---|---|
| `kInvalid` | 8759 | no measurement (aborted, cut, ungraded line) |
| `kOwnDeath` | 8775 | the line kills us in our own turn |
| `kOppDeathBase - d` | 8785 | DR: we die on the opponent's notional turn after our turn `d`. Later deaths rank higher. |
| `Quantity(state)` | 8936 | a graded **live** leaf: opponent life x 1e6, plus sub-terms. Far below `kOppDeathBase`, so it beats every death. |

### Where a duel rollout publishes them

All of this is in `SimulateToEndImplBody`, TurnSolver.cpp 128683-129190.

- **The loop:** `while (state.turn_number <= max_turns)` (128722).
- **A death on the opponent's notional turn** publishes `kOppDeathBase - turn` under `MTG_DUEL_DEATH_RANK` (129153-129168).
- **The NATURAL horizon exit** (129170-129190) publishes `Quantity(state)`.
  - It is reached only when the loop has run past `max_turns`. That means we survived the opponent's round-15 notional
    turn, which is exactly the harness's cap condition.
  - Under `MTG_DUEL_WINPROB` (default OFF) the exit publishes `WinProbSurviveKey` instead. Its doc says *"survive to the
    cap above every death"*: the same meaning.
- **Other exits that publish `kInvalid`:**
  - the branch-and-bound cutoff (128745);
  - `TurnSeqCapped`;
  - **`player_lost_on_draw`** (128749): we decked on our own draw, which is a death, but it is read as "no evidence";
  - the overrun ceiling at `turn >= max_turns`.

### The K-sample death-turn key, `src/ai/NcK.h`

`SurvivalTurn` (681) maps each key to a survival turn:

| leaf key | survival turn |
|---|---|
| `kOwnDeath` | 0 |
| `kOppDeathBase - d` | `min(d, max_turns + 1)` |
| everything else (a live graded leaf, a win the restricted search found, or `kInvalid`) | `max_turns + 1`, *"no evidence of a death"* |

`Aggregate` (642) also clamps every survival value to `max_turns + 1`, and an absent sample defaults to it. `Pick`
(key 3a) then prefers the larger sum.

So "alive at round 15", "survives forever", "aborted", and "no plan admitted" are all the same value, 16.

### Where the key is read

- **The nck exact-tie pick** (`src/ai/AIEngine.cpp` 6274-6330): for tied candidates, one restricted
  `SolveWithLookahead` per no-win sample, read through `LastCommittedTieBreak` and `SurvivalTurn`.
- **Inside every sample's own search, and the K=1 root.** The root's no-win ranking compares the leaf keys directly,
  so **any alive-at-cap line beats any line that dies**, however late the death. This reaches every no-win duel
  decision, not only the nck tie.
- **The root fallback** (TurnSolver.cpp 152024-152036): a root whose every candidate died on the opponent's first
  notional turn publishes `kOppDeathBase - turn`.

### What the horizon is

- **`max_turns = 15`** (`src/duel/DuelRunner.cpp` 234). It is passed to the engine as both the game cap (the round loop
  at 7328, `res.round = cfg.max_turns` at 8005, winner "none") and the search and rollout horizon
  (`BeginDuelGame(st, cfg.max_turns)` at 7041). `MTG_DUEL_STOP_AFTER_ROUND` deliberately leaves the search horizon
  alone (7268-7271).
- **The horizon is absolute, not relative.** At T4 a rollout looks 11 turns ahead. At T12 it looks only 3.
- **The development forecast is `develop_turns = 3`** (`src/duel/DuelRunner.h` 104; manifest range 1..10).
  - Beyond forecast turn `horizon`, `LookaheadOpponentCombatImpl` reads no forecast turn (`src/duel/DuelChannel.cpp`
    4515-4545, 4600: `ft` stays null). The opponent's notional turn then only untaps and attacks with the board it
    already has, under the `TeamHeldAmong` hold-back: no new permanents and no burn.
  - So from about T+4 to T15, "surviving" means surviving a frozen board.

## 2. Evidence

### The seq-38 game

S8__Merfolk__EE__02, gi 9712. A = Merfolk, B = EE, a_play=0, so EE is on the play. Logs:
`build/scratch/duel/set8/batch.err` and `trace/S8__Merfolk__EE__02_gi9712_{A,B}.txt`.

- **The lock.** On T4, EE (Opalescence on board) casts Enchanted Evening. Every permanent becomes an enchantment, and
  Opalescence makes each non-Aura enchantment a creature with P/T equal to its mana value. A land is 0/0 and dies to
  SBA before it can tap.
- **From T5 to T15 both forecasts read `perms=2 burn=0 atk=0` every round.**
  - EE plays Windswept Heath, Wooded Foothills, Forest x2 and Plains. Merfolk plays Botanical Sanctum, Secluded
    Courtyard and Waterlogged Grove. Every one dies at once.
  - Nobody casts anything, and nobody attacks: a 5/5 against Mistbinder 3/3 plus Lord 3/3.
  - Final: `winner=none round=15 a_life=20 b_life=17`.
  - So the "never dies" reading was right about the board. The real game was locked.
- **The lock is not a draw under real rules.**
  - Both kept 7, so each library started at 53.
  - Merfolk, on the draw, takes its 53rd card on T53 and loses on its T54 draw. EE, on the play, would first fail on T55.
  - So EE wins by decking at about round 54. Every out is gone: Aether Vial was Forced away on round 1, the fetches die
    before they can be activated, and every spell in either library needs mana.
- **This T4 choice in set8 did not come from DR.** Its nc-k line shows `drtie=0`. It came from item 1's false "win
  T8-T10", which s8fix-leaf fixed. No post-fix replay exists, so whether DR now picks Enchanted Evening is still
  s8fix-leaf's prediction, not an observation.

### How often real games end drawn or at the cap

Counted by `build/scratch/drh/count.py` over `trace/*_duel.json` `result.winner`:

| set | games | A | B | none (cap) | draw |
|---|---|---|---|---|---|
| set7 | 60 | 28 | 32 | 0 | 0 |
| set8 | 66 | 30 | 35 | **1** (S8__Merfolk__EE__02) | 0 |
| set8_int12d_partial | 5 | 3 | 2 | 0 | 0 |
| set9 | 100 | 53 | 47 | 0 | 0 |

The USER's prior holds: real games are not being cut off by the turn limit.

### How often the DR key decided an nck pick

`drtie=1` appears in 8 of 823 nc-k decisions in set8 and 8 of 1,247 in set9. None of them is the seq-38 decision. The
per-sample and root use of the same ordering (alive beats any death) has no counter in these logs.

### What a death-turn measurement reads

int12_rep is the only run with `MTG_NCK_TRACE` death lines: `build/scratch/duel/int12_rep/batch.err`, 768 measurements.

| survival turn | count |
|---|---|
| 2 | 17 |
| 3 | 113 |
| 4 | 355 |
| 5 | 90 |
| 6 | 79 |
| 7-15 | 65 |
| **16 (alive at the cap)** | **49 (6.4%)** |

The 49 break down as:

- **42 graded live leaves.** These rollouts really ran to the end of round 15.
- **7 with `admitted=0 tb=kInvalid`.** No plan was admitted, which is read as "alive".

By game:

- **S7__EE__Cyclone__00 has 34 of the 42**, all at T7-T12, while EE was at 14 life and Cyclone at 1. The leaves read
  `tb=1000000`: alive at the cap with the opponent on 1.
  - At T12 the cap is 3 turns away, so "survives to the cap" is a cheap claim. That is the horizon artifact in its
    plainest form.
  - This game was unfinished in int12_rep, so its result is unknown.

So in the model 6.4% of no-win samples end "alive at cap", against 0.4% of real games. Two causes inflate it:

- the cap is close late in the game;
- the opponent stops developing after 3 forecast turns.

## 3. Is "draw" a horizon artifact?

**Yes. "Draw" is the turn cap speaking, in the model and in the harness.**

- **The model cannot tell three cases apart.** All of them get `max_turns + 1`:
  - "locked forever";
  - "alive at T15, dead at T16";
  - "alive at T15, winning by decking at T54".
- **The harness scores the cap as "none".** In real Magic no game ends at round 15.
- **The seq-38 lock is the only cap game in 231**, and under real rules it was EE's win.

The search is not playing too few turns *within* the cap: rollouts do run to round 15. The defect is in how the end of
that window is valued.

## 4. Fix shapes

### A (recommended): grade "alive at the horizon" with a projected outcome

At the natural horizon exit of a duel side's rollout, under DR only, add a cheap rules-based projection of the end state:

- **Decking turns.** Each side's library count gives the round its draw fails. Exact, and the counts are public.
- **The opponent's clock on us.** `ctrlblock::ProjectAttack` (`src/ai/Blocking.h` ~345, `kClockHorizon = 4` combats)
  on their board against our rule blocks. The first combat that kills gives `k_them`, or none.
- **Our clock on them,** the same way: `k_us`.

Then publish:

1. **They die first** (our clock, or their deck-out before ours with no clock either way): a "projected win beyond the
   horizon" band. It ranks above every live leaf, earlier projected win first.
   - It is **not a win** for nck keys (1) and (2) or for the win turn. It only orders no-win lines, so it can never
     outrank an in-horizon win, and win% stays primary.
2. **We die first:** `kOppDeathBase - (max_turns + 1 + k)`. That is later than every in-horizon death, so the USER's
   "survive as long as possible" still holds. It ranks below an "unknown" live leaf.
3. **Neither:** unknown, and today's `Quantity` applies.

`nck::SurvivalTurn` and the survival scale need one change: "unknown alive" must sit above projected deaths beyond the
cap, and projected wins above that. For example, death d maps to d, unknown to 1000, and projected win w to
2000 - w, with the `max_turns + 1` clamps and fills replaced.

The sites are:

- NcK.h `SurvivalTurn` and `Aggregate`;
- AIEngine.cpp 2278, 2294, 6302, 6322 and the WP-table read at ~6707;
- TurnSolver.cpp 136459;
- the static_asserts.

**Completeness:** nothing is pruned or truncated. It is a leaf valuation that only reorders no-win lines, and it is
budget-independent.

**Cost:** two `ProjectAttack` calls (up to 4 RulePlans each) plus two library counts, once per rollout that reaches the
natural horizon. Such a rollout has already simulated 3 to 11 turns, each with nested per-turn searches, so the extra
cost is well under 1% of it. Only no-win rollouts reach that exit. Expected wall change is about 0. A held-out A/B is
still needed, because it moves no-win choices.

**On seq-38 it gives the same choice for the right reason.** The 5/5 vs 3/3+3/3 board has no clock within 4 combats,
and Merfolk decks first, so it lands in the projected-win band. A lock where *we* deck first would now rank as a
projected death instead of maximal survival.

### Smaller sound fix (any shape)

`player_lost_on_draw` (TurnSolver.cpp 128749) is our own death by decking. Today it publishes `kInvalid`, which reads as
"alive at horizon". It should publish `kOwnDeath`, or the death-turn key. It is rarely reachable within 15 turns
(Cyclone draw chains). This is a correctness fix, not a valuation.

### B: extend the rollout past the cap only for tied, alive-at-cap samples

Not recommended:

- every extra turn carries the nested per-turn searches (the 936 s Merfolk replay was rollouts in a lock playing to
  `max_turns`);
- a lock never resolves without decking anyway;
- past forecast turn 3 the opponent is frozen, so the extra turns add little information that A's projection does not
  already give.

### C: raise the game cap

Real games almost never reach 15, so raising only the *game* cap (for example, play locks out to decking) is cheap for
real games. In seq-38 that is about 40 more rounds at roughly 10-25 s of EE search each, so about 15 CPU-minutes for
that one game.

But `max_turns` is also the absolute search horizon. Raising it lengthens every no-win rollout (about 5x from T4 to
T54), which is prohibitive. It needs the cap decoupled from the horizon first: a relative search horizon
`min(cap, turn + H)`. That is a structural change, and it would move every duel search. Defer it unless the USER wants
harness results to match real rules for locks.

**Related existing knob:** `develop_turns` (manifest 1..10, default 3) controls how long the opponent keeps developing
inside our lookahead. Raising it makes "alive at cap" honest for longer, at roughly linear forecast CPU. It does not fix
the valuation.

## Questions for the USER (nothing is blocked; defaults stated)

1. **How should "alive at the horizon" be valued?** Today it is maximal survival, the same as a permanent lock and the
   same as a sample with no measurement (`SurvivalTurn = max_turns + 1`). I propose fix shape A: project the end state
   (clocks within 4 combats, plus the decking order) and rank no-win lines as projected win > unknown > projected death
   (later first) > in-horizon death (later first) > own death. Projected wins stay out of the win% and win-turn keys.
   It is a valuation change to the DR key you ruled ON, so it needs your OK. If you agree, it would be built
   default-OFF with an A/B on the small set. **Default: today's DR key stays as it is.**
2. **Should the duel harness keep the round-15 cap as a "none" outcome?** In 231 games it fired once: a lock that real
   rules give to EE by decking at about round 54. Options:
   - keep it (cheap; locks score 0 wins for both);
   - play locks out to decking with the search horizon decoupled from the cap (fix shape C; structural, moves every
     duel search).

   **Default: keep the cap.**
3. **The s8fix-leaf item 2 question is moot as asked.** "A sure draw vs a probable loss" was really "a sure slow win
   (decking) vs a probable loss". Under fix shape A the seq-38 choice stays Enchanted Evening, now for the right reason.
   No separate ruling is needed if you adopt A.

---

## Implemented: decking reads as a death (`MTG_DECKED_IS_DEATH`, default ON)

The coordinator asked for this correctness fix on 2026-12-30. The projection fix (fix shape A) is NOT implemented; a
fresh agent will build it from this record.

### The defect

At the rollout loop head (`SimulateToEndImplBody`, TurnSolver.cpp ~128749), the check `player_lost_on_draw` (we lost by
drawing from an empty library, CR 704.5b) ran BEFORE the own-death check beside it.

- It published `kInvalid`, and `nck::SurvivalTurn` reads that as `max_turns + 1`: "alive at the cap", the best survival.
- So a line that decked itself outranked every line that dies later, both in the per-sample ranking and in the
  death-turn tie-break.

### Where it can happen

The path is reached when the line handed to the rollout has already decked us. In practice that is the root turn's own
apply (a draw spell or cycling past the library).

A deck-out at a turn crossing (the draw step, an upkeep draw) never reaches it. `SimulateEndAndStartNextTurn` returns
false there, and the existing DR exit publishes the death-turn key.

### The fix

- `nck::DeckedLeafKey(lever, own_death_live, self_lost, opp_lost)` (`src/ai/NcK.h`, after `SurvivalTurn`) returns
  `kOwnDeath`. That is the reading the own-death check right below gives every other self-loss in our own turn
  (survival 0). It applies only when all of these hold:
  - own death is live (every duel side, and `own_death_live` goldfish decks);
  - the loss stands (`SelfHasLost`, which honours a can't-lose lock);
  - the opponent has not lost as well.
- In every other case it returns `kInvalid`, as before.
- The loop head publishes it (TurnSolver.cpp, the `player_lost_on_draw` check).

### The flag

- `MTG_DECKED_IS_DEATH`: `EnvOn(..., true)`, default ON; `=0` restores `kInvalid`.
- Reader: `nck::DeckedIsDeathOn()`.
- heurarm slot: `DECKED_IS_DEATH`, at the tail of both the enum and `kNames`, so it is per-job A/B-able.

### Unit test

`test/unit/test_duel_nck.cpp`, test case "duel NC K: a line that decks us reads as our own death, not as alive at the
cap (dr-horizon)". It covers:

- the decision table, both lever positions;
- the reader's default and the heurarm override both ways;
- the slot name;
- a K-sample `Pick` where the self-decking candidate now ranks below one that dies after T4. With the lever off it ranks
  first, which is the old defect.

It is a pure-function test. No integration test runs a real rollout into a deck-out, because a fixture would need a root
draw spell that empties the library, and this session could not build or run one.

### Validation

Syntax only (`-fsyntax-only`) on TurnSolver.cpp and test_duel_nck.cpp. Nothing was built or run.

**Expected play effect:**
- Duel: only on lines that deck us, which is rare within 15 turns.
- Goldfish: only on `own_death_live` decks with a self-decking root line. Other goldfish decks never take the branch
  (own death is not live there), so they stay byte-identical.

Validate it as a play change in the next combined build.
