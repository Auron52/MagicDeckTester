# cast-order-rules handoff (DRAFT, kept current)

Branch `wip/cast-order-rules-20261228` (worktree `.claude/worktrees/cast-order-rules`), base origin/phase-1-2-deck-analyzer 1c03cf1c4.
Scratch: `/workspaces/MagicDeckTester/build/scratch/cast-order-rules/` (repro.sh, tools/{mkab.py,cmp2.py,armsplit.py,gen_d8.py,scan.py}).
Never push `phase-1-2-deck-analyzer` (the parent lands it). Push only the wip branch.

## USER rulings (verbatim)
- "The mana system NEVER adds branches." / "best way to pay turn with plan X is not something that should add branches." / "the search informs the mana system."
- Ordering: "I don't want to search every order." The shape is an ideal order plus fallbacks. Agreed earlier: Wild Growth before Utopia Sprawl with a usable-host fallback; land Auras -> untapper -> rest; the untapped host's Aura first; Auras -> lifegain -> Alchemist tap; a rock goes after land Auras it cannot help pay for.
- "Most cases we want to be solved without any extra search."
- NC: "We need to make the tricky payment decision before we reveal the new cards." "Importantly we cannot look at our actual future first." "Even if we are looking at possible futures ahead to do so."
- 12-28, on proposals (a)-(e) as enforced ideal orders with no fallback: "All but d) seem to make sense. What is going on with d)?"
- Adoption bar (USER 11-24): many decks gain at play settings; every slower game must recover at `--depth 8 --budget-ms 0` (only clear clairvoyance is excepted; check it with MTG_NC_SEARCH=1). CPU is minimised, never justified by headroom.
- 12-28 on existing order searches (decider n<=7 permutations, the 13 unlock-order domains, Sea's land-Aura order search): "Trying multiple options to find the best is different form branching the search on it. As long as we have a preference order encoded I think this is potentially workable. To be clear, we still want to minimize the extra work and minimize it if possible, though." -> try the ideal order first, fall back in preference order only on failure; report whether the decider's call count/cost drops.
- 12-28 AA Utopia Sprawl vs Wild Growth: "We potentially need a fallback here because the right order depends on our needs. If we needed a different colour than green in our current line then Utopia Sprawl would be better, but usually Wild Growth is better because it makes it easier to cast the Utopia Sprawl when we can use the Wild Growth mana."
- 12-28 refinement: "With the Sprawl situation you actually need 2 things: 1. The Sprawl colour is needed 2. We can't or don't want to chain them so that the Sprawl lands on an untapped land. It is because there are two requirements that the Wild Growth would be the default."
  => Wild Growth first is the default. Sprawl first ONLY when BOTH (1) the line needs Sprawl's chosen colour and (2) the chain (Wild Growth first, then Sprawl onto a still-UNTAPPED land) is not available or not wanted. If Sprawl can go onto an untapped host after Wild Growth, keep Wild Growth first even when the Sprawl colour is needed. AA list: DecisionProviders.cpp ~69033 `kAaV2List` (Sprawl first today).
- 12-28 on (d): "It seems like some of the lines are false positives and 7310040 sounds like a really bad line. Why are we not using Song to cast the Unpredictable cyclone and cycling the Curator." Answer (i) was the flagged plan PLAYED (coordinator replay log: build/scratch/line-payer/cyc40/, do not re-run), (ii) why not Song -> Cyclone -> cycle (never enumerated: MTG_GATE_ATTRIB=1 / judged unpayable / valued lower), (iii) classify 7310002, 7310013 with evidence. Diagnosis only; fixes are proposals.

- 12-28 more on Sprawl / Wild Growth (put verbatim in the code comment too): "But yes, I'm sure there will be cases where we can't afford to do this. Wild Growth first is the better default because the G can pay for Utopia Sprawl which is given flexibility in the colour to pick, whereas in the other way around the Sprawl may have to choose G or spend G from a dual to play the Wild Growth. But the calculus changes when we aren't making the Utopia Sprawl usable this turn."
  Coordinator's reading: preference order = Wild Growth first, then Sprawl usable this turn (the default). Fall back to Sprawl first when its colour is needed AND the chain is not affordable, or when the Sprawl-usable-this-turn premise fails (host already tapped, or nothing left in the line can use its mana) -- then compare both orders on the current line. Measure how often each branch fires on AA and any other deck with both Auras.

- 12-28 USER rule on cast-order fallbacks (governs all order work): "These are less of a concern than actual branches from mana payment which we need to avoid. I suppose the idea is that we have a priority order for cast positions for specific spells. If we can't make the best one work we try some of the other options. This is okay from my perspective except that it must be approved by me as a change to the cast order, not randomly searched by the engine. You are free to prototype cast-order changes like, but just not accept them without my consent. We do not want to add new orders that do not actually buy anything."
  => (a)(b)(c)(e) + AA WG/Sprawl are approved; each must BUY something (census flags cleared and/or play gained) or be reported "buys nothing" and dropped. Any NEW order/fallback = prototype, default OFF, proposal only.
  => Inventory task (after builds): for existing order searches (PayableCastOrderCoreImpl n<=7 permutations, the 13 unlock-order domains, Sea's land-Aura order search) log which non-default orders they pick on a pooled all-deck sample, how often each fires, whether the pick buys anything (rerun with that domain off: census + play). Report only; don't change them.

- 12-28 USER clarification: "The reason these need approval is that they are, at root, cast order changes. Those need to go through the user." And: "you can feel free to prototype changes without consulting me. I don't want to be a bottleneck on this, but the final step should be to seek an approval, before moving on to other work that is not blocked."
  => Prototype/measure freely; final report lists each cast-order change as an approval item: the order, what it buys (census + play), CPU cost, slower-game recovery.

## Tasks
1. (a)(b)(c)(e) rules: TurnSolver::ApplyManaCastOrderRules (TurnSolver.cpp after SpellReducerOrderDomainSel), flag MTG_CAST_ORDER_RULES (heurarm CAST_ORDER_RULES, default ON), called first in ApplyPayableCastOrder (ManaPayment.cpp). Stats: MTG_CAST_ORDER_RULES_STATS=1 (moves per rule + strict-rank conflicts by provider).
2. (d) diagnosis.
3. AA Wild Growth default with the two-condition Sprawl fallback (own A/B row).

## Status (2026-12-28 ~18:50 UTC) -- ALL SIX STEPS DONE; report.md is FINAL (sections 1-12)
Second agent (resumed from this file at ~12:20Z). The coordinator had big2b run beside the odometer chain at reduced size
(big2c.sh, no lock, 16/8 threads) -- done. Everything measured; nothing running.
- rep2: every (a)(b)(c) census case clears under only-short too (report section 2).
- ab2 three-arm (report section 6): off->enf -8 (0 slower), off->short -6 (0 slower), enf->short +2 (Elves gi98, Shades gi227).
  d8 b0 replay (d8b.out): neither game recovers in either direction (order realisation, not a search branch). CPU column
  unusable (beside odometer); paired probe cpu2.out: Panglacial +18% CPU at identical play under only-short (the walk).
- Root causes (coordinator's addition): Elves gi98 = Leaf-Crowned Visionary cast trigger / lord order (not mana);
  Shades gi227 = extort (only the Gauntlet-first order also pays an extort; checked with the T4 oracle).
  Narrower-trigger prototype XKEEP ((c)+X spell) measured on 6 decks x 300 (xk.out): 0 games changed -> DROPPED,
  diff in xkeep-prototype.diff, source reverted (the worktree build dir holds that binary; rebuild before use).
- Census short vs off (section 3b): no new defect flag; MISS light 203->170, heavy 176->142.
- Inventory + family-off A/B (section 10): fam.cmp.txt. Rituals family buys +180 (Cantrips is the exception, -19),
  unlock +65, land-aura +15, whole decider +5, domain-widen / scaled-grower / sac-fodder 0.
- Approval items: report section 11; open questions section 12.
Remaining: none on this branch except the USER's answers (section 12). Push only wip/cast-order-rules-20261228.

## 2026-12-29 USER clarification: reviewed orders are the integration target

The USER asked how the generic rules interact with user-defined rules and
clarified: "Really what we should be doing is making sure that we have a
reviewed order." The generic `(a)`/`(b)`/`(c)` pass and `ONLY-SHORT` are
prototypes only. `ONLY-SHORT` can still override a deck list when the given
order fails its payment walk; the measured conflicts are in report section 7.
Report section 14 now defines the gate: draft and review complete, distinct
per-card priorities and explicit payment fallbacks for affected decks, then
implement the approved result in each deck provider and measure it. Do not
land the generic apply-site pass based on the old section 11 recommendations.
The earlier "remaining: none" status above is superseded by this work.

For decks/Elves specifically, the 2026-12-06 USER-reviewed cheapest-first
`ElvesExplicitOrder` already puts Clancaller before Magistrate, but its default
is OFF for that deck after unrecovered depth-8 slowdowns (ON for Wellwisher).
The generic `(a)` pass only masks that gap in some games. See report section 14;
amend and resubmit the existing Elves order rather than treating `(a)` as a new
Elves priority. Keep the distinct tap-choice issue Elves 7310033 separate.

The USER then set the priority: implement reviewed orders that are not applied,
and draft complete orders for decks that have none; stop spending time on small
generic tweaks for unordered decks. Report section 15 inventories the affected
decks and puts the currently disabled reviewed Elves order first. The current
generic-rule branch is diagnostic only.

The USER further clarified the end state on 2026-12-29: "The goal is a set of
fully user reviewed and validated orders for each deck. For decks that have
this it finally makes sense to dig deep into any remaining problems. Note
that decks that are currently undergoing a lot of work should probably be
left for later as they might get orders from the agents working on them."
Report section 15 and `order-coverage-2026-12-29.tsv` now track all 85 active
suite decks, with conservative provisional stages. Check the live provider and
dated review record before trusting the older design summaries: AA V2 and
Soldiers are both USER-adopted and default ON, contrary to stale text in
`cast-order-rankings.md` and the former section 15. Defer substantial active
deck work; Donate is known USER-paused. The only reviewed-but-disabled order
found so far is Elves. Its remaining seven d8 slowdowns after the two proposed
amendments are historical, from the 2026-12-06 engine, in
`docs/design/analysis-Elves.md`; do not call it validated. Report section 16
rechecks those exact seven on PHANTOM `mtg.ph4` at d6/b20: all seven tie
under `listX` (reviewed list + Crossroads-late); `listVX` also ties six but
2HG `9462001+191` still loses T4 to T5, including at d8/b0. The latter is
caused by the unconditional Visionary-first proposal changing T2 Priest into
Joraga; `listX` without that hoist keeps T4. `listX` also ties generic in all
seven exact historical games at current d8/b0. A current-engine full A/B and
depth-8 checks on any *new* slower games remain. Do not develop a conditional
Visionary priority unless the full A/B shows that `listX` still needs one.

## 2026-12-29 scope and latest rulings

The USER identified Shrines, Panglacial Ramp, Cipher, Recursion, Last Stand,
Flicker, Grozoth, Triple Triad, Planeswalkers, Curses and Coin Flip as under
substantial concurrent work. Defer their order work. The matching four keys
in the current 85-deck goldfish suite are marked `deferred_active` in the
tracker; the others are outside that snapshot. Donate remains USER-paused.
New decks in the 1v1 branch are lower priority: finish orders for all decks
that will be goldfished first. Order work on those 1v1 decks does not block
merging or rebasing the 1v1 branch.

The USER chose to **keep Wild Growth before Utopia Sprawl** as the stated
default, even though that A/B had no measured game or census change. Treat it
as an amendment to the adopted AA V2 deck order, with the documented
line-dependent Sprawl fallback, and include it in the full order review and
validation. The earlier generic rule pass remains diagnostic only.
