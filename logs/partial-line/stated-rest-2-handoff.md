# Stated rest, round 2: handoff (2026-12-26)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/stated-rest`, branch `wip/stated-rest-20261225`. Background:
`logs/partial-line/stated-rest-report.md`. Do NOT land; the parent rebases this branch onto batch 5.

## Done (commits on top of 3fbff9650)

* **Task 1 (full3):** already committed by the previous agent as 3fbff9650. I re-ran `compare_rest.py` on
  `build/scratch/stated-rest/full3.jsonl` (`compare3.txt`) and got the same result: 0 turns worse; Maze's End, Mirrorwing and Elves
  fixed; Boars, Cyclone, Prevent_Damage and Stompy still strand.
* **238cb784a, task 2 (gate) + part of task 4 (ritual):**
  * `LinePayProbe.cpp NumbersUnique`: the active player's permanent numbers must be pairwise distinct and held by no
    other player's permanent. Opponent permanents may duplicate among themselves. The comment there gives the proof:
    a payment touches only the payer's permanents; every recorded or looked-up number is an active-player number, and
    Find reaches it uniquely; ApplyDelta moves only active permanents; SnapHash is a bucket hash. `Transfer` now skips
    non-active permanents (they are taken from n_next as is). This is exact under the same "payments never touch
    opponent permanents" fact. `BoardNumbersUnique` (the walks' pass-2 gate) uses the same function. The header comment
    is updated.
  * `TurnSolver.cpp LinePayWalkStated`: the "already there" check on an entering permanent now matches number AND controller.
  * `StatedStep::ritual`: a stated CAST (bound-sequence later cast or `rest=cast`) of a fixed-burst ritual
    (`ritual_floating_mana > 0`, not `untap_x_mana_sources`) gets `ApplyRitualFloat(cp, def, 0)` after it is paid,
    between records, so the backtracker's Transfer carries it as native world. Cycles and acts never get it.
  * Unit tests (`test/unit/test_stated_rest.cpp`): opponent duplicate #0 lands keep the demand on and leave the lands
    untouched; an opponent #60 clashing with the Druid still refuses (applied=false); `BoardNumbersUnique` agrees,
    including an own-duplicate board. Ritual: Swamp, Swamp, Mountain; Bonesplitter {1}; rest Dark Ritual and then {B}{B}{B}{B}.
    The demand pays with the Mountain. A non-ritual in its place, or cycling the Ritual, leaves the engine's own payment.
    `mtg-test -tc="Stated rest*"`: 5/5 cases pass (the built binary also held a probe case, removed before the commit).
* **677813300, task 3:** `test/viewer_client_check.js testPlanAhead` (`--only-plan-ahead`; it is also in the full run)
  plays Goblins s2 T3 through the button, the picker, attack/library/token items, ✕ (a token takes its bound act with it), Done,
  and a commit whose "**" pin carries `rest=atk/<num>//<name>`. The engine accepted it. `server.js` factors the route into
  an exported `planCards()`. PASSED with `node test/viewer_client_check.js --only-plan-ahead`.

## Running job (mine; mine to kill)

`build/scratch/stated-rest/run_gate.sh` holds the bigrun lock (pid file `run_gate.pid`, log `gate.log`, marker
`gate.DONE`), and uses `mtg.gate` (md5 dd9dfb4e..., the build of 238cb784a plus the removed probe test). Head arm =
`mtg.new` (md5 7a7b80f5..., the head engine before this round). It runs:
1. Autonomous identity, `ident2.json` (8 decks x 100: the 6 from round 1 + Goblins, Fungus), `MTG_PGO=0`, both arms:
   compare `ident2.new.dig` with `ident2.gate.dig` (`diff`). Expect identical unless goldfish boards hold opponent
   duplicates.
2. `viewer_protocol_check.py --strict` on mtg.gate -> `vpc.gate.out`. Compare per-reference verdict lines with
   `vpc.new.out` (head). Every changed verdict must be explained (the legacy `--legacy-passive-opponent-lands`
   references are where the gate moves anything). No reference may stop replaying.
3. Full stated-rest measurement on mtg.gate -> `full4.jsonl`, `full4.log`. Then run
   `python3 logs/partial-line/compare_rest.py build/scratch/stated-rest/full4.jsonl`. Expect Boars s8_gi7 T3 and
   Cyclone s8_gi7 T4 now fixed. Rests holding a fixed ritual may move because of the ritual change; attribute them by
   looking at the rest tokens.

## Remaining, in order

