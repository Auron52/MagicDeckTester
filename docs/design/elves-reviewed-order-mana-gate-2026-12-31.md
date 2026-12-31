# Elves reviewed order: Wave menu diagnosis

**Status (2026-12-31):** The proposed full-applier gate retry had no measured
effect and was removed. No engine change is proposed from this experiment.
The shared Elves order stays off; the Wellwisher Elves order stays on.

The current-source mana oracle ran 40 Elves games at seed 7310001, with
the reviewed order off and on. Both arms used one Release binary with the
separate PHANTOM folds disabled. The off arm reported 17
`APPLY-DROP-ORDER` flags and 7 `ENUM-GAP` flags. The reviewed-order arm
reported **zero** `APPLY-DROP-ORDER` and the same 7 `ENUM-GAP` flags.
The oracle-on run was byte-identical to its oracle-off play control. Both
order arms averaged 3.9750 turns over the 40 games; their play digests
differed. These counts are a local census, not adoption evidence for the
reviewed order: the previously documented depth-eight losses remain.

Five of the seven remaining enumeration gaps occur in game 6, turn 3.
The board has Concordant Crossroads and ready Elves; the hand has
Llanowar Elves, two Priests of Titania, and Genesis Wave. The reviewed
sequence is Llanowar → Priest → Priest → Wave. For X=3–5, the independent
oracle pays every selected cast in that sequence. Some smaller subsets
fail the lighter sequential gate, but the full four-cast subset reaches
the generated plan list.
`ElvesOrderShortfall`, which applies the selected line through the
shared full applier, reports zero dropped casts for the reviewed order.
Disabling the sequential walk's cross-enumeration memo, canonical pay
memo, walk memo, and pretest one at a time left all five gaps, so this is
not a stale memo verdict. The remaining two gaps, games 30 and 35,
have different boards and are outside this prototype.

An isolated prototype retried a rejected Wave-last subset through that
full applier, with **the same selected casts in the same order**. A
same-binary 40-game comparison, both arms with the reviewed Elves order
enabled, returned the same 39 MISS, 7 ENUM-GAP, 7,022 audited plans,
4,521 gate rejects, and the same multiset of 1,389 oracle findings.
The prototype did not close any of the five game-6 flags. It was
removed before a test or held-out play run, since it had no behavior
to validate.

`MTG_DBG_MULTI=3` on the single game shows the four-cast subset reaching
`plans.push_back` with and without the prototype, and the existing
reviewed-order trial reports `short=0`. The final-menu cost trace has
the exact no-land key for Wave X=1–2 and X=8–11 but lacks X=3–5.
`MTG_ELVES_SCALING_PRUNE=0` puts X=3–5 into the final menu; the
single-game oracle then reports **MISS=0**. The Elves scaling-count
heuristic is the cause of these five omissions. The oracle's generic
“mana gate kept this plan off the menu” wording is misleading for this
case. The X-count prune needs its own review if this deck is pursued;
changing the cast order or its payment gate would not address it.

Evidence: `logs/mana_oracle/elves-order-current-{off,on,on-identity}/report.md`
in `/workspaces/MagicDeckTester/.claude/worktrees/phantom-folds-isolated-20261231`;
the same-binary prototype reports are
`logs/mana_oracle/elves-wave-gate-{off,on}/report.md` in this worktree.
The exact-game traces are under
`/workspaces/MagicDeckTester/build/scratch/phantom/elves-wave-gate-gi6-*`;
the final-menu and prune-off traces are
`/workspaces/MagicDeckTester/build/scratch/phantom/elves-gi6-{menu-keys,no-scaling}-20261231.err`.
