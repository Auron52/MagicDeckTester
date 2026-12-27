# Payer strands (APPLY-DROP / APPLY-DROP-ORDER) -- 2026-12-27 (INTERIM: measurement pending)

Branch `wip/payer-strands-20261227` (worktree `.claude/worktrees/payer-strands`), base origin/phase-1-2-deck-analyzer
2c4e0f781 (HEAD:src 66510f31 = the census1227 binary). Census compared: `.claude/worktrees/attack-pay-cut/logs/line-payer/census1227-report.md`.

## 1. Classification (census1227: 51 distinct flag lines = 24 APPLY-DROP + 27 APPLY-DROP-ORDER)

Every APPLY-DROP was reproduced single-game (`--seed S --game-index G`, `MTG_MANA_ORACLE=3 MTG_MANA_ORACLE_TURN=T`).

| mech | what | flag lines (deck seed) | side | status |
|---|---|---|---|---|
| A | an ACTIVATION's mana payment was not part of the line: paid alone, never re-choosable, and a plan with one cast + an activation was not restartable (eligibility `why=4` counted casts only) | bruna 7310002 (aura swap {2}{U} took Forest's {G}; Wild Growth then had none); cyclone 7310008 x2, 7310028 x2 (Myriad Landscape {2} took Steam Vents' {U}); maze 7310009 x2 (Maze's End {3} x5 stranded Guild Summit's {U}) = 7 | payer | FIXED (repro: 0 flags, plans still evaluated) |
| C | RestBound's arrival-aware tightening ignored FILTERS: an arriving unit fed to an untapped filter makes the filter's faces, so the split's "no arrival can make {U}" proof was false ("root-infeasible" on a payable line) | cyclone 7310030 (Seething Song's {R} fed to Cascade Bluffs pays Brainsurge + Long-Term Plans' {U}s) = 1 | payer | FIXED |
| D | GenEnum dominance cut ("the remainder still holds a whole pre-tap of a source that stays, so staying untapped is as good") is false for a SCALED producer whose output shrinks by the next cast | stompy 7310031 x3 ({Natural Order sacrificing Priest of Titania, Terastodon}: needs Archdruid + Priest both tapped for NO, 4 floating) = 3 | payer | FIXED |
| B | a breakpoint continuation cast that was not declared in the plan (rest unknown at the opener; after hidden info) | maze 7310004 (Burgeoning after Sylvan Scrying), maze 7310007 (Archdruid's Charm after Maze's End), niv 7310006 (Preordain after Brainstorm) = 3 | design | NOT a payer strand: re-choosing the pre-reveal payment would break NC (no re-choice after hidden information). Reported, not coded. |
| F | oracle pays with Generator Servant (a SacAction source the engine cracks only through a plan's own SacForMana action) in plans that carry no crack | niv 7310012 x2, niv 7310015 x2 = 4 | ORACLE | false positive of the APPLY-DROP class: ManaOracle's ENUM-GAP pass already leaves SacAction routes out (`NoSacActionScope`); the apply audit does not. Without the Servant neither line pays (counted per unit). Oracle owner's fix. |
| E | native per-cast payer REFUSES Faeburrow Elder {1}{G}{W} and then Jared {W}{U}{B}{R}{G} on a board that pays each alone (Pool, Triome, Crypt, Deathrite, Stomping Ground) -- only when both are in the line | five_colour 7310018 x2 | payer (native) | OPEN. Isolated so far: `TapForCostSharedOnceImpl` returns 0 with no hold mask for Faeburrow, and Jared fails before OnceImpl (the fail-fast `PaymentManaCovers` bound is the only pre-Once return in TapForCostSharedImpl). Not the attack hold (MTG_LINE_PAYER_ATTACK=0 same), not the dork reservation (MTG_NO_RESERVE=1 same). Faeburrow first then equip alone pays (DRS W + Pool G + Crypt). Next: print the line context (g_line_unpaid_cost, PlanTraits holds) at OnceImpl entry. |
| H | engine order Bellower-first; the oracle's alternate Bellower target makes Kaheera-first the only payer ("ROLLBACK unfaithful") | beasts 7310003 x3 | order/choice | not a payer strand |
| I | "ROLLBACK unfaithful" (oracle cannot replay the engine's own payments) | niv 7310004 | oracle | not a payer strand |

APPLY-DROP-ORDER (27 lines) are all cast-ORDER needs; per the brief, new orders are PROPOSALS (no code):
* (a) count-producer growth first: elf casts before Priest of Titania / Elvish Archdruid taps (elves 7310004 x2, 7310018 x2, 7310023, 7310026; selesnya 7310009, 7310038); defenders before Overgrown Battlement (walls 7310019 x4).
* (b) cost reducer first: Memory Crystal (buyback 7310012 x2), Urza's Incubator (beasts 7310032 x2).
* (c) mana amplifier first: Gauntlet of Power (shades 7310014 x6).
* (d) ritual first despite the ritual domain: Seething Song before Curator / Brainstorm (cyclone 7310002, 7310013, 7310040 x2).
* (e) X spell after the haste dorks under Concordant Crossroads (elves 7310007, Genesis Wave X=11).

Regressions vs moved: the new-census plans were matched against census1223 flags by (deck, seed, turn, board, plan). Most
were already flagged then (persistent). Absent-board (the game moved before the decision): elves 7310007, selesnya 7310038,
cyclone 7310002, beasts 7310032. Same board, plan unflagged before: cyclone 7310030 (mechanism C -- now fixed), beasts
7310003 (H). niv 7310006 / 7310004 were DROP-COVERED before (B / I). No new payer regression found beyond C.

## 2. Fixes (commit e10702830)

1. **Activation payments are line records** (`MTG_LINE_PAYER_ACTS`, default ON with MTG_LINE_PAYER): `linepay::ActScope` armed
   per planned activation (trailing/inline dispatcher, lead land-search / face-up / sac-tutor passes); `TapForCostDirect`
   records the first payment inside it (CastPre/PinPay/CastPost; ability context -- sac spares, creature-ability scope and
   source, act-line hold -- re-published on every re-payment); applier eligibility counts mana-costed activations. No new
   branch: the record is the payment the applier already makes.
2. **ArrivalColours credits filters** (RestBound tightening stays a relaxation).
3. **A scaled producer whose output shrinks by the next cast is treated as leaving** (no dominance cut).

## 3. Measurement: PENDING (see handoff)
