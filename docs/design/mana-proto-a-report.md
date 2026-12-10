# Prototype A (resource-time solver): spike report

Status 2026-12-10 (session 3). Branch `wip/mana-proto-a-20261210`, rebased on the harness `de86c2059` (site samples
now compared with the engine's FINAL verdict). Code: `src/ai/manasolve/ResourceSolver.{h,cpp}`,
`test/unit/test_manasolve_resource.cpp` (13 cases). Nothing changes play: every run below reports play identity
IDENTICAL across its arms.

Runs (`scripts/mana_shadow.py --solver resource` unless noted; reports under `logs/mana_shadow/<run>/report.md`):

| run | what | binary |
|---|---|---|
| `c-b0-sea` | Sea 200 games, `--mode both`, new harness | session-2 solver (R5, R10 in) = **b0** |
| `c-b<k>-{sea,jen,ea}` | the per-fix regression corpus (below), one set per binary b0..b3 | b0; b1 = +R6; b2 = +R8; b3 = +R4 |
| `a5-five20` | Jumbo, Niv, Elves, EDF, AA, 20 games each, oracle + site (OLD harness) | session-2 solver before R5/R10 |
| `k1` (`scripts/mana_cost.py`, `logs/mana_cost/k1/`) | DIRECT whole-game cost: Sea 200, Jumbo 100, EDF 10 | b3 |

## 1. Residual groups

### 1.1 Per-fix regression (the headline): does a fix for one case break verdicts that were already right?

Method (`scripts/mana_regress.py`): a fixed corpus of shadow records is re-run after every fix on the SAME games
(play is identical, and the site sampling now restarts every game, so records line up one to one). Each record is
classed OK / GAIN (a site refuses, the solver pays and its certificate replays) / MISS / FALSE-PAY / CERT-SHAPE /
UNMODELED, and the table counts transitions from the previous binary. Corpus: Sea 200 games (oracle + sites), Jumbo /
Elves / Niv 10 games (oracle + sites), EDF / AA 20 games (sites, every 4th call; their oracle arm costs 15-48 min a
game, see §2).

_PENDING (session 3 handoff): the b0..b3 corpus was still running at handoff; the table goes here, from `build/scratch/mana-proto-a/var/reg.sh b0 b1` / `b1 b2` / `b2 b3`, with columns fix / cases gained / previously-correct cases broken / rework needed, plus the running share of fixes needing rework. First-round evidence (oracle records, which were already aligned): R6 changed 0 of 41,175 Sea / Jumbo / Elves / Niv oracle verdicts._

### 1.2 The groups

Classification (USER 2026-12-10): **contained** = logic for one case that settles it and needs no revisiting;
**churn risk** = it touches shared logic (the flow formulation, the choice search, order handling, the objective,
bounds or memo keys) that may need re-tuning as cases grow. Size matters much less than this.

| # | group (decks) | cause | fix location | class | status |
|---|---|---|---|---|---|
| R1 | breakpoint continuation (Elves, AA, Jumbo, Niv, EDF: the largest UNMODELED count everywhere) | the plan holds casts drawn or tutored mid-line that the query does not list | the CALLER asks a second query on the post-draw board; not the model | -- (harness / caller) | open (by design) |
| R1b | unlisted continuation payments (Jumbo GSZ / Chariot / T&N, AA Living Wish, Niv; ~1,900 `script-short` in a5) | the engine's apply makes payments after the listed steps (the tutored card, a re-plan); the per-step rule cannot know them. The oracle's own script passes, so the engine pays | harness: `has_continuation` for tutor steps, or the H4 checker treats payments past the last listed step as continuation | -- (harness) | open; shape-only, never a false payable |
| R2 | self-funding repeated activations (AA Crab Umbra, Staff; EDF Displacer K>1) | K activations share one position, so activation k's untap cannot pay k+1 (sound under-count) | `BuildLine` / time grid: K sub-bills inside the position + `BuildCertificate` script form (one entry per activation) | **churn risk** (time grid + certificate positions) | open |
| R3 | optional triggered payments (Elves Leaf-Crowned Visionary) | a "may pay {G}" cast trigger asks the payer for one more payment; the engine decides whether to pay | `EffectOfTriggerPayment` + an optional script entry; needs the engine's pay/decline rule mirrored | contained, but needs the engine's policy | open; shape-only |
| R4 | energy (EDF Aether Hub, 1,468 UNMODELED in a5) | `energy_per_colored_tap`: {C} free or a colour for one energy from a player pool | `EnergyFaces` (one function) + ONE shared node in `RunFlow` | **churn risk** (flow formulation) | FIXED (b3) |
| R5 | `{T}` ability of a land played this turn (EDF Mariposa) | in-line land found by board number only | `FindSrc` | contained | fixed (session 2) |
| R6 | life-scaled dork grown in the line; X-of-one-colour sources (AA Alchemist, Stroke of Genius) | the growth was not emitted; a multi-unit one-colour source was refused | `EffectOfScalerGrowth` (lifegain), `BoardSourceOf`, new `ColourPickFor` + a ColourPick choice in `GroupsFor` / `Search`; memo / board keys gain life gained and `player_target` | **churn risk** (choice search + memo keys) | FIXED (b1) |
| R7 | Wirewood Lodge (Elves) | "untap target Elf" auto-targets the best tapped Elf (and the payer's untap burst) | `EffectOfActivation`: a re-tap of the highest-yield Elf dork, named by name | contained | open |
| R8 | Cavern of Souls coloured face (Elves) | the colours are creature-only (of the chosen type) and go through the restricted route | `CavernFaces` (one function) + `Lane::subtype` / `Demand::card` in `LaneServes` + `creature_route` in the certificate | contained (one new eligibility test in the flow) | FIXED (b2) |
| R9 | wild floating units in multi-payment lines (Sea apco 493 UNMODELED, Niv) | the certificate's stash is typed | `BuildCertificate` (convert wild first) or an H4 `stash_wild` field | contained | open |
| R10 | `{0}` equip | the engine still makes an empty payment | `BuildCertificate` | contained | fixed (session 2) |
| R11 | untap-select vs the engine's ETB untap choice (EDF Drake / Cloud) | the engine untaps the highest-yield lands; a different mixed choice fails its certificate | untap-select domain = the engine's order | contained | open |
| R12 | Generator Servant's haste {C} in the stash (Niv: 30 of 36 false payables at b0) | "set-aside exceeds the floating pool": the stash names haste units the float does not hold | `BuildCertificate` stash accounting for haste-tagged {C} | contained | NEW, open (repro Niv `30900001` T3 `Generator Servant\|Tandem Lookout\|Tandem Lookout`) |
| R13 | in-line Izzet Signet fed from the float (Niv 6 false payables) | the Signet's {1} must come from a unit already floating; the certificate taps in the wrong order | `BuildCertificate` tap order for in-line Signets | contained | NEW, open |

Every remaining FALSE-PAY at b0 is a certificate-builder issue (R12, R13, R8 before its fix, R2's "already tapped"),
never a flow-model over-count: the flow's verdict was right, the script that realises it was wrong.

## 2. Confusion against the oracle and agreement with the engine (§9.3 items 1-2)

**Sea 200 games on the new harness (`c-b0-sea`).** H2, 26,575 plans: 5,907 payable / oracle pays; 20,668 unpayable /
oracle refuses or no-new; 0 off-diagonal. Agreement with the engine 26,575 / 26,575; 0 unmodeled; certificates
pass=3,833, 0 false payables. H3 sites (engine = FINAL verdict):

| site | samples | agree | solver pays, engine refuses | solver refuses, engine pays | unmodeled |
|---|---|---|---|---|---|
| tfcs | 110,769 | 100.00% | 0 | 0 | 0 |
| apco | 29,876 | 99.98% | 7 | 0 | 493 (R9) |
| gate | 98,630 | 99.32% | 675 | 0 | 0 |
| spwf | 103,005 | 96.92% | 3,169 | 0 | 0 |
| ops | 3,333 | 93.28% | 224 | 0 | 0 |
| sps | 8,228 | 91.87% | 669 | 0 | 0 |
| consider | 94,278 | 92.55% | 7,021 | 0 | 0 |

**Zero refusals of an engine-paid line at any site.** Every one of the 11,765 disagreements is the solver paying a
line the engine refuses, and **every one of them carries a certificate the engine replays (`pass`)**: candidate
gains, not false payables. At `consider`, 6,900 of them are provisional admits that the deferred Aura-payer check
then refused although the solver's payment replays (the harness's `site admits, engine drops`).

**Five decks (`a5-five20`, 20 games each; session-2 solver before R5/R10, OLD harness for the site rows).** H2:

| deck | plans | agree with engine | refuses, engine pays | unmodeled | false payables | shape-only certs |
|---|---|---|---|---|---|---|
| Jumbo Cactuar | 12,527 | 98.12% | 198 | 624 (R1) | 1 | 826 (R1b) |
| NivMizzetCombo | 5,463 | 99.20% | 27 | 558 (R1) | 84 (R12, R13) | 342 (R1b) |
| Elves | 5,909 | 93.01% | 143 | 2,274 (R1) | 26 (R8, R7) | 343 (R3, R1b) |
| Eldrazi Displacer Flicker | 8,165 | 97.38% | 85 | 1,719 (R4, R1) | 264 (R5 142, R11) | 99 |
| Accomplished Alchemist | 8,656 | 89.24% | 700 (R2, R6) | 1,816 (R1, R6, R2) | 41 (R2) | 436 (R1b) |

Its oracle arm took 15-48 minutes per AA / EDF game (the oracle, not the solver), which is why the regression corpus
uses the site arm for those two decks.

## 3. Certificate soundness (§9.3 item 3)

Sea: 0 false payables in H2 and at every site. Five decks: every false payable is one of R2 / R5 / R8 / R11 / R12 /
R13, all in the certificate builder (which script realises a correct verdict), none in the flow.

## 4. Flexibility record (§9.3 item 5)

All in `src/ai/manasolve/ResourceSolver.cpp` unless noted.

| mechanic | functions / lines touched | shared logic touched |
|---|---|---|
| Land Auras (Wild Growth, Overgrowth, Fertile Ground, Trace, Sprawl) | `AuraBonusNow`, `EffectOfLandAura`, the aura-window choice (`BuildLine`, `GroupsFor`), `BuildCertificate`; ~110 | choice search (aura-window) |
| Filters, ramp filters, Signets | `FilterShape`, filter-mode choice (`BuildLine`, `GroupsFor`), `BuildCertificate`; ~115 + 12 engine lines (certificate-only) | choice search (filter-mode) |
| Utopia Sprawl's colour | `EffectOfLandAura`, `AuraBonusNow`; ~11 | none |
| Arbor Elf / Satyr, scalers, activations, pain | `UntapperLanes` 21, `EffectOfScalerGrowth` 22, `EffectOfActivation` 51, `PainFaces` 18 + `Lane::alt` in `RunFlow` / `CapOf` ~15 | flow (alternative faces) |
| **R6** one-colour sources + lifegain growth (session 3) | `BoardSourceOf` (+6), `EffectOfScalerGrowth` (+12), new `ColourPickFor` / `RestrictColour` (+30), `GroupsFor` (+6), `Search` / stats (+6), board fingerprint (+1), line key (+1), `Source::one_colour`, `LineModel::life_line`; ~65 | choice search (a 4th choice kind), memo keys |
| **R8** Cavern of Souls (session 3) | new `CavernFaces` (+24), `BoardSourceOf` / `EffectOfLandDrop` (+1 each), `LaneServes` (+1), `AddBill` (+2), `BuildLine` (+1), `BuildCertificate` creature route (+2), keys (+2), `Lane::subtype`, `Demand::card`; ~40 | flow eligibility (one test), memo keys |
| **R4** energy (session 3) | new `EnergyFaces` (+20), `BoardSourceOf` / `EffectOfLandDrop` (+1, -1 each), `RunFlow` shared energy node (+35: merge node, cap, use split), `LineModel::energy` + fingerprint (+3), callers (+2); ~60 | **flow formulation** (a shared-capacity node) |

No earlier fix had to be revisited for R4 / R6 / R8 (see 1.1 for the measured collateral).

## 5. Extra search, for the USER's review (§9.3 item 7)

_PENDING (session 3 handoff): per-choice and per-site shares from `var/xsearch.py` on `c-b3-sea/site.err`. Session-2 figures (Sea, cold): order-search 10.1% of queries / 20.9% of solver time, aura-window 20.8% / 18.6%, filter-mode 7.6% / 4.7%; untap-select EDF only; NEW colour-pick (R6) fires only for a one-colour multi-unit source with two or more asked colours (AA)._

Each choice is a DFS with the relaxed flow as the bound at every node; a capped budget answers Capped, never a guess.

## 6. Cost (§9.3 item 6)

**MEASURED** (`scripts/mana_cost.py`, run `k1`, binary b3): two arms over the same games launched at the same time,
`plain` (today's code) and `cost` (every site call ALSO answered by the solver: the query built on the board the
engine pays on, then Solve, nothing else -- shadow COST mode, `MTG_MANA_SHADOW_COST=1`, `MTG_MANA_SHADOW_SAMPLE=1`).
Play identical in both.

| deck | games | plain CPU | solver CPU in-process (query build + Solve, every call) | ratio | cost-arm process CPU |
|---|---|---|---|---|---|
| Sea Creatures | 200 | 94.0 s | 197.7 s | **+210%** | 346.2 s (+268%) |
| Jumbo Cactuar | 100 | 14.4 s | 24.6 s | **+171%** | 49.6 s (+245%) |
| Eldrazi Displacer Flicker | 10 | 6.4 s | 8.2 s | **+128%** | 18.2 s (+186%) |

The process delta exceeds the in-process solver CPU by the harness's own caller-side work (a GameState copy per
sampled tfcs call, wrapper timing): that part is NOT a cost a migration would pay. Where the solver time goes (Sea):

| site | solver calls | solver CPU | per call | today's code (H5, outer) | today per call |
|---|---|---|---|---|---|
| consider | 6.03 M | 68.1 s | 11.3 us | not timed (inline) | -- |
| spwf | 6.59 M | 52.9 s | 8.0 us | 11.7 s | 1.8 us |
| tfcs | 7.10 M (2.07 M outer) | 27.5 s | 3.9 us | 10.1 s | 4.9 us |
| gate | 6.31 M | 23.6 s | 3.7 us | not timed (inline) | -- |
| apco | 1.91 M | 7.9 s | 4.1 us | 2.9 s | 1.5 us |
| ops / sps | 0.21 M / 0.53 M | 2.0 s / 1.7 s | 9.4 / 3.2 us | -- / 3.9 s | -- / 7.5 us |

**ESTIMATED** net (plain CPU - today's timed site CPU + the solver's CPU at those calls): Sea +165%, Jumbo +115%,
EDF +74%. It is an upper bound in two ways: gate / consider's replaced code is not subtracted (no timer), and tfcs
counts every call while a migrated caller would ask only the outer ones (k1's binary predates the outer split; the
b3 build has it).

**This corrects the session-2 estimate.** The "-31% from the warm medians" figure multiplied the solver's warm
median by H5's OUTER calls at the TIMED sites only; it left out gate and consider (12.3 M of Sea's 28.8 M calls, 49%
of the solver's CPU here) and the nested tfcs calls. Measured directly, answering every query today's code asks
roughly triples game CPU on Sea and doubles it on Jumbo / EDF. The per-call price is small (3-11 us); the volume is the
problem: gate + consider are enumerator-side admission tests asked ~60,000 times a game. A migration would have to
change WHAT is asked there (one query per admitted plan, or a cheap relaxed bound such as the order-free flow in
front), not only how it is answered. That is a design question for the USER (§9.3 item 6), not a tuning knob.

## 7. Verdict against §9.4

- Residuals: every open group is local; the per-fix regression in 1.1 measures whether fixes collide.
- Certificate false payables: 0 on Sea; the five-deck ones are all certificate-builder groups (R2, R5, R8, R11-R13).
- Flexibility: each mechanic stayed in one function plus, for three of them, one shared hook (a choice kind, a flow
  eligibility test, a flow node). See 1.1 for whether those shared hooks disturbed earlier verdicts.
- Cost: measured +128% to +210% game CPU for answering every current query; dominated by query VOLUME at gate /
  consider / spwf, not by the per-call price or the extra search.
