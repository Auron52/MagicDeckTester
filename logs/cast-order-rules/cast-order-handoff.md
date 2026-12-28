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

## Status (2026-12-28 ~12:25 UTC) -- HANDOFF (context ~250K)
Commits on `wip/cast-order-rules-20261228` (pushed with this file): e4fcc281e (rules a/b/c/e + AA WG-first + diagnostics),
7c33dcc11 (CastOrderPin respected; MTG_CAST_ORDER_RULES_ONLY_SHORT default ON; rule (e) dropped), + the logs commit.
Binaries: `build/scratch/cast-order-rules/mtg.ab` = e4fcc281e; `mtg.ab2` = 7c33dcc11 (Release, MTG_PGO=0).
`report.md` (this dir) is the draft final report: sections 1-5, 7, 9 written; placeholders COMMITS_PLACEHOLDER,
RULE_E_PLACEHOLDER, ELVES_7310033_PLACEHOLDER, BODY2_PLACEHOLDER (put sections 6 = ab2 three-arm table + AA row, 8 = unit
tests / pin, 10 = inventory, 11 = approval items, 12 = open questions there).

Done / measured:
- Census-case repros on mtg.ab (enforced rules): all (a)(b)(c) cases APPLY-DROP-ORDER -> 0; Cyclone unchanged.
- Census light/heavy off vs enforced (logs/mana_oracle/cor-{light,heavy}-{off,on}): ADO 25+34 -> 0 (cyclone 8 stays);
  heavy PHANTOM 129 -> 53, no new class; AA identical. Light: elves APPLY-DROP 0 -> 21 = ONE decision, seed 7310033
  gi32 T4 {Visionary x2, Priest, Llanowar}: the same Llanowar drop exists in the off arm (DROP-COVERED there); with the
  rules the realised line also pays a Visionary draw, so it no longer equals another menu plan. Realised order = Llanowar,
  V, V, Priest (inventory picks); the oracle pays Llanowar from a Forest and taps Archdruid after -> a PAYER source choice
  (the scaled dork tapped before its grower resolves), not an order defect. Fill ELVES_7310033_PLACEHOLDER with that.
- ab1 (off vs enforced, 25 decks x 300, seed 7340001): net -8 (elves -4, selesnya -3, shades -1), 0 slower, units
  +0.03%, cpu -0.66%; d8 replay set empty. AA WG-first: 0/0, stats wg_first=46038 sprawl_fallback=948 neither=115444.
- Unit tests: e4fcc281e had 4 failures caused by the enforced rules (all pass with MTG_CAST_ORDER_RULES=0): Beasts
  "Kaheera companion: hand entry ... site-9" (rule b moved Warchief ahead of Kaheera -> no Packleader draw) and 3 Elves
  ladder tests (rule a reordered the ladder's pinned trial). 7c33dcc11: **5567/5567 pass** (`unittest2.log`).
- Decider stats (po2, 8 decks x 30, seed 7360001, off / enf / short): in report.md section 5. Only-short: all fallback
  picks -20%, decider rescues back at the off level; enforced: perm rescue +4%, hoist x42.
- Conflicts with deck lists: report.md section 7 (Stompy + Panglacial USER lists, Beasts Kaheera rank, Wellwisher ladder).
- PRE-EXISTING crash (not ours, reproduced with rules off): Triple Triad seed 7350013 gi12 (no profile, d5 b20) aborts
  "native main continuation has no current search horizon" (TurnSolver.cpp RunNativeMainContinuation; code from
  711237fcd). `build/scratch/cast-order-rules/crash/tt12-plain-off.out`. inv2.json excludes that game.

Running (all mine, detached):
- `big2b.sh` (pid in big2.pid; waits on bigrun.lock, which step2-walks/odometer sessions held all morning):
  A = census-case repros on mtg.ab2 (shipping default) -> `rep2/*-short.txt`, "A done" in big2.status;
  B = ab2 3-arm A/B (off / enf / short; 25 decks x 300; seed 7340001) -> `ab2.cmp-{enf,short,enf-short}.txt`, ab2.DONE;
  C = census light+heavy on the shipping default -> logs/mana_oracle/cor-{light,heavy}-short, beside the all-deck order
  inventory (inv2.err; summarise with `python3 tools/invsum.py inv2.err`), inv2.DONE; big2.DONE at the end.

Remaining, in order:
1. Wait for big2b (background waiter on the DONE markers, PID-based, never pgrep -f).
2. rep2: count APPLY-DROP-ORDER per case (grep -c 'APPLY-DROP-ORDER') -- do the census cases still clear under only-short?
   (The oracle's walk and OrderPaysSequentially can disagree; a case where the given order "pays" by the walk but the
   apply drops would now stay flagged. If some do, report it: that case argues for enforced, or for a walk fix.)
3. ab2: per-deck net and units/cpu for off->enf, off->short, enf->short; slower games -> d8 b0 replay
   (`tools/gen_d8.py ab2.json ab2 d8b.json off:short` then one pooled batch under the lock, MTG_PGO=0).
4. Census short vs off: no new flags (compare with cor-{light,heavy}-off).
5. Inventory (USER ruling 4): fires per stage/domain per deck from inv2.err; then ONE pooled play A/B with each order-search
   family OFF on the decks where it fires (heurarm flags, JSON booleans: MTG_PO_UNLOCK_ORDER [all 13 unlock domains;
   no per-domain flag exists], MTG_PO_LAND_AURA_DOMAIN, MTG_PAYABLE_ORDER_RITUALS [credited-producer],
   MTG_PO_DAMAGE_ORDER, MTG_SCALED_GROWER_DECIDER, MTG_DOMAIN_WIDEN_ORDER if heurarm) vs the default, ~300 games. Report
   only, change nothing. A census per family-off is optional (heavy); say if not run.
6. Finish report.md; commit (`git add -f logs/cast-order-rules`), push ONLY `wip/cast-order-rules-20261228`.

Approval items to list (USER ruling 5; each: order, what it buys, CPU, slower-game recovery):
- (a) grow-the-count, (b) reducer-first, (c) amplifier-first, under ONLY-SHORT (recommended) vs ENFORCED;
- MTG_CAST_ORDER_RULES_ONLY_SHORT itself (a restriction that makes the rules a first-try fallback; recommended ON);
- AA Wild Growth first (bought nothing measurable in ab1 / census: 0/0 games, AA census identical) -- the USER asked for it
  as the default, and ruling 5 says drop what buys nothing: ASK;
- rule (e): dropped (never fired);
- (d): proposals only (decider credits filter conversion; or the drafted Cyclone order ON; dominance fold for 7310002).
