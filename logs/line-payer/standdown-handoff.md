# Line payer stand-down: handoff (2026-12-25)

**COMPLETE (2026-12-25 ~08:30Z): every step below finished in the same session; the results are in
`logs/line-payer/standdown-report.md`. Nothing is running. Kept for the record only.**

Branch `wip/line-payer-standdown-20261225`, worktree `.claude/worktrees/line-payer-rollouts`. Report draft:
`logs/line-payer/standdown-report.md` (inventory + the first combined A/B are written; the final-set sections are not).
Scratch: `/workspaces/MagicDeckTester/build/scratch/line-payer-standdown/`. Never push `phase-1-2-deck-analyzer`, never
use `scripts/push_queue.py`, never accept GT (the parent lands). Push the wip branch only.

## Done (commits)
- `469225a10` `MTG_LINE_PAYER_RETIRE` measurement mask (default 0); binary `mtg.r1` (scratch) is this commit.
- `144f5475d` retire all 14 candidates outside NC (`RungsRetired()`, was `LineKeepRetired()`); deleted the drop mask.
- `9682469da` keep the scaled-land route (64) and line-float tap-first (4096) live (activations; dig hand demand +
  unseen guard are demands the payer does not carry). See `git log`.
- `98b4e13f1` FINAL SET: also keep the scarce-colour hold (8192) and line-spare generic-first (2048) + spare-tight (8)
  live; spare-tight keeps its step-1c live-frame drop (`MTG_LINE_PAYER_DROP`, now bit 16 only). Retired outside NC =
  bits 1,2,4,16,32,128,256,512,1024 = `MTG_LINE_PAYER_RETIRE=1975` on `mtg.r1`. 15 payer-level unit blocks pinned
  with `linepay::LiveForce rung_pin(0)`.

## Measurements so far (12,000 held-out games, seeds 9100001/9200001, play settings, MTG_PGO=0, mtg.r1 both arms)
- `ab.all` (16383, all 14 bits) vs `ab.base`: every deck net <= 0 (elves -1, cyclone -1 [3 faster/2 slower]); user CPU
  -2.1% (24,306 -> 23,792 s summed job CPU). Both slower games (cyclone s9100001 gi83, s9200001 gi221, T4->T5) recover
  at d8 b0 (`rec_all.*`, T4 both arms, digests identical). Table is in the report section 2.
