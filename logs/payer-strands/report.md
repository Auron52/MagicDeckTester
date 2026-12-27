# Payer strands (APPLY-DROP / APPLY-DROP-ORDER) -- 2026-12-27 (FINAL)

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
| E | the joint PREPAY (TurnSolver::BatchPrepayMainCasts) left Deathrite Shaman's graveyard-land exile in place when it declined a solve (its rollbacks restored board, float, life, energy -- not the graveyard), so Deathrite was dead (no fuel) when Faeburrow Elder's own payment ran; Faeburrow {1}{G}{W} then had no {W} and the plan dropped Faeburrow and Jared | five_colour 7310018 x2 | payer (prepay) | FIXED (see 2.4). Diagnosis below kept for the record: Isolated so far: `TapForCostSharedOnceImpl` returns 0 with no hold mask for Faeburrow, and Jared fails before OnceImpl (the fail-fast `PaymentManaCovers` bound is the only pre-Once return in TapForCostSharedImpl). Not the attack hold (MTG_LINE_PAYER_ATTACK=0 same), not the dork reservation (MTG_NO_RESERVE=1 same). Faeburrow first then equip alone pays (DRS W + Pool G + Crypt). Next: print the line context (g_line_unpaid_cost, PlanTraits holds) at OnceImpl entry. |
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

4. **E: prepay rollbacks restore the graveyard** (commits 6bbbc3f14 + 97fe00792, no flag: a state-restore correctness fix).
   Every `NoncombatStateSnapshot` in `BatchPrepayMainCasts` has a graveyard twin restored with it; the copies are taken
   only when a `gy_land_exile_mana` source of ours is on the battlefield (only Deathrite's tap touches the graveyard inside
   a solve). Found by: `MTG_NO_BATCH_PAY=1` made the five_colour flags vanish; a temporary payer trace showed Deathrite
   `usable=0` with `gyfuel=0 gy=0` at Faeburrow's payment only in the two-cast plan (the one-cast plans pay Jared or
   Faeburrow off Deathrite's {W}). The Faeburrow-then-equip-then-Jared order the oracle uses is the engine's own order;
   nothing about cast order was needed.
5. **F (oracle only): the apply audit pays only with the plan's own sac cracks** (`MTG_ORACLE_PLAN_SAC_ONLY`, DEFAULT ON;
   `src/ai/ManaOracle.cpp`). AuditPlan sets `t_plan_sac_audit`; each Realize then publishes the names of the sources its
   plan cracks through its own SacForMana actions (`t_plan_sac_names`), and BuildSources leaves out a direct-action
   SacAction route (not the on-demand Lotus Bloom / Lake) whose source the plan does not crack. A plan that does crack a
   Servant keeps the route (the oracle may still find a better crack timing). This is the ENUM-GAP pass's
   `NoSacActionScope` reasoning, per source; no payer code is called.

## 3. Measurement

