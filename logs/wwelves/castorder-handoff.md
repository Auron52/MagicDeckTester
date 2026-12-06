# Elves cast order -- handoff (2026-12-06)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/elves-castorder`, branch `wip/elves-castorder` (from
origin/wip/wellwisher-elves e3cf78dd4). Push ONLY this branch; never the shared branch, never push_queue, never references/.
Ledger sections: "Elves cast order -- the USER's rule, built and measured" at the end of BOTH
`docs/design/analysis-Wellwisher Elves.md` and `docs/design/analysis-Elves.md`.

## USER rulings (VERBATIM)
* 2026-12-06: "But yes, cheap elves should go first typically. Though, in the other elf deck we need to think about
  whether they have haste as, in that case, we may want to play more scaling elves before we run out of mana. That said,
  even in that case you want to play cheapest first if you can."
* 2026-12-06 (relayed by the coordinator): "That said, I would like you to make a cast (and ability, but not mana ones)
  order with one item on each line." / "And I will review it." -> the coordinator drafts the per-item list; build the
  mechanism to encode it (done: ElvesExplicitOrder), encode the stated rule until it arrives, do NOT settle the final
  default until the reviewed list arrives.
* 2026-11-27 (tap order): "on earlier turns when we are setting up, you usually want to use the scaling elf mana last,
  to get more on board before you tap it."
* Provider ruling: "Maybe it would be preferable to have some shared baseline code rather than just inheriting one from
  the other. That way it would be obvious if you are changing both." (a both-decks rule goes in ElvesBaseProvider)
* Brief: ship DEFAULT ON if not-worse; if worse, root-cause the losing games and amend, do not leave it off / fall back
  to generic. Sink-last (MTG_ELVES_SINK_LAST) stays a pending USER decision, default OFF.

## Done (see the commit on wip/elves-castorder that carries this file)
* `MTG_ELVES_CAST_ORDER` (heurarm ELVES_CAST_ORDER, replaces the retired WWELVES_FEEDER_CHEAP_FIRST slot, the last one):
  ElvesBaseProvider::ArrangeCastOrder + ElvesOrderKey + ElvesOrderPays (DecisionProviders.cpp, "THE ELVES CAST ORDER").
  DEFAULT OFF. ActivationOrderRankForAction reads ability items of the (empty) explicit list.