1. Read the three results above when `gate.DONE` appears.
2. Run scenarios (`test/scenarios.sh` on the worktree binary) and the full `mtg-test` (already built at
   `build/Release/mtg-test`; rebuild first if the source changed), via `scripts/box_lane.sh --slots 2`.
3. Write the results into `logs/partial-line/stated-rest-report.md`: full3, the gate and its evidence, the tests, and the
   step-3 prerequisites below. Commit with `git add -f`, push `wip/stated-rest-20261225`, and start
   `gh run watch <id> --interval 60` in the background.

## Task 4 assessment (for the report's step-3 prerequisites)

* **Ritual mana: DONE** (exact for fixed bursts at no splice; Rite of Flame's graveyard bonus is undercounted because
  the walk moves no cards: the least it adds). The walk does not empty the float at a phase boundary (an atk item).
  This was already true for any float before this round.
* **Treasures: NOT small.** A `rest=tok///Treasure Token` enters the walk, but a probe showed `TapForCostDirect` does not
  pay `{1}{G}` from Mountain + an untapped Treasure Token (is_token, entered this turn) on a bare test board, so the
  token adds nothing as a source there. Find out why the pay-sac route refuses it here (a scope or permission the walk
  lacks, `IsPaySacSource`, `TreasurePaySourceEnabled` is on by default) before the viewer offers a Treasure entry.
  Fetched Gates (Maze's End) need a library choice: not exact.
* **"Untapped by something in the rest": NOT done.** Card-effect untaps need targets or choices. The exact route is an
  explicit stated item (for example `rest=untap/<num>//name`, untapping that permanent on the walk board with no
  payment). The delta model already carries an untap between records as native world. It needs a viewer picker entry,
  and the search would state it in step 3.
* **Activations paid inside the committing segment: NOT done.** Only casts are records (`CastPre` sites: TurnSolver
  13688, 15520, 89461, and the stated walk). Making segment activations re-choosable means instrumenting the
  activation payment sites in the apply with CastPre/CastPost (with `tap_first` for their {T}). It also means letting
  `LineSeqAtLastCast` treat a later activation as a later step, so the demand runs at the segment's last PAYMENT.
  This is medium-sized work.

## USER rulings (verbatim, from the brief)

- "Okay, but we should have defaults for this and only use it when needed. If the user doesn't choose the engine can just do so. Honestly, the mentioned case here is the type we could technically fix based on just general scoring if it does more damage to the opponent and has the same results otherwise."
- "Yes, and even in the case where the search does inform the mana system the mana system itself is not adding the branches. The search is seeing what it might need and letting the mana system know. The mana system NEVER adds branches."
- "We need to make the tricky payment decision before we reveal the new cards." / "Importantly we cannot look at our actual future first."
- "True, that's a good point. We could try just doing it without the hold idea first and see if it is sufficient."
- "I'm not too worried about the order at this point ... I just want to be making progress toward the full solution I outlined."

## UPDATE: the gate chain finished (01:13 UTC). Results in build/scratch/stated-rest/

* **Autonomous digests** (`ident2.{new,gate}.dig`, 8 decks x 100): **identical** (`ident2.diff` empty).
* **Reference replay check** (`vpc.gate.out` against `vpc.new.out`): 1,153 references on both. No reference stops replaying. **One verdict
  changed:** Fungus/claude_s3_gi2 `repaired` (one stale index, 8->7) -> `ok`. **Eight more change only in the detail of
  a `repaired` line** (which stale plan index was remapped; the verdict and outcome are unchanged): Accomplished_Alchemist s6_gi5, Bruna s18_gi17,
  Eldrazi_Displacer_Flicker s13_gi12 / s16_gi15 / s19_gi18, two more Fungus, one NivMizzetCombo. The plan menu at those
  frames changed, consistent with the line payer now modelling boards it used to refuse. STILL OWED: confirm that each
  is a duplicate-opponent-number board (for example a legacy `--legacy-passive-opponent-lands` replay), and say so per
  reference in the report.
* **Stated-rest measurement** (`full4.jsonl`, `compare4.txt`): **0 turns worse; 5 strands fixed** (round 1's three plus
  **Boars s8_gi7 T3 and Unpredictable Cyclone s8_gi7 T4**). The only strand -> strand left with a stated rest is the
  non-payment verdict (Prevent_Damage). Boars s8_gi7 T4 now pays differently mid-turn (H [2,20,47], PR [3,20,47], two
  Birds of Paradise: an identical-source swap) with the same result.