All play arms: `MTG_PGO=0`, one pooled `mtg --batch` per arm with `nproc`=32 threads under the big-run lock, play
settings (each deck's profile), max_turns 8. Moved games are scored with a non-win = 9. "units" is the engine's
deterministic work-unit count (the branching signal); CPU seconds on this shared box swing by +-10% between arms with
no code difference (shadowborn below), so units are the cost figure to trust.

### 3.1 Fixes A + C + D (base = census binary 2c4e0f781, new = e10702830)

* Screen (51 decks x 40, seed 8600001): **0 moved games of 2,040**; CPU +2.2%.
* Held-out A/B (**51 decks x 300 = 15,300 paired games**, seed 8700001): **2 faster, 4 slower, net +2** over 15,300
  games; units **+0.10%** total (every deck within +-0.6%); CPU -6.6% (noise; wall 42:59 -> 39:31).

| deck | faster | slower | net | units |
|---|---|---|---|---|
| blood_sun | 0 | 1 | +1 | +0.3% |
| eldrazi_displacer_flicker | 0 | 1 | +1 | +0.2% |
| unpredictable_cyclone | 0 | 1 | +1 | +0.2% |
| maze_s_end | 1 | 1 | 0 | +0.3% |
| galadriel | 1 | 0 | -1 | -0.1% |
| the other 46 decks | 0 | 0 | 0 | within +-0.6% |

Every slower game at `--depth 8 --budget-ms 0` (`--ignore-play-profile`), new arm:

| game (seed 8700001+gi) | base play | new play | new d8 b0 | verdict |
|---|---|---|---|---|
| blood_sun gi189 | 7 | 8 | 6 | recovers |
| maze_s_end gi92 | 5 | 6 | 5 | recovers |
| unpredictable_cyclone gi238 | 4 | 5 | 4 | recovers |
| eldrazi_displacer_flicker gi217 | 4 | 5 | 5 | **does not recover clairvoyantly; CLEAR CLAIRVOYANCE** |

EDF gi217: base d8 b0 = 4, new d8 b0 = 5; with `MTG_NC_SEARCH=1` (non-clairvoyant) **both arms = 5**. The base's T4 comes
from T1 Mariposa Military Base (enters tapped with two rad counters: the rad mill digs the T3 Wild Growth); the new arm
plays Kitchen T1. Owner: fix A (`MTG_LINE_PAYER_ACTS=0` on the new binary gives 4 at clairvoyant d8 b0), i.e. the
activation records change how the search scores the Mariposa line; the difference exists only with the library order
visible. This is the one exception the bar allows ("clear clairvoyance").

### 3.2 Fix E (base = e10702830, new = + E + F)

ab2, seed 8800001: **five_colour 400 games: 1 faster, 0 slower, net -1**; units +4.5% (Deathrite now stays live in the
search's lines, so more of them pay and get searched; inherent to the fix). shadowborn_apostle 300 games (no Deathrite,
control): identical games, units +0.0% (its CPU +12% is box noise; the shipped version also skips the graveyard copies
on such decks).

### 3.3 Verdict against the bar (USER 11-24)

46 of 51 decks neutral, galadriel and five_colour better, three decks +1 (one game each in 300); every slower game
recovers at d8 b0 except one clear-clairvoyance game. No branching increase from A/C/D (+0.10% units); E's +4.5% units
on five_colour is the price of a correct board. **All five fixes stay DEFAULT ON.** Mitigation items (not root-caused,
each a single game that recovers at d8 b0): blood_sun gi189, cyclone gi238, EDF gi217.

## 4. Census vs census1227 (same corpus and args: light 40 games, heavy 20, seed 7310001, `--no-identity`)

Binaries: light on e10702830 (A+C+D); heavy on + E + F (the 32-thread heavy run hit the 30 GB RSS cap after 6 decks; the
other 22 were re-run at 16 / 12 threads). Flag lines, focus classes:

| | APPLY-DROP | APPLY-DROP-ORDER | ENUM-GAP | ORACLE-GAP |
|---|---|---|---|---|
| light (23 decks) | 29 -> **6** | 37 -> 30 | 145 -> 145 | 72 -> 62 |
| heavy (28 decks) | 18 -> **4** | 34 -> 34 | 147 -> 147 | 254 -> 3 |

Per deck: bruna AD 8 -> 0 (A), stompy_surprise AD 9 -> 0 (D), unpredictable_cyclone AD 6 -> 0 (A, C) and ADO 15 -> 8
(one plan, s7310002 Seething Song/Curator, no longer flagged; the rest are fewer repeat lines), five_colour AD 7 -> 0 (E),
nivmizzetcombo AD 7 -> 2 (F; the 2 left are mechanisms I and B), maze_s_end AD 4 -> 2 (A; the 2 left are mechanism B),
beasts ORACLE-GAP 12 -> 2 and melira_pod ORACLE-GAP 251 -> 0 (A: the engine's activation payments -- Nykthos/Kaheera
pumps, Birthing Pod -- are now line records the oracle can follow). What remains APPLY-DROP: beasts 6 (H, an order/choice
need), maze 2 + niv 1 (B, post-draw undeclared casts, NC ruling), niv 1 (I, oracle rollback unfaithful).

**Regressions: none.** Keyed by (deck, seed, turn, plan, class), no focus-class flag exists in the new census that the
old one lacked (light 0, heavy 0); play is identical on the census corpus (decisions 7,948 = 7,948 light, 5,172 = 5,172 heavy;
every deck equal). F changes nothing outside NivMizzetCombo (worldfire, storage_lands, dragonstorm
re-run on the F binary: every class count identical).

One oracle-side movement to note, not a flag: maze_s_end CAPPED-DECISION 23 -> 81 decisions (the 400000-apply cap 5 ->
24 plans, the 1300-unit audit backstop 23 -> 81): the oracle concludes on fewer maze decisions. **Owner: fix A.** The
same binary with `MTG_LINE_PAYER_ACTS=0` reproduces census1227's maze profile exactly (backstop 23, apply cap 5, board
memory 46, CAPPED-DECISION 23, APPLY-DROP 4). The plans are the `act:Maze's End(x5)` ones: five activation records in one
line make the engine's priced apply work, which the audit backstop counts, much larger. Play cost on maze in the A/B is
small (units +0.3%), so this is census coverage, not play; follow-up below.
blood_sun CAPPED 463 -> 544 is the board-memory budget (thread count differs from census1227's run).

## 5. Commits (branch `wip/payer-strands-20261227`, rebased onto origin/phase-1-2-deck-analyzer 03ff521b6)

* 5152b32fb -- fixes A, C, D (was e10702830; the rebase onto the native-rung deletion 607d4109c resolved one conflict in
  LinePayProbe.cpp and dropped `LiveOn()` from `ActsOn()`, since the MTG_LINE_PAYER switch no longer exists).
* 6bbbc3f14 -- fix E (prepay graveyard rollback) and fix F (oracle: plan-own sac cracks).
* 97fe00792 -- E: copy the graveyard only with a Deathrite-class source on the battlefield.
* c8b903163 / this commit -- report.
* Post-rebase check (rebased binary): bruna 7310002, stompy 7310031, cyclone 7310008/28/30, maze 7310009, five_colour
  7310018, niv 7310012/15 all 0 APPLY-DROP; maze 7310004/7 (B) still flag, as expected. Measurements above are on the
  pre-rebase binaries (the play A/B needs a base without the fixes, and the rebase moved the base).

## 6. Open items

For the USER:
* Cast-order proposals (a)-(e) (section 1) -- not encoded, per the brief.
* Mechanism B (post-draw undeclared casts: maze 7310004/7, niv 7310006) stays unfixed under the NC ruling.

Follow-ups (agent work, no decision needed):
* maze_s_end census coverage: fix A raises maze CAPPED-DECISION 23 -> 81 (five Maze's End activation records per line).
  Either price repeated identical activations once in the line payer, or let the audit backstop scale with the line's
  record count.
* Mitigation items from the A/B (one game each, each recovers at d8 b0): blood_sun gi189, unpredictable_cyclone gi238;
  eldrazi_displacer_flicker gi217 is clear clairvoyance (owner: fix A's scoring of the T1 Mariposa line).
* What remains APPLY-DROP: beasts 7310003 (H: order/choice), niv 7310004 (I: oracle rollback unfaithful).