- `ab.b1` (haste keep alone): 0/0, niv digests moved, niv CPU +8.5% (noise band +-5%).
- `ab.b2` (ramp filter {C} feed alone): 0/0, bruna + niv digests moved.
- Unit target on the 16383 tree (`unit_t1.log`): 33 failing cases. Attribution (rebuilt mtg-test probes):
  * scaled-land route (64): test_mazes_end_f6 g1483 (Maze's End {3} activation), test_merfolk_turns x2,
    test_beasts_cards Nykthos -> kept live.
  * tap-first (4096): test_dragons_eng DIG_FLOAT_HAND_DEMAND (held Bolt outside the line), 5 Dragonstorm line-float
    blocks incl. unseen guard, storage tier -> kept live.
  * scarce hold (8192): test_line_generic.cpp:107 EDF Cloud of Faeries + Wild Growth onto Mariposa, an APPLY-level
    drop (spells_cast 1 vs 2): the line payer does not model a land Aura's host hold -> kept live.
  * line-spare generic (2048) + tight (8): test_mana_oracle.cpp:1172 Auras Kor draw, APPLY-level: a one-cast plan's
    breakpoint continuation [Light-Paws, Rancor]; the one-cast demand does not realise a rest ending in a creature
    Aura (mechanism suspected, not traced: LinePayKnownRest / the rest walk stops at the Aura cast) -> kept live.
  * the rest are payer-level tests of a retired rung (TapForCostDirect with line scopes bound by hand; no apply frame,
    so the line payer cannot act) -> pinned LiveForce(0) as the onecast step did for line-keep.

## Running (chain6, pid in chain6.pid, log lines in ab.log / cs.log / nc.log, marker chain6.DONE)
1. lane build of `mtg` + `mtg-test` at 98b4e13f1 -> `mtg.x3`, `mtg-test.t3`, marker `build_x3.DONE`.
2. `ab.r3` = mtg.r1 `MTG_LINE_PAYER_RETIRE=1975` on ab.json (the MEASURED final arm; under bigrun.lock).
3. `ab.x3` = mtg.x3 default (deletion identity vs ab.r3: compare `ab.r3.dig` and `ab.x3.dig`, must be equal).
4. corpus: `cs.r3`, `cs.lp0` (mtg.r1) vs `csx.x3`, `csx.x3lp0` (mtg.x3): identity with and without the line payer.
5. lane: scenarios on x3 -> `scen_x3.log`; full unit on t3 -> `unit_t3.log` (expect 0 failures); marker lane6.DONE.
6. NC A/B: `nc.base` (mtg.r1, MTG_NC_SEARCH=1) vs `nc.x3` (mtg.x3, MTG_NC_SEARCH=1): expect digest-identical.
7. order check `ordx3.{snowfull,wide}.t{1,4}.{out,err}`: per-game `[win]` lines and job digests t1 == t4.
The CPU agent (`.claude/worktrees/line-payer-perf`, big1.sh) held bigrun.lock ~70+ min at 06:40Z; chain6 waits on it.

## Remaining, in order
1. When `ab.r3.DONE`: `python3 logs/line-payer/ab_compare.py $S/ab.base $S/ab.r3 --moved $S/ab.r3.moved.tsv`; every
   deck net <= 0? Slower games -> `make_recovery_manifest.py $S/ab.r3.moved.tsv $S/ab.json ab.r3 $S/rec_r3.json` and
   `box_lane.sh --slots 2 -- $S/run_rec.sh $S/rec_r3.json rec_r3 $S/mtg.r1 "MTG_LINE_PAYER_RETIRE=1975"`.
   CPU table: `logs/line-payer/cpu_table.py $S/ab.base $S/ab.r3`.
2. Identity: `diff $S/ab.r3.dig $S/ab.x3.dig`, `diff $S/cs.r3.dig $S/csx.x3.dig`, `diff $S/cs.lp0.dig $S/csx.x3lp0.dig`.
3. NC: `ab_compare.py $S/nc.base $S/nc.x3` (+ `diff nc.base.dig nc.x3.dig`); user CPU per deck via cpu_table.py.
4. Order: compare `grep '\[win\]'` (sorted) and job digests between t1 and t4 for each manifest.
5. scen_x3.log 797/797; unit_t3.log all pass (if not: pin or attribute as above).
6. Write report sections: 2b per-bit, 3 unit-target findings (the four holes above), 4 final set A/B + recoveries,
   5 deletion identity, 6 NC, 7 order, 8 recommendation + USER question; update the plan Status
   (`docs/design/line-payer-plan-2026-12-24.md`), commit, push the wip branch.

## USER rulings (verbatim, from the brief and step1c-handoff.md)
- "+1 is not neutral. 0 is neutral."
- "My more than native just means that I was recognizing the lack of convergence under native previously. I'll let you decide what was causing it and work from there. So essentially I want any compromises on performance to be well-used to significantly speed up convergence."
- "a full line payer does not replace smart payment on smaller lines. This is especially true for the non-clairvoyant player using the viewer and non-clairvoyant 1v1 play"
- "Most cases we want to be solved without any extra search." and "If there are ordering issues I think we can take those up explictly. I don't want to search every order."
- The mana oracle stays a separate implementation: the payer must not reuse oracle code.
- "I would rather cost CPU than quality" and "the biggest concern is that we struggle to support the new case without breaking something else."
- NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our actual future first."
- Brief: every slower game must recover at --depth 8 --budget-ms 0; one big run at a time (flock bigrun.lock); lane jobs <= 2 slots; no timeout / pkill -f / pgrep -f; never touch references/.