* `MTG_ELVES_ORDER_PROBE=1` (diagnostic): one stderr line per arrangement (rung, casts, board).
* 4 unit tests in test/unit/test_elves.cpp ("Elves cast order: ..."): pass (run via logs/wwelves/castorder/unit_quick.sh,
  which compiles test_elves.cpp alone against the worktree's libmtg-core.a). The FULL mtg-test target is NOT built yet.
* A/B AB1 (logs/wwelves/castorder/AB1.summary.txt; scratch build/scratch/castorder/AB1.*): net better on all four
  blocks (Elves std 22/5, 2HG 20/2; WW std 15/0, 2HG 8/2); `both` == `on` game for game.
* d8 b0 (build/scratch/castorder/d8a.json, D8A.*, traces D8A_tr/; logs/wwelves/castorder/D8A.wins.txt): recover Elves
  2HG 132, WW 2HG 240; NOT recovered Elves std 46 181 580 1290 1659, Elves 2HG 290, WW 2HG 359.

## Findings to build on
* The 5e lost games: std 1287, 2HG 287 / 666 / 879 = Leaf-Crowned Visionary cast after a 1-drop (lost draw) -> the
  watcher-first key. std 60 = Crossroads haste T3: scenario logs/wwelves/castorder/g60t3_scenario.json (d8 b0, expect T3).
  With a temporary per-name order env (removed) only Clancaller -> Priest -> Taunting Elf wins; Taunting-first,
  Priest-first, Clancaller-Taunting-Priest all fail -- yet ElvesOrderPays (and hand arithmetic) say cheapest-first pays
  with MORE mana. The off line's Genesis Wave X=3 is NOT in the T3 menu (X<=2 in both arms): it comes from a mid-line
  re-solve. So the loss is an engine-realisation / breakpoint mechanism, not payability. Root-cause it with the scenario
  (MTG_BP_TRACE prints [bp-pay] exec lines; the order is what changes which continuation re-sizes the Wave).
* std 46 / 181: Crossroads lines, diverge at T1 (the off arm wins T3 casting hasted Priests early). WW 359 (no haste)
  also diverges at T1: off T2 {Priest, Llanowar}, T3 {Perfect, Warcaller K2}, T4 win; on arm never plays that line.
  At d8 b0 the whole game is in the window, so these are lines the new order makes unreachable (coverage), not rollout
  noise. First step: re-play the off arm's winning turn as a scenario under the new order and see what realises.

## Remaining, in order
1. Root-cause the 7 non-recovered games (above), amend the rule, rebuild, re-run AB (gen_ab.py -> run_batch.sh ->
   summarize.py) and the d8 b0 repros (gen_d8.py) until every slower game recovers and each deck is net <= 0.
2. Then set the default (ON if the bar is met; the final default waits for the USER's reviewed list -- report it).
3. Build the full unit target (`bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh release -- --target
   mtg-test`), run `-tc="Elves*"`, and the `wwelves_*` / `elves_*` scenarios (`build/Release/mtg --scenario <f>`).
4. Final ledger numbers in both ledgers; commit; push wip/elves-castorder; report.

## Box notes
* Never `pkill -f` a pattern (it matched another agent's build command line once here; that build had already finished).
* Builds: `bash scripts/box_lane.sh --slots 2 --cap-gb 4 -- ./build.sh` (cap 6 waits for 14 GB free).
* Running at handoff: nothing of mine. The rule-miner (PID 3839766) belongs to the wellwisher-elves session.

## NEW (arrived at handoff): the USER-REVIEWED LIST -- this supersedes the stated-rule encoding above
Relayed by the coordinator 2026-12-06, VERBATIM:

USER amendments, VERBATIM:
"Marwyn, the Nurturer is likely an exception. It should go at the start if possible. If mana doesn't allow this, (because
you need to play other 1-drops first to afford the line) then it should go as soon as allowed. Lodge untap would ideally
just be handled by the mana engine, ensuring either the creature is available to attack or that it can tap for mana
again."

THE LIST (amended; [E] = decks/Elves only, [W] = Wellwisher Elves only; applies within one main phase):
0. Marwyn, the Nurturer [E] -- FIRST if the plan can pay for it there; otherwise at the earliest position the plan can
   pay for (after only the 1-drops needed to afford it).
1. Concordant Crossroads [E]
2. Llanowar Elves / Elvish Mystic / Fyndhorn Elves (1-mana mana Elves)
3. Pelt Collector [W]
4. Taunting Elf, Joraga Warcaller (unkicked), Allosaurus Shepherd (cast)
5. Imperious Perfect: make a token ({G},{T}) [W]
6. Leaf-Crowned Visionary [E] (first of the 2-drops)
7. Priest of Titania
8. Elvish Clancaller
9. Wellwisher [W]
10. Elvish Archdruid
11. Imperious Perfect (cast) [W]
12. Ezuri, Renegade Leader (cast)
13. Galadhrim Brigade, no squad [E]
14. Reclamation Sage [W]
15. Dwynen, Gilt-Leaf Daen [W]
16. Immaculate Magistrate (cast) [E]
17. Elvish Clancaller: fetch another Clancaller ({4}{G}{G},{T})
18. Genesis Wave (X = leftover)
19. Joraga Warcaller kicked / Galadhrim Brigade with squad (the scaling sinks: after every other creature)
20. Immaculate Magistrate: counters ({T}) [E] -- after every Elf has entered
21. Allosaurus Shepherd's "Elves become 5/5" -- after every Elf has entered
22. Ezuri: +3/+3 and trample -- last (the engine already spends leftover mana on it at combat)
23. Wellwisher: gain life ({T}) [W] -- only on non-attackers, after combat

Haste exception [E]: with Crossroads in play, if cheapest-first can't pay for the whole plan, move Priest of Titania /
Elvish Archdruid (and Marwyn, already first) earlier, cheapest of them first. If cheapest-first can pay for it all, keep it.
REMOVED from the cast order: the Wirewood Lodge untap -- it stays with the mana engine (burst model inside payments + the
trailing untap). No cast-order rule for it. CHECK (report only, do not fix): does the engine ensure the untapped creature
can either attack or tap for mana again? Known gap: the trailing UntapCreature auto-targets the highest-yield tapped Elf.
Visionary's slot (6) and Pelt first (3): accepted as drafted.
Coordinator's encoding instructions: one shared list with per-deck applicability, as DATA; Marwyn's "first if
affordable, else earliest affordable" is the range/fallback shape (same as the haste fallback); abilities (5, 17, 20-23)
apply only where the engine already sequences them -- do not move an activation the engine prices elsewhere (Ezuri's
pump at combat); sink-last (19) is now part of the reviewed list and ships with it, default ON if the measurement holds;
measure the WHOLE list vs the shipped generic order (both decks, both formats; every slower game recovers at d8 b0; net
<= 0 per deck); if worse, root-cause and propose an amendment, never silently drop lines.

### How to encode it on what exists (suggested)
* Replace ElvesOrderKey's rule keys with list positions: ElvesExplicitOrder() becomes ONE shared table
  {name, rank, ability, decks-mask}; rank = list number x 10. Line 4 groups three cards at one rank (plan order or name
  inside it); line 7/10 Priest/Archdruid, 19 = any cast with kick_count > 0 (keyed on the action, not the name);
  Brigade unkicked = 13. Unlisted cards fall back to the current rule key (cheapest first), after the list.
* Marwyn (line 0): a ladder rung like the haste one -- ideal = Marwyn first; if ElvesOrderPays fails, move her later
  one position at a time (past the 1-drops) until it pays. NOTE the std-60 finding: ElvesOrderPays can say "pays"
  where the engine realises worse (Wave X found only after a mid-line re-solve); root-cause that before trusting it.
* Haste rung already exists (scaled dorks earlier when the ideal does not pay).
* Abilities: Imperious Perfect token (5) and Clancaller fetch (17) are BOARD activations in the trailing pass (after all
  casts) -- the list can only order them among the activations (ActivationOrderRankForAction, already wired to ability
  items). Magistrate (20) / Shepherd (21) after the Elves = the trailing pass already. Ezuri (22): leave the combat pump
  alone. Wellwisher life (23): already folded out of autonomous play (MTG_WWELVES_WELLWISHER_FOLD); nothing to do.
* MTG_ELVES_SINK_LAST becomes part of the list (line 19): delete the separate lever or make the list imply it.
* Then: AB (gen_ab.py arms off vs list), d8 b0 on every slower game (gen_d8.py), the 7 non-recovered games from AB1
  (they may change under the list), the g60 scenario, full mtg-test + scenarios, ledgers, commit, push.

## SECOND PASS (2026-12-06, after the reviewed list) -- state at the end
* The USER-reviewed list is ENCODED (kElvesUserOrder, shared data + deck mask; Marwyn first-if-paid rung; haste rung;
  none-pays keeps the comparator); MTG_ELVES_SINK_LAST deleted (line 19). DEFAULT OFF for both decks.
* Engine fix: MTG_HASTE_DORK_X_POTENTIAL (TurnSolver HastedHandDorkXPotential), default ON, fixture in test_elves.cpp.
  It moves play for any deck with a board haste lord + a mana creature in hand at the X sites: smoke GT may move.
* Numbers, mechanisms, d8 b0 results: the "second pass" section at the end of both ledgers. Scripts: gen_ab2.py (arms
  off/list/listV/offNF), gen_d8.py (STD_BASE/HG_BASE env), d8tab.py, trace1.sh (SDB/HGB env), tdiff.py.
* Open: mechanism 5 (Visionary line 6 -- proposal: hoist, MTG_ELVES_ORDER_VIS_FIRST) and mechanism 6 (ElvesOrderPays
  says pays, the payer realises short; Wellwisher 2HG 9432001+359 T1/T2 choice). A faithful judge would realise the
  order with the engine's own payer instead of the hand walk.

## THIRD PASS (2026-12-06, engine pay check + fresh-seed re-measure) -- state at the end
* Brief for this pass (parent, near-verbatim): replace ElvesOrderPays with the engine's own payment on a COPY of the state
  (ordering only, never one plan over another; cache per state, trial only when the cheap check cannot decide); re-run the
  slower games at d8 b0 and name each mechanism; root-cause WW 2HG 9432001+359; re-measure on FRESH seeds 9461001 /
  9462001 (one pooled batch, arms innermost, off / list / list+Visionary-first); bar per deck = every slower game recovers
  at d8 b0 and net <= 0; "If a deck meets it with the USER's list, set the default ON for that deck"; the Visionary
  amendment is a PROPOSAL, never adopted; failing deck stays OFF with the failing games listed.
* Coordinator (2026-12-06): "one big process at a time (MTG_RSS_CAP_GB=20), push only wip/*, hand off at ~250K with a
  handoff file. The USER is done saving references for now, so the viewer is idle."
* Done: MTG_ELVES_ENGINE_PAY (default ON), MTG_ELVES_ORDER_XROADS_LATE (proposal, default OFF), per-deck default
  (ElvesCastOrderOn(wellwisher): Wellwisher ON, Elves OFF). Ledger "Third pass" in both ledgers has the tables,
  mechanisms 7 / 359 / 948 and the d8 b0 table. Summaries: logs/wwelves/castorder/AB4.summary.txt, AB5.summary.txt,
  D8.all.txt; scenarios s1054/s948/s948t2/s359_t3A/s359_t3B.json.
* Open for the USER: adopt Visionary-first and/or Crossroads-late for Elves (listVX still leaves 7 d8 b0 losses:
  2HG 9442001+679/948, 9462001+520/788/191; std 9431001+1659, 9461001+1270); does 359 (payer battlefield-order tie-break,
  a mana-engine gap: hold a land, not an attacker, for the Lodge untap) block Wellwisher ON?
* Landing note: Wellwisher ON moves Wellwisher play -> its smoke/regression GT moves on landing (accept via the normal flow).
