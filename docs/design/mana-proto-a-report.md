# Prototype A (resource-time solver): spike report

**Current payment-model checkpoint (2026-12-11):** source `862dc2bf0` / i63 extends the
provider-owned native forecast policy to direct horizon solves. All 4,826 unit
cases pass and the 96-game off control is exact. The selected diagnostic set now
has seven slower games; the Alchemist four-arm measurement is complete (§55). The preceding
i62 source fixes recorded land-tail certificate execution (§54), and i59 fixes
breakpoint ordering (§52). The completed i54 whole69 comparison failed quality.
Current focused recoveries do not establish whole-population quality or full
mana coverage. The prototype remains unadopted with every lever default off. Audit-only
`2c487ea20` restores global-unpruned inspection, and `35cb882f6` corrects
oracle observation (§56). The fresh whole69 comparison
is running on frozen i63 PGO (§55), with no whole-population verdict yet.

Status 2026-12-10 (session 5: IN-PLAY measurement, §8; session 4: per-fix table, extra-search table, R13 / R4b / R9 / R12 fixed). Branch `wip/mana-proto-a-20261210`, rebased on the harness `de86c2059` (site samples
now compared with the engine's FINAL verdict). Code: `src/ai/manasolve/ResourceSolver.{h,cpp}`,
`test/unit/test_manasolve_resource.cpp` (13 cases). Nothing changes play: every run below reports play identity
IDENTICAL across its arms.

Runs (`scripts/mana_shadow.py --solver resource` unless noted; reports under `logs/mana_shadow/<run>/report.md`):

| run | what | binary |
|---|---|---|
| `c-b0-sea` | Sea 200 games, `--mode both`, new harness | session-2 solver (R5, R10 in) = **b0** |
| `c-b<k>-{sea,jen,ea}` | the per-fix regression corpus (below), one set per binary b0..b3 | b0; b1 = +R6; b2 = +R8; b3 = +R4 |
| `c-d<k>-{sea,jen,ea}` | the same corpus, session 4 | d1 = b3 + R13; d2 = +R4b; d3 = +R9; d4..d6 = R12 passes 1-3 (d6 = HEAD) |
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

Binaries: b0 = session-2 solver; b1 = +R6; b2 = +R8; b3 = +R4 (session 3); d1 = +R13; d2 = +R4b; d3 = +R9;
d4 = +R12; d5 = R12's second pass (session 4, HEAD). Each row compares a binary with the one before it over the same
records (`var/reg.sh` / `var/regb.sh <base> <new>`; outputs `var/reg01full.txt`, `reg12.txt`, `reg23.txt`,
`reg-b3d1.txt`, `reg-d1d2.txt`, `reg-d2d3.txt`, `reg-d3d4.txt`, `reg-d4d5.txt`). "Broke" = a record that was OK or
GAIN and is now wrong (MISS, FALSE-PAY, CERT-SHAPE or UNMODELED). "Rework" asks the USER's question: did repairing a
break mean reworking logic other decks already depend on, or only logic for the new case?

| fix (binary) | cases gained | previously-correct cases broken | what the breaks are | repair: local, or rework of shared logic other decks use? |
|---|---|---|---|---|
| R6 one-colour sources + lifegain growth (b1) | 40,077 (AA sites: 34,869 Unmodeled->OK, 3,373 MISS->OK, 870 Unmodeled->GAIN, 878 FALSE-PAY->OK); 0 changes on Sea / Jumbo / Elves / Niv / EDF (1.3 M records) | 3,339, all AA sites | 1,238 "'Accomplished Alchemist' is already tapped" (Crab Umbra re-tapping the now-modelled Alchemist: R2's K-activation shape, reachable for the first time); ~1,370 CERT-SHAPE "a payment past the script's end" (R1b continuation payments: shape only); 550 "set-aside exceeds the floating pool" (**R14**, not root-caused; AA's life-scaled taps, see 1.2); 30 "did not pay {2}{G}"; ~150 smaller | none of R6's own logic and no earlier fix revisited. The breaks are EXPOSURES: lines R6 made reachable hit open groups R2 (churn risk), R1b (harness) and R14 (unknown) |
| R8 Cavern of Souls (b2) | 18 (Elves: 11 MISS->OK, 5 FALSE-PAY->OK, 2 FALSE-PAY->CERT-SHAPE) | 0 | -- (18 Elves MISS -> UNMODELED: wrong before and after, now reported as a breakpoint continuation) | none |
| R4 energy (b3) | 197,205 (EDF sites: 193,370 Unmodeled->OK, 2,254 Unmodeled->GAIN, ...) | 3,111, all EDF sites | 1,860 at tfcs (1,221 FALSE-PAY, 639 MISS): **R4's own defect** -- the energy on hand was not in the memo key; ~670 CERT-SHAPE (R1b); 232 "already tapped" (Conservatory, Aether Hub, Brushland, Yavimaya: R11 / R2 lines made reachable); 208 OK->UNMODELED wild floats (R9); 41 "'Aether Hub' cannot produce {G}" (the checker's pre-tap cannot name a Hub energy face: harness) | the memo-key defect was repaired by R4b, one key field in R4's own code (contained). No other deck's logic touched |
| R13 Remand rider (d1) | 12 (Niv; plus 5 FALSE-PAY -> CERT-SHAPE) | 10 (Niv sites) | 6 "'Izzet Signet' needs {1} from your floating mana" + 4 "set-aside exceeds": both the Generator Servant take (R12), on lines R13 made payable | none (R12, below, repairs them) |
| R4b energy in the memo key (d2) | 5,381 (EDF: 2,819 MISS->OK, 2,528 FALSE-PAY->OK, 34 -> GAIN) | 14 (EDF) | "already tapped" (Mariposa 10, Conservatory 3, Aether Hub 1): R11 / R2 lines newly reached | none |
| R9 wild stash (d3) | 19,639 (EDF 16,335; AA 2,092; Niv 750; Sea 460; Elves 2) | 20 EDF + 880 AA | EDF: 19 "'Conservatory' is already tapped" (R11). AA: all 880 sit in ONE game (gi 6) whose site-record stream shifted by 10 records between the runs (UNALIGNED; the site arm's search is not byte-stable, units 594,178 vs 594,134 on identical play): alignment artefacts, not verdict changes. Also, NOT counted as breaks: 12,325 EDF records went Unmodeled -> FALSE-PAY "already tapped" (wrong before and after; R11 is now EDF's largest residual) | none |
| R12 Generator Servant pre-pass + haste take, first pass (d4) | 901 (Niv: 870 FALSE-PAY->OK, 16 -> GAIN, 15 oracle FALSE-PAY->OK) | 7 (Niv sites) | 5 "set-aside exceeds" + 2 "did not pay": the first pass re-fed a {C}-fed Signet with "any unit", and the engine picked the {C} the stash needed | its OWN new logic, reworked once (d5); nothing shared |
| R12 second pass (d5): retag / swap / re-feed with the colour the take freed | 75 (Niv: 73 FALSE-PAY->OK, 2 -> GAIN) | 14 (Niv sites) | 14 "'Izzet Signet' needs {1} from your floating mana" on a Remand-ridden Lookout: the take was skipped when the flow had spent the tagged {C} as the Signet's FEED (its tag already counted) | its own logic again (d6) |
| R12 third pass (d6): the take happens whatever the flow tagged | 109 (Niv: 108 site + 1 oracle FALSE-PAY->OK) | 0 (1 CERT-SHAPE -> FALSE-PAY: wrong before and after) | -- | none. Net R12 (d3 -> d6): Niv FALSE-PAY 1,386 -> 347 (its "set-aside exceeds" 1,112 -> 48); what is left is 82 "did not pay {1}{R}" (a Servant CAST, not yet looked at) and 95 "dropped" at apco (a harness-unconfirmed site) |


**Session 6's fixes (rows filled in session 7; corpus runs `c-g0..g4`, binary `s6/mtg-f7`, each fix isolated by its env
toggle; comparisons `build/scratch/mana-proto-a/s7/reg/reg-*.txt`).** g0 = every session-6 fix off + the diagnostic
order search on (the d6 refactor check); g1 = + cycle-breaking bound; g2 = + AA untap loop; g3 = + Jumbo untapper
growth; g4 = the order search removed (session 6's default).

| fix (corpus run) | cases gained | previously-correct cases broken | what the breaks are | repair: local, or rework of shared logic? |
|---|---|---|---|---|
| refactor check d6 -> g0 (should be 0) | 42 (EDF: 26 FALSE-PAY -> GAIN, 16 FALSE-PAY -> OK) | 26 (EDF 17 OK/GAIN -> FALSE-PAY "already tapped"; AA 9 GAIN -> CERT-SHAPE) | all aligned (records match 1:1). Sea / Jumbo / Elves / Niv: 0 changes. The EA moves are certificate changes, not verdict changes: the engine-rule reorders (`MTG_RESOURCE_ORDER_RULE`, default ON since session 6) are tried before the order search, so a payable line can be certified in a different order -- landing on R11 ("Yavimaya Coast / Brushland / Aether Hub is already tapped") or R1b (payment past the script's end) | none |
| cycle-breaking order-free bound (g0 -> g1) | 0 | 0 | -- (zero changes in 3.19 M records: the bound only filters what the order search would refuse) | none |
| AA untap loop (g1 -> g2) | 11 (AA MISS -> OK, Seedcradle Witch loops) | 2 (AA OK -> UNMODELED "untap loop before a later step": an honest no-answer, not a wrong verdict) | 76 FALSE-PAY -> UNMODELED and 30 CERT-SHAPE -> UNMODELED (wrong before, now honest); 68 MISS -> CERT-SHAPE (R1b: the loop's certificate names its first activation only); 4 MISS -> FALSE-PAY "did not pay {2}{W}{G}" (the Witch's loop pays later activations from what it banked; the certificate does not) | its own new logic only |
| Jumbo untapper growth (g2 -> g3) | Jumbo 12 oracle + 57 site MISS -> OK, 6 OK -> GAIN; AA 8,246 MISS -> OK + 2,969 OK -> GAIN | Jumbo 0; AA 757 -- but AA is **UNALIGNED** (records 2,655,943 vs 2,655,968, matched 2,655,839), so AA's counts are not 1:1 | AA: 467 OK -> UNMODELED with exactly 467 UNMODELED -> OK (the alignment shift itself); 180 OK -> FALSE-PAY "'Arbor Elf' is already tapped" (R11, exposed: lines that grow the Arbor Elf are newly payable); 62 "set-aside exceeds the floating pool" (R14); 71 OK -> CERT-SHAPE (R1b) | none of the shared logic; breaks are exposures of R11 / R14 / R1b |
| order search removed (g3 -> g4) | 19 (AA CERT-SHAPE -> OK) + 813 EDF FALSE-PAY -> OK | **2,026 OK -> MISS** (Sea 1 oracle + 663 site, EDF 1,175, AA 187) and **4,182 GAIN -> OK** (lost gains: Sea 699, EDF 900, AA 2,583); EDF 286 FALSE-PAY -> MISS | exactly the ORDERING CASES: lines only an order other than the plan's and the engine rule's pays (section 9.4 lists them by group with proposed encodings). Jumbo / Elves / Niv: 0 changes | by design (USER: "I don't want to search every order") |
| session 7: R15 haste grants (`c-h0` -> `c-h1`, `s7/mtg-g11`, `MTG_RESOURCE_HASTE_GRANTS=0/1`, both with the order-search census) | 10 (Elves site MISS -> OK, e.g. seed 30900000 T3 [Llanowar Elves, Joraga Warcaller, Elvish Mystic]) + 1 OK -> GAIN | 1 (Elves OK -> UNMODELED: a hasted Marwyn, the Nurturer in the line is soft-unmodelled -- "needs unmodelled supply": an honest no-answer where the refusal was right) | all aligned; Sea, Jumbo, Niv, EDF, AA: 0 changes (the corpus's 10 Jumbo games hold no Surrak line; the probe gi 950027 does, 4 -> 0) | its own new logic only |

**Running rework share** (fixes whose repair needed rework of logic other decks depend on / fixes so far): R6 0/1,
R8 0/2, R4 0/3, R13 0/4, R4b 0/5, R9 0/6, R12 0/7 (three passes). **Flat at 0%.** Two qualifications: (1) R4 needed one more pass
and R12 two more passes on their OWN new logic (R4b; R12 d5, d6) -- iteration inside a new case, not churn on shared code; (2) the breaks
are increasingly EXPOSURES of open groups: every mechanism that becomes modelled makes new lines reachable, and those
lines land on R2 (K activations, churn risk), R11 (the engine's untap pick) and R1b (harness). That is where the next
rework risk sits: R11 and R2 are the groups whose repair touches shared logic (the untap-select choice; the time grid).

### 1.2 The groups

Classification (USER 2026-12-10): **contained** = logic for one case that settles it and needs no revisiting;
**churn risk** = it touches shared logic (the flow formulation, the choice search, order handling, the objective,
bounds or memo keys) that may need re-tuning as cases grow. Size matters much less than this.

| # | group (decks) | cause | fix location | class | status |
|---|---|---|---|---|---|
| R1 | breakpoint continuation (Elves, AA, Jumbo, Niv, EDF: the largest UNMODELED count everywhere) | the plan holds casts drawn or tutored mid-line that the query does not list | the CALLER asks a second query on the post-draw board; not the model | -- (harness / caller) | open (by design) |
| R1b | unlisted continuation payments (Jumbo GSZ / Chariot / T&N, AA Living Wish, Niv; ~1,900 `script-short` in a5) | the engine's apply makes payments after the listed steps (the tutored card, a re-plan); the per-step rule cannot know them. The oracle's own script passes, so the engine pays | harness: `has_continuation` for tutor steps, or the H4 checker treats payments past the last listed step as continuation | -- (harness) | open; shape-only, never a false payable |
| R2 | self-funding repeated activations (AA Crab Umbra, Staff; EDF Displacer K>1) | K activations share one position, so activation k's untap cannot pay k+1 (sound under-count) | `BuildLine` / time grid: K sub-bills inside the position + `BuildCertificate` script form (one entry per activation) | **churn risk** (time grid + certificate positions) | open |
| R3 | optional triggered payments (Elves Leaf-Crowned Visionary) | a "may pay {G}" cast trigger asks the payer for one more payment | In the search window the pay / decline is a PLAN PIN (`Plan::mihail_pay_choice`, one bit per optional trigger in resolution order): read it, add one {G} bill on the cast's position and `payments + 1` there. Beyond the horizon the engine's `PaySpare` rule decides (pays when the rest of the line stays payable): only that path needs an engine rule mirrored | contained | open (session 4: mechanism found, not built) |
| R4 | energy (EDF Aether Hub, 1,468 UNMODELED in a5) | `energy_per_colored_tap`: {C} free or a colour for one energy from a player pool | `EnergyFaces` (one function) + ONE shared node in `RunFlow`; **R4b** (session 4): the energy on hand was missing from the memo key, so a verdict on one energy count was reused for another (EDF tfcs: 1,221 FALSE-PAY + 639 MISS) -- one key field | **churn risk** (flow formulation); R4b contained | FIXED (b3, R4b d2) |
| R5 | `{T}` ability of a land played this turn (EDF Mariposa) | in-line land found by board number only | `FindSrc` | contained | fixed (session 2) |
| R6 | life-scaled dork grown in the line; X-of-one-colour sources (AA Alchemist, Stroke of Genius) | the growth was not emitted; a multi-unit one-colour source was refused | `EffectOfScalerGrowth` (lifegain), `BoardSourceOf`, new `ColourPickFor` + a ColourPick choice in `GroupsFor` / `Search`; memo / board keys gain life gained and `player_target` | **churn risk** (choice search + memo keys) | FIXED (b1) |
| R7 | Wirewood Lodge (Elves: 36 MISS in the corpus oracle arm) | the Lodge's "untap target Elf" step (`UntapCreature`) is a NO-OP in the engine when its {G} is unpayable (never a drop), and when it does run it re-taps the highest-yield TAPPED Elf. The solver charges the bill as required and spends the Lodge's tap, so it refuses lines the engine plays (repro Elves `30900008` T3 `land:Wirewood Lodge\|Immaculate Magistrate\|Wirewood Lodge`: engine-apply=pass) | `EffectOfActivation` case `UntapCreature`: an OPTIONAL step (the line's verdict never depends on it) + the Elf re-tap; the payer's own Lodge "untap burst" as a source face | contained (one case; the "optional step" notion is shared with R3) | open (session 4: root-caused, not built) |
| R8 | Cavern of Souls coloured face (Elves) | the colours are creature-only (of the chosen type) and go through the restricted route | `CavernFaces` (one function) + `Lane::subtype` / `Demand::card` in `LaneServes` + `creature_route` in the certificate | contained (one new eligibility test in the flow) | FIXED (b2) |
| R9 | wild floating units in multi-payment lines (Sea 462, Niv 803, EDF ~29,000 UNMODELED at b3) | the certificate's stash was typed; the checker could not hold a wild unit back | `BuildCertificate` tracks `wild` as an 8th float slot and stashes `stash.wild`; the checker (`ScriptedPay`, certificate-only) holds `stash.wild` back like the typed units; the Unmodeled guard in `BuildLine` is deleted | contained | FIXED (d3) |
| R10 | `{0}` equip | the engine still makes an empty payment | `BuildCertificate` | contained | fixed (session 2) |
| R11 | untap-select vs the engine's ETB untap choice (EDF Drake / Cloud) | the engine untaps the highest-yield lands; a different mixed choice fails its certificate | carry the selected cast ETB untap targets in the checked execution witness (§11), preserving ids for later taps | contained execution callback; source models unchanged | cast ETB slice validated; repeated activation untaps open |
| R12 | Generator Servant's haste {C} (Niv: 1,082 site + 30 oracle FALSE-PAY at b3) | two engine rules the certificate did not follow: every SacForMana is cracked in the apply's PRE-PASS (its {C}{C} float from the start), and a CREATURE spell takes ONE tagged {C} for a generic / {C} pip BEFORE its payer runs (`TakeHasteFloatForCreatureSpell`). The flow's haste attribution is only the mana | `BuildCertificate`: `Source::prepass` floats; per creature cast, the take re-attributed (retag a {C} it spends; else swap a colour-paid generic unit for a spare {C}; else re-feed the fed filter that ate the {C} with that colour) | contained (certificate only); needed a second pass (d4 -> d5) on its own attribution | FIXED (d4, d5) |
| R13 | Remand rider (Niv: 6 oracle FALSE-PAY "you control no untapped 'Izzet Signet'") | the session-3 label ("Signet fed from the float, wrong tap order") was wrong: the step is `Action::remand_by` -- X and its Remand are ONE bill ({3}{U} for a Signet) and X is countered back to hand, so the Signet never arrives. The solver modelled it as a mana rock | `BuildLine` cast dispatch: a countered remand variant adds its bill (noncreature) and no resolution effect | contained | FIXED (d1); what remains on those lines is the engine re-casting X afterwards (CERT-SHAPE, R1b) |
| R14 | AA "set-aside exceeds the floating pool" (550 site records, exposed by R6; e.g. AA `30900013` T5 `Nourish\|Stroke of Genius\|Utopia Sprawl\|Nourish`) | NOT root-caused. The lines tap the life-scaled Alchemist for X after Nourish; the engine's scaled tap chooses the colour its surplus floats in by its own rules (`BurstBoardUntapColour`, `LifeScaledManaInOrderWalk`), which the certificate's named colour may not match | `BuildCertificate` (likely: name the colour the engine will float) | unknown until root-caused | open (session 4) |

Every remaining FALSE-PAY at b0 is a certificate-builder issue (R12, R13, R8 before its fix, R2's "already tapped"),
never a flow-model over-count: the flow's verdict was right, the script that realises it was wrong. Session 4 adds two
qualifications: R13 WAS a model error (a remanded spell modelled as resolving), and R4b was a memo-key error (a verdict
reused across energy counts). Both were one-place fixes.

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

Measured (session 4) with `build/scratch/mana-proto-a/var/xsearch.py` over the b3 corpus site records (memo misses
only; a memo hit runs no search). Sea = `c-b3-sea/site.err` (200 games, every 64th call, cold: 364,133 queries, 9.27 s
of solver time); EDF + AA = `c-b3-ea/site.err` (20 games each, every 4th call: 942,428 queries, 15.0 s); Jumbo / Elves /
Niv = `c-b3-jen/site.err` (10 games each: 31,877 queries, 0.57 s). "Leaves" counts the flow solves a choice's DFS ran.

| choice kind | what it decides | fires (share of queries) | leaves per query: median / p99 / max | share of solver time | why one flow cannot answer it | alternative (status) |
|---|---|---|---|---|---|---|
| order-search | the cast order, when the plan's own order is unpayable and the site lets the engine reorder (`OrderPolicy::NearestPayable`): enabler permutations (<= 7), fewest inversions first | Sea 38,315 (10.5%); EDF+AA 27,071 (2.9%); JEN 1,234 (3.9%) | Sea 1 / 23 / 719; EDF+AA 1 / 47 / 119; JEN 0 / 5 / 11 | **Sea 21.8%**, EDF+AA 12.1%, JEN 2.4% | the flow is time-indexed: an order IS the time grid, so each order is a different network. The order-free relaxation already runs first and skips the search whenever no order could pay | (a) ask the engine's reorder rule for its ONE order instead of searching (the engine itself searches; mirroring it exactly is the obstacle); (b) a dominance cut: an enabler that pays for itself from supply it does not need goes first. Neither built. This is the largest share and the first candidate for an alternative |
| aura-window | when a land with Auras arriving in the line taps: before, between or after them (latest window tried first) | Sea 89,353 (24.5%); EDF+AA 128,274 (13.6%); JEN 558 (1.8%) | Sea 2 / 48 / 1,512; EDF+AA 1 / 40 / 960; JEN 1 / 6 / 24 | **Sea 21.4%**, EDF+AA 19.7%, JEN 0.5% | a tap is ONE event that yields a bundle (base + every Aura arrived by then); a flow over timed lanes would let it tap twice (base early, bonus late). Bundles are an integer constraint | the latest window is tried first and pays in most queries (median 1-2 leaves); the p99 / max are the multi-host boards (Sea's Wild Growth + Overgrowth stacks). A dominance test (a host whose earlier window is never needed by the bills before its last Aura) would fix most hosts without branching. Not built |
| filter-mode | a conversion source (filter land, Signet, Astrolabe): free {C}, or fed, and at which step | Sea 31,289 (8.6%); JEN 11,363 (35.6%: Niv's Bluffs / Signets) | Sea 1 / 44 / 528; JEN 2 / 6 / 24 | Sea 6.9%, JEN 19.0% | the fed mode consumes a unit and outputs two: a gain node, not a flow arc | cheap where it fires (median 1-2). Acceptable as is |
| colour-pick (R6) | a one-colour multi-unit source (the life-scaled Alchemist, Stroke-sized taps): which ONE colour all its units take | EDF+AA 31,271 (3.3%) | 2 / 28 / 960 | 2.8% | "X mana of any ONE colour" is a bundle of one colour | fires only with two or more asked colours. Acceptable |
| untap-select | which lands an ETB "untap N lands" (Peregrine Drake, Cloud of Faeries) re-taps | EDF+AA 9,336 (1.0%) | 1 / 10 / 216 | 0.5% | the pick changes which lanes tap twice; identical lands are folded into classes already | R11: the engine picks by a fixed rule (highest yield, then battlefield order), so mirroring that rule would replace this search by one pick. Open |

Per site (share of queries / share of solver time): Sea consider 23.5% / 29.2%, spwf 24.5% / 27.3%, gate 22.7% / 23.1%,
tfcs 19.6% / 10.7%, sps 1.7% / 4.8%, apco 7.1% / 3.9%, ops 0.9% / 0.9%. EDF+AA gate 36.5% / 36.3%, spwf 22.9% / 25.7%,
consider 6.3% / 10.8%, tfcs 13.6% / 10.7%, ops 5.3% / 6.7%, apco 12.5% / 5.9%, sps 2.9% / 4.0%. Order-search is
asked only by the reordering sites; the extra search as a whole is ~50% of Sea's solver time (order + aura-window +
filter-mode) and ~35% of EDF+AA's.

**For the USER's review (post-implementation, as ruled):** the two choices worth an alternative are order-search and
aura-window: together ~43% of Sea's solver time, with a heavy p99 tail (23-48 leaves, max 719-1,512). Both have an
identified non-search candidate (the engine's own reorder rule; a window-dominance test). The other three are cheap
where they fire (median 1-2 leaves, <= 7% of solver time except Niv's filter-mode at 19% of a very small total).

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

- Residuals: every open group is local except R2 (churn risk); R14 is not yet root-caused.
- Per-fix regression (1.1, measured): 8 fixes across seven groups gained ~264,000 corpus records and broke ~6,500
  previously-correct ones; none of the breaks needed rework of logic other decks depend on (running share 0/8). The
  breaks are exposures of open groups (R2, R11, R1b), one own-key defect (R4b) and one own-logic second pass (R12).
- Certificate false payables: 0 on Sea; the five-deck ones are certificate-builder groups (R2, R11, R14) plus the
  harness-side shapes. R11 is now the largest EDF residual.
- Flexibility: each mechanic stayed in one function plus, for three of them, one shared hook (a choice kind, a flow
  eligibility test, a flow node). Measured in 1.1: those hooks changed 0 verdicts on the decks that do not use them.
- Extra search (5): order-search + aura-window are ~43% of Sea's solver time with heavy p99 tails; both have a
  non-search candidate. For the USER's review.
- Cost: measured +128% to +210% game CPU for answering every current query; dominated by query VOLUME at gate /
  consider / spwf, not by the per-call price or the extra search.
- IN PLAY (§8, session 5): A answering gate + consider at play settings costs +24% to +136% CPU on Elves / Jumbo /
  Niv / Sea and +310% / +464% on AA / EDF (one pathology: the order search on unpayable Aura stacks); quality neutral on
  Sea / Niv / EDF, worse on Jumbo / Elves / AA (+0.03 to +0.06 turns: lines A refuses that the engine pays -- one missing
  mechanic, R2, one open). Stage 2 (paying by A's certificate) is not contained (§8.3).

## 8. In-play measurement (session 5)

**What runs.** `MTG_MANA_SOLVER_PLAY=1` (EXPERIMENTAL, default OFF; heurarm slot, so one pooled batch carries both
arms): prototype A answers the enumerator's per-subset mana gate (EnumeratePlansCore) and Solve::consider's twin chain
IN PLAY, asked FIRST. Payable admits the subset and skips every mana check of the chain (flat pool, colour models,
filter / sequential rescues, the deferred Aura-payer check); Unpayable refuses it; no verdict (Unmodeled / Capped)
leaves today's chain to answer. The engine's own applier still pays every line (Stage 1). Code:
`src/ai/manasolve/Play.{h,cpp}` and two hooks in `TurnSolver.cpp` (`sv`). Lever OFF is byte-identical to HEAD
(96 games, six decks: digests and units identical, `build/scratch/mana-proto-a/ident/`).

**Run `ip500`** (`scripts/mana_inplay.py --name ip500 --games 500`, binary `mtg-e3` = this commit's solver with the
order rule OFF): ONE `mtg --batch` of 6,000 games, 500 per deck per arm, held-out seeds / game indices 950000-950499,
each deck's play settings (d5 b20), 32 workers (load 32 until the tail). Report: `logs/mana-proto-a/inplay/ip500/report.md`.

| deck | CPU off (s) | CPU on (s) | CPU change | wall off / on (job s, pooled) | won off / on | avg win turn off | avg win turn on | play changed | slower / faster | paired d(turn) on - off |
|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | 463 | 1,095 | **+136%** | 498 / 1,174 | 491 / 491 | 5.642 +- 0.034 | 5.640 +- 0.034 | 5 | 0 / 1 | -0.002 +- 0.002 |
| Jumbo Cactuar | 176 | 285 | **+62%** | 190 / 313 | 500 / 500 | 4.054 +- 0.034 | 4.110 +- 0.033 | 184 | 29 / 1 | **+0.056 +- 0.011** |
| Elves | 48 | 60 | **+24%** | 59 / 64 | 499 / 499 | 4.166 +- 0.024 | 4.200 +- 0.023 | 148 | 17 / 0 | **+0.034 +- 0.008** |
| NivMizzetCombo | 955 | 1,413 | **+48%** | 1,027 / 1,520 | 499 / 499 | 4.429 +- 0.033 | 4.435 +- 0.032 | 131 | 7 / 4 | +0.006 +- 0.007 |
| Eldrazi Displacer Flicker | 870 | 4,909 | **+464%** | 936 / 5,266 | 498 / 499 | 3.986 +- 0.035 | 3.998 +- 0.035 | 217 | 8 / 7 | +0.004 +- 0.008 |
| Accomplished Alchemist | 675 | 2,766 | **+310%** | 737 / 2,993 | 492 / 492 | 4.841 +- 0.044 | 4.886 +- 0.043 | 125 | 23 / 1 | **+0.045 +- 0.010** |

CPU = summed per-game thread CPU. "Play changed" = the final-state fingerprint (turn, lives, every zone's names) or the
win turn differs on the same game. Quality: Sea, Niv and EDF are neutral; **Jumbo, Elves and AA lose** (5, 4 and 4.5
se). Search units barely move (Sea 5.43 M both arms; EDF 5.49 M -> 5.34 M), so the CPU is the solver, not a bigger
search.

Where the on-arm CPU goes (solver thread CPU inside the asks; memo hits are answered from the solver's memo):

| deck | gate asks | gate memo hits | gate solver s (share of on CPU) | consider asks | consider memo hits | consider solver s (share) |
|---|---|---|---|---|---|---|
| Sea Creatures | 16.1 M | 70% | 304 (28%) | 14.7 M | 70% | 332 (30%) |
| Jumbo Cactuar | 8.6 M | 91% | 79 (28%) | 2.9 M | 93% | 51 (18%) |
| Elves | 0.83 M | 64% | 15 (26%) | 0.07 M | 80% | 1 (1%) |
| NivMizzetCombo | 10.8 M | 75% | 155 (11%) | 12.3 M | 70% | 276 (20%) |
| Eldrazi Displacer Flicker | 20.9 M | 64% | **4,343 (88%)** | 3.7 M | 77% | 89 (2%) |
| Accomplished Alchemist | 27.6 M | 74% | **1,999 (72%)** | 8.5 M | 89% | 88 (3%) |

**Stage 1 downstream waste** (run `t1`, `--audit`, 20 games per deck per arm: every verdict re-checked by the
engine's own apply of the line on an isolated copy):

| deck | A pays, the applier drops an action (gate / consider) | ...of which A's certificate replays (Stage 2 would realise it) | A refuses, the applier resolves every action (gate / consider) |
|---|---|---|---|
| Sea Creatures | 1,098 / 2,651 | 1,098 / 2,651 (all) | 0 / 0 |
| Jumbo Cactuar | 197 / 6 | 1 / 3 | 4,633 / 144 |
| Elves | 333 / 0 | 294 / 0 | 2,319 / 0 |
| NivMizzetCombo | 3,603 / 2,128 | 2,562 / 1,850 | 900 / 79 |
| Eldrazi Displacer Flicker | 2,104 / 314 | 1,276 / 162 | 14,077 / 256 |
| Accomplished Alchemist | 2,610 / 2,706 | 1,366 / 212 | 53,372 / 26,655 |

Against 0.65 M (Sea) to 1.5 M (AA) asks in those games, the downstream waste (A admits, the applier drops) is 0.2-1.0%
of asks; on Sea every such line is one A's certificate realises (the engine's payer is what fails), so Stage 2 would
turn all of it into a played line. The right-hand column is the quality signal: it is 0 on Sea (no quality change) and
large exactly on the three decks that lose.

### 8.1 Root causes

**EDF / AA cost: one pathology, the order search on unpayable Aura stacks.** EDF's gate solver time is concentrated:
the top 10 games hold 3,136 s of 4,343 s, the median game 0.18 s (`[mana-play-slow]` probe, `MTG_MANA_SOLVER_PLAY_SLOW_US`):
a T4 gate subset such as [Trace of Abundance, Fertile Ground, Wild Growth, Emiel, Overgrowth, Fertile Ground,
Overgrowth] is UNPAYABLE, yet the order-free bound passes it (with every Aura's arrival at time 0, the Auras pay for
one another), so the solver tries 1,439 enabler orders, each with its own aura-window search (16,128 leaves, ~85 ms per
query); one game asked ~1,900 such queries (271 s). A sound tighter order-free bound must break that cycle (no Aura
pays for itself, nor for an Aura that funds it) -- not built; see 8.2 for the order rule.

**Quality losses: A refuses lines the engine's applier pays** (`MTG_MANA_SOLVER_PLAY_AUDIT_TRACE`, three slower games
per deck, `build/scratch/mana-proto-a/rc/`; `MTG_RESOURCE_TRACE` on the top lines):
* **Elves** (T4 [Elvish Archdruid, Joraga Warcaller kicked, Priest of Titania]): board 8 G against 10. The engine
  taps the board Archdruid AFTER the Elves the line casts, so it yields one more G per Elf; the model gives it a fixed
  Gx4. **A missing mechanic** (an Elf-count scaler growing with in-line Elf casts: a tap-window choice like the Aura
  window). Contained: one `EffectOf*` plus a window choice.
* **AA** (T4 [Accomplished Alchemist], 99 of 177 traces, a one-step line paid from a floating {U}{U}{U}): the bill is
  {U}x1,048,576 + generic x2,097,152 (2^20 / 2^21 times the {2}{U}), i.e. the step's repeat count is a sentinel the
  line builder bills literally. Most likely a repeatable {2}{U} activation named for the Alchemist (a Crab Umbra-style
  untap), i.e. **group R2** (K activations, the churn-risk group); not confirmed beyond the trace.
* **Jumbo** (T3 [Wild Growth, Jumbo Cactuar, Arbor Elf / Overgrowth]): the modelled supply is 7 G (Forest + Wild
  Growth re-tapped by Arbor Elf and Voyaging Satyr) against 9. Not yet explained; whether the engine's apply really
  resolves every cast here (the audit's "pass" is the drop sinks' silence) is the first thing to check. **Open.**

### 8.2 Cost alternatives (task 2; Sea corpus = the 200-game per-fix corpus, against `c-d6-sea`)

| alternative | verdict changes on Sea (oracle 26,575 + site 447,478 records) | EDF + AA site (2.66 M) | order-search share of solver time (Sea) | aura-window share (Sea) | aura-window leaves median / p99 / max | kept? |
|---|---|---|---|---|---|---|
| none (d6) | -- | -- | 21.6% | 21.3% | 2 / 48 / 1,512 | -- |
| aura-window dominance (`MTG_RESOURCE_AURA_DOM`, sound) | 0 | 0 | 20.9% | 20.0% | 2 / 48 / 1,512 (unchanged) | ON, but it removes NOTHING: every inter-arrival window holds the next Aura's own bill, so no earlier window is ever provably unneeded by timing alone |
| order rule v1: anchor, then enablers first in anchor order (`MTG_RESOURCE_ORDER_RULE`) | **3,672 site + 37 oracle OK -> MISS** (e.g. T4 Overgrowth, Wild Growth: the engine pays the cheaper Aura first) | 2,463 OK -> MISS | -- | -- | -- | no |
| order rule v2: + enablers cheapest first | **663 site + 1 oracle OK -> MISS** (e.g. T4 Overgrowth, Overgrowth on two hosts) | not run | 8.5% (p99 2 orders) | 10.1% | 1 / 16 / 90 | no (default OFF) |

The order rule does what it is for on cost (Sea order-search 21.6% -> 8.5%, aura-window p99 48 -> 16, and it would
remove the EDF pathology outright), but it refuses lines the engine pays, so by the brief's bar it is not kept. The
remaining misses are same-cost enablers whose order matters (which of two Overgrowth hosts first); a v3 would need the
engine's own reorder (ApplyPayableCastOrder) or the cycle-breaking bound above.

### 8.3 Stage 2 (pay by A's certificate): not contained -- what it would take

Stage 2 was not built. The certificate replay exists (`CheckScript`: `manaoracle::Hook` + ScriptedPay inside
`TurnSolver::ApplyPlan`), but a play route needs four things the spike does not have: (1) the payer lives in TWO
apply worlds -- the search's `ApplyPlanDirect` and the committed executor `AIEngine::TakeTurn` (68 `TapForCost` call
sites) -- and both must take the script; (2) the gate's verdict is for the SUBSET, while the plan that is scored and
played gains its land variant, X / kicker fill and tutor variants after the gate, so the certificate must be re-derived
for the final plan at apply time (one more solve per scored plan); (3) a breakpoint continuation re-solves mid-line,
so a script must stop and hand over at the breakpoint; (4) a certificate that fails mid-apply (R1b shape failures)
needs a fallback to the engine's payment on a copy, i.e. apply on a copy first. The audit sizes the prize: on Sea
every line A admits and the applier drops is one A's certificate realises (3,749 in 20 games); on Niv 4,412 of 5,731;
on EDF 1,438 of 2,418.

### 8.4 Asking once per decision instead of once per subset

Not built: no contained change found. The volume is real (EDF 42 K and AA 55 K gate asks per game) but the solver's
memo already answers 64-91% of asks (a repeated subset or board); the misses are distinct subsets, and a
once-per-decision answer would need either a monotone structure the enumerator could exploit (a superset of an
unpayable subset is unpayable only when the added casts produce no mana) or one solve over the whole candidate set
returning the payable family -- an enumerator change, not a payer change. A cheaper contained step for consider: build
the "greedy land drop + subset" board once per chosen land rather than per subset (a GameState copy per ask today).

### 8.5 Reading for the USER (cost is a discussion item, not a gate)

At play settings, A-in-play costs **+24% to +136% CPU** on four decks and **+310% / +464%** on AA / EDF, where one
mechanism (the order search on unpayable Aura stacks) dominates and is concentrated in a few games. Quality is neutral
on Sea, Niv and EDF and **worse on Jumbo, Elves and AA** (+0.03 to +0.06 turns), each traced to lines A refuses that
the engine pays: one missing mechanic (Elves), the open R2 group (AA), one unexplained (Jumbo). Downstream waste is
small (<= 1% of asks) and mostly realisable by A's own certificate (Stage 2).

## 9. Session 6: augment mode, no order search, the per-case fixes

### 9.1 What changed (USER rulings 2026-12-10, verbatim in the handoff)

* **AUGMENT mode** (`MTG_MANA_SOLVER_AUGMENT=1`, heurarm slot, default OFF; wins over `MTG_MANA_SOLVER_PLAY`). Today's
  gate and consider chains answer first. A is asked ONLY at a MANA refusal of today's chain (gate: the flat-pool /
  rescue verdict after every rescue, colour-exists, ritual-colour, colour-exact; consider: ritual-colour, total-short,
  the filter-payer rescue, colour-exists, colour-exact, the Aura-exact board gate, the Aura payer, the deferred checks).
  A's Payable admits the subset (sv = 1: the rest of the chain's mana checks stand aside, as for a mode-1 admit);
  Unpayable or no answer leaves the refusal. So A can only ADD lines. Inside A (`SolveAugmentUncached`):
  1. a per-thread verdict cache keyed by a hash of the board, the candidate list and the subset, and a SCALAR
     PREFILTER before any query is built (`ResourceAugmentMayPay`: the subset's bill units against the board's supply
     units plus a generous per-step supply bound, both cached per (board, cands); sound -- it only refuses what the
     order-free bound would);
  2. the order-free bound (ONE flow; cycle-breaking form, below);
  3. the DIRECT route: the plan's order, then the engine rule's reorders, each ONE flow with every choice at its first
     value (latest Aura window, first filter mode, ...);
  4. the EXTENSION (`MTG_MANA_SOLVER_AUGMENT_EXT`, default ON): the choice DFS on the same orders. Never an order search.
* **No order search in any mode** (USER: "I don't want to search every order."). A line is tried in the plan's order,
  then in the engine rule's reorders (`MTG_RESOURCE_ORDER_RULE`, now default ON: enablers first in plan order; enablers
  cheapest first). The enabler-permutation search survives only as a DIAGNOSTIC (`MTG_RESOURCE_ORDER_SEARCH=1`, default
  OFF), which prints each line only another order pays as `[resource-ordering-case]` (9.4).
* **The aura-window choice is not an order search.** The cast order is fixed; the choice is WHEN the host's single tap
  happens relative to the Auras arriving in that order (which bills its one bundle can pay). It is branching, so augment
  takes only its first value (the latest window) on the direct route and leaves the rest to the extension.
* **Cycle-breaking order-free bound** (`MTG_RESOURCE_CYCLE_BOUND`, default ON): every supply a step brings (in-line
  source, Aura bonus, growth, untap event, re-tap) carries `Group::no_pos` -- it never pays the bills of the step that
  brings it, true in every order. One flow, no branching. (A subset-of-Auras DFS -- "one tap per host" -- would prove
  the EDF Aura stacks unpayable outright, but it is search, so it was dropped per the ruling.) With the order search gone
  the EDF / AA pathology (1,439 orders x ~11 aura-window leaves) is gone by construction.
* `Feasible` skips the flow when the bills exceed the groups' total cap (an identity: the max flow never exceeds it).
* Play asks skip `fail_step` (reporting only) and, in augment, the certificate (outside the audit).
* Diagnostics: the `[mana-play]` line carries `lever=0/1/2`, `binds=` / `reads=` (budgetbind::t_binds / t_reads per
  game) and `r<site>=` route counts; the trace prints, for a refusal the engine's apply passes, the end board (cards
  that entered, which were tapped, counters, the float left).

### 9.2 The per-case fixes

* **AA (task 3): confirmed, a sentinel billed literally -- NOT R2.** The `{2}{U}` x 2^20 step is
  `ActivateUntap` with `chosen_x = kUntapLoopToNeed` (= 1 << 20): the closed-form untap loop ("activate until the payoff
  is funded", `ApplyUntapLoop`). `EffectOfActivation` multiplied the bill by the repeat count. Fix
  (`MTG_RESOURCE_UNTAP_LOOP`, default ON): the loop fires iff its FIRST activation is paid (later ones are paid from
  what earlier ones banked), so one activation's bill and one re-tap of the target; a loop before a later step, and the
  Staff of Domination's loop (it interleaves self-untap / life-gain ops), answer Unmodeled. The certificate names the
  first activation only. Probe (AA gi 950035): the four `Accomplished Alchemist{{2}{U}}` loop lines are now PAYABLE and
  that game has 0 "A refuses, engine pays" (was 99 of 177 traces).
* **Jumbo (task 4): untapper growth.** First check done: the engine's apply really resolves every cast of
  [Wild Growth, Jumbo Cactuar, Arbor Elf] (end board shows them). Root cause: an untap-target-land source (Arbor Elf,
  Voyaging Satyr) re-taps the BEST host of its subtype at its tap, so a land Aura cast in the line on a Forest grows
  the untapper's yield as it grows the host's; the model kept the board-time yield (7 G modelled, 10 real). Fix
  (`UntapperGrowth`, `MTG_RESOURCE_UNTAPPER_GROWTH`, default ON): when the host's bonus after the arrival covers the
  untapper's modelled class, the untapper gains the difference as an arrival (a tap window, as for the host). Probe
  (Jumbo gi 950027): 303 -> 4 "A refuses, engine pays"; the 4 left are a HASTE GRANT (Surrak and Goreclaw gives the
  in-line Arbor Elf / Satyr haste, so they tap the turn they are cast; `EffectOfManaPermanent` treats every in-line
  creature as summoning sick) -- a new, contained group (R15: haste grants for in-line dorks).
* **Elves (task 2) -- CORRECTED in session 7: the engine's tap is LEGAL; A was missing haste grants (R15).** Session 6
  read the repro (Elves gi/seed 950093 T4 gate [Elvish Archdruid, Joraga Warcaller kicked x3]: the engine's apply taps
  the Archdruid cast in the line, `+Elvish Archdruid[T]`) as a summoning-sick tap and an engine rules defect, on the
  belief that Concordant Crossroads was still in hand. It was not. The off-arm game log
  (`build/scratch/mana-proto-a/s7/el/`, `--log-dir`) shows Crossroads #4 CAST ON T3 and on the battlefield at T4; the
  T4 hand is exactly {Archdruid #8, Warcaller #45, Priest #57}, the 3-card hand of the trace's `end:hand=1/3` lines
  (the `hand=1/4` lines are a lookahead board where the line casts the second Crossroads #5 first -- also a haste
  grant). "All creatures have haste" (cards.json `grants_haste` + `affects_all_creatures`; `HasHasteFromLords`, the
  engine's own `CanTapNow`) lets the fresh Archdruid tap for its Elf count (CR 302.6). No convoke, untap or other route
  is involved (checked: the list's only other tap-related card, Wirewood Lodge, untaps an Elf but cannot lift sickness).
  **Not an engine bug; nothing to report to the USER as a rules defect.** It is the same group as Jumbo's last four
  (Surrak and Goreclaw hastes an in-line Arbor Elf / Satyr), so both are fixed by one contained change, **R15**
  (`MTG_RESOURCE_HASTE_GRANTS`, default ON; section 9.6).
* **R11** not reached this session.

### 9.3 In-play measurement of augment (run `ip500s6`; session 7 reads it)

Run `ip500s6` (`scripts/mana_inplay.py --name ip500s6 --games 500 --arms off,on,aug,augd`, binary `s6/mtg-f7` =
session 6's augment with the Play verdict cache): ONE pooled `mtg --batch` of 12,000 games, 500 per deck per arm,
held-out seeds / game indices 950000-950499, each deck's play settings, 32 workers. Report:
`logs/mana-proto-a/inplay/ip500s6/report.md`. Arms: `on` = mode 1 (A asked first) with the order search removed and the
session-6 fixes; `aug` = augment with the extension (the choice DFS after the direct route); `augd` = augment,
direct route only. Beside it, session 5's mode 1 (`ip500`, order search on).

| deck | s5 mode 1: CPU / d(turn) | s6 mode 1 (`on`): CPU / d / changed / slower-faster | `aug`: CPU / d / changed / slower-faster | `augd`: CPU / d / changed / slower-faster |
|---|---|---|---|---|
| Sea Creatures | +136% / -0.002 | +79.3% / -0.002 +- 0.002 / 9 / 0-1 | +30.9% / 0.000 / 2 / 0-0 | +26.7% / 0.000 / 1 / 0-0 |
| Jumbo Cactuar | +62% / **+0.056** | +42.5% / **+0.016 +- 0.006** / 82 / 9-1 | +32.4% / 0.000 / 1 / 0-0 | +24.9% / 0.000 / 1 / 0-0 |
| Elves | +24% / **+0.034** | +14.0% / **+0.034 +- 0.008** / 148 / 17-0 | +8.0% / 0.000 / 5 / 0-0 | +5.0% / 0.000 / 0 / 0-0 |
| NivMizzetCombo | +48% / +0.006 | +44.4% / +0.006 +- 0.007 / 131 / 7-4 | +6.1% / -0.002 +- 0.005 / 41 / 3-4 | +6.7% / -0.002 +- 0.005 / 40 / 3-4 |
| Eldrazi Displacer Flicker | +464% / +0.004 | +1.4% / +0.004 +- 0.008 / 225 / 8-7 | +20.8% / **-0.006 +- 0.003** / 47 / 0-4 (+1 win) | +18.1% / -0.004 +- 0.003 / 42 / 0-3 (+1 win) |
| Accomplished Alchemist | +310% / **+0.045** | +46.0% / +0.002 +- 0.002 / 21 / 1-0 | +35.6% / 0.000 / 7 / 0-0 | +31.0% / +0.002 +- 0.002 / 6 / 1-0 |

CPU = summed per-game thread CPU vs the off arm on the same games; d = paired d(turn) (arm - off) over games both arms
won, negative = faster; changed = games whose final state or win turn differs from off; slower-faster = games won
later / earlier. Search units and budget binds: unchanged on Sea, Jumbo, Elves, Niv, AA in both augment arms (units
within 1%); EDF's augment arms search 6% more units (5.83 M vs 5.49 M) with binds 17 vs 18 -- the added lines are
searched, not the budget squeezed.

**Reading.** (1) Augment keeps quality: no deck is slower; EDF is faster (4 faster games, one extra win), Niv is mixed
3-4 inside noise. Mode 1 without the order search still loses on Jumbo and Elves -- Elves' 17 slower games are the
haste-grant group (R15, 9.6), fixed this session. (2) Augment's CPU, +5% to +36%, is far above the USER's "few
percent": section 9.5 takes it apart. (3) The `aug` vs `augd` columns are the extension decision below.

**The extension (task 2): DEFAULT OFF from session 7.** Direct-only matches the extension on quality on every deck:
the same d within 0.002, the same slower/faster counts except EDF (aug 4 faster games vs augd 3; +1 win in both) and
AA (augd 1 slower game, inside its se). The extension's pays (route 4) are 0.1-0.3% of asks, and it cost 11.3 s (Sea),
13.6 s (Jumbo), 0.2 s (Elves), 1.4 s (Niv), 19.7 s (EDF), 47.7 s (AA) of CPU on 500 games -- AA's whole aug-augd gap
(31 s of 895 s). Under the USER's direction (extra search kept to a minimum, a costly addition replaced by an
alternative), `MTG_MANA_SOLVER_AUGMENT_EXT` now defaults OFF; `=1` restores it. Its unique finds are choice-dependent
lines (an Aura window or filter mode other than the first): if a narrow version is ever wanted, the condition to gate
it on is "the direct route's flow fails at a step whose bill an Aura-window or filter-mode choice serves" -- not
proposed, since quality does not ask for it.

### 9.6 R15: haste grants for in-line dorks (session 7; `MTG_RESOURCE_HASTE_GRANTS`, default ON)

`EffectOfManaPermanent` treated every creature cast in the line as summoning sick. A creature dork that has haste when
it arrives taps that turn (CR 302.6), so it is now a source from its arrival when: it has the keyword; a board haste lord
covers it (`HasHasteFromLords`, the engine's own `CanTapNow` / hasted-cast credit); a board entrant-haste trigger applies
(Surrak and Goreclaw: `other_nontoken_enters_counter_haste`); or an EARLIER step of the line made such a grant
(Concordant Crossroads, a typed haste lord, Surrak and Goreclaw cast before it; the order-free bound counts a grant
anywhere in the line). A hasted scaled dork (Archdruid, Priest) taps for `ScaledDorkEntryYield` (board count + itself)
plus the counted creatures cast before it -- later growth is not credited (an under-count, Payable stays sound); a
life- or power-scaled one is left out (soft). A hasted in-line untapper (Arbor Elf, Voyaging Satyr) gets the board
untapper's lanes (`UntapperLanes`). What it reads off the board outside the sources is keyed (`StepKey`: the board
haste bit and the board count), and the prefilter stands aside for a subset holding an in-line grant plus an in-line
dork, or a board-hasted scaled dork (their supply depends on the other steps).

Probes (mode 1, the trace's "A refuses, the engine's apply pays"): Elves gi 950093 T4 50 -> 0 (and the game wins T4,
as the off arm does, instead of T5); Jumbo gi 950027 4 -> 0 (the game wins T3 instead of T4). Certificates of the new
pays replay (`cert=pass`); the remaining Jumbo CERT-SHAPE lines are the pre-existing R1b group.

### 9.5 Augment's CPU (task 3): diagnosis, cuts, funnel (session 7)

**Diagnosis.** A per-path clock (`t<site>=` in the `[mana-play]` line: ns per route, steady clock -- the thread-CPU
syscall itself was two syscalls an ask) and perf (`perf record --call-graph dwarf`, Sea and EDF augd games) showed the
cost spread over four places, not one: (1) the scalar prefilter's per-(board, cands) rebuild -- one ONE-STEP MODEL PER
CANDIDATE built up front for every new enumeration (~5% of a Sea game alone, ~37% of A's time); (2) solver-memo hits,
each building the whole LineQuery, the board fingerprint, a COPY of the board model and the key (~2.3 us); (3) the
order-free bound's flow (SPFA per augmenting path: RunFlow ~5% of an EDF game); (4) the bound refusals and direct-route
refusals themselves (unique lines, 16-60 us each on EDF / AA). Session 6's verdict cache never hit once keyed per scope.

**Two defects found on the way (both made augment refuse lines it pays, i.e. lose augment's own gains; neither could
admit a wrong line):** the prefilter priced the consider board's land drop off `c.IsLand()` on HAND cards, which carry
no types (always false: the drop was never priced -- Sea's consider pays rose 176 -> 240 on one game once fixed), and
the (board, cands) hash tag omitted the hand's contents, so two lookahead boards with the same battlefield and hand size
shared cached data. `MTG_AUGMENT_PREFILTER_CHECK=1` (a prefilter refusal still runs the full route and counts a pay as
`pfu=`) found both, and then two SOLVER MEMO-KEY gaps (affecting mode 1 too): the life gained this turn (a life-scaled
dork's growth reads it; its lanes do not show 0 vs 1) and the step fields the model reads but the key did not carry
(`victim_id`, activations, `chosen_x`, `gy_exile_mode`, the Remand riders: AA's Seedcradle Witch untapping an Arbor
Elf or a non-source creature shared one entry).

**The cuts** (all exact: same verdicts; checked with `MTG_AUGMENT_PREFILTER_CHECK` = 0 unsound refusals and
`MTG_AUGMENT_KEY_CHECK` = 0 key / verdict mismatches on 24 games x six decks, and `MTG_RESOURCE_DINIC=0/1` identical
play and verdict counts on 288 games):
1. **AugScope**: one per enumeration of a fixed (state, cands), opened beside `paymemo::Scope` in EnumeratePlansCore and
   Solve; caches key on its id (exact by construction). Replaces the hash tag and the verdict cache.
2. **Lazy, cross-scope prefilter data**: a candidate's one-step data are built the first time a subset holding it is
   asked, and cached across scopes keyed by the board part's model key + the step's key fragment (what the solver
   memo keys on); the board's numbers likewise.
3. **Tighter prefilter, still sound**: K and A (the re-tap multipliers) are the SUBSET's, not every candidate's; Hall's
   condition per colour set over the unions of the line's bill masks (a missing colour; a hybrid and a coloured pip
   competing for one dual); the cycle rule per step (a step's bills fit the supply without its own); a board source a
   {T} ability in the line spends supplies nothing.
4. **Fast memo probe** (gate site): the solver memo key assembled from the scope's per-candidate step fragments
   (`LineKeyHead` / `StepKey` / `LineKeyTail`, the same bytes Solve builds) without building the query.
5. **BuildBoard split** (`BoardPart` / `LineFacts` / `AppendLineKey`): a solver-memo hit copies no board model.
6. **DinicFlow** for feasibility-only flows (Feasible, the bound, a direct leaf without a certificate): the max flow's
   value is unique, so verdicts are identical (`MTG_RESOURCE_DINIC=0` restores the SPFA flow).
7. The extension default OFF (9.3).

**Before / after** (augment direct-only, arm CPU vs off; 500 games per deck, the same held-out games):

| deck | ip500s6 (session 6, `mtg-f7`) | ip500s7 (session 7, `mtg-g11`) | A's own CPU, ip500s7 (share of the arm) | quality ip500s7: d / slower-faster |
|---|---|---|---|---|
| Sea Creatures | +26.7% | **+19.7%** | 73.9 s (13.4%) | -0.002 +- 0.002 / 0-1 |
| Jumbo Cactuar | +24.9% | **+9.4%** | 11.0 s (5.8%) | 0.000 / 0-0 |
| Elves | +5.0% | +5.6% | 1.3 s (2.6%) | 0.000 / 0-0 |
| NivMizzetCombo | +6.7% | **+2.5%** | 31.1 s (3.2%) | -0.004 +- 0.005 / 2-4 |
| Eldrazi Displacer Flicker | +18.1% | **+8.2%** | 113.9 s (11.6%) | -0.004 +- 0.003 / 0-3 (+1 win) |
| Accomplished Alchemist | +31.0% | **+17.5%** | 80.9 s (10.6%) | +0.002 +- 0.002 / 1-0 |

(The 50-game samples, same games: s50c -> s7e = Sea +21.5 -> +8.1%, Jumbo +32.2 -> +14.6%, Elves +5.1 -> +2.8%, Niv
-1.1 -> +0.5%, EDF +19.6 -> +11.1%, AA +34.7 -> +19.2%; a 50-game sample moves +-3% between identical runs.)
**Not at the USER's few-percent target on Sea, AA, Jumbo or EDF.** What is left and the next levers:
* **Sea's consider site** (38.7 s, more than its gate): every consider ask with a land drop builds the landed board
  (a GameState copy + the greedy land play) and has no fast probe (the drop depends on the subset). Lever: expose the
  greedy drop's choice (which land) from TurnSolver, cache the landed board and its part key per (scope, land), and let
  the probe serve consider too.
* **The full route's refusals** (EDF 2.7 M bound refusals, AA 1.8 M; AA 1.0 M direct-route refusals at ~37 us): the
  per-step K / A exclusion (a tighter cycle rule, if GroupsFor's no_pos attribution of re-tap groups allows it -- not
  yet checked), caching `IsEnabler` by part key + step fragment (RuleOrders builds one model per step), and dropping the
  double copy of the board sources (BoardModel, then LineModel).
* **The per-ask floor** (~0.8 us on Jumbo's 5.9 M asks): the hook chain, two clock reads, the subset loops.

In play (ip500s7, mode 1 `on`, which asks A first): Elves d(turn) **+0.034 +- 0.008 (17 slower) -> +0.004 +- 0.003 (2
slower)**: the haste group was Elves' whole mode-1 loss. Jumbo is unchanged (+0.016 -> +0.014 +- 0.006, 8 slower):
its remaining mode-1 loss is not haste. Augment is unaffected either way (A only adds lines).

### 9.4 The ordering cases (task 5) -- PROPOSALS ONLY, nothing implemented (the USER agrees each first)

Method: the corpus re-run with the diagnostic order search (`c-h1-*`, binary `s7/mtg-g11`, `MTG_RESOURCE_ORDER_SEARCH=1`,
mode-1 shadow on Sea 200 / Jumbo, Elves, Niv 10 / EDF, AA 20 games). Each line only another order pays prints
`[resource-ordering-case]` (now with every Aura's host and its tapped state, and the job / gi); every solved line
holding two or more enablers is counted per ENABLER SIGNATURE (`[resource-order-stats]`: answered by the plan's order,
by the engine rule's reorders, only by another order, or by none). `scripts/mana_order_cases.py` groups them; output
`build/scratch/mana-proto-a/s7/order-cases.md`. The fallback-firing rate below = lines only another order pays / lines
holding the signature (the ideal = today's plan order + rule reorders fails while the condition holds and a fallback
order would pay).

**Overall: 2,792 of 450,491 solved lines with 2+ enablers (0.62%) pay only in another order.** Sea and the two
Aura-heavy decks (EDF, AA) hold all of them; Jumbo, Elves and Niv have none. For augment they matter only where
today's chain refuses the line too (augment asks A only at a refusal).

| group | cases | decks | the order that pays | proposed IDEAL order (tried first) | proposed FALLBACK (condition -> order) | firing rate (top signatures) | repro |
|---|---|---|---|---|---|---|---|
| **A. Two or more land Auras on untapped hosts** (Utopia Sprawl, Wild Growth, Overgrowth, Trace of Abundance) | ~1,100 named (Sprawl/WG 546, Overgrowth pairs on two hosts 175, Sprawl/Overgrowth 92, WG/Overgrowth 43, ...) + 232 identical-looking pairs | Sea, AA | WG before Sprawl (330 of 364); for an Overgrowth pair, either order (36 vs 33 on Forest/Breeding Pool) -- the Aura whose host is NOT needed to pay it goes first, so the host it grows pays the next Aura | today's (plan order; enablers first; enablers cheapest first) | condition: the line holds 2+ land Auras on different untapped hosts and the ideal fails -> (1) the land Auras in REVERSE plan order; (2) for 3+, each Aura moved to the front once (n orders, not n!) | Sprawl+Sprawl+WG@Forest 7.7%; Sprawl+WG+WG@Breeding Pool 9.0%; Overgrowth pair@BP 1.4%, @BP/Forest 2.3%; Sprawl+Sprawl@Forest 0.6% | Sea gi 71 seed 30900071 T2 apco [Sprawl, WG, WG @Forest]; Sea gi 13 T3 gate [Overgrowth@BP, Overgrowth@Forest] |
| **B. An ETB land-untapper (Cloud of Faeries, Peregrine Drake) with a land Aura** | ~430 | EDF | the untapper FIRST, then the Aura (Cloud > Trace 81 of 106; Drake > Trace all 29 / 24): the untapper re-opens the lands that paid it, and they pay the Aura | the untapper before the land Auras when the Aura's host is among the lands it can untap | condition: the ideal fails and the line holds an untapper + a land Aura -> the Aura first, then the untapper (it untaps the now-bigger host) | Cloud+Trace@Yavimaya 5.9%, @Brushland 4.9%, @Brushland(T) 7.5%, @Yavimaya(T) 12.0%; Cloud+Trace+Trace@Aether Hub 15.0%; Drake+Trace 2.9-3.2% | EDF gi 15 seed 30900015 T3 gate [Trace@Yavimaya, Eldrazi Displacer, Cloud] pays Cloud > Displacer > Trace |
| **C. A land Aura on a TAPPED host with one on an untapped host** | 50 (+ the T-host rows of B) | AA | the untapped host's Aura first (50 of 50) | Auras on untapped hosts before Auras on tapped hosts (a tapped host's bonus is reachable only through an untap) | none needed (no counter-example seen) | Sprawl@Forest(T)+Sprawl@Forest(U) 0.24% | AA gi 13 seed 30900013 T3 gate [Sprawl@Forest(T), Stroke of Genius, Sprawl@Forest(U)] |
| **D. A life-gain spell with land Auras feeding the Accomplished Alchemist** | 63 (Feed the Clan / Nourish + Sprawl, + Stroke of Genius) | AA | the Auras first, then the life gain, then the X spell | today's rule already hoists the Auras when they are enablers; the case is the plan putting the life gain first | condition: the ideal fails and the line holds a life gain + a life-scaled dork -> the life gain moved after the land Auras and before the first spell it funds | (in the Sprawl signatures above) | AA gi 13 seed 30900013 T3 sps [Feed the Clan, Sprawl@Forest(T), Sprawl@Forest(U)] |
| **E. A rock (Sol Ring) with land Auras** | 27 (+ 26 on Overgrowth/Sol Ring/Sprawl) | Sea | the Aura first, then Sol Ring (its {1} from the grown host's extra unit) | today's | condition: the ideal fails and the line holds a rock + a land Aura -> the Aura before the rock | Overgrowth+Sol Ring+Sprawl@BP 19.9% | Sea gi 26 seed 30900026 T3 gate [Sol Ring, Sprawl@BP, WG@BP] |

Not grouped: 232 cases whose two Auras print identically (two Overgrowths on two Breeding Pools, say) -- the host's
identity matters (one already carries an Aura); the next print should add the host's existing Auras. Group A's
fallback covers them (a 2-Aura reverse). All five proposals add at most n orders (n = the line's land Auras), each
tried only after the ideal fails, so the expected cost is the firing rate times n flows on those signatures alone.

**The funnel** (augment direct-only, `s7e` = 50 games per deck, `mtg-g11`; both sites summed; "today's refusals" = asks,
since A is asked only at a mana refusal of today's chain):

| deck | asks (today's refusals) | refused by the scalar prefilter | answered by the memo (fast probe + solver memo) | reach the full route | refused by the order-free bound | survive the bound | A pays, direct (plan order / rule reorder) | refused after the direct route | A pays incl. memo | A's CPU s |
|---|---|---|---|---|---|---|---|---|---|---|
| Sea Creatures | 1,748,351 | 1,082,943 (62%) | 434,399 | 231,009 | 165,476 | 65,533 | 5,560 / 5,838 | 54,135 | 32,722 | 6.23 |
| Jumbo Cactuar | 454,340 | 311,416 (69%) | 129,424 | 13,500 | 9,981 | 3,519 | 60 / 63 | 3,396 | 361 | 0.53 |
| Elves | 18,295 | 10,593 (58%) | 2,833 | 4,869 | 3,399 | 1,470 | 39 / 5 | 1,426 | 88 | 0.10 |
| NivMizzetCombo | 108,678 | 58,440 (54%) | 37,882 | 12,356 | 3,665 | 8,691 | 1,899 / 39 | 6,753 | 5,385 | 1.48 |
| Eldrazi Displacer Flicker | 1,135,382 | 478,514 (42%) | 419,359 | 237,509 | 189,626 | 47,883 | 1,019 / 2,025 | 44,839 | 6,096 | 7.15 |
| Accomplished Alchemist | 1,400,922 | 837,936 (60%) | 282,111 | 280,875 | 163,004 | 117,871 | 1,666 / 10,603 | 105,602 | 17,125 | 7.12 |

**How many A's pays the engine's payer realises** (`t1s7`, `--audit`, 20 games, augd: every admitted line re-applied by
the engine's own payer on an isolated copy; gate / consider): Sea 2,464 of 2,854 / 9,057 of 9,374 (86% / 97%); Jumbo
23 of 47 / 120 of 120; Elves 0 of 1 / 83 of 83; Niv 271 of 335 / 2,225 of 2,351; EDF 909 of 1,408 / 1,119 of 1,149;
AA 2,761 of 2,984 / 2,379 of 2,510. Of the dropped ones A's certificate replays for Sea all, Niv 175 of 190, EDF 468 of
529, AA 316 of 354 (the engine's payer is what fails: Stage 2 would realise them), Jumbo 6 of 24. The waste is 0.05-0.2%
of asks. On these 20 games augd played differently from off in 1 game (EDF), with no win turn changed.

## 10. Session 9: final-plan certificates and surviving admission gaps (2026-12-10)

The prototype remains an **augment**: today's mana checks admit first and A may add a line after a mana refusal.
The per-cast fallback payer from session 8 was removed after its forced audit recovered zero lines. The proposed
plan-level payer is behind default-off `MTG_MANA_PLAN_CERT`, arm `augpc`; the gate is still `augd`. A-marked plans
are re-queried at apply time, and their whole-line script is used only after `CheckCertificate` replays every action
on a copy. The search's `ApplyPlanDirect` and the committed executor both install the same script. Breakpoints and
post-combat deferrals are excluded from this first slice. An undecided pre-combat land drop is projected on the
query board; without that, EDF's final-plan A asks lacked a land the gate and the engine both credited.

| focused case | old-binary augment oracle | current augment oracle | finding |
|---|---:|---:|---|
| Mirrorwing seed 30024000, T2 Gold Rush → Mystic | `ENUM-GAP=3` | `APPLY-DROP=6` | A now models Gold Rush's guaranteed Treasure. All 12 marked final-plan certificate asks in this game passed replay; the oracle independently exercises the old payer. |
| Elves seed 30000005, T2 Crossroads → hasted Llanowar → Priest | `ENUM-GAP=2` | `APPLY-DROP-ORDER=2`, `PHANTOM=7` | A pays the line with a fixed haste-grant order after the gate sees the projected land and the scalar odometer admits the candidate set. |

The first ten Mirrorwing games from the same c8 seed block give a broader focused check. The old augment binary
recorded 18 `ENUM-GAP`, 1 `APPLY-DROP-ORDER` and 6 `ORACLE-GAP`; the current binary recorded 0 `ENUM-GAP`,
83 `APPLY-DROP`, 4 `APPLY-DROP-ORDER` and the same 6 `ORACLE-GAP`. These are oracle reports, not independent
games won: the new Treasure model gets the missing subsets onto the menu, while the old payer often drops an
action. In a paired ordinary-play replay of those ten seeds, `augd` and `augpc` had identical final states and win
turns before the safe-hook fix. Only nine marked final plans reached the certificate helper, seven passed strict
replay, and none was an old-payer drop; this sample did not demonstrate a selected-game payment rescue.

On the first ten Elves seeds, `ENUM-GAP` fell from 9 with the old augment binary to 2 with the haste-chain change.
The ordinary-play final state and win turn were identical old versus current on all ten seeds, and `augd` versus
`augpc` was also identical. The current oracle reported more other issues on some newly enumerated boards, including
`APPLY-DROP-ORDER` 25 → 32; the different menu changes which outcomes the oracle compares, so those reports need
per-board classification before treating them as a quality regression. Two marked final-plan certificate asks were
payable in A, but neither replayed. On seed 30000005 the copied start board had already used its land drop
(`drops=1`), while the final-plan query modeled another Forest (`land=Forest slot=0`); the real replay left the two
existing Forests tapped and correctly refused A's virtual third Forest. This is an impossible final-plan land
projection, separate from EDF's deterministic untap mismatch.

The corrected script converts each derived entry's `step N` label to its pinned mana bill and performs a second
preflight through the **same safe hook** used by search apply and the executor. On Mirrorwing seed 30024000, the
oracle's six `APPLY-DROP` reports disappear with `augpc` (`pc=6` old-payer drops, six safe-replay rescues). Across
the ten Mirrorwing seeds, `APPLY-DROP` falls from 83 `augd` to 56 `augpc`; the corrected audit records 46 marked
old-payer drops and 27 safe-replay rescues, with 34 of 53 final-plan asks passing both checks. Four A-payable
certificates fail one of the two replays, so the certificate remains a proposal until checked. The other oracle
classes in the ten-game comparison are stable (`ENUM-GAP=0`, `APPLY-DROP-ORDER=4`, `ORACLE-GAP=6`). These are
oracle-sampled candidate plans, not a measured selected-game quality gain.

The 96-game, six-deck lever-off identity check is byte-identical to the previous binary after stripping timing.
`chk2` found `kcx=0` and `pfu=0`, but `domx=5`: the proposed subset-dominance shortcut was unsound and has been
deleted. The narrowed binary's full unit suite passed: 4,765 cases and 3,852,152 assertions. Windows CI remains
pending at this checkpoint.

The corrected eight-game-per-deck `pc8labels` run measures **marked plans applied during search**, not all
oracle-sampled missing lines. `old drop` means the same final plan dropped an action with the old payer on a copy;
`rescued` means A's certificate passed both its strict replay and a preflight of the live safe payment hook from
the original board. This is a bounded estimate of the marked-plan path's actual yield. The earlier `pc8audit`
count of 42 was only a strict-replay candidate count because the old safe hook abandoned its `step N` labels.

| deck | final-plan A asks | payable | full replay passed | old payer dropped | certificate rescued |
|---|---:|---:|---:|---:|---:|
| Sea Creatures | 1,315 | 1,275 | 1,255 | 65 | 25 |
| Jumbo Cactuar | 103 | 28 | 28 | 74 | 0 |
| Elves | 33 | 18 | 16 | 15 | 0 |
| NivMizzetCombo | 122 | 79 | 60 | 49 | 5 |
| Eldrazi Displacer Flicker | 226 | 196 | 166 | 40 | 12 |
| Accomplished Alchemist | 6 | 6 | 6 | 0 | 0 |
| **Total** | **1,805** | **1,602** | **1,531** | **243** | **42** |

The corrected paired run had identical final state and win turn for `augd` versus `augpc` on all 48 games, even
though the search applied some candidate plans with the certificate. Eight games are too few for a quality
conclusion; the 500-game-per-deck rerun below measures selected-play quality. Under the concurrent c8 sweep,
summed game CPU for `augpc` versus `augd` was Sea +5.5%, EDF +0.1%,
Jumbo −9.3%, Niv −1.1%, Elves −2.4% and AA −0.1%. These small samples and contended runs are noisy; a larger
held-out pooled A/B remains required. Off versus augment had no slower win in the earlier 48-game sample.

The corrected certificate helper's own timer was 308 ms over 13.7 s of Sea game thread CPU (2.3%), 116 ms over
28.6 s EDF (0.4%), and at most 17 ms on the other four decks. It uses a wall timer around each ask, so contention
can inflate these shares; it also excludes any change in search work caused by using the new payment.

The old-binary `c8` ledger sweep was checkpointed after 19,292 off and 19,288 augment games of 30,282 planned per
arm, across 69 decks. The 20-worker batch stayed alive, but an Accomplished Alchemist job alone used about two CPU
hours; its original 6,000-core-second-per-deck sizing estimate was far too low. Completed jobs and their oracle
output are preserved, and `conv.py resume c8` can finish the rest. These are **partial, old-binary** class counts;
they do not include this section's Treasure, haste, or certificate fixes:

| issue class | off | augment direct-only |
|---|---:|---:|
| `ENUM-GAP` | 1,273 | 1,280 |
| `APPLY-DROP` | 1,140 | 1,447 |
| `UNMODELED` | 1,156 | 1,009 |
| `CAPPED-DECISION` | 22,954 | 24,300 |

The old augment does not measurably reduce admission gaps in this partial sweep. Its largest repeated `ENUM-GAP`
signatures include Gold Rush chains (now fixed in the focused current-binary sample), Jumbo Finale tutor lines,
and Goblins sacrifice lines. The class totals are not independent games or a clean-deck result; one oracle game can
report many candidate lines.

The first current-binary held-out play A/B, `ip500s9`, completed 500 paired games per deck and arm (off, direct
augment, direct augment plus certificates; 9,000 games). It used the **broad** pre-combat land projection at the
augment gate. Sea improved by 0.002 average turns, Niv by 0.006, and Jumbo, Elves and EDF were even against off.
AA slowed by 0.004 average turns: seeds 950077 and 950158 each won one turn later, with no faster AA game. The
certificate arm had the same win turns as direct augment on every deck; only EDF and Niv changed a few final states.
Relative to off, the broad-projection augment CPU was Sea +17.4%, Jumbo +25.8%, Elves -4.6%, Niv +0.7%, EDF
+19.4% and AA +48.9%; certificate CPU was +22.1%, +27.7%, -5.7%, +1.5%, +20.6% and +75.9% respectively. The
AA certificate helper itself used only 2.4 s for 23,847 asks across its 500 games, so the larger AA arm CPU
separation needs a quieter paired measurement before attribution. The narrowed rerun below is the preferred CPU
comparison.

AA seed 950158 isolates a new quality loss. Off and the prior augment binary play a Forest, two Utopia Sprawls and
Living Wish on turn 2, then win on turn 4. Broad-projection augment casts just one Sprawl, holds the Forest, and
wins on turn 5. Its gate admissions rose from 526 on the prior binary to 3,463. This is an extra-search/menu
effect, not a payment failure. The gate's land projection is now limited to candidate sets containing a haste
grant and a mana creature it can haste, the family where Elves' measured missing line required it. A new build
restored AA seed 950158's turn-4 win. Elves seed 30000005 still has no `ENUM-GAP` (two
`APPLY-DROP-ORDER`), and the first ten Mirrorwing oracle games still have no `ENUM-GAP` (83 `APPLY-DROP` under
augment alone).

The narrowed `ip500s9n` rerun completed another 9,000 held-out games (same 500 seeds per deck and arm, 16 workers;
the old oracle sweep was paused). Here, the quality entry is the arm's paired change in win turn against off;
an unwon game is scored as `max_turns+1` in the batch average. CPU is summed per-game thread CPU, against off in
this same run:

| deck | direct augment: paired turn change / slower-faster / CPU | + certificate: paired turn change / slower-faster / CPU |
|---|---:|---:|
| Sea Creatures | -0.002 / 0-1 / +21.8% | -0.002 / 0-1 / +26.5% |
| Jumbo Cactuar | 0.000 / 0-0 / +10.9% | 0.000 / 0-0 / +14.0% |
| Elves | 0.000 / 0-0 / +9.7% | 0.000 / 0-0 / +7.3% |
| NivMizzetCombo | -0.004 / 2-4 / +4.6% | -0.004 / 2-4 / +4.7% |
| Eldrazi Displacer Flicker | -0.006 / 0-3, one extra win / +8.9% | -0.006 / 0-3, one extra win / +10.9% |
| Accomplished Alchemist | +0.002 / 1-0 / +14.0% | +0.002 / 1-0 / +15.3% |

The in-play report previously excluded unwon games from its averages and paired deltas. It now scores them as
`max_turns+1`, matching BatchRunner, and the report was regenerated from the existing run without rerunning games.
This corrects EDF's paired change from -0.004 to -0.006; the other five deltas are unchanged. The 18 recomputed
arm averages match the batch's loss-penalized aggregates.

The certificate arm has the same win turn as direct augment in all 3,000 paired games; only one Niv and one EDF
game differ in final-state fingerprint. It is therefore a demonstrated payment capability on sampled candidate
plans, with no selected-game win-turn gain yet. AA remains the sole deck whose average is worse than off. Its one
slower seed, 950077, matches the older prototype: both arms take the same actions through turn 4, then off uses
the winning Combo Off route on turn 5 while augment takes a setup line and wins on turn 6. Augment makes 2,495
payable gate admissions and reports 325 budget binds in that game, versus six binds with off. Replaying just this
game at a 40 ms or 80 ms search budget, from its usual 20 ms, restores a turn-5 win. This identifies **search
budget displacement** by the added menu as a quality blocker. A general baseline-first priority or separate
budget for A-only plans needs design and a pooled A/B; increasing AA's budget globally is only a diagnostic, not
a shipped fix. Prototype A is not ready for adoption under the user's quality and CPU targets: direct augment
still slows one held-out AA game and costs +4.6% to +21.8% CPU across these decks, while adding the bounded
certificate path costs up to another 4.7 percentage points. A baseline-first search priority, or a similarly
bounded way to admit A-only lines without displacing today's plans, is the next design experiment; measure it
against the same paired seeds before considering adoption.

**Remaining payment work in the broad-projection audit.** The marked-plan path left 201 of 243 old-payer drops in
that earlier sample; §11 repeats the audit on the narrowed source. EDF's 30 failing
certificates tried to retap a land that the engine's deterministic Cloud of Faeries untap had left tapped; A's
untap-select choice is more permissive than the real untap. Jumbo's old drops mostly have no A-payable final query,
and Elves has A-payable plans whose certificates do not rescue its dropped ones. The second path, a plan today's
checks admitted but whose payer drops, requires a trial apply and rollback to the original board; it is not yet
implemented. The full `c8` convergence tally is still running on the previous binary, so no clean-deck claim is
made here.

**Remaining admission groups in completed old-sweep samples.** Mirrorwing Treasure and Elves haste are the two
contained fixes above. Goblins' surviving examples use Skirk Prospector to eat board and plan-made Goblins for mana;
A does not yet model that sacrifice-fodder route. A focused replay of seed 30145054, T2 main 2, reproduced two
`ENUM-GAP` lines. `MTG_DBG_MULTI=2` shows the Lightning Bolt + Stingscourger + Twinshot Sniper subset reaches the
mana gate and is rejected there. The augment scalar bound refuses it before a full A solve; forcing the full solve
with `MTG_AUGMENT_PREFILTER_CHECK=1` still returns `Unpayable`. The oracle's paying script sacrifices Muxus,
Piledriver, the freshly cast Stingscourger, Lackey, and Prospector itself. This is a missing resource effect in A,
not evidence that the scalar bound disagrees with A. A contained fix would model each eligible creature as a
one-shot source available only while an outlet is live, then replay-check the exact victims and the outlet's own
last sacrifice. Some Jumbo Finale lines fund a later cast with a creature Finale
finds, and some Cyclone draw/dig lines use resources revealed during the line. Those cases need a visibility and
oracle-class audit before changing A: a gate must not price a card unknown when it chooses the subset. The user's
ordering rulings A–E have not been encoded; case B's fallback requires examples to be shown first.

An AA sample exposes another admission boundary. Seed 30005001, T4, has a payable oracle line with two Arbor Elves,
Nourish, Feed the Clan and Stroke of Genius: it casts a cheap Elf first, gains life with Nourish, then uses the
now-scaled Accomplished Alchemist to fund the rest. In the ordinary augment run, the scalar odometer's bound was
only 5–6 mana at that decision and emitted no subset containing both life-gain spells and Stroke; A received four
gate asks, all refused by its prefilter. This needs a narrow bound that credits a live life-scaled source's possible
growth, plus a fixed order that keeps enough green to cast the first life-gain spell. It is not yet shown that A can
pay the full line once emitted, so this is a candidate for a measured focused fix rather than a claimed recovery.

**Extra search and rework for review.** The new conditional scalar-bound bail causes the old enumerator to emit more
subsets only when augment is active and the candidate set contains a haste grant and a mana creature it can affect.
A then judges each emitted subset. This is an explicit search expansion, not an exact cost-only change; the Elves
one-game gate asks rose from 1,897 to 2,184 with the narrow condition. The plan-level certificate re-query adds
solver work at applied marked plans but no menu enumeration. The unsound dominance cut was removed rather than
retuned. The new Gold Rush and haste fixes did not rework a previously accepted A mechanic; the rework share in
the per-case table remains 0 to date. A larger quality/CPU run and the full convergence classes decide whether this
direction remains economical enough to pursue. No adoption or ground-truth change is proposed yet.

## 11. Cast ETB untap targets in the payment witness (in progress)

The narrowed pre-change binary (`s8/mtg-i0`, source 134363e35) was re-audited on eight held-out games per deck,
seeds 950000–950007, using `mana_inplay.py --arms augd,augpc --audit` (`pc8untap-old`, 96 games). This corrects
the scope of the residual-payment estimate: the broad land projection had emitted many plans with no payable
final query. On the narrowed source, the certificate asks and recovery are:

| deck | final-plan asks | A payable | both replays pass | old payer drops | certificate rescues |
|---|---:|---:|---:|---:|---:|
| Sea Creatures | 1,275 | 1,275 | 1,255 | 25 | 25 |
| Jumbo Cactuar | 16 | 16 | 16 | 0 | 0 |
| Elves | 16 | 16 | 14 | 0 | 0 |
| NivMizzetCombo | 78 | 78 | 59 | 6 | 5 |
| Eldrazi Displacer Flicker | 200 | 192 | 162 | 18 | 12 |
| Accomplished Alchemist | 5 | 5 | 5 | 0 | 0 |
| **Total** | **1,590** | **1,582** | **1,511** | **49** | **42** |

All 48 paired ordinary games match in final state and win turn between augd and augpc. EDF contributes six of
the seven remaining marked old-payer drops and has the same 30 certificate replay failures seen earlier. A's
certificate picks an untap set but did not carry that choice to the engine; the engine's yield order can return
different lands. The proposed R11 slice carries those already selected physical targets through a validated
`untap-lands` script entry, shared by search and executor. It adds no solver choice or cast-order search. It is
implemented and the new-source audit (`pc8untap-new`) improves EDF's replays from 162/192 to 186/192. Other decks'
certificate counts are unchanged, and all 96 individual game final states and win turns match their old-binary
counterparts (both augd and augpc). Within the new run the 48 augd/augpc pairs also match. The focused EDF seed
950006 improves 160/184 to 184/184 while keeping its turn-4 win. **Rescued drops remain 42/49**: the additional
passing certificates occur on plans the old payer already executes, so they demonstrate a more faithful witness
without another sampled old-payer rescue. The current-source full unit suite passes 4,766 cases / 3,852,174
assertions (`s8/test_all26.log`); the 24 mana-solver cases account for 609 assertions, including strict/safe replay
and rejection of missing ids, duplicate targets, and wrong effect limits. The 96-game default-off identity check
also matches the earlier binary after stripping timing. Scope and current
build checkpoint are in `mana-plan-certificate-scope.md`. Repeated activation untaps remain open.

The six remaining EDF failures all occur on seed 950003, T6, with `[Conservatory, Clue Token]`. A's query prices
the investigator's {4} and the explicitly named Clue's {2}. Actual investigate resolution also tries the user's
implicit fused Clue crack for another {2}, before reaching the named activation. That extra payment is absent
from the certificate and causes `script-short`. The certificate must represent the execution's composite effect
and preserve the fused-Clue policy; merely changing a repeat count would misdiagnose it. This is the next EDF
payment group, separate from R11.

The pooled held-out `ip500untap` run completed 6,000 games (500 x six decks x off/augpc, 32 workers, 18 GB RSS
cap while the old oracle was paused). All 3,000 off results and all 3,000 augpc results match the respective
pre-change `ip500s9n` game win turns **and final-state fingerprints**. The current paired quality and CPU are:

| deck | paired turns vs off | slower / faster | augpc CPU vs off |
|---|---:|---:|---:|
| Sea Creatures | -0.002 | 0 / 1 | +27.0% |
| Jumbo Cactuar | 0.000 | 0 / 0 | +15.7% |
| Elves | 0.000 | 0 / 0 | +10.1% |
| NivMizzetCombo | -0.004 | 2 / 4 | +2.6% |
| Eldrazi Displacer Flicker | -0.006 | 0 / 3, one extra win | +11.4% |
| Accomplished Alchemist | +0.002 | 1 / 0 | +19.5% |

CPU compares both arms inside this pool; it is the cost of augment plus certificates, not an isolated estimate
for the new untap entry. The full unit suite ran alongside in the small lane. The old and new pools used different
worker counts, so their absolute CPU totals are not a before/after cost measurement. AA seed 950077 is the same
existing budget-displacement slowdown; this change introduces no new slower game in the paired sample. The
prototype remains unadopted.

| isolated fix | candidate cases gained | previously passing cases broken | measured play change | shared rework |
|---|---:|---:|---|---|
| R11 cast ETB untap witness (`pc8untap-old` → `pc8untap-new`) | EDF 24 certificate failures → passing replays | 0 in six-deck audit | 0/96 audit games and 0/6,000 held-out arm results | New execution callback in the common land-untap resolver; existing source models unchanged. Activation untaps remain open. |

The one unrescued Niv drop in the narrowed eight-game audit is seed 950004, T5. Its certificate tries to tap a
newly cast Izzet Signet by a hand id that is absent after the plan's preceding sacrifices/casts. `HandNumber`
interprets `Action::hand_index` on the initial query hand, although an action can carry an index after earlier
steps. Trace: `s8/niv_four_trace26.err`, two-Signet line and the marked four-action Servant variant. This is a
source-identity binding candidate; it is not yet fixed or counted as recovered. The same replay exposes a second,
distinct safe-hook mismatch: the certificate labels a Generator Servant cast `{1}{R}`, but the engine has already
taken its haste-tagged {C} and asks the payer only for `{R}`. Strict replay passes that plan while safe replay
rejects its label. Any label correction must account for the engine's pre-payment take, without changing the
actual tap/spend model. These give concrete next payment tasks rather than another untap-policy change.

## 12. Haste payment labels and binding newly cast sources (2026-12-10)

The two Niv failures at the end of §11 are now fixed separately. `474ec4609` carries the payer's actual bill after
the existing pre-payment haste-{C} take. The original full cost remains the flow's demand; its tap and stash
attribution is unchanged. A native script preserves the adjusted label through the final-plan helper. The new
safe-hook regression casts Generator Servant with one tagged {C} and a Mountain, verifies the `{R}` payer bill,
complete script consumption, and haste on the resulting creature.

`d0d5166fa` binds new mana sources through the declared hand in realised order. Both engine cast worlds select by
name and prefer the earliest-expiring staged copy, while the old `HandNumber` trusted an enumeration hand_index
on the initial hand. A three-Signet line could consequently try to tap a copy not cast yet. The new binding
consumes the copy selected by the cast rule at each step. The memo's per-candidate fragment includes all
same-named source copies' physical ids, staged flags and expiries; the fast augment probe constructs the same
fragment. Tests cover repeated copies, staging priority, safe replay, and a later id changing without a cache
clear. This is declared-hand binding, not a simulation of arbitrary draws, tutoring or discard costs; both
certificate replays still guard execution.

Isolated eight-game six-deck audits use the same seeds 950000–950007 and frozen binaries. All 96 ordinary game
final states and win turns agree across the three stages. The combined audit enables key/prefilter checks;
both are zero. Deckwise passing-certificate counts outside Niv are unchanged.

| fix / audit | Niv certificate replays | Niv old-payer rescues | total old-payer rescues | new regression checks |
|---|---:|---:|---:|---|
| R11 baseline, `pc8untap-new` | 59/78 | 5/6 | 42/49 | §11 |
| haste label only, `pc8bill-only` | 74/78 | 5/6 | 42/49 | 25 solver cases / 622 assertions; 96-game off identity |
| + cast binding, `pc8bind-new` | 78/78 | 6/6 | 43/49 | 26 solver cases / 664 assertions; key=0, prefilter=0 |

These are net candidate-certificate gains, not games won. The Niv seed-950004 failure reproduces in isolation:
22/24 → 23/24 → 24/24 certificates, with the final change rescuing its one marked payer drop. No deck's passing
count declines. The aggregate audit does not store a per-query alignment, so it cannot independently enumerate
every previously passing certificate; the full game comparison below checks the play consequence. Neither fix
adds a solver choice point, cast-order search, or a plan option. The identity correction touches the shared
new-source binding and key, without reworking a deck's mana-effect model.

The full current-source unit suite passes **4,768 cases / 3,852,229 assertions** (`s8/test_all28.log`), and the
96-game lever-off output matches the previous binary after removing timing (`ident_bind28.out`). The final
`ip500bind` comparison contains all 9,000 expected records (500 x six decks x off/augd/augpc). Every win turn and
final-state fingerprint matches its pre-change `ip500s9n` counterpart in all three arms. There is no new slower
game; AA's existing seed-950077 budget-displacement slowdown remains.

| deck | direct augment CPU vs off | + certificate CPU vs off | paired turns vs off (both arms) |
|---|---:|---:|---:|
| Sea Creatures | +26.5% | +31.1% | -0.002 |
| Jumbo Cactuar | +14.6% | +20.2% | 0.000 |
| Elves | +5.9% | +4.6% | 0.000 |
| NivMizzetCombo | +9.4% | +12.0% | -0.004 |
| Eldrazi Displacer Flicker | +8.3% | +8.2% | -0.006, one extra win |
| Accomplished Alchemist | +14.6% | +20.6% | +0.002 |

This is total arm cost against off within each deck's cohort, not an isolated cost attribution for the new
binding/key code. The pool used 32 workers. Its first attempt hit a 16 GB RSS cap after 13/18 jobs; the original
Python harness printed rc=137 but incorrectly exited zero and generated a partial report. That report was
invalidated. `3bb3ef732` propagates child failure and refuses reports without every expected game and completed
job. Its `--resume` preserves attempts and reruns every arm of any incomplete deck. The retry used the unchanged
binary at 40 GB and reran all six Niv/Sea jobs (3,000 games), so each deck's arms share a batch. Only completed
jobs from their own attempt contribute. The retry engine returned zero, and the final report contains exactly
9,000 records. Failure propagation was also checked with `/bin/false` (parent exit 1), incomplete historical
output is rejected (exit 1), and a complete historical report still succeeds.

The remaining six marked drops in this audit are EDF's fused-investigate cases from §11. Unmarked old-payer
drops, repeated activation untaps, unsupported admission effects and the agreed ordering ideals remain work.
The old `c8` sweep was deliberately stopped by the coordinator (updated original handoff, `d3331d05b`): its tail
was projected at another 12 hours. Do not resume that obsolete binary. The next convergence census must use
current source and smaller per-deck samples on the oracle-heavy decks, with its coverage stated explicitly.
Reference safety passed all 145 checkouts/worktrees (`references_safe28.log`). The prototype remains default-off
and unadopted; no ground truth or ledger was changed.

## 13. Fresh opening-turn census across all 69 decks

Following the coordinator's smaller-sample direction, `c11-t2` used the frozen current binary `s8/mtg-i3`
(source d0d5166fa) on all 69 ledger decks: 621 games per arm, off versus augd, auditing **turn 2 only**. AA,
EDF, Niv, Snow, Storage Lands and Landfall Elementals were capped at two games each, other decks at ten;
the existing cost-based sizing reduced some further. A second pool, `c11-t2-pc`, ran the certificate-enabled
arm on the identical 621 seed/game-index pairings. Both pools used 32 workers under the heavy lock and a
40 GB RSS cap. All 1,863 games and 291 jobs finished, both engine return codes were zero, and every per-deck
count matches its manifest. Scope and exact inputs are in `mana-current-convergence-scope.md` and the committed
`logs/mana-proto-a/conv11/` artifacts. These ledger-seed samples are separate from the held-out quality A/B.

| turn-2 issue reports | off | direct augment | + certificates |
|---|---:|---:|---:|
| ENUM-GAP | 11 | 1 | 1 |
| APPLY-DROP | 0 | 41 | 28 |
| APPLY-DROP-ORDER | 0 | 2 | 2 |
| ORACLE-GAP | 2 | 2 | 2 |
| UNMODELED | 20 | 20 | 20 |
| CAPPED / CAPPED-DECISION | 0 | 0 | 0 |

The Treasure and haste changes remove ten observed admission-gap reports. Admitted lines can then expose
multiple payment outcomes, so class totals are not independent games or a one-to-one conversion of missing
lines. The certificate arm has 13 fewer sampled payer-drop reports than augment alone; this is not 13 games won.
No issue was observed in the sampled turn-2 decisions on 64 decks in each arm. There is **no full-game
clean-deck claim**, and no ledger change: later-turn coverage remains required.

The residual signatures make the next work concrete:

- **Mirrorwing (28 payer drops):** 14 `land=Gruul Turf + Ancestral Anger + Gold Rush`, 14 with no declared land.
  Every remaining drop in this opening sample includes the cantrip. The current certificate path excludes
  breakpoint plans; investigate a checked payment segment ending at the draw before attempting its continuation.
  The sample does not establish that all 28 will certify once that exclusion is addressed.
- **Elves (two ordering reports):** Crossroads + fresh Llanowar + Priest, with or without Brigade, on seed
  30000005. The fixed haste-grant order is payable; executing the permitted ideal consistently remains work.
- **Cyclone (one admission gap):** seed 30010004 T2, `no land + Ponder + dig:Curator of Mysteries`. The paying
  script uses Steam Vents #45 then #46, although only #45 is on the initial board. The hand contains Scalding
  Tarn and Islands, so inspect the undecided drop/fetch before inferring a resource revealed by Ponder.
  DigDraw is also explicitly unsupported in A's Special-step dispatch. Trace both query construction and land
  projection before adding a cycling bill or crediting unseen resources.
- **Anti-Lifegain (two oracle coverage gaps):** Grove of the Burnwillows with Invigorate or Tainted Remedy.
  These need an oracle-coverage audit before attributing them to A.
- **EDF (20 unmodeled reports):** the oracle explicitly reports an engine tap-ahead before an untap effect
  that it does not drive, on Aether Hub / Living Wish / Fertile Ground / Cloud lines. Keep that coverage
  limitation distinct from the corrected certificate untap targets.

The census is a bounded first stage. Composite effects, payment segments, repeated activations, the remaining
later-turn admission groups, and AA's quality regression remain necessary parts of the original full-gamut goal.

## 14. Whole-apply certificates for draw plans (Session 12)

Source `0a039ac95` removes the blanket draw-breakpoint exclusion in both search apply and the committed executor.
No resource-model, cost, order-search, or global-budget change is needed for this slice. A plan still needs
the full strict certificate replay and the SAFE preflight of its actual order from the original board.
An explicit continuation remains Unmodeled; any extra payment exhausts the strict script and rejects it.
This is a verified whole apply, not a prefix script allowed to run through arbitrary new continuations.

The measured Mirrorwing example is Gold Rush creating the Treasure that pays Ancestral Anger. In seed 30024008
/ gi24008, the old guard skips those draw plans. Removing it changes turn-2 APPLY-DROP reports from 28 to 0:
four additional marked applies pass the certificate (passes and rescues 8 -> 12), while 24 other reports become
DROP-COVERED by a menu entry with the same actions and at least the resources. **This does not mean all 28 plans
were individually certified.** The game still wins T3 with the same final state.

The same-input followup `c12-t2-pc` completed 97 jobs / 621 games, driver rc=0 and engine rc=0. Every deck's
played count matches the manifest. Inputs, binary/source identity, class totals and signatures are in
`logs/mana-proto-a/conv12/`, compared with the previous `conv11` certificate arm:

| issue class | previous augpc | draw certificates |
|---|---:|---:|
| ENUM-GAP | 1 | 1 |
| APPLY-DROP | 28 | 0 |
| APPLY-DROP-ORDER | 2 | 2 |
| ORACLE-GAP | 2 | 2 |
| UNMODELED | 20 | 20 |
| CAPPED / CAPPED-DECISION | 0 / 0 | 0 / 0 |

65/69 decks have no observed issue in this **turn-2-only, small sample**, up from 64. It is not a full-game
clean result, a ledger update, or completion of the redesign. The four surviving opening groups remain Elves
ordering, Cyclone dig/land admission, Anti-Lifegain oracle coverage and EDF oracle tap-ahead coverage.

### Quality and cost

The full suite passes **4,769 cases / 3,852,245 assertions** (`s8/test_all29.log`). New tests accept the explicitly
funded Gold Rush -> Anger order, reject the reverse generic plan through SAFE replay, and reject an explicit
continuation. Default-off play is identical on 96 games (`s8/ident_draw29.out`). Frozen engine `s8/mtg-i4`:
src tree `effe053414cc5b9c58a71496d72f97824f5d4251`, SHA256
`d8ef0a3adb2a2580ff324f4766a004c198436b9947c02ea987958f4df7718a20`.

The current six-deck held-out comparison `ip500draw29` completed all 9,000 games (500 x six x off/augd/augpc),
32 workers, 40 GB RSS cap. Against i3 / `ip500bind`, every individual game's win turn is unchanged. Only Niv
augpc gi950351 changes its final-state fingerprint, still T4. AA's existing gi950077 slowdown is unchanged.
Total arm CPU overhead in this pool, not isolated attribution to this guard change:

| deck | augd vs off | augpc vs off | paired average delta, both arms |
|---|---:|---:|---:|
| Sea Creatures | +22.0% | +28.7% | -0.002 |
| Jumbo Cactuar | +17.0% | +20.1% | 0.000 |
| Elves | +8.3% | +11.4% | 0.000 |
| NivMizzetCombo | +2.8% | +4.8% | -0.004 |
| EDF | +7.5% | +8.7% | -0.006 |
| Accomplished Alchemist | +10.9% | +18.2% | +0.002 |

Mirrorwing was added as an opt-in deck in the existing in-play harness; the default six-deck corpus is unchanged.
Its separate 1,500-game old/new pools are `ip500mirror-pre29` and `ip500mirror-draw29`. All 500 off and all 500
augd results are identical between binaries. Augpc changes two fingerprints and delays **gi950363 T6 -> T7**;
its average becomes 4.176 versus off/augd 4.174, with 499/500 wins in every arm. The new pool's CPU versus off is
augd +5.4%, augpc -7.4%; that does not establish a causal CPU saving (the old pool's ratios were -3.1%/-11.3%).

The slower game recovers to T6 at profile depth 6 / 40 ms and explicit depth 8 / unlimited budget, on both
binaries (`s8/mirror_budget29-{old,new}.{out,err}`, each six-game batch rc=0). At depth 8 both arms/binaries have
the same digest. This demonstrates a budget-sensitive regression, not acceptable per-deck neutrality. A bounded
temporary trace found no live root-budget charge during certificate verification on this replay; the trace was
removed. It does not justify changing general observer accounting or raising the shipped budget.

| fix | development / rework | recovery evidence | quality limit |
|---|---|---|---|
| Whole-apply draw certificate | remove two execution guards, test strict/SAFE eligibility; no earlier mechanic reworked | 28 opening payer-drop reports -> 0, with coverage accounting above | new Mirrorwing +0.002, existing AA +0.002 |

The lever remains default off, and **adoption is blocked on quality**. Remaining work includes composite
activation payments (EDF investigate plus fused Clue), repeated activation events, unknown-card continuations,
the agreed ordering ideals, the remaining admission cases and a budget policy that preserves the original
search's quality while exposing the additional lines. The original full-gamut goal remains active.

## 15. Composite activation payments (Session 13)

Source `2e2efff2e` gives a declared action an ordered list of extra bills. Investigate prices its activation,
then the fused Clue crack, then later declared actions. It reads the shared fusion policy and the token's
effective activation cost; the memo key includes that resulting bill. Native certificates carry the distinct
cost labels and preserve the checker's existing per-action payment counts. The existing flow assigns the mana;
no new cast-order, payment or target search is added.

The crack is conditional: the engine banks the token if it cannot pay both. Therefore the order-free and scalar
bounds omit that extra bill, and a failed full solve returns Unmodeled rather than falsely refusing a legal
banked-token line. A certificate for that banked branch, and changing library guards during the line, remain
work. This implements the funded composite operation without treating its conservative price as an exact
negative verdict.

The six failing EDF certificates were **underpriced candidates**, not six missing executable payments. In the
matched gi950003 replay, asking for investigate plus a named Clue had priced `{4}+{2}` while execution also
attempted the fused `{2}`. The new model leaves those candidates unresolved, rather than proposing a short
script. The same game remains T5 with the same final state. A funded unit fixture separately verifies strict
and SAFE `{4} -> {2} -> {2}` execution, using eight other mana units while Conservatory taps for its ability.

### Validation

- Build34 succeeds. Full suite: **4,770 cases / 3,852,287 assertions**, own rc=0 (`s8/test_all34.log`). The 23
  focused solver cases pass 493 assertions, including the funded composite, actual four-mana banking, the
  relaxed/scalar bounds, augment's Unmodeled answer and a library-guard memo miss. Two intermediate test builds
  failed on Library API misuse; `test_composite33-stale.log` is excluded because it ran the prior binary.
- `pc8composite-old32` versus `pc8composite-new34`: eight games x seven decks x augd/augpc, both batches rc=0.
  All 112 final states and win turns are identical. Key and prefilter checks are zero. EDF asks506 ->500,
  payable494 ->488, passing488 ->488, failures6 ->0, old drops28 ->22, rescued18 ->18. Other deck certificate
  counts are unchanged. Across the sample, rescues stay53 while old-drop candidates fall65 ->59.
- `ip500composite34`: all **10,500 games /21 jobs** completed, engine and wrapper rc=0, 500 games x seven decks
  x off/augd/augpc, 32 workers, 40 GB RSS cap. Compared with i4's `ip500draw29` and `ip500mirror-draw29`, every
  individual win turn is unchanged. Only EDF gi950321 and gi950451 change fingerprints in each augmented arm,
  all still T6. The existing AA and Mirrorwing +0.002 average regressions remain.
- The 96-game default-off identity is exact (`s8/ident_composite34.out`). Frozen engine i6: src tree
  `2727e89307d76e7e054e8000a621c70e91bae839`, SHA256
  `138ecb8dba6f5c98cc85a986310cf0e24b03da7f32b88b89807eedcc45b2262a`.

Current pool CPU versus off (total arm overhead, not isolated attribution to this change):

| deck | augd | augpc | paired average delta, augd / augpc |
|---|---:|---:|---:|
| Sea | +22.9% | +27.2% | -0.002 / -0.002 |
| Jumbo | +13.9% | +16.4% | 0.000 / 0.000 |
| Elves | +9.2% | +11.2% | 0.000 / 0.000 |
| Niv | +1.9% | +2.1% | -0.004 / -0.004 |
| EDF | +8.7% | +9.4% | -0.006 / -0.006 |
| AA | +15.2% | +23.0% | +0.002 / +0.002 |
| Mirrorwing | +5.8% | +6.2% | 0.000 / +0.002 |

| fix | development / rework | evidence | remaining limit |
|---|---|---|---|
| Composite bills | ordered bill list and native emission; extends the existing certificate emitter, no source mechanic rewritten | funded strict/SAFE replay; six underpriced EDF proposals removed; no new slower held-out game | banked-branch certificates and intervening state changes |

### Later-turn coverage probe

The known AA seed30005001 / gi5001 was replayed with off and augpc, auditing **turn 4 only**, at a deliberately
small 20-priced-second decision budget through the existing oracle (`s8/aa_late35`). Both games win T4 with the
same digest. Both audits report one unsupported Combo Off macro and 79 CAPPED-DECISION reports; neither proves
clean or establishes the status of the old missing lines. Inputs, settings and counts are in
`logs/mana-proto-a/late35.json`. This cost result argues for targeted line fixtures from the existing captured
board, not a blind replay of the obsolete multi-hour sweep.

A second targeted check, Goblins seed30145054 / gi145054, completes both turn-2 audits without a cap. Off and
augpc each still report the same ENUM-GAP: Lightning Bolt + Stingscourger + Twinshot Sniper channel, funded by
sacrificing existing Goblins and the newly cast Stingscourger. Both games win T3 with the same digest. Inputs
and counts are preserved in `logs/mana-proto-a/goblins36.json`. This confirms a current missing line beyond the
first ten opening seeds; it is a concrete next source/fodder modelling target.

Next structural work remains repeated payments with mana effects between them: the current model places K
untaps at one action position. The shared untap resolver also pre-taps its target before each payment, outside
the payment hook, so merely multiplying bills cannot supply a faithful witness. Ordered internal events must
cover that pre-tap as well as the payment and untap. The agreed ordering ideals, remaining admission groups,
unknown-card continuations and budget-sensitive quality losses also remain. No adoption, ground-truth or mana
ledger change is made here.


## 16. Sacrifice fodder through a live outlet (Session 14)

### Model and recovered line

Existing physical bodies, including tapped creatures and tokens, become one-shot sources through the
payer's canonical `LiveSacPayOutlet` / `IsSacPayFodder` gates. Newly cast ordinary creature bodies enter
at the following payment boundary, bound to their real hand-copy ids. Printed types come from the definition:
real runner hand cards can contain only a name and identity. Reserved victims and the live outlet participate
in memo identity; a hand-held death payoff changing the canonical gate also changes that identity.

The Goblins turn-2 line from §15 now pays: **Stingscourger, Lightning Bolt, channel Twinshot Sniper**.
Muxus and Piledriver pay Stingscourger; its new body pays Bolt; Lackey and Prospector pay the channel.
The uncapped seed30145054 /gi145054 oracle replay reports ENUM-GAP1 off ->0 augpc, and all four final-plan
certificates pass. Both games still winT3 with identical final state/digest. This is a recovered candidate
line, with no demonstrated selected-game improvement on this seed.

Unsupported interactions preserve ordinary-mana proofs: counted creatures are withheld as fodder, an incoming
counted source disables fodder supply for that line, and a body claimed by a named action is conservatively
withheld for the whole line. New outlets, newly created token identities, tap-versus-sacrifice choices for
mana creatures and later sacrifice of a claimed action source remain unresolved. These exclusions are not
claims of complete outlet coverage. The final review also removes a restriction wrongly inherited from the
sacrificed creature's own tap ability; mana is produced by the outlet's ability.

### Additional search for user review

`outlet-retire` is one new bounded choice site. Normal direct flow keeps the selected outlet until the final
payment. Only if that fails without a simple total shortfall does it try earlier payment positions, latest
first, with every other choice fixed. It stops at the first proof or the query's existing budget. Other bodies
must have arrived before the cut and be converted by it; their mana may be spent later. This admits an early
Prospector sacrifice to launch Rite of Flame, while rejecting a later body that needs the now-dead outlet.
The full choice DFS also includes this choice; augd/augpc leave that extension off. There are no cast permutations.

Physical counters exclude memo hits and include final certificate queries. In the 13,500-game i10 pool:

| deck / arm | fallback executions | candidate attempts | elapsed ms | games with fallback /500 |
|---|---:|---:|---:|---:|
| Goblins /augd | 485 | 677 | 0.334 | 38 |
| Goblins /augpc | 489 | 686 | 0.357 | 37 |
| all other augmented arms | 0 | 0 | 0 | 0 |

These are steady-clock elapsed timings, not isolated thread CPU. Most attempts fail a cheap aggregate check.
The earlier-retirement unit proves a successful fallback; counts alone do not establish successful recoveries.
The existing extra choices remain Aura windows, filter mode, untap selection and single-colour bundles, with
fixed engine-rule ordering candidates. This new site is experimental and requires review before adoption.

### Validation, quality and CPU

Build43/i10 passes the full suite: **4,773 cases /3,852,348 assertions**. The old-i6 /new-i10 paired audits
(pc8fodder-old42/new43) complete18jobs/144games each across nine decks. Every win turn and final fingerprint
matches, key/prefilter checks are zero and board-cache mismatch count is zero. Final-plan asks2109,
payable2097, passes2069, failures28, old-payer drops59 and rescues53 are unchanged. The sample contains
existing certificate failures; this is cache integrity and identity evidence, not universal certificate success.

`ip500fodder43` completes **27jobs/13,500games**,500 per deck x off/augd/augpc, one pooled32-worker batch,
40GB RSS cap, engine and wrapper rc0. Compare its seven earlier decks with `ip500composite34`, and Goblins /
Fungus with old-i6 `ip500sacbase40`: **every individual win turn and final-state fingerprint matches**.
Default-off identity is exact on the established96games. Canonical totals and baseline links are preserved in
`logs/mana-proto-a/fodder43.json`. Frozen i10 SHA256:
`836ab5dc00ab42e0b62129adcb23f615f3d5fc2369c8151ac9fbab522000a41a`.

Whole-prototype thread CPU versus off, in the same i10 pool:

| deck | augd | augpc | average turn delta, augd /augpc |
|---|---:|---:|---:|
| Sea | +23.7% | +26.4% | -0.002 /-0.002 |
| Jumbo | +14.8% | +15.9% | 0.000 /0.000 |
| Elves | +6.9% | +8.1% | 0.000 /0.000 |
| Niv | +5.4% | +4.8% | -0.004 /-0.004 |
| EDF | +8.8% | +9.3% | -0.006 /-0.006 |
| AA | +15.0% | +30.9% | +0.002 /+0.002 |
| Mirrorwing | +5.3% | +4.2% | 0.000 /+0.002 |
| Goblins | +7.0% | +13.1% | 0.000 /0.000 |
| Fungus | ~0.0% | +3.4% | 0.000 /0.000 |

This is total arm overhead, not causal attribution to fodder. Old/new runs use different pool composition,
so cross-pool elapsed/CPU changes cannot isolate its cost. AA and Mirrorwing's previously diagnosed slower
seeds remain adoption blockers. Several decks still exceed the user's few-percent CPU target.

Final restriction correction: build44/i11 focused tests pass26cases/563assertions and the exact Goblins
strict/SAFE replay passes unchanged. Its full suite passes4,773cases/3,852,357assertions (test_all44, rc0). The final-source144game audit
(pc8fodder-new44, rc0) matches i6 on every win turn/fingerprint, kcx0/pfu0 and no board mismatch. The
large pool above is explicitly i10. Source commit `ea493ee74`, src tree
`432b530d55620232b027333b57db98bbc1c72a4c`. i11 SHA256:
`f24706149cd8a5e16acd081044ce318ddf30fb71b4d85982043e1ebc1911c999`.

| fix | development /rework | evidence | remaining limit |
|---|---|---|---|
| Sacrifice fodder | canonical gates and one-shot sources; adds a retirement deadline and script tap ordering | uncapped missing Goblins line recovered; strict/SAFE units;13,500 prior-source identities | new outlets/tokens, counted and claimed bodies, tap-or-sac choice |

Next work is structural: encode the approved ideal ordering rules, represent repeated actions as ordered
internal events, and bind new sources without card-specific exceptions. Case B's fallback still requires
leftover examples shown to the user before encoding. Unknown-card continuations, Cyclone's dig/drop query,
unmarked-plan payment rollback and budget-sensitive quality losses remain. No adoption, ground-truth or
mana-ledger change is made.


## 17. Shared ideal-order prototype (Session 15)

Source `41976da64` adds default-off `MTG_MANA_IDEAL_ORDER`, shared by A and `ApplyDeckCastArrangement`
in both execution worlds. The approved constraints are applied by a stable topological order, with no
permutation search. A tries that ideal in place of its generic hoist/cheapest retries. Fixed-order queries
remain fixed; Vial puts, land steps and alternative casts form barriers. The model memo includes the arm.
`resource-ideal` is a diagnostic alias which forces the ideal only inside Solve and restores the arm, allowing
the existing shadow harness to compare it on unchanged ordinary game boards.

| ruling | implemented basic constraint | remaining scope |
|---|---|---|
| A | Wild Growth before Sprawl, with C's untapped-host priority | the non-green host-assignment fallback is not a general new host search |
| B | land Auras before cast ETB untappers, then ordinary funded consumers | early-untapper fallback remains unencoded; multiple-untapper ordering needs explicit review |
| C | known untapped-host Aura before known tapped-host Aura | unknown/future host state stays unclassified |
| D | Auras before life gain; with a live life-scaled source, gain before funded consumers | direct colour selection can still miss a blue Alchemist tap |
| E | plain rock before an Aura its output helps pay, otherwise after | fed converters are excluded from this basic classification |

A compound C/E case is unresolved: WG on a tapped land, Overgrowth on an untapped land, and Sol Ring.
C requires Overgrowth before WG, while E requires WG before Ring before Overgrowth. The user has been asked
whether Ring ->Overgrowth ->WG should apply because the tapped host cannot fund anything now. Until answered,
the section keeps its old order and A returns Unmodeled; the prototype chooses no priority.

A verified **one-untapper** B example was shown to the user: tapped Forest, untapped Mountain +Yavimaya Coast,
Trace@Coast and Cloud. Cloud uses Coast U +Mountain, then returns Forest +Mountain for Trace; Trace first
spends both live lands and strands Cloud. Strict replay verifies the paying order and the ideal refuses.
This is evidence for a future fallback proposal, not an encoded fallback. The complete fresh census is still
running before that proposal is settled.

Frozen i12: source tree `eb3d91cd33784a13872742e9a7a0804aeee79c3c`, SHA256
`6e1240719a6d9e63a455d14a8162f500901cc82637243a6553bde7e320d1c58e`.
Build47 focused29cases/649assertions and full4,776cases/3,852,449assertions pass. An initial blue-payoff fixture
proved payable in the full choice solve but failed the final direct route because its first colour was green
(three G pips versus one U); the corrected green fixture isolates ordering and strict/SAFE integration.
That first-choice colour limitation remains a recovery obligation.

Paired `pc8ideal48`: **18jobs/144games**, nine decks x8x augpc/augideal, engine/wrapper rc0. No individual
win turn changes; seven final fingerprints change (Sea2, EDF3, AA2). Key/prefilter checks and board-cache
mismatches are zero. Every one of the72 ideal-off augpc games matches i11. The96game all-off identity is exact
(2workers in the small lane beside the main census). Final certificate counts:

| arm | asks | payable | passes | failures | old-payer drops | rescues |
|---|---:|---:|---:|---:|---:|---:|
| augpc | 2109 | 2097 | 2069 | 28 | 59 | 53 |
| augideal | 2071 | 2071 | 2055 | 16 | 30 | 28 |

Candidate populations differ, so fewer failures alone do not prove additional recovery. Eight seeds per deck
are insufficient for quality or net CPU conclusions. Canonical summary: `logs/mana-proto-a/ideal48-audit.json`.
The report tool now compares against the first requested arm when `off` is absent; formerly it printed
zero changed games without a comparator. The corrected report exposes these seven changes. Historical
manifests remain usable and keep their exact original flags when resumed.

The `ideal_census48` chain repeats the original six-deck order corpus (Sea200, EDF/AA20 each,
Jumbo/Elves/Niv10 each), baseline resource versus same-board resource-ideal, sample4,32workers/40GB, with
plain identity arms. This is model/order coverage plus certificate checking, distinct from a held-out quality
comparison. Its raw artifacts remain available; results are pending here. Later Aura-grown untap work is a
separate source change, not included in i12. No adoption or ground-truth/ledger change.


## 18. Aura-grown land untaps and chained receipts (Session 16)

Source `b7f5d18cb` includes a land in a cast ETB untap when all its in-line Auras have arrived. Its additional
tap includes those bonuses. This is the same yield-arrival mechanism used for its first tap, without a
card-specific rule. A future Aura still requires a separate second-tap window and remains excluded.
The existing untap-select domain gains the newly eligible classes; there is no new choice kind or retry.
The ideal experiment starts with the largest yield, while normal A retains its old classes first to preserve
existing direct proofs.

A strict/SAFE fixture now pays **Trace@Coast ->Cloud ->Displacer** on Coast/Mountain/Forest. The grown Coast's
second tap supplies Displacer's colourless pip and another unit. A second fixture rejects borrowing a future
Overgrowth's bonus to pay itself. A third repeats two Clouds and verifies every intermediate tap before the
next receipt, even when its mana is banked or unused.

The initial extension exposed a real witness defect: EDF950006 gained18 failed ideal-arm proposals, and
normal augment lost four previous rescues. Game win turns/fingerprints stayed unchanged because the final
verification rejected those proposals. The general fix schedules every source tap before its next untap;
then legacy-first class order restores the four normal proofs. These intermediate snapshots are rejected
experiments, not recovery gains.

Final i15: src tree `ec1e2263b5c63c4973c3e73f238a02db0e08c58a`, SHA256
`62b99459b4c3e159824282f82fca464956fbe2eaa0c313f48f87a452aae33166`. Focused53 passes30cases/687assertions.
Full52 passes4,777cases/3,852,487assertions; it precedes only the legacy-first class correction, which was
rechecked with focused tests and the complete144game `pc8aura53` audit. Every audit win turn, fingerprint and
final certificate count matches i12; key/prefilter checks and board-cache mismatches are zero. No additional
selected-game improvement is demonstrated by that sample. `logs/mana-proto-a/aura53.json` preserves totals.

The native ordering diagnostic now prints the actual failed ideal as `plan=`, with the original raw vector
retained as `input=`. This prevents an ideal-refused line that pays in raw order from appearing as an empty
moved group. The grouping script reads both formats. The existing cost-mode reader also now ignores the
five-value solver fields when reading three-value site fields; its EDF15 check passes identity.

The full EDF15 shadow comparison is **UNALIGNED** (different sampled query sets despite identical game digests).
Its raw gained/broke totals are not acceptance evidence. A future policy comparison needs both solvers run
on each identical query in one shadow callback. Cost-only order counts omit the ordinary certificate replay;
those counts alone cannot prove universal recovery. The strict fixtures and paired in-play audit above remain
valid separate evidence.

Queued `ip500ideal54` measures i15 on nine decks x500x off/augpc/augideal (13,500games),32workers/40GB,
after census48 releases the heavy lock. Compare off/augpc with `ip500fodder43` and ideal against same-pool
augpc; investigate every slower game. Results, whole-prototype CPU, the B fallback proposal and the pending
C/E ruling remain open. No adoption, ground-truth or ledger change.


## 19. Held-out global-order rejection, verified leftovers, and A-only correction

The queued runs above are complete. `ip500ideal54` (i15) completed all 27 jobs / 13,500 games;
its wrapper returned 0. Off and normal `augpc` preserve every win turn from `ip500fodder43`.
Normal `augpc` changes twelve EDF fingerprints, all at unchanged win turns; other control fingerprints match.
The global ideal changes five games for the worse and two for the better relative to same-pool `augpc`:

| deck / game index | augpc | global ideal | depth 8, unlimited augpc / ideal |
|---|---:|---:|---:|
| AA 950020 | 4 | 5 | 4 / 5 |
| AA 950145 | 4 | 5 | 4 / 5 |
| AA 950330 | 5 | 7 | 5 / 6 |
| EDF 950050 | 3 | 4 | 3 / 4 |
| EDF 950311 | 3 | 4 | 3 / 3 |
| AA 950039 | 5 | 4 | not retested |
| Mirrorwing 950363 | 7 | 6 | not retested |

All five slower games also remain slower with the profile depth and a 40 ms budget. Four remain slower
at depth 8 with budget 0 and `ignore_play_profile=true`. This is not solely budget pressure. The global
variant is **rejected on quality**. AA's average is 4.908 off, 4.910 augpc, 4.916 global ideal. Mirrorwing
returns from 4.176 augpc to 4.174 (equal to off); EDF is 4.006 off, 4.000 augpc, 4.004 global ideal.
`logs/mana-proto-a/ideal54-quality.json` preserves the complete deck/arm and focus results.

Whole-prototype CPU versus off, normal certificate / global ideal: Sea +30.8/+28.8%, Jumbo +13.0/+14.6%,
Elves +12.9/+12.2%, Niv +2.2/+3.4%, EDF +15.8/+12.9%, AA +9.4/+12.4%, Mirrorwing +2.0/+5.7%,
Goblins +6.8/+13.2%, Fungus +1.3/+0.6%. These are total arm overheads, not isolated costs of this fix.
Quality remains the first requirement; CPU mitigation remains open.

### 19.1 Verified ordering census

The original census48 chain finished all identity arms successfully (wrapper 0). Its verbose Sea report is
multi-GB and expensive to render; do not rerun it for proof counts. The EDF15 before/after record sets are
UNALIGNED, so their raw gains/losses remain excluded.

Diagnostic source `015491163` instead verifies each proposed fallback witness immediately with the existing
strict `CheckCertificate`, while the same query and board are alive. Cost mode can retain this small proof
record without millions of ordinary shadow records. Failed proofs are excluded from grouped cases. Native
lines contain canonical enabler signature, actual failed ideal, proposed order, and proof outcome. This is
sufficient for within-query ideal-fails/fallback-passes evidence; it does not require comparing unaligned runs.
Cross-version acceptance-rate comparisons still require aligned queries.

`ideal56-proof` (i16) completed the original 270-game corpus plus 270 plain identity games, identity true,
wrapper 0. Proof outcomes: 54,333 pass, 141 script-short, 140 script-long, 118 pay-failed, 330 tap-refused.
For signatures with 2+ enablers: n=1,474,449, ideal=323,580, other-flow=44,154, none=1,106,715;
43,563 other-flow witnesses pass strict replay. The 54,333 total also includes one-enabler cases and must
not be divided by that signature denominator. These are sampled uncached query witnesses, not unique games
or wins. Canonical metadata: `logs/mana-proto-a/ideal56-proof.json`.

Many leftovers expose missing general priorities: cheap Sprawl/Growth before Overgrowth, a rock before a
spell it funds, Cloud before expensive Drake. They cannot all be labelled case B. Correct the single default
priority before using leftover counts for a B fallback proposal. No B fallback has been encoded.

### 19.2 Preserve the existing engine's accepted plans

AA950020's game logs show the fault concretely: the winning old-admitted T4 plan casts Living Wish before
Nourish, then Galvanic Alchemist. Global D ordering moves Nourish first, and the old payer spends the
Alchemist's burst green on Wish, leaving no blue for Galvanic. This plan was never admitted by A, so it
had no whole-plan certificate. The global helper changed the old engine's successful execution.

Source `2f86cb349` removes that global mutation. Only marked A-admitted plans can realise the ideal;
query construction, search apply, and committed execution use the same realiser. Explicit searched orders,
human sequences, explicit continuations and precombat deferred-tail providers keep their current scope.
Pin-vector storage remains intact. Complete strict and SAFE preflight still decide script installation;
a conservative static breakpoint marker cannot replace those complete proofs.

Immutable i17 SHA256 `5da4d5bc7660f832e56009816dd2c34cd8e3149f7edeb129a969ccfd8c335744`:
31 focused cases / 704 assertions pass; full suite 4,778 / 3,852,504 passes. `pc8added61` completes all
144 games / 18 jobs with key and prefilter mismatches zero. Normal augpc games match i15; ideal fingerprint
changes versus i15 are Sea 2, EDF 3, AA 1, all at unchanged win turns. The 96-game all-off identity is exact.
Every build, test, audit and identity tool returned 0. Details: `logs/mana-proto-a/added61.json`.

At normal settings, i17 restores AA950020/145/330 and EDF950050 to the augpc win turn and digest. EDF950311
remains 3 -> 4; Mirrorwing950363 remains improved 7 -> 6. The old AA950077 regression remains 5 off / 6 augpc
and ideal. AA950039's global improvement disappears when its old-admitted execution is preserved (5 / 5).
This is a contained correction with existing-case rework; it is not adoption or full convergence.


## 20. Restore a complete default resource priority

Source `d3d286d37` retains one deterministic default order under `MTG_MANA_IDEAL_ORDER`: within each ordinary
cast section, resource enablers precede consumers, inexpensive enablers precede expensive ones, and a haste
grant precedes the dorks it affects. The A-E constraints then apply. Enablers are identified using the existing
one-step resource model, shared with normal A's classification. No second parameter approximation or extra
feasibility attempt is added. Land, activation and alternative-cast barriers remain. A and the A-only realiser
use the same `ResourceIdealOrder`. Existing accepted plans keep their execution.

This fills the missing *general* ideal rule rather than proposing new fallbacks. Fixtures prove Ring pays
Greaves, Sprawl pays Overgrowth, and Crossroads precedes its dork. Fixed-order queries remain fixed. The
concrete Trace/early-Cloud fallback remains refused, as required before the user's B review.

Immutable i18 SHA256 `b7037c77d236f1844e99741930adeb9404d049d6db4126a5d7a9ac4999cca401`:
32 focused cases / 736 assertions and full 4,779 / 3,852,536 pass. `pc8priority62` completes 144 games /
18 jobs; key/prefilter checks are zero. Normal augpc matches i17. Four Elves ideal fingerprints change,
all at unchanged win turns. The 96-game all-off identity remains exact. All tools return 0.
Audit certificate totals (asks/payable/pass/order/fail/old-drop/rescued) are normal
2109/2097/2069/196/28/59/53 and ideal 2149/2149/2141/0/8/55/53. Candidate populations differ;
this does not establish a 20-line recovery gain. `logs/mana-proto-a/priority62.json` retains the evidence.

All five previously slower global-ideal focus games now match normal augpc's win turn and digest. Mirrorwing
950363 returns to the prior augmented T7 (the temporary T6 gain is lost). AA950077 remains T6. Both existing
regressions recover at depth 8 / budget 0: AA077 T5, Mirror363 T6, identical across normal and ideal augmented
arms. These four focused games complete with tool 0; the adopted play settings remain unchanged.

A direct analyzer replay checks the previously residual Elves seed30000005 / gi5 T2 case on i18, two paired
jobs. Normal augpc reports the same two APPLY-DROP-ORDER lines as c12; ideal reports zero. No capped or
unmodeled decisions. Both games still win T3. The marked final-plan certificates go from 0/2 passing to 2/2,
realising Crossroads -> Llanowar -> Priest [-> Brigade]. This is demonstrated line recoverability with the
fixed ideal, without a new order search. It is not a full-game clean-deck result.

### 20.1 Completed held-out pool

`ip500priority63` completes 27 jobs / 13,500 games, wrapper 0. Every off and normal augpc win turn AND
fingerprint matches i15. Ideal versus normal augpc has **no new slower game**, and eight Elves games
improve T4 -> T3 (950022, 075, 239, 321, 383, 477, 493, 494). All other deck win turns match normal augpc.
Elves averages 4.176 off / normal augpc and 4.160 ideal. The existing AA and Mirrorwing +0.002 regressions
versus off remain adoption blockers; their deeper replays do not change this result at current settings.
Canonical paired data: `logs/mana-proto-a/priority63-quality.json`.

| deck | normal augpc CPU vs off | ideal CPU vs off |
|---|---:|---:|
| Sea | +27.7% | +31.6% |
| Jumbo | +14.4% | +13.5% |
| Elves | +9.8% | +6.5% |
| Niv | +2.6% | +4.1% |
| EDF | +15.3% | +21.2% |
| AA | +15.9% | +20.2% |
| Mirrorwing | +4.3% | +10.8% |
| Goblins | +7.4% | +12.8% |
| Fungus | +0.7% | +1.2% |

These are whole-prototype overheads in one paired pool. Most are still above the earlier few-percent
aspiration; CPU remains a discussion item below quality. No adoption, ground-truth or ledger change.

| contained change | recovery evidence | existing-case rework | remaining limit |
|---|---|---|---|
| A-only execution | restores four hard global-order regressions | shared cast execution moved into marked-plan path | fifth EDF case needed the default priority |
| General default priority | two Elves analyzer order drops -> zero; eight held-out Elves games T4 -> T3 | reuses existing resource effects and enabler classification; no new order attempt | existing AA/Mirror budgeted quality, CPU, explicit continuations |


## 21. Fresh ordering leftovers and narrow B proposal

`priority64-proof` completes the same 270-game corpus plus 270 plain identity games, identity true, wrapper 0.
It records 7,810 strict replay passes and rejects 62 script-short, 129 script-long, 109 pay-failed and
270 tap-refused witnesses from grouped cases. For 2+ enabler signatures: n=1,473,960, ideal=359,215,
other-flow=8,329, none=1,106,416, verified fallback=7,807. The three additional passes are outside that
signature denominator. These are uncached query witnesses, not unique games. The before/after census
populations are not aligned, so the change from the earlier counts is not a paired gain/break result.
Canonical metadata: `logs/mana-proto-a/priority64-proof.json`.

The remaining groups include Aura host/colour ordering, life gain versus Auras on already tapped hosts,
and early ETB untappers. Also, 1,055 passing witnesses have identical printed card/host sequences: repeated
names can conceal different action identities or pinned choices. A diagnostic identity field is being added
to distinguish that from solving exactly the same order twice. Do not present that group as a proved
specific ordering rule.

### B evidence shown for user review

Signatures with a land Aura and Cloud/Drake account for 62,137 uncached queries: 13,272 ideal-payable,
1,518 other-flow, 47,347 no known paying order. Of their fallback witnesses, 1,372 pass strict replay;
1,075 printed orders differ only by moving a single untapper earlier across an Aura. In 782, that move is
the cheapest untapper immediately before the first Aura (1.26% of this eligible signature denominator).
This is a printed-witness match count, not a measured live fallback success rate; other paying fallback
orders may exist and repeated action identities need care.

Concrete board, already covered by a strict fixture: Forest tapped, Mountain and Yavimaya Coast untapped,
hand Cloud of Faeries and Trace of Abundance targeting Coast. Ideal Trace -> Cloud fails. Cloud uses
Mountain + Coast, returns Forest + Mountain, then those lands pay Trace. The fresh native census also has
single-Cloud cases, e.g. EDF seed30900000 T3 `spwf`, Fertile Ground@Conservatory -> Cloud fails while
Cloud -> Fertile Ground strictly replays. This is not restricted to chains with two untappers.

The user has been asked whether to prototype **one** condition-gated attempt: after the ideal is unpayable,
move the cheapest ETB land untapper immediately before the first Aura, leaving everything else in order.
No B fallback is encoded. The separate C/E cycle ruling is still pending. Internal resource events,
fresh source identities, revealed-card continuations, colour choices, unmarked payer drops and budgeted
quality remain independent work.


### 21.1 Identity diagnostic verification

Diagnostic-only `a0818c655` records `ideal-ids` and `paid-ids` and groups moved steps by identity when
available. The two-game `orderids67` check (AA seed30900015 and Sea seed30900008) plus two plain games
passes identity, wrapper 0: all 951 verified witnesses change step order; 21 change identities while their
printed labels remain identical. None is a second successful solve of an identical step order. This
explains that ambiguity in the focused sample, without claiming every one of the original 1,055 records
has been rerun. The old-record parser still counts exactly 7,810 verified witnesses in priority64.

Build67 and focused 32 cases / 736 assertions pass. Immutable i19 SHA256
`af2b630cfda4ee94081e03d477b38399e77f51ffafe417d8def81f7fe1bbeca3`. No production ordering or payability
change since i18; its full quality and unit evidence remains applicable. Metadata: `orderids67.json`.
The next structural slice is specified in `docs/design/mana-resource-events.md`.


## 22. Finite internal untap events

Source `c66076b30` extends A's time representation for explicit finite pure self-untaps. A declared K=2
activation stays one public action; the internal compiler gives each invocation its own bill and retap
window, then maps the native payment script back to that original action. Initially tapped plain mana
sources are inactive until a declared untap. A target-specific receipt chooses its tap before the shared
resolver's automatic pre-tap. No cast permutation or oracle frontier is added.

The new engine witness pays two {2}{U} activations using three lands followed by the first returned
six-mana Alchemist tap. The old A refuses; the new A and strict/SAFE replay end with 3U and an untapped
Alchemist. K=1/2/3, repeated queries, invalid SAFE target receipts and oversized counts are covered.
The finite internal capacity is 250 events; larger counts return Unmodeled. Repeated compound Staff/pump
activations and loop-to-need retain their conservative boundary.

Build69 failed because the core resolver could not name the AI namespace. The registered-callback pattern
fixed that layering issue before testing; no stale test binary was used as evidence. Final focused tests
pass 34 cases / 822 assertions; full units pass 4,781 / 3,852,622. The 144-game audit preserves every win
turn, final fingerprint and non-time certificate count against i18; key/prefilter checks are zero. The
96-game off comparison is exact. Metadata: `events71.json`.

The 13,500-game `ip500events72` pool completes 27 jobs, engine/wrapper 0. Every win turn matches i18;
two AA augpc final fingerprints change (950162, 950447). No selected-game speed gain is demonstrated by
this slice. Whole-prototype ideal CPU versus off ranges from -0.2% to +29.2%; these are not isolated
marginal event costs. Snapshot i20 SHA256
`1ec8bb73867f8b27498e0adbe563e6f6f4c497959ffb3a638c3bdf1479fd53ae`.
Per-deck rows: `events72-quality.json`. Earlier AA/Mirror budgeted quality blockers remain.

## 23. A colour choice belongs to a tap

Source `cd9458339` attaches whole-bundle colour choices to individual pinned retaps. Previously all taps of
one source inherited one colour. An engine witness requires a six-unit blue tap for the second self-untap,
then a six-unit green tap for a Witch's {2}{G}{W}; Harbinger provides W. The previous A refuses despite
strict and SAFE engine success. The new direct augment path pays without enabling the choice extension.
The negative fixture still rejects splitting a single six-unit bundle into G and W.

Colour choices use the existing choice kind and global candidate colours. The preferred colour counts
pips between that tap's availability and its next untap. Fixed singleton choices are bound to the tap,
so fixing one cannot erase a later tap's domain. An unused last untap creates no tap choice. This does
not yet give independent choices to nonpinned ETB untap returns or model every later yield modifier.

Focused tests pass 35 cases / 852 assertions; full units pass 4,782 / 3,852,652. The 144-game audit
preserves every win turn, final fingerprint and non-time certificate total against i20, with zero checks;
96-game off identity is exact. `ip500colours76` completes 27 jobs / 13,500 games, engine/wrapper 0:
every win turn and final fingerprint matches i20. AA augpc's job digest and deterministic work differ,
so this is not a claim that every intervening gameplay event is identical. Whole-prototype ideal CPU
versus off ranges from -0.3% to +29.2%. Metadata: `colours75.json`, `colours76-quality.json`.
Snapshot i22 SHA256 `a6af2e7005d108feb6254bf0cbba44ef2f7d5eeed4b2292dbac1f1118b27e5e2`.

| contained change | recovery evidence | existing-case rework | remaining limit |
|---|---|---|---|
| Finite self-untap events | one K=2 engine-payable/model-refused line now proves; K=1/2/3 strict+SAFE | internal time mapping and target pre-tap receipt | compound repeats, loop sentinel, fresh source identities |
| Per-tap colour | U then G on successive Alchemist taps now proves in direct augment | colour scope moves from source to pinned tap | nonpinned ETB returns and later yield modifiers |

Neither pool demonstrates another selected-game improvement. These fixes close proved representation
gaps while preserving earlier measured gains. Full-gamut coverage and adoption remain open.


## 24. Yield-window colour priority restores AA's budgeted quality

Source `a7b008ac5` fixes two characterized cases. For WG -> Nourish -> Galvanic, the selected late
Alchemist tap can pay the blue bill but cannot pay the earlier green bills. Counting all pips made the
default direct route choose G and refuse a strictly engine-payable line. It now prioritizes coloured
bills within that selected window, preserving the global candidate domain and existing choice search.
This closes the earlier blue-payoff fixture limitation from §17.

The creature-only board-source branch also omitted the canonical one-colour bundle flag. A Somberwald
Sage incorrectly proved {W}{U} by splitting one three-unit tap, then failed H4. The branch now uses the
same `IsSingleColorBurstSource` descriptor as ordinary sources: mixed WU rejects and creature {2}{U}
pays. No card-name special case or new search kind was added.

Characterization78 fails exactly these desired verdicts, including the false Sage certificate. Final
focused tests pass 37 cases / 881 assertions, full units 4,784 / 3,852,681. The added SAFE blue fixture
initially used the wrong test script form/labels; converting per-step entries and exact bills as production
does fixes the test. Those failures did not establish a production SAFE defect. The 144-game checked
audit preserves all win turns, final fingerprints and non-time certificate totals against i22;
kcx/pfu/unscoped are zero. The 96-game off comparison is exact. Metadata: `semantics80.json`.

`ip500semantics81` completes all 27 jobs / 13,500 games, engine/wrapper 0. AA gi950077 improves T6 -> T5
in both augpc and augideal; every other win turn and final fingerprint matches i22. **AA's augmented
average returns to 4.908, level with off**, closing that measured +0.002 deficit at the existing play
settings. Mirrorwing remains 4.176 versus off 4.174 and still blocks adoption. The earlier eight Elves
T4 -> T3 gains are preserved. This is held-out outcome evidence for the colour fix, not a claim of
analyzer convergence.

| deck | off average | augpc average | ideal average | whole ideal CPU vs off |
|---|---:|---:|---:|---:|
| Sea Creatures | 5.702 | 5.700 | 5.700 | +27.2% |
| Jumbo Cactuar | 4.054 | 4.054 | 4.054 | +14.6% |
| Elves | 4.176 | 4.176 | 4.160 | -0.5% |
| NivMizzetCombo | 4.438 | 4.434 | 4.434 | +5.2% |
| Eldrazi Displacer Flicker | 4.006 | 4.000 | 4.000 | +21.5% |
| Accomplished Alchemist | 4.908 | 4.908 | 4.908 | +24.7% |
| Mirrorwing Dragon | 4.174 | 4.176 | 4.176 | +8.9% |
| Goblins | 3.740 | 3.740 | 3.740 | +20.3% |
| Fungus | 4.554 | 4.554 | 4.554 | +1.6% |

These are whole-prototype CPU totals in one paired pool, with Release on every arm; the spread includes
runtime noise and is not isolated marginal attribution. Per-deck rows and changed games are in
`semantics81-quality.json`. Snapshot i23 SHA256
`a303062dacea857e5250f2dbecc5b620ccd1ae4d028c145a4116edf39a9f2718`, source tree
`4785ebaa434f2f0f236514e4815bb82ce9863caf`.

| contained change | recovery evidence | existing-case rework | remaining limit |
|---|---|---|---|
| Initial tap colour priority | blue yield-window fixture; AA950077 T6 -> T5, AA average level with off | reuses existing temporal colour preference | other default physical choices remain incomplete |
| Creature-only bundle identity | Sage's false mixed-colour certificate now rejects; mono bill pays | canonical source descriptor applied on restricted path | restrictions and future bundle mechanics still require receipts |

The next exact analyzer fixture uses the stopped c8 seed30005001 T4 board. A's strict+SAFE final-plan
certificate already pays Staff + Nourish + two Arbor Elves, but the current menu still omits that subset
(test_aa84: engine/model proof passes, desired menu assertion fails). This is an admission gap before
A's gate, not another reason to change the old payer. The broad aa_late35 audit was capped; no clean
result is claimed. No B fallback, adoption, ledger or ground-truth change.


## 25. A resource proof is useless if the subset never reaches A

The recorded c8 seed30005001 T4 board has two Forests, Arbor Elf, Harbinger and Alchemist; its hand has
Staff, Nourish, Feed, two Arbors and Stroke. A's final-plan certificate already proves Staff + Nourish +
two Arbors through strict and SAFE execution. The main-plan menu nevertheless omits it. The isolated
characterization test_aa84 passes the proof then fails the desired menu assertion; the existing trace
shows the odometer's initial scalar ceiling of 5 pruning this seven-mana subset before A's gate.

Source `13cb80019` exposes optimistic additional capacity from A's existing one-step resource summaries
before the EnumerateMainPlans odometer. It shares `AugYieldBound` with the existing subset prefilter,
combining candidate supply, growth and untap terms and any priced cost relief. These gains are added
to the old ceiling, so old scalar/refinement inequalities become at least as permissive. Unsupported
summaries initially give an unbounded ceiling. The older selection-exact mana gate stands aside when
widened. Each emitted subset still reaches the ordinary gate; A only augments its mana refusals.
There is no new flow, choice kind, order attempt, payer or env flag.

The exact subset now appears. test_aa89 also applies the ACTUAL generated plan, using its real provenance
flag/payment path: all four cards cast, hand retains only Feed and Stroke, life ends at 26. The manually
marked proof is not the only evidence. This is a targeted analyzer-case recovery on the recorded mana
board, not a full-game oracle-clean claim. Solve's separate rollout ceiling and other candidate-generation
filters remain unextended boundaries.

Build85/86 pass; focused38/898 and full4785/3852698 pass; 96-game off identity is exact. The 144-game
pc8walk87 audit has no win-turn changes versus i23, two Elves950001 final fingerprints change, and
kcx/pfu/unscoped are zero. Certificate populations change: augpc asks2161/pay2118/pass2090/fail28;
ideal2201/2171/2163/fail8. Old drops/rescues remain59/53 and55/53. Extra passing certificates are NOT
paired-query recovery counts. Metadata: `walk87.json`. i24 SHA256
`0fff58452ffbd4e4a161befe4a96e8a57bf33de9d3880ddbede64f1c1c9dccf4`.

### 25.1 Broad-ceiling quality and cost

`ip500walk88` completes27jobs/13500games, engine/wrapper0, against the pushed i23 production source:

- Ordinary augpc recovers three Elves T4 -> T3 games (950321,950477,950494); ideal already won those T3.
- EDF950110 loses its T8 win in both augmented modes. EDF mean4.002 is still better than off4.006 but
  regresses from i23's4.000. The lost win remains an explicit investigation item.
- AAaugpc has950213 T4 -> T5,950435 T5 -> T4,950455 T7 -> T6, mean4.906. Ideal also has950251 T5 -> T6,
  mean4.908, level with off. No other deck's win turns change. Mirror remains the prior+.002 blocker.

| deck | off average | augpc average | ideal average | whole ideal CPU vs off |
|---|---:|---:|---:|---:|
| Sea Creatures | 5.702 | 5.700 | 5.700 | +51.4% |
| Jumbo Cactuar | 4.054 | 4.054 | 4.054 | +26.7% |
| Elves | 4.176 | 4.170 | 4.160 | +29.2% |
| NivMizzetCombo | 4.438 | 4.434 | 4.434 | +46.2% |
| Eldrazi Displacer Flicker | 4.006 | 4.002 | 4.002 | +45.4% |
| Accomplished Alchemist | 4.908 | 4.906 | 4.908 | +37.6% |
| Mirrorwing Dragon | 4.174 | 4.176 | 4.176 | +42.1% |
| Goblins | 3.740 | 3.740 | 3.740 | +15.8% |
| Fungus | 4.554 | 4.554 | 4.554 | -8.0% |

Full rows and final-fingerprint changes: `walk88-quality.json`. These are whole-prototype paired CPU
costs, not marginal attribution. The small audited sample was much worse on Mirror (~3.6–3.8x the
previous audit); the larger pool's whole-prototype overhead is lower but still substantial. This broad
variant is not an adoption result. The new admission path is experimental and default off with A.

### 25.2 Ignored extra supply is different from an unresolved dependency

The next characterization (test_walk90) proves Gold Rush makes the walk ceiling INT_MAX: its guaranteed
base Treasure is modeled, but the note about possible copies disables the one-step summary. A's flow
never credits those copies. Treating this note as infinite modeled capacity makes unrelated subsets
reach the expensive old checks and A. This is a concrete over-widening mechanism, not a special rule
about one card's payability.

Source `9938e166b` marks the explicitly omitted positive effects at their existing model handler, retains
all soft diagnostics, and allows a finite walk summary when every soft note is such an omitted extra.
Unresolved contextual dependencies still return an unbounded ceiling. The old per-subset prefilter
remains conservative: its state stays unsafe for those soft notes. No copied Treasure, amplifier yield
or untap-ritual output becomes usable merely because the ceiling is finite.

Build91 and focused39/909 pass. Both the36-game small checked sample and144-game pc8walk92 preserve
all i24 win turns/final fingerprints, kcx/pfu/unscoped0. In the144-game audit Mirror's gate asks fall
53004 ->40987 in each arm; CPU falls3.171 ->2.636s ideal and3.041 ->2.511s augpc (about17%). This is
versus the broad variant, not a return to the pushed milestone's cost. i25 SHA256
`7531aeeae5bbc7c6acb8d3f5c8c433df9594c206c10cf626a2ec99c4f99a9c58`.
The full finite-ceiling quality/CPU comparison and bounded EDF replay are in progress.


### 25.3 Finite-ceiling full comparison

Final full units pass4786cases/3852709assertions (test_all92, engine/wrapper0). The39 focused cases pass909
assertions. `ip500finite93` completes27jobs/13500games, engine/wrapper0: **every win turn, final fingerprint,
job digest and deterministic work total matches the broad i24 variant**. The finite summary removes
measured wasted gate queries without losing a selected-game outcome in this pool. All4500 off games'
win turns/fingerprints and all nine off job digests/work totals also match the pushed i23 source.
`finite92.json` and `finite93-quality.json` retain the evidence.

| deck | off average | augpc average | ideal average | whole ideal CPU vs off |
|---|---:|---:|---:|---:|
| Sea Creatures | 5.702 | 5.700 | 5.700 | +44.5% |
| Jumbo Cactuar | 4.054 | 4.054 | 4.054 | +17.8% |
| Elves | 4.176 | 4.170 | 4.160 | +19.6% |
| NivMizzetCombo | 4.438 | 4.434 | 4.434 | +46.3% |
| Eldrazi Displacer Flicker | 4.006 | 4.002 | 4.002 | +40.7% |
| Accomplished Alchemist | 4.908 | 4.906 | 4.908 | +40.8% |
| Mirrorwing Dragon | 4.174 | 4.176 | 4.176 | +36.2% |
| Goblins | 3.740 | 3.740 | 3.740 | +18.9% |
| Fungus | 4.554 | 4.554 | 4.554 | +9.6% |

Whole ideal overhead remains9.6%–46.3% in this paired pool. Cross-run percentages contain runtime noise;
the controlled audit's reduced query count and17% Mirror CPU reduction are the narrower cost evidence.
This is still a substantial overhead to mitigate, and Mirror's prior+.002 average deficit still blocks
adoption. The admission bridge also retains the EDF950110 lost win even though EDF's average stays
better than off.

The bounded EDF follow-up uses i25, two games at2threads in the small-job lane. Shipped play still fails
to win950110 (same final fingerprint as the held-out loss); budget40 winsT7. This supports search-budget
pressure rather than proving a payment disappeared. It does not justify changing shipped budgets or
marking the game fixed. Metadata: `edf110-budget94.json` (engine/wrapper0).

| contained change | recovery evidence | existing-case rework | remaining limit |
|---|---|---|---|
| Resource summaries before the odometer | recorded AA Staff/Nourish/twoArbors subset now appears and actually casts all four | parent scalar ceiling consumes the existing resource model | separate rollout/early filters, EDF lost win, CPU |
| Finite summaries for omitted extras | GoldRush ceiling no longer INT_MAX;144audit and13500-game outcomes preserved | distinguishes ignored supply from unresolved dependencies, leaves old subset prefilter conservative | genuinely unresolved interactions still widen without a finite bound |

`docs/design/mana-resource-coverage.md` is the compact remaining-work and completion map. The next
measurement should return to bounded current analyzer cases across decks, rather than infer full-gamut
coverage from more repetitions of this quality pool. No adoption, default-on change, B fallback, ground
truth or ledger update.


## 26. Hand cycling, compound C/E, and useful-line completion

USER clarified that legal order coverage is not itself the objective: a line may be
resolved as an intentional strategic exclusion, with a useful alternative retained.
For the combo decks, Cloud/Drake are held for the go-off turn to accumulate mana or
start the combo; their bodies are insignificant. Verbatim rulings are in
`logs/mana-proto-a/ordering-rulings.md`; scoped dispositions and engine proofs are
in `mana-strategic-exclusions.md`. No B fallback or cast permutation search is enabled.

### 26.1 Declared hand cycling uses canonical ability bills

The recorded Cyclone case led to an explicit missing model boundary: DigDraw was a
Special step. A now models one declared hand cycling seed as an ability, consumes
an unstaged declared hand copy, and uses EffectiveCyclingCostFor rather than the
Action's stale cost. Earlier declared Fluctuator casts reduce the generic bill.
An empty cycling bill still has one payment. Native certificate labels also carry
prefix-reduced ordinary cast bills; Ruby Medallion/Song and Cid/Hammer fixtures
verify nonzero and zero labels against the engine. The zero ordinary cast still
enters the payer: test98 caught and removed an incorrect assumption that it skipped
payment. The final code preserves that multiplicity.

Life cycling, pre-payment reserve splits, sacrifice-draw and multiple seeds remain
explicitly unsupported. No revealed card or future continuation is guessed. The
memo key includes hand-copy staging data and cycling dispatch pins.

An independent proof defect was also exposed: a refused Street Wraith seed at life2
could silently return and CheckScript reported Pass. The existing action-drop sink
now observes cycling's early refusals. The engine transition is unchanged; the
checker correctly reports Dropped. This changes diagnostic drop accounting, not
whether that illegal payment executes.

| contained change | engine proof | remaining limit |
|---|---|---|
| Declared hand cycle | Ponder + Curator pays two separate U bills, draws twice, strict+SAFE | unknown continuation and root query board |
| Earlier cycling reducer | Fluctuator + Meadow pays2 then0, draws once, strict+SAFE | ordered life and split guards |
| Truthful refused-cycle observation | Street Wraith at life2 is Dropped, hand/life unchanged | does not repair an unpaid cycle |
| Compound C/E precedence | approved Ring → Overgrowth → Growth for Growth on tapped host; zero graph conflicts | untouched hosts still expose stronger-Aura priority gap |

### 26.2 Resolve the reviewed B example without admitting it

The fixed early-Cloud order is payable, but Trace alone achieves the same Aura while
holding Cloud. On the next main phase after the same untap, with no new draw or land,
the held Cloud enables Cloud + Peregrine Drake; the deployed Cloud's board cannot
pay Drake. The test checks actual resulting boards and payment certificates.
Under the user's combo doctrine this witness is resolved without adding the B order.
The drafted one-move fallback was removed from live admission. Existing old-path
admissions have not been globally pruned. A profitable untapper chain or combo-start
remains a useful candidate; this exclusion does not close every B witness.

### 26.3 Preserve useful unresolved examples

The user's stronger-Aura example is now an engine-checked characterization: one
Growth-enchanted Forest plus one bare Forest; Ring, Overgrowth, Growth and Muscle
Sliver in hand. Ring uses G and leaves G; Ring's CC + G pays Overgrowth on the bare
host. Its GGG pays Growth and Sliver. The current Growth-first ideal cannot pay all
four. This is a useful order dependency to integrate with A's resource data, rather
than another reason to permute casts or exclude the line.

The latest bounded Cyclone30010004 T2 run still reports ENUM-GAP1. Canonical cycling
alone did not recover the full-game line. Existing MTG_DBG_MULTI shows the two-mana
Ponder + cycle subset rejected on the one-source current board (ef-no-interact);
the oracle witness uses the undecided land. A's gate currently projects that land
only for the narrow haste family. The contract remains open; broad projection had
previously cost AA quality and is not reinstated here. The same run now reports
DROP-COVERED4 because silent seed failures are observable. T6/digest/work stay the
same as before the cycling change; kcx/pfu0. Do not call this deck clean.

### 26.4 Validation checkpoint

Optimized builds98/99/100 exit0. Focused45cases/1016assertions pass. The144-game
checked nine-deck sample (pc8policy100) has identical win turns, final fingerprints
and job work to i25; key/prefilter/unscoped error counts are0. Full units4792cases/3852816assertions pass (own55041rc0). The96-game off identity
check is identical (own83703rc0). The13500-game quality comparison (ip500policy101, own77980rc0) is complete:
all win turns and final fingerprints match i25, and all27 job digests match. Three
job work totals change slightly: Goblins augpc +18, ideal -8; Sea ideal +12. All4500
off outcomes and nine off job digests/work totals are unchanged. Whole ideal CPU
versus off is +13.8% to +45.6% in this pool; this includes runtime noise and is not
isolated attribution of the current change. The previous Mirror +0.002 average
and EDF950110 lost win remain. Metadata: policy100.json and policy101-quality.json. i27 SHA256:
`4ac368eeaab152216f9db63be3b617aba29b03b4cfb8016bfdbb300f767ee9a1`.

No adoption, default-on change, GT or mana-clean ledger edit. The goal remains active:
useful missing lines, remaining model/execution boundaries, per-deck quality and CPU
still require work. Existing Mirror and EDF quality problems remain visible.


## 27. Port stronger-Aura funding through a preserved tap

USER clarified that a tapped host can deserve Overgrowth first when a later untap
makes that Aura usable, and that the original engine already handled these cases.
The new tests explicitly check the original engine's own payments before claiming
A parity. No old payability approximation is modified. This is a port into A's
ordering/default-witness path, not a claim of a newly invented mana mechanic.
Verbatim rulings are in ordering-rulings.md.

### 27.1 One model for outside funding and an untapper return

The initial cheap-enabler ideal put Growth before Overgrowth. A new conditional
priority uses the existing BuildLine, GroupsFor, RunFlow and UntapperGrowth:

- Compile a fixed funding prefix with preceding immediate positive rocks. Preserve
  either the host's own tap or an already-present untapper whose growth receipt
  proves it can return that host with the larger yield.
- Require a positive funding proof before proposing stronger-first. Unknown contexts
  remain conservative. Physical tap receipts carry the allocated source's window and
  colour into the complete line's default assignment. Existing domains are rotated,
  never removed; choice DFS retains their alternatives.
- Check **at most one complete stronger-first candidate per query** before selecting
  it. If that complete fixed assignment cannot pay, retain the existing ideal and
  its choices. There are no cast permutations or general order enumeration.
- The final ordinary resource solve and strict plus SAFE preflights still verify
  the full payment. Only A-added plans use this realization; old accepted plans'
  execution is unchanged.

| engine-checked compatibility case | funding and later payment |
|---|---|
| Two Forests, one Growth-enchanted; Ring/OG/Growth/Sliver | GG pays Ring and leaves G; Ring CC + G pays OG outside bare host; its GGG pays Growth + Sliver |
| One three-mana enchanted Forest and one Elf | Forest pays OG; Elf returns it for five, paying Growth + two Slivers |
| Tapped three-mana Forest and two Elves | first Elf's three pays OG; second Elf's five pays Growth + two Slivers |
| Tapped three-mana Forest, stored GGG and one Elf | stored mana pays OG before any untap; Elf's five pays Growth + two Slivers |
| Tapped host without a return | productive untapped host's Aura stays first |
| Alchemist GGG funding OG, with later UU payload | funding colour remains green; two Islands pay the later blue bill |

The untapper cases use the existing UntapperGrowth arrival; no separate estimate
of an Elf's future yield is introduced. The earlier-default miss was not merely an
order bug: keeping a funding source at a later Growth window also made the final
direct payer refuse an otherwise valid order. The prefix's physical receipts repair
that boundary while keeping the same model and domains.

### 27.2 Prefix-only proof was insufficient

The first i29 variant passes48focused/1118assertions and4795full/3852918assertions.
Its13500-game comparison (priority107, own35684rc0) improves EDFideal950086 T5->T4,
mean4.002->4.000, with no other win-turn change and four other final-state changes.
Metadata: priority107-intermediate.json. This is a superseded intermediate result.

A precise counterexample blocks keeping it unchanged: Forest, Forest, boardRing;
blueSprawl/OG/Ponder hand. Sprawl first uses the other Forest, then the enchanted
host's G + Ring CC pays OG while its U floats for Ponder. OG first can be funded
outside the host, but that host then taps before Sprawl and cannot supply Ponder's
blue. Legacy execution and A's fixed-order proof pass; the prefix-only ideal wrongly
refuses (test108:18/19pass). Removed gate options were not labelled intentional
strategic prunes. The complete-line guard preserves this paying alternative.

Build109 succeeds and49focused/1138assertions pass, including that counterexample.
i30 SHA256 `f9769e0ae476d13f2aa092cdcdf91eec58f5b6c746f049ab63450e51ad69c0a5`.
This version is the candidate for the final comparison; do not substitute i29 data.

### 27.3 Cost and final validation

The final144-game audit (pc8priority110, own51673rc0) preserves every win turn and
final fingerprint from i27, with kcx/pfu/unscoped0. Existing mana-play stats disclose
`priority=prefix_probes/complete_successes/ns/complete_checks`; these are physical
checks including final-plan realization, not distinct live recoveries.

| ideal arm, 8 games | prefix probes | complete checks | complete successes | total guard time | guard share of CPU |
|---|---:|---:|---:|---:|---:|
| EDF | 67,649 | 11,934 | 195 | .189s | .71% |
| Jumbo | 2,151 | 228 | 10 | .0076s | .11% |
| Sea | 29,149 | 18,176 | 178 | .109s | 1.05% |

A complete conditional candidate is additional order work and is disclosed as such;
it is not described as a free sort. Prefix and complete fixed-assignment flows add
no new permutation axis. No new environment flag is added. Full final units pass4796cases/3852938assertions (own76626rc0). Source5d82cb8f3,
validation metadata priority110.json. Final quality priority111 (own29703rc0) completes
27jobs/13500games. All final win turns and fingerprints match the intermediate i29;
the complete guard preserves its EDF950086 T5->T4 improvement while protecting the
explicit blue counterexample. Relative to i27 there is one faster win, no slower
wins, and four other final-fingerprint changes, all EDFideal. All4500off win turns,
final fingerprints and nine off job digests/work totals match i27 exactly.

| deck | off average | augpc | ideal | whole ideal CPU over off |
|---|---:|---:|---:|---:|
| Sea | 5.702 | 5.700 | 5.700 | +50.6% |
| Jumbo | 4.054 | 4.054 | 4.054 | +24.7% |
| Elves | 4.176 | 4.170 | 4.160 | +26.6% |
| Niv | 4.438 | 4.434 | 4.434 | +44.5% |
| EDF | 4.006 | 4.002 | 4.000 | +40.2% |
| AA | 4.908 | 4.906 | 4.908 | +40.4% |
| Mirror | 4.174 | 4.176 | 4.176 | +37.3% |
| Goblins | 3.740 | 3.740 | 3.740 | +17.8% |
| Fungus | 4.554 | 4.554 | 4.554 | +14.7% |

These are the established repeated control seeds950000..950499, not a fresh
independent validation sample after tuning. MTG_PGO=0 in all arms. Whole CPU includes
runtime noise and all earlier prototype work; it is not attribution to this port.
The guard itself consumes EDF19.739s (1.456% of ideal CPU), Jumbo1.007s (.413%),
Sea7.691s (1.040%). Full counters and all job changes are in priority111-quality.json.
Key/prefilter/unscoped counts remain0. Physical checks greatly outnumber complete
successes; they are not counted as distinct useful live recoveries.

No adoption: Mirror remains+.002 average versus off and EDF950110 still loses its
old win despite the better aggregate. Global completion, CPU mitigation and the
remaining coverage map stay open. References106 own32825rc0: all145trees safe.


## 28. Recheck Cyclone's land provenance before widening admission

The next recorded case is Cyclone30010004 T2. Earlier sections attributed its
Ponder+Curator ENUM-GAP to querying the board before an undecided land drop. That
attribution was incomplete: the full enumeration marks its no-land entries
`land_decided=true`. Its matching land-first entries are separate plans. The
oracle labels this rejected candidate **no land**, not `land=(heuristic)`.

A fresh i30 level3 trace (cyclone_land113, own80015rc0) shows the first payment on
SteamVents45. After Ponder resolves, the hand's ScaldingTarn is gone and a new
SteamVents46 appears before the second payment. The no-land Ponder-only engine
line also ends on that two-land board. That is a continuation's drop; it does not
justify crediting an extra land to the root no-land gate. Current play remains
T6/digest0ca3d829da5fc1cc/work157776, ENUM-GAP1/DROP-COVERED4, CAPPED0.

The oracle already excludes a continuation land when its corresponding land-drop
plan is offered or observed. Its TapsContinuationLand check identifies the
starting hand's physical card numbers. A fetched land has a different number,
so the check loses the relationship across the fetch/shuffle. A reduced test
retains a genuine ENUM-GAP when the land-drop twin is absent and correctly finds
coverage when the twin's engine outcome directly covers it. Its observed-twin
control fails before the fix: test116 five of six assertions pass, claiming a
missing no-land line paid by SteamVents1 then fetchedSteamVents203.

The prototype observes actual PlayLandByName entries on the oracle's own copy:
played card id/name -> newly present land ids. No source id is predicted. The
continuation-land check follows that receipt back to the root hand's land; a
single drop's resulting sources share one origin. The play's identity joins the
existing continuation frontier context so histories with different provenance
are not silently folded. Normal land choice and payment remain unchanged. No
new mana gate, cast-order search, provider prune, ledger edit or envflag is added.

Build117 own97865rc0 and initial test117 six of six assertions pass. Build118
own89020rc0 adds the receipt memory accounting and skips provenance work in
standalone certificate replays. Focused ENUM-GAP tests7cases/59assertions pass;
full118 own46369rc0 passes4797cases/3852944assertions. Its96-game lever-off identity
check (own55747rc0) matches all six averages, digests and work totals from i27.

The exact post-fix run cyclone_land118 (own99005rc0) resolves the recorded report:
MISS/ENUM-GAP1 ->0, DROP-COVERED4 unchanged, CAPPED/UNMODELED/ORACLE-GAP0. The trace
identifies the continuation source and the land-drop twin already on the menu.
Both runs audit63plans, make394applies and256frontiers, check29gate rejects,
and play T6/digest0ca3d829da5fc1cc/work157776. Normal game queries/counters and
final fingerprint5326485707285935561 are unchanged; key/prefilter/unscoped0.
The oracle's reported time is12ms before and14ms after on this single case, which
is too small and noisy to establish a CPU trend. No in-play quality mechanism is
changed, and the existing Mirror/EDF quality issues remain.

i31 SHA256 `9bcaedd320d2ddb5f8c457f8fc9ac6a30763ad526f8aa54962892eac1c8797ff`.
Final build119 own8576rc0 changes only trace wording, naming the actual fetch origin.
Focused7cases/59assertions pass, and exact cyclone_land119 own5181rc0 repeats the
uncapped MISS0 with identical game, work and oracle applies/frontiers. Its trace
says SteamVents46 **from ScaldingTarn40**, and identifies the land-drop plan already
on the menu. Sourcec7882aa16; metadata land119.json. Final i32 SHA256
`085b1305f3108f0058f0f89a0b9d10251050cffa5acae955e603e7c2110d94a6`.
References117 own92619rc0: all145trees safe.

This is an oracle repair, not a new payable line or a strategic waiver. It extends
the existing continuation-land check and keeps each land-drop twin audited on its
own. No mana-clean ledger edit is made. One recorded T2 report is resolved; full-game
Cyclone closure, broader admission, source-birth and unknown-continuation coverage
remain separate work.


## 29. Preserve the existing fresh-Treasure policy in certificates

Mirrorwing950363 was a recorded current-engine quality deficit: i32 off and
augment without certificates winT6, while both certificate arms winT7. Four-arm
mirror_quality120 (own60553rc0) reproduces it exactly. Full logs show the first
change onT1: off develops Ignoble Hierarch, while the certificate arm holds it.
OnT2 the latter plays Rootbound Crag, Gold Rush, then Hierarch. Gold Rush permits
up to one target; an untargeted cast is legal. A target-dependency hypothesis was
rejected after reading the card data. FD/search trace121 preserves all digests
and work totals; the preflight observer restores decision/game/work counters, so
its CPU alone cannot be blamed for the work-budget loss.

### 29.1 Rejected ordering experiment and independent baseline

A temporary Mirrorwing provider ordering tried a lands-only-board, untargeted
negative Treasure spell plus an already payable creature after other plans. It
removed no plan. Build122 succeeds; i33 SHA256
`2021d9ff8dcd3979f4ddf35d879eacc9c8f481be77a0ec29e3078da854dc19aa`.
Its global per-process MTG_MW_TREASURE_PAIR_LAST=0 control (own43475rc0) preserves
all four baseline outcomes/digests/work. At1 (own70331rc0), both certificate arms
still winT7, and work rises91728 ->114278. The experiment is rejected and removed
from source/header; its draft remains only in scratch. No new flag or provider
heuristic is retained.

Independent baseline ip1000mirrorbase123 (own56037rc0), seeds955000..955999, has
1000games per arm: off4.097, ideal4.099. Slower:955118T4->5,955552T5->6,955926T6->7;
faster:955610T5->4. Whole ideal CPU+39.7% (343118/245604ms), all prototype work and
runtime noise included. This fresh sample is separate from the repeatedly used
950000 control. It confirms a per-deck deficit before the proposed fix.

### 29.2 Reuse the original spending doctrine

SpellEffects.h documents the USER's original rule and its motivation: a magnetless
Gold Rush's fresh Treasure is banked; negative same-turn ramp had made the search
prefer worse lines. FreshHoldActive, PaySacSpendableNow and FreshMintSpendableNow
are the canonical policy. Explicit freshmode=1, a live copy engine and exempt ETB
Treasures retain their existing releases. Current FSLineWin v2 admits the explicit
release when it realizes a win within the horizon; older comments saying only a
this-turn lethal is admissible are stale.

A new resource fixture first proves both legal payments through strict engine
certificates: GoldRush->Hierarch consumes the Treasure on Forest+Crag, whereas
Hierarch alone ends with the same body, Gold Rush retained and one untapped land.
It does not claim universal dominance or erase spell-cast history. Then it checks
policy separately: a final-plan certificate with freshmode0 must not spend the held
mint, while freshmode1 remains payable. Before the fix, test125 passes27/28 and
fails exactly the freshmode0 rejection: PlanCertificateScript returned true.

The safe scripted pre-tap now calls the existing PaySacSpendableNow predicate on
the actual source and board. It does not invent another resource estimate or
another policy. Strict oracle replays and human manual taps remain legal inspection;
the safe autonomous certificate respects its plan's spending context. No new cast
order/choice/flow/search site, envflag or budget change. Two old positive payment
fixtures now state their freshmode1 release explicitly rather than silently relying
on the bypass. This is a correction to certificate validation, with no resource-flow
or source-effect rewrite.

Build126 own14394rc0; its focused run catches the second old fixture's implicit
release. Test-only build127 own5167rc0 fixes that fixture; selected resource tests
43cases/1016assertions pass. i34 SHA256
`968b67d564493266fb2114803ecabc8c08f325996d1d67a1fd77201c083ea13d`.
Mirror focus126 own91854rc0: all four arms now winT6 with the off-engine digest
bead02e5c1c61b8a. Off/augd work is unchanged; certificate arms use104085 units.
This is a focused recovery, not evidence of overall quality closure.

Full127 own6369rc0 passes4798cases/3852972assertions. Audit128 own19096rc0
completes144games/18jobs across nine decks: every win turn and final fingerprint
matches audit110; key/prefilter/unscoped checks remain zero. Its eight-game samples
do not exercise the motivating held-mint path.

Independent rerun ip1000mirrorfresh129 own66136rc0 completes2000games/2jobs.
Off is identical in mean4.097, digest18a64d404b7d4eb8 and4051174work units.
Ideal remains4.099, digest94ffeb4f121cdb54 and4265522units. Against i32,
955552 recoversT6 ->5, while955701 becomesT4 ->5; four other final fingerprints
change with identical win turns. Relative to off the slower games are now955118,
955701 and955926, with955610 faster. Whole ideal CPU+39.6% (315313/225845ms),
including all prototype work and runtime noise. This is the fresh baseline's
rerun after diagnosis, not another independent validation sample. The per-deck
quality deficit remains. The repeated nine-deck control is reported below.

Gate eligibility may still expose held-source candidates before final validation;
this fix does not claim every policy boundary solved. No adoption/default/GT/ledger
change. References122 own74859rc0: all145trees safe.

### 29.3 Final repeated quality control and cost

ip500fresh130 own45511rc0 completes27jobs/13,500games at32workers, Release with
MTG_PGO=0 in every arm. Against ip500priority111, only Mirrorwing950363 changes
win turn: both certificate armsT7 ->6. Four other Mirrorwing fingerprints change
with equal win turns. All4,500 off outcomes/fingerprints and all nine off job
averages/digests/work totals are identical. The other eight decks' augmented win
turns and fingerprints are unchanged.

| deck | off mean | certificate mean | ideal mean | whole ideal CPU vs off |
|---|---:|---:|---:|---:|
| Sea Creatures | 5.702 | 5.700 | 5.700 | +49.7% |
| Jumbo Cactuar | 4.054 | 4.054 | 4.054 | +25.1% |
| Elves | 4.176 | 4.170 | 4.160 | +32.3% |
| NivMizzetCombo | 4.438 | 4.434 | 4.434 | +40.7% |
| Eldrazi Displacer Flicker | 4.006 | 4.002 | 4.000 | +41.9% |
| Accomplished Alchemist | 4.908 | 4.906 | 4.908 | +32.5% |
| Mirrorwing Dragon | 4.174 | 4.174 | 4.174 | +56.8% |
| Goblins | 3.740 | 3.740 | 3.740 | +17.9% |
| Fungus | 4.554 | 4.554 | 4.554 | +12.4% |

Every per-deck average meets off in this established repeated control, not a fresh
validation sample. The independent Mirrorwing sample above still fails the bar.
CPU is the whole prototype, including other added lines and runtime noise; this
run does not isolate the seven-line guard's marginal cost. Major overhead remains.

All-off identity131 own26116rc0 checks96games/sixjobs against ident_policy101:
averages, digests and work match. It uses two small-lane workers beside the full-core
quality job. The earlier32worker identity129 had complete matching stdout, but its
own terminal handle was lost in compaction; the explicit repeat preserves that exit.

Traced diagnostic131 own98520rc0 completes12games/fourarms on three slower seeds.
955701 is already slower in augd, with or without certificates: T1 holds Mystic,
then winsT5 versus offT4. On955118 only ideal is slower; T4 casts Gold Rush and a
second Zada instead of land plus Gold Rush. On955926 only ideal is slower; T2 Gold
Rush before land and draws replaces the old damage line. These are observations
for further diagnosis, not causal proofs or new strategic exemptions.

| contained change | recovery evidence | existing-case rework | remaining limit |
|---|---|---|---|
| SAFE pre-taps respect the existing fresh-mana policy | red freshmode0 certificate now rejects; freshmode1 passes; Mirror950363 recoversT6 | two positive fixtures explicitly pin their intended release; no earlier resource-effect model changed | independent Mirror mean still +0.002; gate/context and whole-prototype CPU remain open |

Source ce0a17d0c is pushed to the WIP branch. Windows run48683010614 is pending,
watched with gh run watch --interval60 --exit-status; it has not validated this
source yet. Older queued6580 run48676127731 was superseded/cancelled (own watcher8198
exit1), not a build failure. The running e7d run48672079859 remains separate.
Metadata: fresh128.json, fresh129-quality.json and fresh130-quality.json. No
adoption, shipped default, ledger or ground-truth change; the full-gamut goal stays
active.

## 30. Recording apply and committed payment must agree

### 30.1 A measured lockstep failure

Mirrorwing955118 is slower only in ideal mode: T5 versus T4 for off/augd/augpc.
All arms report zero binding budget tests. Trace133 (own59663rc0, two games,
two small-lane workers) reproduces the old digests/work. The ideal arm commits a
verified T4 line on T1. Its FD replay predicts T4 opponent life -1; actual play
leaves5. This is a concrete payment/execution mismatch, not evidence for a new
provider prune or a diagnosis of budget churn.

ApplyPlanDirect skipped the plan-level certificate whenever a recording sink was
present. FSLineWin and FD both use that sink. AIEngine installed the certificate
when executing the committed line. In the fixed Gold Rush -> second Zada line,
the ordinary payer spends the copied Treasures and preserves the mana creatures.
The certificate retains two Treasures and taps both mana creatures. Both payments
resolve the spells, but the ready attackers and resulting combat damage differ.
Certificate legality alone did not establish that search scored its payment.

The reduced resource test compares the existing public apply and recording apply:
Forest/Forest/Mountain, Ignoble Hierarch, Elvish Mystic and Zada; hand Gold Rush
(targeting board Zada) and another Zada. Both hands empty, but the ending battlefield
sizes differ8 versus6. Build134 own44372rc0; red test134 fails exactly that comparison
(14/15 assertions pass). No duplicate-legend or early-Gold-Rush heuristic is added.

### 30.2 Intermediate repair and focused validation

The recording-sink exclusion is removed. Public ApplyPlan accepts an optional
recording vector so SAFE validation can exercise the search's actual route. A
certificate must pass both recording and committed SAFE applies, with every entry
consumed and no dropped action, before either route installs it. The existing strict
replay remains. This adds one complete engine validation, not an order or payment
choice search. Node-capture/resume and post-combat-tail guards remain explicit
boundaries; this change does not claim those segmented applies solved.

Build135 own50103rc0 succeeds (432 objects after the public header change).
Selected resource tests pass44cases/1055assertions. Full135 own78619rc0 passes
4799cases/3853011assertions. Frozen i35 SHA256
`b73253fd86a121c743fc54fd157f297a57eccd84d77ad29859c138908f3dc0bb`, source9117075f3.
Focus135 own7667rc0 completes12games/fourarms across the three slower seeds.
955118 now winsT4 with off digest9965ed8c6b6a5d94. The other two slower seeds remain
unchanged. Checked nine-deck audit136 own99854rc0 completes144games/18jobs with
all win turns/fingerprints unchanged and key/prefilter/unscoped checks zero.
Certificate asks/passes/failures use different populations now that recording
applies participate; raw totals are not paired verdict comparisons.

All-off identity138 own52985rc0:96games/sixjobs, two small-lane workers alongside
the full-core quality job. Every average/digest/work total matches ident_policy101.
References134 own74077rc0: all145trees safe. Every lever remains default off;
no adoption, ledger, ground-truth or shipped search-budget change.

### 30.3 Diagnosed independent sample and draw control

ip1000mirrorrecord137 own25635rc0 completes2000games/twojobs at32workers.
Off stays4.097 with identical outcomes/fingerprints/digest/work; ideal improves
4.099 ->4.098 versus i34. Only955118 improvesT5 ->4;955586 changes its fingerprint
with the same win turn. Relative to off,955701 and955926 remain slower,955610 is
faster. This is a rerun of the previously independent sample after diagnosis, not
fresh validation. Whole ideal CPU+43.9% (359373/249748ms), including all prototype
work and runtime noise. The quality bar remains unmet by0.001 on this deck.

The earlier draw witness30024008/gi24008 is checked on both CURRENT snapshots,
i34 andi35, T2 oracle only: draw_record139-old own69513rc0 and-new own35606rc0.
Each winsT3 with digest5217ac2bac44421f/work86/finalfp15443097959821032459.
Each reports36APPLY-DROP and zero passing/rescued plan certificates; neither has a
capped/unmodeled report. The historical i4 draw recovery28 ->0 is **not current i34
behavior after the fresh-hold repair**. Both current snapshots reject held-mint
certificates. No additional drop is caused here by the recording repair, but this
control cannot be described as preserving a currently live28-report rescue.
The positive draw unit still proves the explicit freshmode1 payment. Legal-query,
autonomous-policy and oracle interpretation remain open boundaries; no waiver is
added for this seed.

Counterfactual diagnostic140 own21659rc0 sets only the existing fresh-hold flag to0
on i35. APPLY-DROP36 ->0; the old chain now pays every relevant line, with zero
A gate admissions or certificate asks. It keeps the sameT3 win/digest/final state
(work78 versus86). This isolates a policy/admission context, not a missing mana
effect or proof that certificates rescued those36 lines. Normal holding policy is
unchanged. The dork-only witnesses and the colour-fixing cantrip witnesses need
separate retained-alternative or existing-release-branch evidence; no broad Gold
Rush waiver follows from this diagnostic.

The repeated nine-deck500game control138 own38932rc0 completes13,500games/27jobs.
This intermediate changes13outcomes/fingerprints versus i34, including nine slower
arm-games: EDFaugpc950025/950068/950196/950336, EDFideal950068/950196/950336, and
Sea950318 in both certificate arms, each one turn later. EDF certificate mean rises
4.002 ->4.010 versus off4.006; ideal4.000 ->4.006. Sea certificate/ideal5.700 ->5.702,
equal to off. Other deck means are unchanged; four other fingerprints change at
identical win turns. All4,500 off results/fingerprints and nine off average/digest/work
totals match. This intermediate fails per-deck quality; metadata138 preserves it.
No adoption claim follows from the focused Mirrorwing recovery.

### 30.4 Preserve complete ordinary payments; repair actual drops

The next implementation keeps the consistency repair but first checks the ordinary
whole apply on an isolated copy. A complete ordinary payment is retained in both
search and execution. An incomplete apply may use A's complete certificate from
its original board, with both SAFE context checks. The witness generator remains
independently callable. This changes execution selection without adding a provider
prune, resource approximation, cast-order search or flag.

The ordinary check's depth scope suppresses recursive certificates. Existing
CheckScript isolates observations. New repair=probes/complete/ns accounting keeps
this validation frequency/cost separate from the existing certificate counters.
A retained-payment unit and a real old-payer-drop Cloud/Douser unit cover both
paths. Build141 and validation are pending; this policy is not yet quality-cleared.

### 30.5 Serve certified tap-ahead in the actual executor

The repair-only policy by itself does not recover the intermediate's EDF/Sea
losses: focus143 completes27games and preserves those slower results. EDF950196
is another actual execution mismatch. Its new search commits a verifiedT4 line,
but actual execution winsT6; off winsT5. T3's selected Cloud + Emiel plan is paid
in simulation, while the real game leaves Emiel in hand.

The board is Yavimaya Coast and Mariposa Military Base enchanted by Fertile Ground.
The certificate banks white before Cloud, pays{1}{U}, untaps the lands and pays
Emiel's{2}{W}{W}. Diagnostic145 confirms the executor installs the four-entry
certificate. Existing real-payment trace146 then shows its first bill meets
next0/4 entry=tap-ahead and abandons the script. Search/preflight reaches that same
bill at next1/4. CastSpellFromHand ran heuristic tap-ahead without serving the
certificate event; ApplyPlanDirect already served it. Temporary diagnostic
additions using the existing trace flag are removed after capturing this proof.

The actual AIEngine test commits that fixed plan through MtgTestSeam and resolves
the real stack with EffectHandler. Its recording apply resolves both creatures;
the executor leaves Emiel in hand. Red147 fails two live-state assertions,12/14
pass. This replaces the unsuccessful fixture drafts: Cloud/Douser's direct-only
certificate is currently unpayable, an initial dual-land draft used an absent card,
and the corrected dual-land draft is already payable by the ordinary engine.
Those failed fixture premises are not new engine bugs or source regressions.

AIEngine's ritual and ETB-untap branches now serve the same TakeEngineStep /
ScriptedTapAhead / EngineStepScope protocol as ApplyPlanDirect, retaining the
existing TapAheadUndo rollback. No resource formula, new flag, provider heuristic
or search branch is added. Build148 own40745rc0 succeeds. Resource tests pass
45cases/1065assertions, including the live executor. Full148 own89124rc0 passes
4800cases/3853021assertions. Frozen i37 SHA256
`046243f88572c94cabe80ebfc0bccaf45eaa843feffe81f05e9559a83f639d7e`.

Focus148 own97538rc0 completes27games. EDF950196 now winsT4 in both certificate
arms, versus i34T5 and intermediateT6. Mirror955118 staysT4. The other focused
slower games remain open, including EDF950025/950068/950336 and Sea950318.
Checked audit149 own58564rc0 completes144games/18jobs, with every win turn/final
fingerprint unchanged versus128 and key/prefilter/unscoped checks zero.
The new ordinary-payment probes record augpc3498/2540 and ideal3477/2735
probed/complete in that audit. repair ns uses the steady clock, not a separately
isolated thread-CPU measurement; whole-prototype CPU is reported by the game timer.

Final Mirror150 own27398rc0 completes2000games/twojobs: off4.097, ideal4.098.
Only955118's win turn/final fingerprint changes versus i34, T5 ->4. The other
999 ideal results/fingerprints match. Off averages/digests/work match. The full
repeated nine-deck control151 and final all-off identity are running.

### 30.6 A successful land-first drop is already part of the executor board

The intermediate full control151 completes13,500games/27jobs (own5540rc0).
Every per-deck mean meets off, but the remaining individual losses are still
visible: EDFaugpc4.006 versus off4.006 and ideal4.002; Sea both5.702. Against i34,
EDF950196 improvesT5 ->4, while950025(augpc),950068/950336(both) and Sea950318(both)
remain slower. This is a checkpoint, not closure of execution mismatches.

Trace152 own95830rc0, three games/one small-lane worker, shows950068 also commits
a verifiedT4 line but actually winsT5. Its T3 plan plays Conservatory, Cloud and
Emiel. The executor has already played Conservatory before asking for payment.
The certificate checker correctly rejects a second land drop; the executor was
asking it with the original pre-drop plan instead of the remaining apply. The
same guard that prevented Elves' virtual extra land therefore refused a legitimate
already-landed execution query. No actual SAFE payment is served on that T3.

The executor now records TryPlaySpecificLand's successful return for this call.
Only for that applied drop, an A-marked plan and certificate mode, it uses a local
payment view with the drop removed. Ideal-order realization uses the same remaining
view, copying its three existing order fields back when needed. Deferred/failed
drops retain the original contract. The duplicate-land guard is retained; no
counter-based guess, extra land projection or new future physical id is introduced.

A draft expansion of the earlier live unit was rejected: adding a tapped
Conservatory made the ordinary core payer complete that fixture, so its requirement
that the repair helper return a certificate was false (test15322/23 pass). It is
not a red proof of this defect and is not retained. The actual full-game witness152
is the before/after test for this query boundary; the live bank-before-untap unit
continues to test the other independently reproduced defect.

Build154 own27427rc0; selected45cases/1065assertions and full154 own72324rc0
4800cases/3853021assertions pass. Frozen i38 SHA256
`5544f5e3c877ef4c5cc411a510e67d11f604e990d4d04da828ded9a9ae86e679`,
sourcec256fad0d. Focus154 own48353rc0 completes27games. EDF950068 returnsT4;
950336 improves toT5 versus oldT6/intermediateT7, both certificate arms. Sea950318
returnsT5/off digest. EDF950196 keeps the recoveredT4. Only the non-ideal diagnostic
arm's EDF950025 remains slower among these EDF/Sea focus games. Mirror955118 stays
T4; its two other independent slower games remain.

Checked audit155 own23965rc0 completes144games/18jobs with identical win turns/final
fingerprints versus149 and key/prefilter/unscoped zero. All-off identity157 own94586rc0
checks96games/sixjobs: every average/digest/work total matches ident_policy101.
Final Mirror156 own98811rc0 completes2000games/twojobs: every win turn/fingerprint,
job digest and work total matches150, off4.097 and ideal4.098. New full quality157
completed with an AA regression described below. No default, budget, ledger, ground-truth or adoption change.


### 30.7 Complete plans in node-capable callers need the same payment

Quality157 completes13,500games/27jobs (own58564rc0). The land-query correction
recovers the EDF/Sea games, but AA950139/950237/950297 lose1/2/4turns in both
certificate arms. AA means become off4.908, augpc4.920, ideal4.922. This intermediate
is not quality-cleared. Its results are retained in `drop157-intermediate.json`.

Trace159 (own35008rc0, two games/one small-lane worker) reproduces950237.
Search commits a VERIFIED T4 line, yet its own FD replay fails to win onT4 and
actual execution winsT6 versus offT4. The main-phase search caller passes a
breakpoint-capture object even for plans that cannot open a hosted breakpoint.
That pointer excluded certificates unconditionally. Its ordinary payer silently
held Crab Umbra, whereas the recording replay and actual executor paid it onT2.
The search therefore selected a plan using the state of a different payment.
This is not evidence for an early-Crab prune or another cost approximation.

The guard now uses the existing canonical hosted-site predicate:
`(PlanOpensBreakpoint(state, executable) & BpNodeHostSites()) == 0`.
A complete plan in that caller uses the same repair helper as other complete
applies. Plans that really can capture a pending prefix and resumed segments remain
outside this path. A negative bp_choice alone would be insufficient: base plans
can pend at a hosted site. No new flag, priority, order branch or heuristic is added.

Build160 own12150rc0; resource45cases/1065assertions pass. Frozen i39 SHA256
`73f07785f436828a5cf7a82ea91996cdef4884924aecb9d753a5a982726f4a4e`,
source0bb84fed8 / src tree72abec7111a8634fb3560779ef030cb62734144d.
Focus160 own38075rc0 completes36games/36jobs with two small-lane workers.
All three AA seeds returnT4 in both certificate arms. The EDF/Sea recoveries and
Mirror955118 remain. Trace160 own88256rc0 repeats the original trace: search's
T4 line now also winsT4 in actual play, using a different valid continuation.
Checked audit160 own35202rc0 completes144games/18jobs: every win turn/fingerprint
matches155 and key/prefilter/unscoped checks remain zero. Full160 own74356rc0
passes4800cases/3853021assertions. Off identity161 own63411rc0 checks96games/sixjobs:
all played/average/digest/work fields match101.

These four corrections rework the new certificate execution integration across
its callers; they do not introduce four new mana mechanics. The recording-only
repair first exposed EDF/Sea losses; the actual tap-ahead repair recovered one;
the applied-land repair recovered the others but exposed the complete node-caller
mismatch. Intermediate regressions are retained rather than counted as clean
mechanic recoveries. The original engine's Aura/untap cases remain requirements.


### 30.8 Final repeated quality control for the four execution corrections

Quality161 own66549rc0 completes13,500games/27jobs on i39,32workers, Release on
both sides. Every per-deck mean meets off. Compared with i38, six AA arm-games
recover the three slower seeds; ten win-turn/fingerprint pairs change in total.
Compared with i34 before the recording correction,41pairs change, five win turns.
No default or search-budget change is involved.

| deck | off mean | certificate mean | ideal mean | whole CPU vs off, certificate / ideal |
|---|---:|---:|---:|---:|
| Accomplished Alchemist |4.908|4.906|4.908|+40.0% /+44.9%|
| Eldrazi Displacer Flicker |4.006|4.000|3.996|+34.9% /+46.3%|
| Elves |4.176|4.170|4.160|+37.3% /+30.1%|
| Fungus |4.554|4.554|4.554|+9.3% /+8.5%|
| Goblins |3.740|3.740|3.740|+8.1% /+13.0%|
| Jumbo Cactuar |4.054|4.054|4.054|+23.8% /+27.7%|
| Mirrorwing Dragon |4.174|4.174|4.174|+35.7% /+34.5%|
| NivMizzetCombo |4.438|4.434|4.434|+36.5% /+40.6%|
| Sea Creatures |5.702|5.700|5.700|+47.2% /+49.0%|

CPU is summed game thread CPU, including changed search work, rather than isolated
solver cost. The helper's repair timer is steady elapsed time and is not substituted
for this measure. Overhead remains substantial and needs exact mitigation after
useful recoveries are established; it is not hidden by increasing a search budget.

Individual slower games versus off remain: AA950213 in both arms, AA950251 in the
ideal arm, EDF950025 in the non-ideal arm, Niv950094/950350 in both arms. Niv950094
has no budget binds; the others do. The independent1,000-seed Mirror sample is a
separate quality obligation. Neither this even-or-better control nor the passing
144-game audit establishes full-game mana completeness or adoption readiness.


Independent Mirror162 own70317rc0 completes2,000games/twojobs: every win turn and
final fingerprint matchesi38. Off average/digest/work remains identical; ideal
work changes while its digest stays identical. Off4.097 versus ideal4.098 remains
an independent quality deficit. Whole ideal CPU is+45.0% in this repeat. The
nine-deck control's passing means do not cancel this failure.

## 31. Refresh affordable full-game residuals before extending the model

The old T2-only census cannot establish later-turn completeness, and its draw
recovery counts predate the fresh-source policy correction. Current frozeni39
therefore runs a separate full-game oracle sample using the existing `s8/conv.py`
driver. Ten historically issue-bearing decks with ledger cost below1.1s/game get
100seeds each in off and ideal arms. Manifest inputs retain their ledger
seed/game-index pairings, with25-game chunks. Historical cost estimate is496core
seconds per arm; it is a sizing estimate, not a current runtime promise. Heavy
AA/EDF and other expensive oracle decks remain excluded. No cap, budget, ledger
or ground-truth change is made.

`c27-cheapfull` own73362rc0, engine DONErc0, completes80/80jobs and2,000games at
32workers/40GB under the heavy lock. Every job's count matches its manifest.
`logs/mana-proto-a/conv27/` retains exact inputs, scope, per-deck counters, job
results and every issue line. Both arms report the same residual counts:

| deck | admission gap | payer drop | order report | oracle gap |
|---|---:|---:|---:|---:|
| Creature Giving |1|0|0|0|
| Midrange Burn |2|0|26|0|
| Stompy Surprise |0|3|0|0|
| Morph |0|0|0|1|

No CAPPED/CAPPED-DECISION or UNMODELED report occurs in this sample. No issue is
observed on Angels,1DropBurn,Dragons,TreasureHunt,StuffyDoll or SeaCreatures in
these100seeds per arm. This is not a clean-deck/69-deck verdict, nor proof that A
models every mechanic in these decks. A did not recover these residuals.

Next exact witnesses, before choosing an implementation:

- CreatureGiving seed30138040 / game-index138040, T3: CropRotation + SuturePriest +
  CropRotation. The engine witness includes a new ForbiddenOrchard. Trace the
  queried board, actual action order, gate reachability and source lifetime;
  do not assume the missing boundary is source birth before tracing it.
- MidrangeBurn seed30105035 / game-index105035, T3: landMountain + ChainLightning +
  SkewerTheCritics + ChandrasIncinerator. Its witness spends three red payments.
  Dynamic spectacle/damage reduction is a concrete cost-event lead; reuse the
  canonical cost readers rather than another burn-specific payability formula.
- StompySurprise seed30036087 / game-index36087, T3: NaturalOrder's undeclared
  continuation loses CallOfTheWild. Oracle requires earlier source taps and a
  different sacrifice body. A complete declared line does not describe this
  prefix/continuation boundary; keep it separate from unmarked simple-plan retry.

The26order reports cluster on MidrangeBurn30105017 T5, including loyalty and
Lavamancer actions. Keep the actual witness before deciding whether an order is
useful or an intentional strategic exclusion. Morph's oracle gap is a harness
coverage obligation. None is waived by a broad card-name or provider exception.


Initial scope163 traces reproduce both admission witnesses, two games per deck,
one small-lane worker per deck for readable output. Crop own99170rc0 and Burn
synchronousrc0 both finish; off/ideal actual games still matchT4 and final states.
All augmentation gate asks in these two games are scalar-prefilter refusals:
Crop23/23, Burn14174/14174. Existing prefilter-check diagnostics164 (Crop own85527rc0,
Burn synchronousrc0) run the full route behind those refusals and reportpfu0,
unchanged turns/fingerprints/work. Neither complete missing line appears in the
resource trace; this is an early-admission lead, not proof that adding a birth or
a cost event alone will recover it. Next inspect the scalar walk and exact candidate
query before choosing the model change. Existing duplicate-card/partial-apply
trace passes are not treated as complete engine witnesses.


## 32. Conditional bills proved by the engine (2026-12-11)

### 32.1 Recover the original engine's cost behavior

The affordable census exposes two Midrange Burn lines that the engine already
pays: Chain Lightning → Skewer the Critics → Chandra's Incinerator, and Lightning
Bolt → Skewer → Incinerator, each from three red sources. Their initial nominal
bills exceed that supply. Spectacle and damage reduction change the later bills.
These are existing engine capabilities to preserve, not newly implemented rules.

The reduced first fixture proves that distinction. Ordinary complete apply pays
all three cards and records six noncombat damage; A answers Unpayable. Red166
passes13/14 assertions, failing only A's payable requirement. This gives a small
engine witness before changing admission or introducing another cost formula.

### 32.2 One relaxed witness, with complete engine proof

The prototype first tries the nominal resource model. Its complete witness must
pass strict engine replay and both SAFE apply contexts (recording and committed).
When that cannot prove payment, one further invocation of the existing solver
route uses fixed optimistic bills: the canonical spectacle bill for a matching
coloured shape, and zero generic for damage reduction. Different coloured modes
have only the zero lower bound here. These are optimistic demands, not predictions
of actual damage or unconditional payable verdicts.

A relaxed payment is admitted only after the actual engine realizes it through
all three checks. A failed witness returns Unmodeled; it does not claim that the
legal line is impossible. There is no enumeration of cost amounts or new cast
permutation search. The extra invocation can still use the solver's existing
configured order/choice route, so its work is reported separately. Keeping a
complete nominal witness first preserves already working payments.

This avoids another damage/spectacle approximation. It also has clear limits:
an intermediate actual bill can differ from both tested bills; a failed selected
allocation does not exhaust all legal allocations; other dynamic cost families
and genuine continuation segments remain open. This is not full cost completeness.

The engine proof reads more of the board than A's resource key. Such queries
therefore bypass both full and fast model memos, even when the input bill is
already cheap. Tests change the engine's damage history while holding source and
nominal-bill data fixed, including pre-credited cheap pins; the former proof cannot
be reused. Candidate summaries and odometer credits use the same lower bills.
Their cache also keys the candidate-list cost context.

The former SAFE helper is moved unchanged from Play.cpp to shared
`CheckSafeScript` in Certificate.cpp. Both the final-plan installer and this
prototype use it. No new environment flag, default, provider ranking, search
budget, ledger or ground-truth change is introduced.

### 32.3 Extra attempt and cost for user review

`bill=` reports physical calls / extra solver calls / engine proofs / relaxed
passes / proof elapsed ns / extra-solver elapsed ns. The `bill-proof` and
`bill-relaxation` ChoiceUse rows expose the added attempt. These timers use the
steady clock; whole-game CPU is measured separately. Counters include repeated
queries and diagnostic work, not unique lines or selected live plays.

Broad trial i40 (`cd41c30b9`) recovers the first oracle witness but fails quality:
500 games on each of Midrange Burn,1DropBurn and ModernRWBurn, off/pc/ideal,
4,500 games total. Midrange is off4.358 versus4.362 in both prototype arms, with
950361 and950446 each one turn slower and no faster game. The other two deck
means stay3.668 and3.784. Its Midrange ideal arm makes749,333 extra solver calls,
731,783 engine proofs and4,719 relaxed passes. Prior-source i39 repeats the same
inputs with every mean matching off. Source-specific metadata preserves both.

FD/RP trace175 confirms that the two losses start with different earlier choices
under the existing search budget. They are not another verified-T5 claim that
executesT6. Pure replay time is not asserted to explain deterministic budget work.

A second experiment separates coupled damage-discount lines from standalone
spectacle discovery. It restores all three means and every win turn against off,
while retaining the first recovery. This does not establish a general strategic
prune or resolve standalone spectacle. No allowance or card-name waiver is added.
In that i41 control, Midrange ideal CPU is+37.6% versus off, compared with+21.4%
for prior i39. Its526,607 extra calls yield1,516 relaxed passes. This substantial
waste remains a concrete engineering cost to mitigate, below quality in priority.

### 32.4 Correct the query's order before judging the broader family

The second census witness remains after that scope experiment. A reduced fixture
with the real Midrange provider shows why: the ordinary plan pays; its compiled
query starts with Bolt and A proves payment; a literal Incinerator-first query
correctly stays Unmodeled. Only the subset gate fails (red18214/15 assertions).
The gate was fabricating a searched-order plan from an unordered candidate list.
That changed the question relative to actual execution.

For the conditional family, the subset query now uses an ordinary plan so the
existing compiler applies the provider's established order. The same family
already bypasses the fast model memo. A shared structural classifier supplies the
caller; no new ranking rule or fallback permutation is added. Literal Fixed
queries retain their order. The reduced test also covers the consider caller.

Coupled source `cd100e385` / frozeni42 builds successfully (183 own41175rc0), with
50 resource cases/1154 assertions passing. Full184 own14278rc0 passes4,805 cases /
3,853,110 assertions. Focus184 own41445rc0 runs both witnesses in both arms: each
ENUM-GAP falls1off →0ideal, with actual T4 and final state unchanged. Key,
prefilter and scope checks remain zero. All repair probes on these games find a
complete ordinary payment; this recovers admission without replacing that payer.

Final coupled quality184 own83350rc0 completes4,500 games/9 jobs at32 workers:
Midrange4.358,1DropBurn3.668 and ModernRWBurn3.784 in every arm, with every win turn
matching off. Midrange ideal CPU is+39.3%;522,494 extra calls yield9,697 relaxed
passes. This is more useful recovery than the misordered query, with eight final
fingerprint changes versus i41 and no win-turn change. Audit185 own60181rc0 covers
192 games/24 jobs across all12 decks; all win turns/final states match179 and
key/prefilter/unscoped checks are zero.

The preceding i41 nine-deck control180 own1933rc0 completes13,500 games/27 jobs:
every win turn, final state, job digest and work total matches i39/control161.
Bill work is zero on all nine decks. This is distinct from the final three-deck
cost-family control, not an18,000-game run on one binary. Independent Mirror's
previous+0.001-turn deficit remains open; this feature does not clear it.

Before retaining the narrower scope, a broader trial was repeated with
the corrected native query order (results below). The earlier broad failure combined capability
expansion with the query-order defect. It is not sufficient evidence by itself
that standalone spectacle recovery is undesirable. The coupled checkpoint remains
available if the corrected broad trial fails. No adoption decision follows.


### 32.5 Completed full-game sample and corrected broad trial

The same full-game inputs are repeated after each contained change. Both runs
finish80/80 jobs and2,000 games, with driver and engine exits0,32 workers and
40GB cap. Their exact inputs, counts and issue lines are committed under
`conv28-cost/` and `conv28-order/`.

| sample | admission gaps off / ideal | payer drops off / ideal | order reports off / ideal | oracle gaps off / ideal |
|---|---:|---:|---:|---:|
| prior i39 / conv27 |3 /3|3 /3|26 /26|1 /1|
| cost proof i41 /181 |3 /2|3 /3|26 /26|1 /1|
| native query order i42 /186 |3 /1|3 /3|26 /26|1 /1|

The remaining admission gap is CreatureGiving's CropRotation line. Stompy's three
drops, Midrange's26 order reports and Morph's oracle gap remain. There are no cap
or unmodeled reports in these inputs; six of the ten sampled decks have no issue.
That is not a69-deck clean verdict, and the current prototype is not adopted.

The corrected broad family is also tested rather than assumed bad. Frozeni43
uses the canonical query order for spectacle-only as well as damage-discount
queries. It retains both focused recoveries and passes50 resource cases /
1,156 assertions. But quality188 (own43875rc0,4,500 games/9 jobs) still loses two
Midrange turns per arm:950180 T7→8 and950446 T5→6. Its mean remains4.362 versus
off4.358, with no faster game. Those differ from the first trial's lost pair;
we do not claim the earlier trace explains the new950180 choice.

The broad edits are therefore removed, preserving their exact patch against
`cd100e385`, frozen binary hash and per-game results in `native188-rejected.json`
and `native187-rejected.patch`. The worktree returns to the validated coupled
implementation. Build189 own47026rc0 rebuilds that exact source after restoration.
Standalone discovery remains unresolved, not strategically waived. A future
extension needs its own useful-line and quality evidence.

### 32.6 Remaining design work

This approach improves recoverability without implementing a second damage or
spectacle engine, but minimum-bill witnesses are not a universal dynamic-cost
model. Better proof reuse or stronger canonical bills are needed to avoid the
many failed extra attempts. A resource-key cache is insufficient for an engine
proof; exact board/context and full plan semantics must be accounted for.

For unsupported source births, a separate option is a fixed ordinary-engine
witness before adding a parallel event approximation. H6's existing engine wrapper
already makes an unsearched apply, unlike the rejected payment-search prototype D.
It is not yet a production fallback: finite payment receipts, declared-action
closure, both apply contexts and unknown-continuation boundaries need explicit
proof. In particular, H6's no-drop result alone is not enough, and its treatment
of a line that dies must not be carried into an autonomous payment proof.

Before adding source-birth machinery for CreatureGiving30138040 T3, compare the
missing line's value with the retained line. Session28 below records that check.
Only a useful missing line warrants the additional machinery; the family remains
open even if one sampled line cannot improve the objective.
Keep the stopped c8 tail stopped. Other source/outlet lifetimes, guarded bills,
compound loops, shared life/fees, genuine captured/resumed segments, old-admitted
payer recovery and independent quality remain completion obligations.

## 33. Check the value of the next missing line before expanding the model

The ordinary i42 engine, all five redesign levers explicitly off, reproduces
CreatureGiving30138040 and winsT4. Single-game `--log-dir` replay191 exits0 on one
small-lane worker using the deck's shipped profile. An earlier invocation190 with
an explicit depth exits1 because the profile locks depth; it supplies no evidence.
The retained actions and resulting boards are in `logs/mana-proto-a/crop191-retained.json`.

AtT3 the engine plays WindsweptHeath, casts both CropRotations and DefenseOfTheHeart,
and holds SuturePriest. It ends with three Orchards and four opposing Spirits.
AtT4 upkeep Defense puts two MassacreWurms into play; the logged opponent life
is already-9 before main1. This is a complete existing winning alternative.

The missing no-land Suture/two-Crop line cannot winT3 from the recorded starting
board: the only new creature is the sick Priest, its two fetched Orchards supply
too few entry drains to kill from20, and the existing Birds/Warden cannot make up
that damage. Its remaining hand has Defense and Heath. Even playing and fetching
Heath afterward leaves at most two mana after the Priest and both Crops, short
of Defense's four; Defense also needs a later upkeep. Thus recovering this exact
line cannot produce an earlier win than the retainedT4. This is a state-specific
objective comparison, not a theorem that every pair of Crops is bad or that the
retained board dominates every resource of the alternative.

No new source-birth implementation, provider prune, oracle exception or ledger
resolution follows from that single example. Source-birth coverage remains open.
Use other concrete missing lines to justify its implementation rather than
spending development solely to remove this report. The all69-deck turn4 discovery
stage now broadens the population; its limits and completion are recorded in the
convergence scope document.

## 34. Broaden discovery without waiting on known oracle tails

Frozeni42/sourcecd100 runs two existing-driver discovery stages,32workers and
40GB under the heavy lock, with no oracle/search limit or default changes:

| stage | intended population | completed evidence | unfinished work |
|---|---|---|---|
| c29-t4-two | all69ledger decks,2seeds/arm, oracleT4 only |148/150jobs,274/276games |2EDFjobs already reporting unsupported tap-ahead and payment-search caps |
| c30-full-noedf |68ledger decks excludingEDF,2..10seeds/arm, full games |142/146jobs,1,128/1,150games;66complete deck samples |2AAjobs reporting macro limitations and2Galadrieljobs reporting capped payment enumeration |

Each owned engine is stopped after about10minutes on the known diagnostic tail.
Both drivers exit0 but engineDONE is-15, not0. Completed-job summaries exclude
unfinished jobs; their counters/examples and exact pending manifests are retained
separately under `logs/mana-proto-a/conv29/` and `conv30/`. A game ending beforeT4
has noT4 audit in c29. No clean-deck, held-out quality or full-gamut claim follows.

Selected c30 complete-job counts (AA's row covers only its finished seed job):

| deck / class | off | ideal |
|---|---:|---:|
| Alchemist admission |21|2|
| Alchemist macro unmodeled |3|1|
| Goblins admission |5|5|
| Beasts admission / oracle gaps |2 /43|2 /43|
| Merfolk payer drops / oracle gaps |1 /52|1 /52|
| Elves ordering drops |3|3|
| Mirrorwing admission / payer drops / ordering drops |18 /0 /1|0 /86 /1|
| Mirrorwing oracle gaps |6|6|
| Cyclone payer drops |6|0|
| Anti-Lifegain oracle gaps |8|8|
| Hinata unmodeled |68|68|
| Maze's End capped |1|1|

Counts are reports, not distinct useful lines or proven same-line recoveries.
Changed actual play can change the observed population. In particular Mirror's
GoldRush/fresh-Treasure policy boundary remains: removing an admission report
while adding an unexecutable autonomous plan is not a recovery. No broad waiver
is introduced. The complete-job paired means differ only on Cyclone's three-game
job,4.6667off versus4.3333ideal. Ledger seeds and small censored samples do not
replace the held-out controls; independent Mirror's+0.001 deficit remains open.

### 34.1 Preserve an existing native payment before extending its model

Beasts30012002T4 has StompingGround with Growth/greenSprawl, twoForests and
Thragtusk. Nykthos is in hand with Kaheera, KrosanWarchief and Packleader.
The missing Kaheera/Packleader line uses the enchanted land to pay Kaheera, then
the Forests fund Nykthos's two-mana activation. Devotion has grown3->5, so its
GGGGG pays Packleader. Krosan/Packleader is a second reported word. The native
engine already models the generic feed and per-colour devotion at activation.
A's board/inline source readers explicitly skip `mana_per_creature_feeder_generic`.

New test-only commita2ed55151 preserves the reduced native Kaheera/Packleader
payment. Build195 own80793rc0 uses two small-lane slots beside c30; the freshly
built selected test exits0 with1case/20assertions. It verifies both actual casts,
the land drop, final devotion6, empty hand, zero float and four tapped lands.
No production source changes. This is an engine anchor, not a newly recovered A
line. Ordinary replay194 exits0 atT5; scope194 own39659rc0 retainsT5/same final
state, prefilter-checkpfu0. Metadata/actions/selected traces are in beasts194.json.

This is a candidate for comparing a finite fixed-engine proof with a proper
generalized-feeder port. The former searches no payment alternatives, but needs
declared-action closure and both apply contexts: H6's empty/no-drop answer does
not suffice, and SAFE currently rejects engine=true script entries. Neither
option is implemented here. Unlike the Cloud example, additional developed bodies
and draw/reduction engines are real alternatives; their quality still needs
measurement rather than a blanket exclusion.

Before expanding that family, inspect the cheaper Mirror gate-policy issue:
strict legal feasibility may admit a held fresh mint that final SAFE payment
rejects. Reuse the existing canonical spending policy and preserve explicit
release, copy-engine and ETB exemptions; do not add a card-name prune or reject a
working combo-starting line. The current86reports make the waste measurable.

## 35. Autonomous eligibility preserves the policy and ordinary payments

### 35.1 The gate promised a legal spend that SAFE could refuse

All86Mirrorwing APPLY-DROP reports in c30 group into19seed/turn/word groups;
each witness spends newly created Treasure. Their starting boards contain no live
copy magnet or Heroism. `policy196-groups.json` preserves every group and example.
The resource solver answers legal payment; the autonomous payer additionally uses
the existing fresh-source hold. A positive legal memo was bypassing that second
contract, while the final SAFE certificate correctly refused the spend.

Red196 uses Forest/Hierarch and GoldRush/Mystic. The legal resource certificate
pays, but both cold and repeated autonomous admissions wrongly returntrue:
12/14assertions pass. No new card rule or strategic doctrine is needed.

Source543/i44 requests a witness for potentially held-source queries and validates
strict replay plus SAFE committed and SAFE recording contexts before admission.
A failed witness yields no verdict, not an impossibility theorem. Legal model
memos remain legal; a positive fast memo cannot bypass this policy check. The
gate passes its existing fresh_tag into queryfreshmode, preserving the existing
FSLine host gate for explicit release. Live/prefix copy engines, ETB exemption,
banked Treasure, explicitrelease and held/released memo reuse have positive tests.
Direct legal resource questions retain their old answer. No process flag,
payment-choice search, cast permutation or default changes.

`CheckCompleteCertificate` centralizes the conditional-cost wrapper's unchanged
strict/SAFE triple check. These are full applies and may invoke the engine's
existing continuation machinery; they are not free. `policy=asks/pass/elapsedns`
records composite checks and steady elapsed time, not unique lines, live choices
or isolated gameCPU. No verdict is cached under a partial model key as a policy
proof. i44 fullunits4808/3853188 pass; its4000-game independentMirror control
remains4.098 versusoff4.097. Waste199 repeats exactly9c30 seeds/arm,18games:
newpayerdrops86->0, withENUM18,orderingdrop1 andoracle-gap6 ineacharm. Botharms
now matchoff's jobmean/digest/work. This preserves policy; it is not18recoveries
or an oracle waiver. Failed198 assumed10seeds and produced no valid evidence.

### 35.2 Remove duplicate walk credit with the same resource summaries

The previous augmentation added all of A's optimistic gains to the old bound,
which already credits board mana and some of those gains. The existing summary
bounds A's absolute supply by `B + extra`, including its cost discounts. Sourcebee5
keeps the entire old bound and adds only `max(0, B + extra - old_bound)`.
Unsupported/unbounded bails remain. The caller's land-projected haste family
already disables this bound. This narrows unreachable walk positions, not legal
payment verdicts, and introduces no new mana approximation or heuristic.

Property fixtures enumerate every model-payable subset across mint, ritual, rock,
ETBuntap, Aura and lifegain boards under varying old credits; each remains within
the resulting bound. The complete legal mint word also verifies that an already
credited Treasure does not enlarge the walk twice. Build200 and selectedtests
pass3cases/330assertions; full200 passes4809/3853460. These fixtures are scoped
evidence, not a universal proof of every future source class.

i45 preserves all4000win-turn/final-state pairs versus i44. Whole idealCPU falls
from379.771s to316.316s, with off227.025s/227.671s in those runs: overhead about
67%->39%. Search work falls too; no budget is raised. Identity200's96games match
ident_policy101 inmean/digest/work. The18000-game12deck repeated500seed control202
meets everyoff mean. Only Mirror has nonzero policyproof work. The separate
1000Mirror control still fails4.098 versus4.097. Metadata: policy197.json,
bound200.json andbound202-quality.json.

### 35.3 A certificate failure must not discard a working ordinary payment

The policy check needed a local revision. With twoForests and Nykthos, the native
payer pays GoldRush/Hierarch using Nykthos's freeC face and leaves its mint held.
A omits that source and chooses a legal certificate that spends the mint instead.
Rejecting solely on that certificate loses an ordinary-completing candidate.
Red204 passes13/14assertions: native casts/hand removal and certificate refusal
are verified; only the autonomous admission fails.

Source306/i46 first retains the ordinary no-drop path in both apply contexts,
matching the final-plan payer's policy. If that path fails, the strict/SAFE witness
can still admit the query. `CheckScript` gains an optional recording context with
its prior default retained. Native checks have separate asks/pass/elapsedns
(`policy_native`). This retains an existing resource admission; it does not infer
a standalone native certificate, prove declared-action closure for arbitrary
unknown continuations, or implement the proposed generalized native fallback.
Those boundaries remain open. No new source math or allocation search is added.

Build205 passes; selectedtests4cases/344assertions andfull4810/3853474 pass.
The Nykthos counterexample now admits. Legal held-mint queries still pay, held
autonomous queries refuse, and the release/exemption positives remain. This is
one revised policy feature, not a third independent recovery. It extends the
shared checker without changing existing call defaults; historical rework
denominators are not silently reset. See native205.json for the failed trial,
final source/binary and actual work.

Independentquality205 completes4000games/fourarms: allprototype means4.098 versus
off4.097;955701 alone losesT4->5. Native preservation does not restore955610's
earlier gain. No causal connection between that game's changed path and the
synthetic Nykthos fixture is claimed. Whole idealCPU331.212s versusoff231.781s,
about+42.9%; composite validation is still substantial and needs mitigation.
Only86of317710ideal checks fall through a successful resource certificate rather
than a retained native no-drop path (28144native keeps,28230total passes);
these repeated-query counts are not live fallback rates.

### 35.4 Remaining quality question and final controls

Trace201 replays955701: both T1choices forecastT5 at searcheddepth3 withverified0.
Off deploys Mystic; Aholds it. Off later verifies/executesT4, while A later
verifies/executesT5. There is no demonstrated failed verifiedT4 at that first
decision. Trace203 independently records955610's lost gain: oldA'sT2 verifiedT4
executesT4; the revised path forecastsT5 and executesT5. These are search/choice
leads, not grounds for a fixed-seed exception, arbitrary prune or budget change.

Identity206's96games match101 inmean/digest/work. Mirroraudit206 completes16games
withkey/prefilter/unscoped checks0. Waste206 retains the86->0payer-drop result and
the same18legal admission reports,1orderingdrop and6oracle gaps perarm. All145
reference trees are safe (scanner202 exits0). Final control206 exits0 in its own
session83480:18,000games/36jobs,12decks x500 xoff/augpc/augideal,32workers.
Every deck mean meets off, and all18,000 win-turn/final-state pairs plus job
means/digests/work match the intermediate i45 control202. Individual slower
games remain in the per-deck report. Whole game CPU totals are4,393.097s off,
5,891.299s augpc (+34.1%) and6,126.469s ideal (+39.5%). These are Release on
both arms, not mixed PGO comparisons. Only Mirror incurs policy proof: ideal
108,302checks/6,970passes,6,961 retained by ordinary payment. Composite elapsed
10.285s includes native elapsed5.684s; do not sum nested timers or call these
unique lines. Metadata native206-quality.json and inplay/ip500native206/report.md
preserve the rows and counters. This repeated500-seed control does not erase
the separate independent1,000Mirror failure.

Full-gamut obligations and independent quality remain open. The next useful
payment family is still the scaled generic-feed source (Beasts/Nykthos), with the
preserved native witness as its anchor. The original engine's semantics should
be reused. Native proof needs actual action/payment receipts and segment closure
before it can replace a missing source model; bareH6/no-drop remains insufficient.
No ledger, oracle allowance, GT, reference or adoption change is made here.

## 36. Scaled conversion sources: preserve the allocation receipt first

The original engine already implements this family. In `SpellEffects.h`,
`IsScaledManaLand`, `ScaledManaYieldFor` and `DevotionAllColors` supply its
canonical classification and per-colour yield. Existing Beasts tests cover
hybrid devotion, colour-specific cache keys, growth between casts, land Aura
bonuses, and taking the fed mode before the ordinary payer strands a later bill.
The native fixture in §34.1 preserves the measured Kaheera/Packleader word.
A currently omits these sources in both board and land-drop compilation.

The first missing execution contract is smaller than the source model:
`PreTap::feed_color` names only a single feed unit. `ApplyPreTapImpl` deliberately
uses it only for a one-mana generic fee. A flow allocation of red plus green for
Nykthos's two-mana fee cannot be replayed while independently preserving blue.
This needs an exact allocation receipt, not another search over feed payments.

Source `432be7c13` / i47 adds an empty-by-default `feed_colors` receipt. Its
consumer checks the actual generic fee, pays the named units through
`PayCostFromFloat`, and retains the old path when the receipt is absent. Invalid
lengths, colours, a free/hybrid mode, or conflicting legacy feed metadata are
refused before payment. No oracle enumeration, source-model admission or cast
order is changed by this prerequisite; no current producer emits the new field.

Build207 and the finalized-test rebuild207b both exit0. Red207 exits1: two tests,
36/54 assertions pass. The actual pool is U0/G4 instead of requested U1/G3;
complete replay fails with a set-aside exceeding the pool. The fixture uses
Nykthos plus existing Questing Beast/Thragtusk definitions (green devotion3).
Build208 exits0 and the same tests pass2/55. A complete Clancaller/Banneret
certificate now passes strict and both SAFE contexts; deleting its receipt
still fails. Missing named units and malformed receipts leave the pool and tap
unchanged. This is a missing certificate contract, not a claim that the native
payer lacked these legal activations.

Identity208 completes96games/sixjobs and matches ident_policy101 in mean, digest
and search work. Full shared-executor tests208 exit0 in their own session96578:
4,812 cases / 3,853,529 assertions pass. The broad quality/CPU figures in §35 belong to i46,
not a new measurement of i47. Full source-model admission, its yield profiles
and any additional choice costs remain unimplemented.

The later source port must preserve these separate contracts:

- Free and fed modes share one physical tap. Fed output depends on the selected
  colour and the prefix at the activation, rather than the maximum devotion
  applied to every colour.
- Permanent arrivals change only later yield profiles. Ordinary and hybrid pips
  must reuse canonical counting; a source cannot fund the cast that grows it.
  Sacrifices, departed permanents and nonpermanent alternate modes cannot receive
  an unconditional positive arrival credit.
- The selected generic feed must be fully paid before output exists, using its
  exact receipt. A land Aura adds independently on the chosen tap.
- Memo keys distinguish every initial colour profile and later dependency.
  Current plain-land untap groups do not represent a second fed activation;
  that remains a separate explicit boundary, not implied support.
- Mode, activation time and colour choices must be counted and measured before
  adoption. Reuse the existing filter/whole-colour mechanisms where appropriate;
  do not add cast permutations or search over activation costs.

These are implementation obligations, not questions for the user or a claim of
newly recovered analyzer lines. They prevent a contained Nykthos fixture from
being reported as the full scaled-source family.


## 37. Scaled-source candidates reuse the canonical counters

The native Beasts30012002 T4 payment from §34.1 is the anchor. Nykthos's
per-colour devotion, Three Tree City's chosen-type creature count and Baldur's
Gate's other-Gate count now compile through the existing fed-source events.
The free colourless and fed faces share one physical tap. Declared permanent
arrivals update later profiles using `DevotionAllColors` / `ScaledManaYieldFor`;
there is no second devotion formula. A fed tap emits the exact multi-unit
allocation receipt introduced in §36, and its land Aura adds independently.

These profiles generate candidate witnesses. They do not simulate every token,
copy, death, replacement or alternate-face effect. A positive answer is proved
by full strict engine replay; autonomous augmentation additionally proves both
SAFE contexts. Failed witnesses and model negatives remain Unmodeled, rather
than claiming impossibility. Complete proofs bypass both model memo routes;
conditional-bill queries reuse their existing proof. Future-entrant credit that
belongs to a native payer's hypothetical continuation remains an explicit
unsupported boundary for the non-devotion source compiler.

### 37.1 Reach the actual menu before crediting a recovery

Build209's reduced native witness fails both normal and direct augmentation
before this port (red209:2cases,30/33assertions pass). Builds210/211 make the
source and receipt tests pass, but the actual two-game replay still has both
Beasts ENUM-GAPs. A real-menu test with the original five-card hand also fails.
No analyzer recovery is credited to that initial port.

Trial213 added a scaled-land projection at the subset gate and disabled the
scalar bound. It still failed the real-menu fixture. It was removed in full;
`s8/projection213-rejected.patch` preserves the rejected change. The existing
land enumeration already presents the correct land-folded board.

The missing boundary was the older selection index: it prices current supply,
and still ran when the scalar bound was already infinite. The narrow repair
bypasses that index under augmentation with an actual ready scaled land. A's
existing subset model and complete proof then judge the candidate. No new land
projection, cast permutation, activation-cost search or live choice DFS is
introduced. The real-menu fixture now finds and executes Nykthos + Kaheera +
Packleader. Build215 also corrects this trial's proof contract: raw legal
inspection can spend fresh mint; autonomous admission must satisfy SAFE.

### 37.2 Cache validation is a required part of the port

Trial215 completed64games/10jobs with its own exit0, but reported9,475 board
cache mismatches. It is a failed validation trial. The new compiler reads a
temporary entrant-credit gate; linked Island effects and changing canonical
profiles must also invalidate its board cache. The fingerprint now records the
gate, linked targets and every canonical initial colour yield. This avoids
maintaining a second approximate list of the scaled counter's dependencies.

Build216 exits0. Targeted216 passes23cases/619assertions, plus the separate
real-menu fixture1case/15assertions. Warm-cache tests toggle temporary credit
and Tide Shaper's Island link on the same query board. The previous native
mint-preservation fixture is extended rather than deleted: newly modeled
Nykthos now has a SAFE certificate; unmodeled Bloom Tender retains the old
counterexample where the native payment works despite a rejected certificate.
Full216 exits0 in its own session54907:4,818cases/3,853,711assertions pass.
The96-game off identity216b exits0 in session33167 and matches the baseline in
all means, digests and work. An initial identity invocation exited1 before any
game because it named the wrong manifest directory; the corrected input is
preserved in `scaled216.json`. Held-out quality remains separate.

The repeated full-game census216 completes64games/10jobs, own99375rc0, with
zero board-cache, key-check or prefilter-check mismatches. Both Beasts ENUM-GAPs
are recovered (off2 -> ideal0), with43ORACLE-GAPs remaining in each arm.
Goblins retains5ENUM-GAPs per arm; Merfolk Turns retains1APPLY-DROP and
52ORACLE-GAPs per arm. Maze's End g5001 is oracle-capped in both arms; absence
of a printed gap there is not a clean claim. Diagnostic whole-game CPU includes
the oracle and cache checks and must not be used as held-out quality CPU.

The scaled proof counter reports repeated queries, accepted witnesses, additional
full proofs and steady elapsed proof time. These are not unique lines or a live
fallback success rate. Existing filter-mode choices now include the scaled
activation position and output colour; direct live augmentation still takes one
assignment. Wider filter choices remain in the existing non-direct solver.

### 37.3 Scope still open

This is a contained measured recovery, not completion of the scaled family or
the redesign. Repeated fed activations after untaps, hidden entrants and source
lifetimes remain explicit work. The unrelated Stonybrook Banneret dual-type
reducer is still unsupported: the mixed-receipt fixture uses equal-cost Supreme
Phantom to isolate its contract, not to waive that reducer gap. A more general
contract between A's unknown bounds and the older selection index remains a
possible follow-up; it is not implemented by broadening this narrow bypass.
The original Aura/untap cases and reviewed go-off-turn spending doctrine remain
requirements. Independent Mirror quality and the broader residual families
remain unresolved.


### 37.4 Per-fix and rework accounting

| revision | recovered / retained | break or required revision | scope |
|---|---|---|---|
| canonical scaled profiles210/211 | focused native Nykthos normal/direct proof and subtype/colour/Aura cases | actual menu still missing both Beasts words | own new source compilation; not yet an analyzer recovery |
| projection213 | none | real-menu test still fails; patch withdrawn | rejected gate integration, no retained shared change |
| selection-index214 + proof contract215 | actual menu executes Nykthos/Kaheera/Packleader; checked census later recovers2ENUM-GAPs | raw legal proof initially used autonomous SAFE; fixed locally;215 exposes9,475cache mismatches | narrow existing-index bypass plus own proof wrapper |
| cache216 | retains both recoveries;64-game checks zero mismatches; full4,818units pass | old Nykthos rejection fixture now has a valid free-face certificate; retained as positive and added Bloom Tender counterexample | shared board fingerprint extended for new dependencies; no prior other-deck algorithm reworked |

This is one new feature requiring revisions to its own compilation, proof and
integration. The board key and selection-index condition are shared surfaces;
calling the entire change contained would hide that risk. The historical rework
share in §1.1 is retained, not reset or relabelled by these passes. No measured
previously-correct case has been lost in the96-game off control; the new quality
comparison is still required before claiming prototype quality is retained.


### 37.5 Cost trial: reuse candidates, reprove every positive

Quality217's initial completed rows expose a major cost: Beasts augpc executes
19,145,740 scaled queries, accepts88,310 witnesses and makes120,461 additional
proofs. Those proofs take14.689s steady elapsed, against5,579.481s total game
CPU. Different clocks prevent treating that as an exact CPU subtraction; it
still gives no basis for blaming the complete replay for most of the increase.
The query generator and repeated candidate model work need attention first.

Dirty trial218 restores the candidate-model memo, extending its key with the
canonical prefix counter inputs: identities/controllers, live creature/land/type
properties, live colour pips/hybrids, linked Island effects, attachments and
the current provider type pick for an incoming scaled land. An initial total
alone cannot describe a later named departure. The full engine proof is outside
the memo and reruns for every positive hit; the fast verdict probe still stands
aside for this family. No bound, choice order, search budget or gameplay policy
changes. A scope-local verdict cache was considered but not prototyped: the
existing Play.cpp record says that earlier per-scope reuse did not hit.

The first build218 exits1 on the new test provider's unimplemented abstract
certificate method; it supplies no runtime evidence. The fixture now derives
from GenericProvider. Build218b exits0,2small-lane workers alongside217; selected
218 exits0,26cases/662assertions. A positive cached candidate is refused when the
current engine context starts dead, with a fresh proof on all three calls.
Changing an incoming City's provider pick on the same query separates Merfolk
and Goblin profiles; restoring the first choice reuses its candidate and replays
it. Full units, checked census, exact play comparison and CPU/memory still need
measurement before retaining this cost trial. It is not part of frozen i48.


### 37.6 Completed i48 quality and the remaining lost game

Quality217 own98399rc0 completes12jobs/12,000games,32workers/cap40,Releaseboth
arms, original play settings and auditon. All job and metric counts match the
manifest. Means include nonwins at the existing max-turn score.

| deck | off | augpc | ideal | augpc / ideal CPU versus off |
|---|---:|---:|---:|---:|
| Beasts |4.959|4.958|4.958|+263.6% /+275.1%|
| Goblins |3.731|3.731|3.731|+64.4% /+76.9%|
| Merfolk Turns |5.459|5.459|5.459|+55.7% /+57.0%|
| Maze's End |5.331|5.333|5.333|+18.2% /+23.8%|

Only Beasts955409 changes a win turn, T5->4, with no losses. Goblins and Merfolk
have no changed win turn; Maze has7slower/5faster, net+2turns per arm. Every changed
seed is retained in scaled216.json and the driver's report. These results fail
the per-deck quality requirement on Maze, despite recovering the sampled Beasts
lines. They are not an adoption recommendation.

Control219 own99768rc0 replays the13changed seeds with both augmented arms on
prior i47:26games/26jobs,1small-lane worker. It confirms the Beasts gain is new.
Of Maze's12changed seeds,11retain i47's win turn and final fingerprint;955612
alone changes i47T5->i48T6 in both arms. This focused comparison does not
establish i47's full1,000-game mean, because unchanged-versus-off seeds could
also have differed from i47.

Game traces222 old/new own94061/33975rc0 reproduce the same win turns. The first
live difference is T1: i47 plays Baldur's Gate, i48 plays Manor Gate. T1solve
traces223 own42504/7531rc0 retain T5/T6 respectively. At the printed depth1 /
subdepth0 pass, i47 forecasts ManorT8/BaldurT9 then aborts at its existing
181-unit overrun ceiling; i48 forecasts ManorT6/BaldurT9/no-landT9 and commits
Manor. The trace does not show a false verified T5 certificate or justify an
arbitrary fixed-seed prune. This is another horizon/stopping-path quality lead,
not evidence that a legal scaled activation is wrong. The original gameplay
rules and search budgets remain unchanged.

Trial218b is now source80af11f16/i49, src77abe8e979ea8247754e87312c248bce680ae52b,
frozen SHAac163139ab92e25eb91441fb2fab5802b3bb5c90201918ee2ce54106769eec6f.
Full218 own29589rc0 passes4,820cases/3,853,739assertions. Census220 own72150rc0
repeats the64games/10jobs with all checks: zero mismatches and identical issue
counts to216, including both Beasts recoveries and both Maze oracle caps.
Quality221 is running the same12,000-game inputs on i49 to measure exact play,
CPU and memory. It cannot be credited as a quality repair merely by reducing
candidate work. The independent Mirror deficit also remains unresolved.


The CPU percentages above include the audit instrumentation (`--audit`), not
just normal play. Recorded audit thread CPU is2,810.4s /2,827.7s for Beasts
augpc/ideal, roughly half its augmented game CPU. Subtracting only those timers
leaves2,769.0s /2,928.8s against1,534.5s off, still substantial but not a
production timing measurement: auditing also requests certificates and disables
the fast-probe return. A quiet run on the retained source is needed to measure
normal-play cost and confirm audit transparency. Do not present the audited
+263.6% /+275.1% as shipped overhead. Other audit totals are preserved with the
quality metadata rather than mixed with proof elapsed time.


Quality221 own15535rc0 completes12jobs/12,000games. Every win-turn and final-state
fingerprint matches217. Job work matches except Beasts ideal+4units out of21.9M;
no perfect work-identity claim is made. The first candidate cache is NOT a proven
cost improvement: Beasts augpc5,747.0s versus5,579.4s before, ideal5,881.8s versus
5,756.4s, with comparable off CPU. i49's96-game off control224 own44092rc0 matches
all101baseline means/digests/work. Its source is a checkpoint, not an adopted
optimization.

Trial225 narrows that key. With no declared departure, the generator's existing
contributions are specified by initial canonical profiles; no original body is
removed. A named SacForMana retains the complete body footprint. Linked Island
effects remain keyed, and an incoming scaled land separately keys its canonical
initial profile as well as the provider's chosen type. A new test changes the
live types beneath an incoming City on the same board/query. It must not borrow
the prior candidate. A final rebuild225b is required after an edit during225's
build; no runtime result is attributed to that ambiguous first build. Quiet227
on unchanged i48 is running250games/arm/fourdecks (3,000games) as the production
cost reference; this smaller timing sample is not a replacement for217's
quality gate. No gameplay rule or search budget is changed by this key trial.


Codex-play counterfactual226 (single probe, not a sweep) isolates955612 further.
The initial exit70 mulligan frame exactly matches the seven-card batch opening;
keep1 leads to the inspected T1main frame, whose explicit index1 is Baldur's Gate.
Frozen i49 with choices`1` then auto winsT6 (own59454rc0), reproducing the ordinary
control. Choices`1,1` then auto winsT5 (own23161rc0). Both hand back at T1pre-main
with shipped depth5/budget20ms. Thus the current engine/search can still execute
the faster line after that single earlier land choice. This supports a decision
quality investigation, not a new mana rule, arbitrary land prune or increased
budget. Exact frames, results and provenance are in maze226.json.


Full-depth line trace230 (one ideal game per source, oldown49330/new35310rc0)
shows both first decisions forecastT6 at searched_depth1, verified0. i47 commits
Baldur and later winsT5; i49 commits Manor and later winsT6. The lower Solve
trace223's different aborted pass is not the final root's win prediction. No
false verified T5 is demonstrated. The counterfactual proves a useful retained
alternative, not a universal rule that Baldur should precede Manor.

A next candidate is a provider-owned horizon playout policy: keep the native
policy beyond the search horizon, while A still discovers and pays searched and
actual lines. Existing `RolloutNarrowScope` precisely marks the tail and already
participates in major cache keys. `g_greedy_solve_nest` alone would incorrectly
include the actual depth-zero runner. This is an unimplemented experiment,
requiring context/cache review, current analyzer recoveries and both independent
quality samples. It adds no cast-order search and is not permission to prune a
known useful current-turn plan. It should be measured before adding further
case-specific fixes to explain the two unverified first-turn choices.


### 37.7 Reject the candidate cache; retain the measured mechanism

Final key225b passes26cases/664assertions and full4,820cases/3,853,741assertions
(own21306rc0). Census228 own66526rc0 matches all216issue counts with zero
board/key/prefilter mismatches. Identity229 own26732rc0 matches101on96games.
Sourceb499/i50 is preserved in history with its exact snapshot and metadata.

Quiet227/231 both complete3,000games/12jobs at32workers/cap40,250perdeck/arm,
same955000inputs and Releasecompiler; own53260/81585rc0. Every win turn, final
fingerprint and job work count matches between i48 and i50. Quieti48 also
matches its3,000audited217counterparts in win turn/fingerprint, validating audit
transparency over this sample. It is not a new independent quality sample.

The candidate cache changes total augmented CPU by roughly-1%augpc/-2%ideal,
with mixed deck results and no useful reduction on Beasts, the largest new cost.
Individual timing noise is visible in the off arms. The exact dependency keys
add maintenance risk while delivering little toward the major cost problem.
Both memo commits are therefore REVERTED (dcfd75d88,d9ae2cf26); this is a rejected
optimization, not a gameplay concession. The retained source again bypasses
model memoization for scaled witnesses and replays every positive. An unused
one-field dependency audit compiled as233 but has no runtime evidence and is
removed with the entire experiment.

The retained i48 quiet normal-play overhead in this250-seed timing sample is:

| deck | augpc | ideal |
|---|---:|---:|
| Beasts |+76.7%|+92.2%|
| Goblins |+36.7%|+49.3%|
| Merfolk Turns |+24.5%|+25.1%|
| Maze's End |+16.9%|+16.3%|

Those are normal-play measurements with audit disabled, not the much larger
instrumented percentages in §37.6. They are still a major cost, and neither
cache trial repairs the known quality losses. Further work should first test the
horizon policy/choice lead with current mechanic recoveries preserved, then
continue the explicit source/loop/segment coverage work. Full69-deck convergence
and adoption remain unfinished. The rejected cost variants are fully reviewable
rather than silently rewritten as successful cuts.


Final retained rebuild234 exits0 at32workers under the heavy lock; frozeni51 is
byte-for-byte identical to i48 (SHA55a6f490d1d7f2e5aa21959534587a8151fe2a47c980bbc663b628b3ccdc0a3d).
The source and resource test diff against6820 is empty. Focused234 passes24cases/
634assertions; final off identity235 own47417rc0 matches101on all96games, job
means/digests/work. Full216's4,818cases remain evidence for the exact retained
source/test tree and executable. Reference232 own31128rc0 scans145trees safe.
No engine jobs remain; Windows validation of the batched WIPpush is separate.


## 38. Provider-owned native mana generation beyond the horizon

### 38.1 Scope and cache boundary

Default-off trial `MTG_MANA_NATIVE_TAIL` asks the Beasts, Goblins, Mirrorwing,
Merfolk Turns and Maze's End providers to use the existing native mana menu in
forecast tails. Other providers return false. Actual searched nodes, the actual
depth-zero runner and committed execution retain A. This is a playout policy
experiment, not a dominance theorem about additional legal lines or an adoption.
It adds no cast-order search, beam, source approximation or search-budget change.

`NativeManaTailScope` is entered at the four existing beyond-horizon rollout
sites. Its context is independent of `MTG_ROLLOUT_FAN_NARROW`. The common
`BuildSimKeyBase` folds the active context, separating greedy, menu, full-line,
rollout and depth-free cache entries even when rollout narrowing is disabled.
The diagnostic plan context appends a bit without shifting old bits. An inactive
scope leaves old state keys unchanged. Nested scopes preserve the outer policy.

Generation and execution are separate: `AugmentGenerationOn` suppresses new
A-only candidates in this tail; `AugmentOn` remains the configured certificate
payment guard. An already admitted searched plan can still execute its complete
certificate inside a forecast scope. Suppression does not activate mode 1.
The actual ready-scaled-source menu test retains the two Beasts witnesses outside
the scope, removes them inside it, successfully proves the explicit searched
witness there in strict and both SAFE contexts, then recovers the menu after scope
exit on the warm board.

### 38.2 Build, controls and initial quality tradeoff

Source9242eca3e / src0667e56c7ab3484875e87708729220993f667372, frozeni52 SHA
83081d9746cd07631dc79914792cb17251a19e6948a9cabf0d2f56c66b474b76.
Build237c exits0 (own80922), build.sh,32workers/cap40/heavy lock. Focused units
pass25cases/663assertions; the full unit log reports4,819cases/3,853,734assertions
with zero failures. The full unit process was observed complete at the previous
context boundary; its now-expired handle cannot be used to independently recapture
its own exit. The earlier237compile error (helper before Fold's declaration) is
not runtime evidence. The final cache wiring was rebuilt before these tests.

Identity239 own7005rc0 covers288games/18jobs: six original decks,16seeds each,
new flag unset/off/on while A is off. Every job mean, digest and deterministic
work count matches101. Focus238 own42181rc0 adds24games on eight focused seeds;
all16off/ideal controls exactly match frozeni51's prior-source run238
(own88769rc0) in mean/digest/work. This is a focused inactive-policy check, not
a universal identity claim for changed arm namespaces.

| focused game | native engine | full A | A with native tails |
|---|---:|---:|---:|
| Maze955612 |5|6|5|
| Mirror955701 |4|5|4|
| Beasts955409 |5|4|5|

The other five focused games keep their win turns. Recovering both known losses
also loses the Beasts gain. Every native-tail consider counter is zero in this
sample while current gate queries remain active. These observations support
measuring the proposal, not calling it a quality improvement. The larger quiet
comparison240 uses the existing in-play driver, five decks,1,000games per arm,
off/ideal/native, original955000inputs and shipped budgets. Current recovered
analyzer witnesses must also remain available. Fresh inputs are needed before
judging a policy chosen with knowledge of these seeds.


The independent-context risk check242 initially exits1 because rollout narrowing
is not a per-job lever. Retry242b sets it via the environment, uses the same six
focused augmented games on two small-lane workers, and exits0 with six DONE rows.
Native-tail consider queries remain zero while current gate queries remain active;
Maze955612 and Beasts955409 retain the same win turns as their normal-context
focused runs. No claim that disabling the separate narrowing policy preserves
all forecasts is needed. The retry and rejected invocation are recorded in
`logs/mana-proto-a/tail237.json`.


### 38.3 Completed same-input quality and checked mechanic census

Quality240 own67840rc0 completes15jobs/15,000games,5decks,1,000perarm,32workers,
cap40,quiet Release. All8,000 off/full-A control win turns and final fingerprints
for the four earlier decks match audited217. This validates the inactive policy
and audit transparency on these inputs; it does not make them fresh validation.
Native tails match EVERY one of the old engine's5,000win turns, including nonwins.
Some final fingerprints differ (22Beasts,5Maze,4Mirror), so play identity is not
claimed. Full A retains its Beasts gain and the previously identified losses.

| deck | old engine | full A | native-tail A | full / native CPU overhead |
|---|---:|---:|---:|---:|
| Beasts |4.959|4.958|4.959|+74.7% /+15.6%|
| Goblins |3.731|3.731|3.731|+46.3% /+51.0%|
| Merfolk Turns |5.459|5.459|5.459|+29.9% /+3.2%|
| Maze's End |5.331|5.333|5.331|+17.8% /+8.8%|
| Mirrorwing Dragon |4.097|4.098|4.097|+33.0% /+23.9%|

CPU is per-game thread CPU in the same pool; limited small-lane checks also ran.
The reductions are substantial on three decks, while Goblins remains a major
cost and Mirror still costs about24%. The proposal trades away Beasts' one gain
while removing all sampled win-turn losses. No default, adoption, shipped budget
or source feasibility rule is changed. Fresh244 uses unused975000inputs,
1,000games/arm on the same five decks with off/native arms:10,000games.

Census243 own51907rc0 completes15jobs/96games,32workers/cap40 with board,
key and prefilter checks. All checks are zero. Its17admission reports are exactly
the two old-engine Beasts omissions and five Goblins reports in each arm: both
Beasts menu recoveries remain available with native tails. The existing Merfolk
payer drop remains in all three arms; Maze's known memory cap remains in all
three. Global ORACLE-GAP285 equals three copies of the prior two-family totals,
but level1 prints only the first25perclass globally: individual unprinted
per-job oracle-gap counts are UNKNOWN, not zero. All17ENUM,3APPLY and3CAPPED
flags are printed and match the global totals. Detailed manifests, rows, checks,
raw printed flags and exact exits are in tail240.json and tail243.json.


### 38.4 Fresh validation and its one improved game

Fresh244 own21695rc0 completes10jobs/10,000games on unused975000inputs,1,000
perdeck/arm,32workers/cap40,quiet Release. Beasts improves4.965->4.964; Goblins
3.771,Merfolk5.489,Maze5.334 andMirror4.149 all tie. There are no slower win turns
in any deck. OnlyBeasts975456 changes a win turn,T5->4. Per-deck CPU overhead is
+13.8%,+28.7%,+3.3%,+4.7%,+23.7% respectively. These are sample measurements,
not a universal quality/CPU guarantee or a full69-deck adoption gate.

Single-game replays252 oldown64932/new45297 bothrc0 reproduceT5/T4 with the
shipped profile, nonconvergence and full-depth oracles enabled. Neither flags.
The first visible action difference isT2: native tails deploy KrosanWarchief
with the second Sprawl, while off holds it. TwoSprawls are stacked on Stomping38;
Forest12 pays the new Sprawl and that three-mana host pays Warchief. The new arm
winsT4 with21combatdamage from18opponentlife. Trace metadata is in beasts252-gain.json.

Turn2oracle253 exits0 on two small-lane workers,2jobs/2games,4decisions. It finds
zeroMISS,zeroORACLE-GAP,zeroUNMODELED andzeroCAPPED in both arms. Consequently the
observed game gain is not credited as a newly recoveredT2mana omission: the old
menu already covers the paying alternatives. Current mechanic recoverability
comes from the separately checked Beasts census/menu witnesses. This distinction
avoids attributing every better forecast to a missing payment repair.

## 39. Check the next token-chain gap against its retained lethal

Goblins30145005T3 accounts for all five admission reports in the current
four-family census. Replay245 own51211rc0,1small-lane worker, frozeni52 with
all redesign flags off, matches the exact six physical permanents printed by
the oracle at T3. The retained line plays Mountain29, casts staged GoblinKing8
and Prospector57, then deals24combatdamage from17opponentlife and winsT3.
The five omitted Siege/Matron/Muxus/sacrifice chains cannot improve the earliest
winning turn from this same T3 decision. The retained complete win is stronger
objective evidence than merely observing another paying sequence.

The sample is recorded as needing no extra source-birth development solely for
these reports. No blanket card exclusion, provider prune, oracle allowance or
ledger closure follows. Other useful token/outlet examples remain open; the earlier30145054T2 example
was separately recovered by the declared-fodder port in report16. This applies the user's useful-line criterion before
adding source identities, token-generation modeling and new receipt binding.
Exact board/action evidence and the five raw reports are in goblin245-retained.json.


## 40. Port the original either-subtype reducer rule

Stonybrook Banneret's Merfolk-or-Wizard reduction is already supported by the
canonical payer. A's inline reducer compiler explicitly rejected it. Reduced
fixture246 first checks the native engine, then A, on Merfolk-only Sovereign,
Wizard-only Magus and dual-type Wanderwine Prophets. It also checks that a dual
match cannot discount twice and a Beast receives no reduction. Native results
match the intended payable/unpayable split in all five subcases; old A returns
Unmodeled throughout. Red246 exits1 with66/74assertions passing. Its extra SAFE
failures follow from attempting to prove the empty unmodeled certificate, not
from a failing ordinary payment.

Sourcef3a8f7624 / src767c0f58ef8922087e6327301921a24e7ead2062 adds the second
subtype to the existing reducer event and calls the same `CardHasSubtype` OR
predicate as the canonical payer. It remains one reducer/one subtraction even
when both types match. Availability, amount, creature-only restrictions and
existing bill labels remain in their existing mechanisms. Colourless-only
reducer variants stay explicitly unsupported. There is no new source model,
choice/search site, cast-order trial, runtime flag or generic cost approximation.

Build247 own44512rc0 uses build.sh,2small-lane workers beside frozeni52's fresh
quality run. Selected247 exits0 with56cases/1,559assertions, including complete
strict and both SAFE proofs for each positive fixture. Frozeni53 SHA
9edaaa41cbf7f824a41aee869558c997bb1b1bb59adb53fbb1e49df7c21f20a0.
Only Merfolk Turns and Treefolk lists contain these two-type reducers. The existing
in-play driver's opt-in deck map now includes Treefolk; its defaults stay unchanged.
Full units,96-game off identity, checked census and a paired1,000-game quality
sample for both affected decks are pending. No actual Merfolk APPLY-DROP recovery
is credited before those measurements: an unmarked old-admitted plan can still
bypass the prototype's repair path even when its resource model becomes supported.
This is a contained missing-mechanic port; no previously passing case has required
rework so far. The existing cumulative rework accounting in §1.1 is retained.


### 40.1 Completed controls and an internal-payment boundary

Full247 own85674rc0 passes4,820cases/3,853,811assertions. Identity251 own5697rc0
matches101on all96games/6jobs in mean,digest and deterministicwork. Census249
own17956rc0 completes the same96games as243, with every global class count
identical and all board/key/prefilter checkszero. Merfolk's raw payer drop remains.

Quality250 own67692rc0 completes6jobs/6,000games,Merfolk+Treefolk1,000perarm,
975000,32workers/cap40,quiet Release. Merfolk off/native5.489 and fullA5.487;
fullA has twoT6->5games975418/975899 and no losses. The native arm's every win
turn/fingerprint matches priori52native. PriorTreefolk248 own30382rc0 completes
3,000games and is entirely identical across its arms. NewTreefolk stays5.231,
but both A arms gain975133/975346/975495T6->5 and lose975479/975882/975902T5->6;
27fingerprints move. These are new losses with a neutral aggregate, not play
identity. Native policy was not yet implemented in Treefolk, so both arms used
full-A tails. A further default-off trial applies the same policy to that provider;
it must be measured before claiming those losses are repaired. No loss is waived.

Shadow254 exits0 on one small-lane worker, frozeni53, Merfolk30005001T4 only:
78oracle-shadowrecords. The target old-admitted plan is still Unmodeled even
with the reducer port: its scaled witness hits an extra{1}{U} payment beyond the
script. The oracle's own complete witness passes. Thus changing the unmarked-plan
hook alone cannot recover it. Compile the actual pinned internal event stream
before promising a whole certificate. Emperor Mihail's token and Visionary's draw
payments already share the engine's `MihailPayChoices` ordinal stream. A proposed
next port can use existing `extra_bills` for explicitly paid guard events and
canonical `Paid(ordinal)` pins, with complete strict/bothSAFE proof for positives
and unknown negatives while token growth/hidden events are omitted. It adds no
choice search, but source lifetime, trigger order, zero-base bills, prefix arrivals
and memo dependencies need tests. Do not silently change those pins or synthesize
an optional decline to make a script fit. Exact target data is in merfolk254.json.

### 40.2 Treefolk uses the same default-off native-tail experiment

Sourceb723/i54 (src12160f3d422f375d24a25e07ef8078a3997ddf0d) adds Treefolk's
provider override to the same policy. Build255 own62597rc0,32workers/cap40,
build.sh; frozen SHA b933d62dc76fd8fb356da428ef58902a93ec6d9ef2994d989bc8c676e480a7ca.
Selected56/1559 and full255 own46636rc0,4,820/3,853,811pass. Off identity259
own7374rc0 again matches101on96games/6jobs in mean,digest/work.

Quality257 own78169rc0 repeats975000on1,000Treefolk games perarm. Off/full-A
controls match i53 in every win turn and fingerprint. Native tails match off in
EVERYwin turn,fingerprint and jobwork, recovering all three losses while giving
back all three gains. Its CPU overhead is11.5%,versus39.7%fullA. Fresh258
own50451rc0 uses1,000new985000pairs: off/native5.216both, everywin/fingerprint
identical; work differs by-4out of11.9M,so perfect work identity is not claimed.
CPU overhead is1.2%. This is a sixth measured provider, not a blanket adoption.

Finalchecked260 own49494rc0 completes18jobs/126games, adding Treefolk's three
arms to the prior four-family manifest. Oraclelevel2prints all43Beasts and52
Merfolk oracle gaps perarm; current cache/key/prefilter checks arezero. Existing
17ENUM,3APPLY,3CAPPED totals remain; allTreefolk samplearms report no issue and
bothBeasts recoveries remain available. Full provenance is in tail255/tail260.json.

## 41. Refresh the completed full-game population

Census31 runs the existing convergence driver on frozeni53,32workers/cap40,
full-gameoracle2, exact conv30counts/seeds for66decks. Whole AA andGaladriel
populations are omitted because of their recorded diagnostic tails; EDF was
already absent from conv30. All three remain unresolved work. Driverown91316rc0
and engineDONErc0; every140jobcount matches the manifest,1,126games total.

| raw class | off | A with native tails in five providers |
|---|---:|---:|
| ENUM-GAP |25|23|
| APPLY-DROP |7|1|
| APPLY-DROP-ORDER |4|4|
| DOMINATED-CREATURE |3|3|
| DOMINATED-HASTE |4|4|
| ORACLE-GAP |109|109|
| UNMODELED |68|68|
| CAPPED |1|1|

No issue is observed on56/66off and57/66on samples. This is neither69-deck
convergence nor a clean ledger claim. Beasts' two admission gaps and Cyclone's six
payer reports disappear. The remaining23admission reports are five GoblinsT3
chains (retained lethal documented in §39) and18Mirror GoldRush/fresh-mint words.
Mirror now has the same raw18admission reports as off and no added86payer drops;
those earlier unsafe admissions are not recoveries. Individual fresh-mint words
still require the existing canonical policy/retained-alternative evidence; no
blanket GoldRush allowance is installed. Elves'3ordering reports, Mirror's1,
Merfolk's1payer drop and the source/guard/segment families remain open. All raw
reports, scope, completed counts and manifests are in logs/mana-proto-a/conv31.


## 42. Elves' retained lethal avoids three extra ordering repairs

Shadow261 exits0 on one small-lane worker: A has strict passing certificates for
all three old-admitted T3ordering reports at30000001. Ordinary replay262 exits0
with all redesign flags off and winsT4 using Clancaller/Llanowar/Clancaller atT3.
The actual initial physical board matches every report. Native fixture263 proves
that shorter plan is already in the old menu, pays completely, and after the
normal untap can pay Shepherd and win from20without any draw or land drop.
None of the three reported alternatives can killT3 with those sick bodies and
no haste. No general order-retry machinery is warranted solely for them. The
same game's threeT4resource-dominance reports also cannot improve the earliest
winning turn over the already retainedT4lethal. This is objective evidence, not
payment-resource dominance or a blanket Elf exclusion.

Build263 own54168rc0 builds the unit target; the native fixture exits0,19asserts.
Full263 own95506rc0 passes4,821cases/3,853,830assertions. Sourcee17 adds only
this test and the driver's opt-in `--decks ledger`, using the canonical registry
for the exact mana-ledger population. Default aliases and the six-deck default
remain unchanged; replaying report240 is byte-identical. No engine source changes
from b723/i54. Exact actions/flags are in elves263-retained.json.

## 43. Whole-population quality remains a required test

Whole264 is RUNNING on i54,69ledger decks,1,000games/deck/arm,off/native:
138jobs/138,000games,unused995000inputs,32workers/cap40,quiet Release both arms,
shipped profiles and unchanged budgets/horizon. Its scope/manifest are retained.
The two heavily censored oracle populations and EDF are INCLUDED here: ordinary
play quality is a separate measurement from the expensive completeness oracle.

The first completed Goblins pair FAILS quality:3.660off versus3.661native,only
995403T3->4. A admitsZEROplans across that native game; there is no certificate
execution. Same-opening single replays265 oldown11284/new72955 bothrc0 reproduce
the loss with zero nonconv/fd-diverge. Old startsLackey, newstartsVial. The265
`MTG_FD_LINE_TRACE` setting is an invalid diagnostic flag and has no effect;
correct266 uses `MTG_FD_TRACE`, oldown13142/new38396rc0. The final root is old
verifiedT3/depth3/52,215units versus newunverifiedT4/depth3/58,436units.

This exposes a quality issue with zero A-specific gate admissions. Broader walks
can still expose old-check accepts, so the counters do not establish menu identity. Widened
candidate enumeration, its deterministic work charge and cache namespaces need
investigation; no cause is declared proved. The current walk widener returns an
unbounded allowance when a one-step candidate is a reducer/unsupported effect.
An unreachable expensive enabler is a plausible source of waste, but any startup
bound must use canonical cost invariants and guard dynamic/coloured reductions;
an arbitrary bound or seed-specific prune is not justified. A paired960ms
(depth7) diagnostic267 is running to test budget pressure, not to change shipped
settings. Do not recommend adoption from the earlier smaller samples or hide
this slower game behind a better result on another deck.


Diagnostic267 own11087rc0 completes2jobs/2games at explicitdepth7/budget960ms,
with the same profiles and a diagnostic `ignore_play_profile` setting override.
Both arms winT3 with identical digest and verifieddepth3roots (31,913/35,977units).
This supports a finite-budget pressure cause; it does not isolate widened walks
from cache namespace effects. No shipped setting changes. The full69-deck run
continues. Several completed providers outside the six-policy scope also lose
quality under full-A tails, including Gods. The next minimal policy experiment
is a common provider default for native tails, retaining the same virtual hook,
current-window generation and payment execution. It would remove per-deck
boilerplate and must face the full population measurement before adoption.


## 44. Scoped Merfolk and Mirrorwing retained wins; broad run resumed

Ordinary replays271/274 both exit0 with all redesign flags off, one small-lane
worker and shipped settings. Merfolk30005001 winsT5; the omitted T4line exhausts
its mana, holds Sovereign and has only5ready power against17life, so cannot win
T4. Mirrorwing30024004 already winsT4 with21combatdamage. Heroism's copies and
haste tokens are included, so no general GoldRush dominance is asserted. These
exact reports do not justify new retry machinery solely to clear them. Evidence
and boundaries are in the strategic-exclusions document and retained JSON files;
guarded payments and other Mirrorwing source-birth reports remain open.

Whole264 owner19386 exits137, enginebatchrc137 after78/138completed job rows:
process RSS guard40GB, cgroup OOM counters0. Partial jobs contribute nothing.
Existing driver resume273 owner94745 is queued on the SAME frozeni54 and game
inputs/settings at16workers to reduce concurrent resident games after the
measured memory failure. Complete decks are preserved; every arm of incomplete
decks is rerun together. No full-population quality/CPU conclusion is available.
The queued build270 also exits1: implementation qualifier DeckProvider did not
match the DecisionProvider declaration. Rebuild272 fixes that qualifier only.
The shared native-tail experiment remains unvalidated and defaultOFF.


## 45. Shared native forecast policy: validated implementation, failed quality probe

Commitf665cfbe084d5053c931b92a23524d3cadd5f7ac moves the same defaultOFF reader
into the common DecisionProvider hook and removes six duplicate overrides. No
new flag, hash slot, choices or search; current-window generation/payment unchanged.
Build272 own46096rc0, selected54cases/1521asserts, full275 own89805rc0 passes
4821cases/3,853,830asserts. Identity276 own71988rc0:96games/6jobs all mean,digest,
work EXACTLY baseline101. Frozeni55 SHA6b0db2be734de9c97374eefb2c538581271438eefb2710303db4bf037a4273fd.

The39complete deck pairs before264's RSS abort contain102faster,129slower,
7to-unwon and2from-unwon games; every moved turn is retained in whole264-partial.json.
These are partial results, not69closure. Critical277 own52733rc0 DONE21jobs/
21games checks those7to-unwon cases under off/fullA/sharednative. All14off/fullA
wt/fp controls match264. Native recovers Gods995185 from unwon toT6, still slower
than oldT5; the other6remain unwon. Zero nonconv/fd-diverge flags. This fails the
quality bar; no second broad candidate run is warranted before addressing it.

Gods278 old/native ordinary replays own23667/6028bothrc0 show identical opening
andT1/T2. Old plays ReflectingPool onT3, retrieves Replenish T4 and winsT5; native
omits thatT3land, retrieves a turn later and winsT6. A resource shadow at sample512
preservesT6 and samples1969queries:1190unmodeled graveyard/Vial cast kind,603payable,
176unpayable. This is an observed query sample, not causal proof. The next small
capability investigation is ordinary nonpermanent flashback casts via the shared
GraveyardCastSpellCost helper, with physical graveyard-copy accounting and complete
certificate checks. No speculative startup bound or ordering search is added.


## 46. A small flashback port restores five lost wins

Commitd5d2e737169e8bd5370eb90185a041ff0abcc0e5 models ordinary nonpermanent
flashback using GraveyardCastSpellCost, physical starting graveyard copies and
native bill labels. Inline graveyard generic reduction follows the existing
cycling-prefix pattern; scalar bounds remain conservative around such reducers.
The step key carries the canonical bill and same-name physical graveyard copies.
No new flags, choices, orders or DFS. Permission casts, retrace, permanents and
pending copies remain outside this first port's claim.

Red280 own11552rc1 passes all native controls but fails3/28model assertions.
Build281 own16377rc0 uses the admitted2slot worktree build lane beside frozen273,
selected55cases/1564asserts PASS. Full282 own35114rc0 passes4822/3,853,873.
Identity284 own54079rc0:96games/6jobs mean,digest,work EXACTLY baseline101.
Frozeni56 SHA332acda2ead34730b5669aab12a81ca2eeabba60bf96e3428dbbaa50334d631c.

Critical283 own59688rc0 DONE21jobs/21games repeats277. Every off control matches.
Sharednative restores EXACT old wt/fp/work for Gods995185T5,995456T6,995474T8,
995601T8 and995681T7. Gods995183 and Alchemist995587 remain unwon. Flagsnonconv/
fd-diverge0. This validates useful recovery from a small engine-mechanic port,
not adoption or whole-population quality. All raw metrics are in flash281.json.

Gods285 native/off own1272/33286bothrc0 reproduce the remaining Gods unwon/T7.
A shadow at sample4096 yields2378records:781unknown pending flashback copies,
1269unpayable,328payable. The active follow-up is a physical arrival from a
normal hand cast to a later flashback, with optimistic availability only for the
order-free bound and matching hand-copy memo dependencies. The same receipt
must never be consumed twice. No additional ordering search is proposed.

Windows48753532289 for pushed5fad passes, watcher58835 ownrc0. Exact4fee run
48761832221 watcher35684 continues. Broad273 remains on unchangedi54/16workers;
no final whole-population report is available.


## 47. Pending flashback restores the sixth Gods win; fuel policy is separate

Commitdb1617b259339c8ebb8e3c33160bda1f7813ac20 adds one physical arrival receipt
when a normal hand-cast flashback card resolves to the graveyard. Rebound/exile/
buyback/alternative destinations do not supply it. Fixed orders consume actual
copies; only the order-free envelope assumes availability. The hand-copy key reads
all matching physical copies and the actual-line graveyard vector is built lazily.
Native/H4/bothSAFE fixtures validate hand cast -> flashback and reject reusing it.
Build286 own33769rc0, selected55/1583PASS; full287 own25946rc0:4822/3,853,892PASS.
Identity289 own85698rc0:96games/6jobs exact101 mean/digest/work. Frozeni57 SHA
e263b8eb031f8b041ff51895666c4469324ce442e368f22d71259457e12e7a7a.

Critical288 own29430rc0 DONE21/21 restores the sixth Gods995183T7 with EXACT old
wt/fp/work. All7off controls match277; all6Gods native results now match old.
Alchemist995587 remains unwon. nonconv/fd-diverge0. Evidence: flash286.json.
This focused recovery does not establish quality over all1,000Gods games or69decks.

Alchemist291 ordinary native/off own62244/17953bothrc0 reproduce unwon/T7.
Same opening/T1; native spends Nourish onT2 before an Alchemist is on the board,
ordinary retains it for itsT7combo. Sample4096 shadow yields280records:247payable,
28unpayable,5unknown Staff repeats. The late Staff unknowns do not establish the
cause of the earlier choice. Budget diagnostic293 own89752rc0 DONE2/2 at explicit
depth7/budget960 (ignore play profile) recoversT7 in both arms with different final
digests. No shipped budget change. Evidence: aa291.json.

A SEPARATE defaultOFF provider experiment, MTG_AA_HOLD_EARLY_LIFE, is being built294.
It holds only Nourish/Feed/Weather while no controlled tap-eligible Alchemist exists.
Tapped eligible Alchemists retain fuel because an untap can use it; sick ones need
haste. Existing human-play bypass retains every legal cast. This pool has no life
spend or other payoff for banking life on an earlier turn. This is an explicit
strategy/branching restriction, separate from A's add-only payment contract, and
is not adopted. The user was asked for the policy preference; no answer is assumed
as approval. Measurement can proceed behind the defaultOFF lever while it is open.

References292 own66913rc0: all145trees safe. Source/data through e9c260d93 is pushed;
exactWindows48763619863 watcher18660 active. Earlier4fee watcher35684 continues.
Current broad273 remains active on frozeni54; complete decks are preserved across
its memory-guard resume, with no whole-population conclusion yet.


## 48. Completed earlier 69-deck quality run and Goblins cost probe

Whole264/273 is now COMPLETE: resume owner94745 own exit0, DONE60jobs/60,000games,
plus78 previously completed jobs:138jobs/138,000games,69deck pairs at1,000/arm.
Every expected metrics row was verified with read_results/complete_job; incomplete
original attempts supply no results for replacement jobs. The frozen engine is i54,
with native horizon policy only in six providers; this does not measure latest i57.
Across the population140faster,169slower,7to-unwon,3from-unwon. Pooled thread CPU
ratio1.16359, with important deck differences (Hydras3.402x, Gods0.747x). The
per-deck quality bar fails. All69 summaries and every moved turn are retained in
whole264-final.json; this supersedes the scope of the39-pair partial snapshot,
without overwriting its provenance. No adoption or ground-truth edit.

Goblins297/298 use frozen i57 and the normal995403 settings: trace owners27402/
83993 and census owners84931/22023 all own exit0. Old winsT3, nativeT4, matching
the prior root controls: T1old52215units vs native58436. InitialT1 and simulatedT2
scalar bounds are already INT_MAX in BOTH arms. Thus an A-only unbounded Warchief
startup widener does not explain the initial divergence; do not implement that
speculative fix. T1census has contended0 in both arms. Delta+6221charged units is
mainly fs_main2+3291, enum_charge+2358, fs_pre+879, partially offset by wave charges.
Enum misses11482->14248, hits8323->8619; enum entries29877->38963. This describes
where work went, not whether changed menus or cache contexts caused it. Neither
cache aliasing nor a new strategic Goblins prune is proved or implemented. Full
first-root census and bounded trace aggregates: goblins297-298.json.

USER Alchemist ruling: "Hold them until they can fuel mana"; clarified as a
goldfish doctrine. Real1v1 may need defensive early life against burn/aggression.
The defaultOFF fuel294 policy is still building/testing, independent of A's
add-only payment contract and without an adoption/default change.


## 49. Selected changed-case replay and Alchemist fuel controls

Changed300 finished638jobs/638games, owner19976 own exit0, on frozen i57.
It replays ONLY the319 cases whose win turn moved in earlier i54 whole264; it
is a selected diagnostic, not a new full69-deck quality/CPU comparison. All319
off win-turn/fingerprint controls match whole264. Per-game work is not available
in the old whole-deck job totals, so no work-identity claim is made for this set.
Against old:272 same win turn,27 better,20 worse. The remaining worse cases
include9 Alchemist,3 Elves and one each Goblins, Bruna, FiveColour, Gods, Minotaur,
Worldfire, EDF and Spirits. All records and exact indices: changed300.json.
No NONCONV/fd-diverge flags; printed MISMATCH summaries all equal0 (no new
safety instrumentation is claimed). Cases previously unchanged still need a
full population rerun before any quality conclusion.

Fuel299 owner34533 own exit0 DONE4/4 uses linked i58 (SHA
bc88235155a55c1821de1ea9ec7ab87c5d6e764f936827819f4e1d83ae961b8c).
At normal995587 settings: old/plainT7 (86933units), A/native/plainunwon
(151559), old/holdT7 (81526), A/native/holdT7 (74493). Both hold arms reach
the same final digest; both plain controls match i57 win turn, digest and work.
Off identity301 owner74696 own exit0:96games/6jobs exact101 mean/digest/work.
Unit build294 and policy sample302 (known1000 plus fresh250 per four arms)
are still pending. This is separate provider strategy, defaultOFF and unadopted.

Gods303 off/native owners92297/35762 own exit0 reproduce995463T5/T6.
Same opening and identical initial full-depth attempt (16467units, unverified
with no phases), followed by different lookahead fallback: native skipsT1, old
plays City and Looting. Sample4096 resource shadows are1873/1912payable records,
no sampled unknown. FullA304 owner54578 own exit0 alsoT6, same native final
digest (43409vs43389units). Thus toggling native-tail policy alone does not
recover this case, and these samples do not justify another mechanic port.
Actions, FD traces and sampled counts are retained in gods303.json; cause open.


## 50. Goldfish fuel policy measured; quality is still insufficient

Source569ac757cc3604eeb33ee21a2fcec5e261b176a0 (src57dcf2f731477b8595847e5511c6379a6bb5ba22)
adds only a default-off provider restriction for Nourish/Feed/Weather, independent
of A. Current pool has no haste or payoff for early banked life; tapped eligible
Alchemists conservatively keep the spells available for untaps. Human inspection
uses the existing bypass. The user specifically scoped the doctrine to goldfishing.

Build294 owner38040 own exit0; selected56/1598pass. Full305 owner91288 own exit0
passes4823cases/3,853,907assertions. Off301 matches96games/6jobs exact101.
Fuel302 owner23893 own exit0, DONE8jobs/5,000games. Normal shipped settings,
known1,000 and fresh250 per arm; old known mean/digest/work exactly match264.

| cohort | old/plain | old/hold | A/native/plain | A/native/hold |
|---|---:|---:|---:|---:|
| known1,000 |4.862|4.858|4.876|4.871|
| fresh250 |4.792|4.800|4.808|4.808|

Holding reduces work15–21%; CPU savings vary by arm/sample (see fuel302.json).
It restores995587 toT7, but does not close the prototype quality gap. Old/hold
has5known and2fresh slower games. Diagnostic307 owner20766 own exit0 DONE14/14
replays exactly those seven with old/plain vs old/hold at explicitd7/b960,
ignore_play_profile=true: both arms recover every original normal plain win turn.
This supports budget sensitivity, not adoption or an unbounded dominance proof.
All normal budgets and defaults remain unchanged.

Larger AA995915 slowdown with hold enabled isT5->T8. Ordinary306 replays
own56557/42754 exit0; sample4096 yields old59payable/70unpayable and native
117payable/56unpayable, no sampled unknown. Both declare a verifiedT5line atT1.
Oracle308 own5346 exit0 DONE2/2 preserves both final digests/work and reports
`fd-diverge ... realized_win=8 predicted_win=5 proven_at_turn=1 leaf_est=none`
for native. This is a real simulated-line/live-execution mismatch, not a learned
leaf estimate. Breakpoint/cast-order trace309 is active to locate it. Do not
explain this three-turn loss solely as budget pressure or add a speculative
mechanic port; the existing complete line must execute consistently.


## 51. A node prefix must retain its mana order on complete execution

The AA995915 divergence exposed an order-contract bug. A base plan is reordered
to Feed -> Weather -> Wish -> Stroke before its breakpoint prefix is captured.
RealiseAddedManaOrder then refused bp_choice children and nonempty recorded
continuations. Their complete/live applies used Wish -> Feed -> Stroke -> Weather.
The resumed search therefore started from a different prefix state.

Red310 owner78651 own exit1 fails12/32 assertions for base/child/recorded order
consistency. Extended red312 owner23550 own exit1 fails14/35: the complete engine
apply gains5life while its captured/resumed child gains11, and state keys differ.
Independent ideal0 diagnostic311 returnsT5 without an FD divergence.

The patch keeps the same ideal main order when continuation metadata is attached.
It leaves recorded actions/pins intact and skips normalization on a resume, whose
main prefix has already executed. No new choices, search sites, permutations or
flags. Build313 owner32476 own exit0,58cases/1648assertions pass, including exact
complete/resumed state equality. Frozeni59 SHA
097959bf98afbca5ac99987b2f8aaece07cb01783c8a0d4f50bb397c7f2a28fe.

Replay314 owner9949 own exit0 DONE2/2 at shipped settings with FD_ORACLE=1 restores
native995915T8->T5 (21680units) with no divergence. The old control remains
T5 with exact prior final digest and18000units. This repairs a real execution
boundary rather than masking it with a strategy prune. Full315, off identity317
and selected319-case cohort316 are running; the latter arms FD_ORACLE explicitly.
All prior quality failures remain open until remeasured; no adoption.


Ordering repair source3353110d1c65a2aa3d7e4932c542272d4910b4c1,
src3e80da0f52b669037c079f4978e4f74e2bada858. Full315 owner27599 own exit0
passes4824cases/3,853,942assertions. Identity317 owner44727 own exit0 matches
96games/6jobs exact101 mean/digest/work. This is rework of the shared ordering
integration, not an additional card model. No other deck heuristic was changed.
The historical table's0-rework labels must not be extended to this integration
repair. A repeat of the5,000-game four-arm Alchemist comparison is queued318
on i59 with explicit FD_ORACLE=1. Earlier302 results describe i58 only.


## 52. Ordering repair recovers more cases in the selected cohort

316 owner82883 own exit0, DONE638jobs/638games, on i59 with32workers and
FD_ORACLE explicitly enabled. Every one of319old controls matches300 in win
turn, final fingerprint AND per-game work. The selected set now has280same,
27better,12worse versus old, compared with272/27/20 on i57. It remains a selected
changed-case diagnostic, not a new full69-deck sample.

All three previously slower Elves cases recover exactly in win turn (995153,
995631,995788). AA995516,995523,995797,995924 and995915 recover their old win
turns;995951 improvesT5->T4 but remains behind oldT3. The12remaining slower
cases and all records are in order316.json. Explicit FD diagnostics report five
lines: Gods995933leaf estimates in BOTH arms; Cyclone995671simulated mismatch
in BOTH arms; EDF995334new/native simulatedT5->actualT6 only. The EDF boundary
is still open. Earlier unarmed runs' absence of an FD flag was not evidence
that no mismatch existed.

Goblins319 owner20769 own exit0 tries fullA (native-tail off) at995403 and still
winsT4, versus oldT3. T1uses58442units, close to native-tail's58436 and above
old52215. Thus the native-tail cache tag alone does not explain this gap; no
cache-alias framework is justified by it. Gate admissions are0, but consider
accepts105queries; zero gate admissions must not be presented as no A influence.

The i59 Alchemist5,000-game repeat318 is running. Its completed known/plain
A arm is now4.862, tying old4.862 (i58was4.876). Fresh/native plain and hold
are both4.800; old/plain4.792 and old/hold4.800. Wait for the complete run and
all exact controls before a final policy or quality conclusion.


## 53. Completed i59 Alchemist comparison, with policy kept separate

318 owner70919 own exit0, DONE8jobs/5,000games,32workers, explicitFD_ORACLE=1.
Old known/plain mean, final digest and work exactly match264.

| cohort | old/plain | old/hold | A/native/plain | A/native/hold |
|---|---:|---:|---:|---:|
| known1,000 |4.862|4.858|4.862|4.858|
| fresh250 |4.792|4.800|4.800|4.800|

Under the USER's hold-fuel doctrine applied to BOTH arms, the mana redesign
matches the old engine's aggregate on both samples. Individual differences
remain: known mana/hold4faster/4slower; fresh2faster/2slower. Combined versus
original defaults, known10faster/7slower; fresh1faster/3slower. This neither
adopts the independent strategy change nor hides its fresh-sample cost.

Holding reduces search work about15–21%. A/native versus old with hold costs
+59.9%threadCPU known and+23.7%fresh; search work rises2.0% and4.4%. These are
within-run Release comparisons, not cross-run timing against264. CPU overhead
remains substantial. Full metrics, every moved turn and explicit FD reports:
order318.json. The oracle reports leaf_est=none for native AA995948plain,
AA1010189plain/hold and AA995713hold. Their prediction provenance still needs
checking: the diagnostic resets per decision and SearchLine carries no leaf
provenance. A short cached/forecast line is not by itself an execution proof. No adoption/default/GT/ledger changes.

Focused321 (EDF995334old/native) and322 (AA1010189hold old/native) are collecting
normal-settings breakpoint/payment traces to diagnose the remaining execution
boundaries. The source audit also notes direct HorizonLeaf Solve paths outside
RolloutNarrowScope; their native-policy coverage is an investigation lead, not
an implemented scope change or a demonstrated cause of the remaining losses.


## 54. A recorded land tail must not discard its main payment witness

321 old/native EDF995334 (owners1819/46596) and322 AA1010189hold
(46625/89673) all own exit0. EDF324 owner80563 own exit0 DONE2/2 isolates
certificate execution: PC0/ideal0T5 versus PC1/ideal0T6. AA325 owner23639 own
exit0 with game-line/in-window/solve memo verification remainsT6; reported
material disagreements0 and solve mismatches0. It does not establish the origin
of the single-phaseT3forecast flagged as a predictedT5win.

Diagnostic-only builds326/330 own59960/26678 exit0 add marker/installation and
certificate-reason traces behind existing flags.327/328 own42233/18410 exit0
retain EXACT opening, mulligan, every phase/action/board and result versus321/322.
The EDF plan retains mana_added=1 but installs no live certificate.331 owner80587
own exit0 shows why: without recorded actions, the main query is payable; once
the same plan carries its recorded Azorius Chancery drop, it becomes
"breakpoint continuation (listed steps payable)". Board/key/prefilter checks
were enabled; no mismatch was reported. Full retained evidence execution321-325.json
and the S8traces; do not implement the speculative cache-alias/marker-key fixes.

New land-tail port333 allows solving the MAIN prefix only for fixed recorded
land plays, without an unresolved rank/compound selector. The existing strict
and both SAFE full applies still run. SAFE recording must reproduce the exact
land actions, including source/face/mode/segment and land scry/bounce pins;
other continuation pins are excluded. LandFloatDemand is compared by its actual
unpaid bill. Every other action field remains an exact equality check. A wrong
land or any unlisted cast/activation/rank remains unsupported. No extra search
or new flag. Public resource queries retain the general continuation boundary.

Red332 owner87812 own exit1:3/22 assertions fail; the search pays the tutor but
the live game retains it and does not fetch. Green333 owner74479 own exit0:
22/22pass, including negative unresolved-rank and different-land checks.
Frozeni62 SHA9530f0343171116009edcf434275c2026f8c5471a0d0382e28c584e04eda3f9f.
334 owner45059 own exit0 DONE4/4 restores EDF nativeT6->T5 with no FD flag.
Both old controls remain exact; AA995915native retains its repairedT5, final
digest and21680units. Full335, identity336 and changed-case337 are running.
This is an execution-boundary port, not adoption or full-deck quality closure.

References320 owner31238 own exit0: all145trees safe. Push323 owner87245 own
exit0 published4dc221dac615665a0b44f6ace96440f6436e6d47. ExactWindows48780098242
watcher97586 is pending behind earlier8e2 run48768084425/watcher58204.


Land-tail source6d2a4e12dde68c186969c230b7b6fb868f2a60b6,
srcf553773dd9e8dd1b9a36e5f4b8d8dd3e34486552. Full335 owner96457 own exit0
passes4825cases/3,853,964assertions. Identity336 owner87062 own exit0 matches
96games/6jobs exact101 mean/digest/work. Changed337 owner29217 own exit0
DONE638/638 verifies all319off win-turn/fingerprint/work controls against316.
Its selected set is281same/27better/11worse. EDF995334T6->T5 is the sole
win-turn change from i59. Both-arm Gods leaf-estimate and Cyclone reports remain;
the EDF-only FD report is gone. All exact remaining cases: land337.json.

## 55. Direct horizon policy coverage is being tested separately

The native forecast policy previously scoped only SimulateToEnd tails. A direct
Solve(HorizonLeaf) bypasses that scope. Test338 owner61068 own exit1 fails1/12
assertions: the horizon still collects with A enabled, while the actual D0 turn
and a nested helper inside its permit correctly keep A. The new candidate339
puts the provider policy scope at Solve entry before memo keys, excluding the
whole actual-D0 permit extent. Existing nested scopes preserve an inherited
forecast context. No new permit/search site, runtime flag or in-window prune.
This is a default-off policy-scope experiment; build and measurement are pending.


339 owner80760 own exit0: selected60cases/1,682assertions pass. Frozeni63
SHAfa36fddcb5c6d46ad33783b0b9c5b06b4b271b788132a8ada0a6b78f866c6e55.
Goblins341 owner57554 own exit0 DONE3/3 does not improve: oldT3, fullAT4,
nativeT4. Native58525units matches the prior native control exactly; prior native
consider counts were already0. FullA's105 accepts must not be attributed to the
native-policy arm.

Bounded342 owner14776 own exit0 DONE24/24 covers the eleven selected slowdowns
and EDF's repaired case. All12off controls match i62 win turn/fingerprint/work.
Four native results recover: Bruna995659T6->5, Gods995463T6->5,
Worldfire995541T6->5, AA995587unwon->7. The last now matches the old final
fingerprint without the independent hold policy. Goblins and the other seven
results are unchanged; EDF retainsT5. This warrants broader checking, not adoption.
Exact rows: logs/mana-proto-a/tail342.json. Selected319 recheck343 (45958),
full unit344 (27812), off identity345 (98274) are running on frozeni63.


Source862dc2bf09ddd383e4583bb8ac5b6758a9918858,
src0ad71099499224572a0da5e6deab7380a5e3eaa7 committed after full344
owner27812 own exit0:4,826cases/3,853,976assertions pass. Identity345
owner98274 own exit0:96games/6jobs mean/digest/work exact101. Frozeni63
matches this source. Selected343 and AA346 remain in progress; neither is a
completed quality result yet.


Selected343 owner45958 own exit0 DONE638/638 verifies all319off controls
against i62 win turn/fingerprint/work. Results:286tied/26faster/7slower.
The four repairs above remain, while Gods995105 gives back a previousT6gain
and now ties the oldT7. All six earlier lost Gods wins still match old win turn,
final fingerprint and work. Both-arm FD lines are unchanged (Gods leaf estimate,
Cyclone leaf_est=none); there is no new native-only report in this selected set.
This is not a fresh/full quality sample. AA346's four-arm sample is running.


AA346 owner18265 own exit0 DONE8/5000. Four old controls match i59 mean,
digest and work exactly. Known plain improves4.862->4.860 (6faster/4slower),
fresh plain remains4.792->4.800 (1faster/3slower). Under hold, both means tie:
known4.858 (4faster/4slower), fresh4.800 (2/2). Prototype CPU under hold is
+62.3%/+26.2%; holding cuts work about20%/15% in the prototype and21%/16% in
old. Combined versus original defaults is known4.862->4.858 but fresh
4.792->4.800. The policy and prototype remain unadopted. Exact metrics and every
moved turn: tail346.json. The historically named fresh250cohort has now been
reused diagnostically and is not a new untouched holdout for a future change.

PGO347 owner56991 is building the frozen source using ./build.sh pgo, for the
next whole-population quality/CPU check with both arms on the same compiler.
Remaining-seven d8/b0 diagnostics349 owner27764 run separately in the two-slot
lane. A larger diagnostic budget cannot replace the normal-settings failures.
Push348 owner68432 own exit0 published4002d4cd38f37f1149802d41b9b0b693276a9c37;
exact CI48791034624 watcher76914 is pending. Superseded0b53 CI48787345225 was
cancelled; its watcher35315 own exit1 is captured (not a compiler failure).


349 owner27764 own exit0 DONE14/14. All seven remaining selected cases recover
the old normal-settings win turn at d8/b0 in BOTH arms, with identical old/native
final fingerprints. No FD divergence line is printed. Exact pairs and work in
tail349.json. This satisfies that specific unbounded diagnostic for these cases;
it is not d5-unlimited equivalence and cannot excuse their normal-settings costs.
Per-deck held-out means and useful missing-line coverage remain required.


PGO347 owner56991 own exit0 trains360jobs/9526games and stamps src0ad71099.
Frozeni63-PGO SHAb68d86366b63d4769f048feed27e798d504d4b2ec92be000784dd11652efdef5.
Parity352 owner55681 own exit0 DONE30/120: all30job means/digests/work match
Release345/342. Fresh whole351 owner73656 is now RUNNING on16workers/RSS40,
with source862dc/i63; this worker exception follows the prior whole26432worker
RSS40failure. The main69pairs use1,000games/arm from untouched1020000 at normal
settings. Two extraAAholdjobs give a separate new four-arm policy comparison:
140jobs/140,000games total. Both arms use the same frozen PGO binary. No partial
quality verdict. Ref350 owner14314 own exit0: all145trees safe.

The optional AA prune also needs a global-unpruned audit escape. Existing human
collection already bypasses it, but DecisionUnpruned does not. Red353 owner32874
own exit1 after successful build: exactly2/13assertions fail (fuel0 rather than3)
in a fresh unpruned process, while ExecutorMenuScope's suppression works.
The audit-only early-return fix and restoration test are building354 beside
frozen351. No normal-play effect is intended; the full measurement retains its
explicit i63source identity.


Audit-only source2c487ea206f3ebfc52b590d8c4ccdd6aa58875a5,
src32ec53f444394bcee59cf4ef5b02871c207e5305. Build354 owner13438 own exit0:
unpruned1case/13assertions and normal60/1682 pass. It uses the existing
DecisionUnpruned global escape, adds no flag/gate and restores ExecutorMenuScope's
prune. Frozeni64 SHA3a4edc874f9442273df33597994d0309af040f79ae0213a48bcde09a47d1c099.
Control355 owner21821 own exit0 DONE34/124: first30jobs/120games match i63
mean/digest/work; four AA995587plain/hold old/native controls match346win turn
and final fingerprint. Full4,826suite was run on i63; this audit-only delta has
the targeted checks above. Exact evidence: fuel355.json. Main351 stays on frozen
i63PGO; no partial whole-population verdict is made.


## 56. Count real mana choices, then separate missing mechanics from policy

### 56.1 Oracle counters included discarded plans

The previous full-game census emitted 68 UNMODELED Hinata reports per arm. Half
came from plans containing only cantrips or other ordinary casts. The reduced
T5 Ponder + Preordain test reproduces the problem: both spells resolve, Reality
Spasm stays in hand, and the oracle nevertheless reports an unsupported untap.

The first guard covered only sequential payment walks and failed. GDB traced the
remaining calls to full trial applications used to construct subdecision axes.
Commit `35cb882f6` isolates the two diagnostic counters around
`EnumeratePlansWithLand`, whose trial boards are discarded. Actual applications
outside enumeration retain their counters. The control casts Spasm for X=1,
returns exactly one of two different tapped lands, increments the real counter,
and still reports UNMODELED.

| check | scope | result |
|---|---|---|
| Reproducer 357 | cantrip-only plan | one failing assertion before the fix |
| Focused 362 | false cantrip flag and real untap choice | 2 cases / 17 assertions pass |
| Combined suite 370 | oracle, resource, script and policy tests | 110 cases / 70,059 assertions pass |
| Normal control 365 | 124 games / 34 jobs | means, digests and work exactly match i64 |
| Paired replay 364 | original seed 30010001, both arms | opening, mulligan, every turn/action/board and result exactly match |

In that paired replay, UNMODELED falls from 68 to zero in each arm. The complete
observations now expose eight PHANTOM reports and five DROP-COVERED reports per
arm, while retaining two DOMINATED-LAND reports. This is not a clean Hinata
verdict. PHANTOM and DOMINATED-LAND were outside conv31's selected MISS summary;
that summary could not establish their absence. Both replays still win T6 with
digest `69778cfacde600ea` and 120,894 work units.

This repairs observation rather than adding a resource mechanic. Exact source,
binary hash, test exits, discarded attempt, traces and every old/new issue are
in `logs/mana-proto-a/hinata362.json`. The frozen engine is i65, source tree
`9f40b08fc734cb7db135f09273000d0f7f512a73`.

### 56.2 Eighteen Mirrorwing reports do not establish eighteen source-birth defects

Shadow 363 replays the four original off-play seeds 30024000, 30024003,
30024004 and 30024008 with the oracle and resource shadow. It reproduces all 18
enumeration reports. Eleven exact queries already have Payable verdicts and
passing strict certificates. Seven anchor orders fail with the possible-copied-
Treasure advisory. Their oracle witness casts Gold Rush before the dork or
Heroism. That advisory alone does not establish a missing token mechanic.

Four controlled literal-order fixtures now pass complete strict and both SAFE
certificate contexts:

| starting sources | declared line |
|---|---|
| Forest, Hierarch | Gold Rush → Mystic |
| Forest, Mystic | Gold Rush → Hierarch |
| Turf, Hierarch, Mystic | Gold Rush → Heroism |
| Game Trail, Hierarch | play Mountain → Gold Rush → Gold Rush → Mystic |

These fixtures pin the target and explicitly release fresh mana with
`freshmode=1`. They demonstrate existing mint-arrival mechanics. They do not
replay all seven original plan pins or establish a full-game advantage from
spending Gold Rush early. The original anchor reports remain available for
usefulness review; the fixtures add no autonomous fallback or family waiver.

Test-only commit `40d20c6b9` shares the same source tree. Build 368 failed on a
const-certificate compilation error and supplied no mechanic result. Corrected
369 passes all four subcases and 40 assertions; combined suite 370 passes as
listed above. Inputs, all exact shadow rows and the fixture boundaries are in
`logs/mana-proto-a/mirror363.json`.

### 56.3 Fresh quality remains a separate requirement

The saved incomplete snapshot of run 351 contains 35 fully completed deck pairs
out of 69: 29 faster and one slower individual win turn, with no completed deck's
mean worse. The run is still active; this is not a whole-population pass. Every
moved turn in that snapshot is retained in `whole351-partial.json`.

Its first slower case, Landfall 1020479, reproduces old T4 versus native T5 in
probe 367. At depth 8 with unlimited budget, both reach T4 with the same final
fingerprint and 20,709 work units. No FD-diverge line is printed. The normal
slowdown remains in the quality report; the diagnostic does not change shipped
budgets or prove depth-5 unlimited equivalence. Exact controls and scope are in
`logs/mana-proto-a/landfall367.json`.

## 57. Fresh Alchemist policy evidence and the cost of refusing a line

### 57.1 Complete four-arm sample

All four Alchemist jobs in run 351 have completed: 1,000 paired games per arm,
seed and game index 1020000–1020999, frozen i63 PGO, normal shipped settings.
The parent whole-deck run is still incomplete. The policy is the user's goldfish
rule: hold Nourish, Feed the Clan and Weather the Storm until they can fuel mana.
An opposing aggressive deck could justify defensive life gain in real 1v1;
this experiment does not model that use.

| arm | average turn, losses scored 9 | thread CPU s | search units |
|---|---:|---:|---:|
| Old engine, ordinary policy | 4.889 | 664.971 | 19,079,989 |
| Prototype, ordinary policy | 4.886 | 1,070.044 | 19,481,931 |
| Old engine, hold fuel | 4.876 | 524.832 | 15,148,560 |
| Prototype, hold fuel | 4.871 | 937.067 | 15,553,373 |

Holding fuel under the prototype gives nine earlier wins and three recovered
wins, with no later or lost wins. Under the old engine it gives eight earlier
wins and three recovered wins, but one later win. Comparing mana engines with
holding enabled gives five earlier wins and no later wins. Comparing the
combined change against original defaults gives thirteen earlier wins, three
recovered wins and one later win. Every moved game is retained in
`logs/mana-proto-a/aa374-fresh1000.json`.

Holding reduces CPU by 21.1% under the old engine and 12.4% under the prototype.
The mana prototype itself still costs 60.9% more CPU with ordinary policy and
78.5% more with holding. The combined change costs 40.9% more than original
defaults. This supports the fuel rule while leaving a substantial payment cost
to address. It does not establish whole-deck readiness or adopt a default.

### 57.2 Slower games remain visible

Probe 375 completes ten exact replays covering both Alchemist mana slowdowns
and the old-engine policy slowdown. Normal win turns and final fingerprints
match run 351. At d8/b0 both mana arms recover T6 for 1020263 and T5 for
1020709, with equal final fingerprints within each pair. The old-engine hold
policy also recovers T6 for 1020263, with a different final fingerprint.
No FD-diverge report appears. The traces show changed early development;
they do not establish a new dropped-payment defect. The normal losses remain
counted. See `logs/mana-proto-a/aa375.json`.

The later incomplete 58-of-69 deck-pair snapshot also contains EDF1020480
(old T7, prototype unwon by the eight-turn limit) and EDF1020669 (T4→T5).
Probe 377 completes eight exact controls: both normal pairs reproduce win
turns and fingerprints; d8/b0 reaches T7 and T4 in both arms, respectively,
with pair-equal final fingerprints. No FD-diverge report appears. Average 9
for the normal unwon job is its loss penalty, not a turn-nine win. These
failures remain part of the normal quality result. See
`logs/mana-proto-a/edf377.json`.

### 57.3 Measure refusals before adding alternatives

The complete AA subset's timers identify the largest measured paths:

| prototype policy | gate elapsed s | route-1 bound path s | ordinary apply probes s | certificate construction s |
|---|---:|---:|---:|---:|
| Ordinary | 240.756 | 146.989 | 69.222 | 0.940 |
| Hold fuel | 230.881 | 139.808 | 79.905 | 0.676 |

These are steady-clock elapsed timers, while the earlier CPU table uses thread
CPU. They can overlap and must not be summed as disjoint CPU attribution.
Route 1 includes query construction and the full refusal path, not only flow.
The data are in `logs/mana-proto-a/aa374-timing.json`.

A single-game trace, probe 376, reproduces AA1020709's normal turn, digest and
work. Its 403 full bound refusals have twelve printed summaries; every summary
includes a pinned Seedcradle Witch retap. The scalar filter treats extra taps
as any color. The summaries do not identify which full-flow constraint fails.
An initial reduction was unsuitable: the original filter already rejected its
missing color, and its positive control could not realize the declared order.
Corrected test 379 uses a blue-funded Galvanic untap of a green Elf beside a
white bill. The full solver refuses it, but the scalar filter passes it. Its
Plains control and the existing multi-color repeat-tap control pass. Retaining
the pinned source's original color mask is therefore a soundness and performance
candidate, subject to unchanged-play and measured-cost checks. It adds no cast
permutations or strategic prune. Raw runtime summaries and scope are in
`logs/mana-proto-a/aa376-bound.json`.

The color-mask candidate passes its corrected focused checks (2 cases / 51
assertions) and the combined suite (111 cases / 70,080 assertions). Probe 382
then runs the same 48 games on i65 Release and the candidate Release, including
old-engine controls. All per-game win turns/fingerprints and job means/digests/
work match. It reduces full bound misses from 112,163 to 109,836, but native
total CPU is 1.0230 times baseline while its off control is 1.0247 times baseline.
That is no useful measured total saving. The sequential old-hold windows also
have substantial timing variation. The candidate is rejected and its source
and test changes are reverted exactly; no additional repeat is warranted.
`retap382.json` retains the data, exits, hashes and rejected patch. This is an
example of declining additional maintenance without an observed benefit.

## 58. Complete fresh 69-deck quality and CPU comparison

Run 351 has completed with its own exit 0 and DONE140/140 jobs. All 140,000
per-game records and every expected game index pass `complete_job`. The main
comparison is 69 decks × 1,000 games × two arms; the extra 2,000 AA hold games
remain the separate four-arm policy analysis in §57. Source is i63
`862dc2bf09ddd383e4583bb8ac5b6758a9918858`, PGO binary SHA
`b68d86366b63d4769f048feed27e798d504d4b2ec92be000784dd11652efdef5`.
Seed and game index start at 1020000. Shipped profiles and budgets are unchanged.
The original 16-worker / RSS40 settings were retained because the preceding
32-worker population run had exhausted its cap.

**This prototype still fails the per-deck quality requirement.** Seven deck
means improve, 60 tie, and two get worse. There are 41 earlier wins, six later
wins and one lost win among 69,000 paired games. All individual changes remain
in `logs/mana-proto-a/whole351-final.json`; the complete per-deck quality, CPU
and query table is in `logs/mana-proto-a/inplay/whole351-fresh69-i63/report.md`.

| deck with changed mean | old | prototype | earlier / later / lost wins | CPU change |
|---|---:|---:|---:|---:|
| Accomplished Alchemist | 4.889 | 4.886 | 5 / 2 / 0 | +60.9% |
| Bruna | 4.853 | 4.851 | 2 / 0 / 0 | +45.1% |
| Eldrazi Displacer Flicker | 4.039 | 4.040 | 2 / 1 / 1 | +50.6% |
| Elves | 4.184 | 4.160 | 24 / 0 / 0 | +23.8% |
| Fungus | 4.531 | 4.528 | 3 / 0 / 0 | +19.6% |
| Merfolk Turns | 5.446 | 5.445 | 1 / 0 / 0 | +7.3% |
| NivMizzetCombo | 4.506 | 4.505 | 1 / 0 / 0 | +14.2% |
| Pirates | 4.319 | 4.321 | 0 / 2 / 0 | +29.6% |
| Treasure Hunt | 4.038 | 4.036 | 2 / 0 / 0 | +10.9% |

All seven slower/lost cases have exact normal replays and paired d8/b0 checks:
Landfall1020479 (367), AA1020263/1020709 (375), EDF1020480/1020669 (377), and
Pirates1020433/1020691 (385). Every normal win turn and final fingerprint
matches the main run. Both Pirates pairs recover T4 with equal fingerprints
and work at d8/b0; all other pairs also recover the old normal win turn, with
pair-equal final fingerprints. No FD-diverge report appears in these probes.
These diagnostics do not repair the normal losses or prove d5-unlimited
equivalence. `pirates385.json` retains the final eight controls.

Pooled thread CPU increases **15.1%**, with substantial variation. Hydras costs
109.2% more, AA 60.9%, EDF 50.6%, Merfolk 49.1%, and Bruna 45.1%. Gods adds
813 CPU seconds and Blood Sun 597 seconds in this sample. A single pooled
ratio cannot justify these deck costs. The result argues for measuring and
removing repeated refusal work, while retaining the requirement to prove any
proposed filter sound. The rejected color-mask candidate in §57 is not a
solution to that overall cost.

Complete per-deck elapsed-timer counters are retained in `whole351-timing.json`.
Hydras has 33,979,564 route-5 queries taking 405.49 elapsed seconds, versus
12,951 route-1 queries taking 0.28 seconds. It accepts no added line and has
identical final fingerprints in all 1,000 pairs. The next performance diagnosis
should establish why those repeated queries reach route 5; the AA color-bound
experiment addresses a different path. Route 5 alone does not distinguish an
ordinary refusal from an unsupported dependency.

No default, ground truth, ledger allowance or adoption changes follow. The
fresh sample is now diagnostic if used to change the design; a later tuned
design needs a new held-out quality measurement. Remaining mechanic coverage
and the omitted heavy oracle populations are independent requirements.

## 59. Stop rebuilding a query whose board model is already unsupported

Hydras389 replays seed/game index 1020561 with the existing H3 resource site
sample. Its final win turn and fingerprint match run 351. All 35 sampled
nonempty gate UNMODELED answers name the same hard board obstruction:
`land-tap amplifier on the battlefield: Vernal Bloom`. This identifies a cause
for that sample; it does not prove the cause of every route-5 query in run 351.
The original resource model and full solver remain unsupported on that board.

Commit `fdbed9595b605de7ac36661799ac90d2705b6032` reuses that existing board fact
before building candidate models or a whole-line key. A nonempty query retains
the same non-answer, -1; it does not become Unpayable. Empty queries remain
payable. The existing key-check diagnostic compares this answer against the
full solver and still compares full keys for memo-backed answers. There is no
new flag, cast order, search branch, walk ceiling or strategic prune. Adding
actual amplifier support later must remove the underlying hard obstruction;
this change does not close that coverage gap.

| check | result |
|---|---|
| Reduced old-source test 394 | 3 intended failed assertions out of 17 |
| Focused 395 | 1 case / 17 assertions pass |
| Full suite 396 | 4,830 cases / 3,854,050 assertions pass |
| Normal controls 396 | 40 jobs / 160 games; means, digests, work, win turns and fingerprints exactly match references |
| Full solver comparison 397 | 4 games; no key/verdict mismatch; means, digests and work match |

The first sixteen ordinary Hydras games had little overhead. The cost probe
therefore selects up to sixteen games from run 351 with 100,000–200,000 route-5
misses, in game-index order. Only two qualify, 1020621 and 1020858. This is an
explicit cost diagnostic, not a fresh quality or whole-deck runtime estimate.
An initial setup incorrectly asserted that sixteen existed and produced no
gameplay evidence; corrected 392 uses all available qualifying games.

| selected two-game total | old i65 Release CPU ms | new i67 Release CPU ms |
|---|---:|---:|
| Off controls | 4,299 | 4,202 |
| Prototype | 8,737 | 6,168 |

Prototype CPU falls 29.4%, versus 2.3% for the off controls. Every result,
fingerprint and work count is exact. Most full unsupported queries become fast
cached non-answers; substantial enumeration cost remains. These measurements
justify retaining this small implementation change, but cannot establish a
new whole69 CPU ratio or repair either deck-quality loss in §58.

The frozen i67 Release SHA is
`1f24344fa24f90271995cb3f2d98dff33da8a731d4a6f9f6995c7d6833809685`,
source tree `d80d5ee54d006827e737784e85ac233cf5fbdd73`. Inputs, failed and
successful checks, hashes and timing scope are retained in `hard396.json`;
the original sampled site records are in `hydras389.json`.

### 59.1 Whole Hydras diagnostic confirms the current overhead

PGO399 completes 360 training jobs / 9,526 games and parity403 completes 40
jobs / 160 games with exact i67 Release results, digests, work and per-game
fingerprints. Frozen i67 PGO SHA is
`f24ed923f15a38b0380d5addeffd4727970b5ea5ee8a619f45b2e970dc10353d`.
The exits, stamp and parity results are retained in `pgo399.json`.

Run401 then completes one pooled comparison, 80 interleaved jobs / 2,000 games
on 32 workers: 1,000 legacy-off and 1,000 prototype-on Hydras games, the same
1020000 block, unchanged profile/budget, 25-game chunks. Parent exit is zero;
every job and expected game index is verified. **Every win turn and final
fingerprint matches run351**, with mean5.415 in both arms and no added gate
acceptance. Thread CPU is 667.786 seconds off and 829.078 seconds on: current
prototype overhead is **24.2%** in this isolated pool. Full route-5 misses are
645; total gate elapsed time is 3.738 seconds.

The prior whole69 pool measured Hydras overhead109.2%. It used different
batching and compiler profile; the two ratios are not a controlled before/after
percentage for this code edit. The selected Release comparison in §59 measures
the edit directly, while this pool measures current whole-deck overhead against
the legacy path. The reused block is diagnostic, not new held-out adoption
quality. Remaining overhead is material and is not removed by shrinking a walk
ceiling or dropping an option. All 2,000 outcomes, job results and exact scope
are in `hydras401.json`.

## 60. Refreshed full-game coverage census, with all report classes retained

PGO386 completes its normal whole-suite training: 360 jobs / 9,526 games, own
exit 0. Compiler parity393 completes 34 jobs / 124 games, own exit 0, with
exact Release means, digests, work, per-game win turns and final fingerprints.
This freezes i65 PGO, source tree `9f40b08fc734cb7db135f09273000d0f7f512a73`,
SHA `63691d5f87b4fb51318f7dcddfbabb6178455d38ca8e97a9bec7766a328c3627`.
Evidence: `logs/mana-proto-a/pgo386.json`.

Run387 uses that engine on the exact conv31 inputs and flags: 66 decks, 140
jobs, 1,126 full games. All jobs and expected game indices are complete; its
driver and engine exits are both zero. AA, EDF and Galadriel remain omitted
from this census and independently under discovery373. This is not a full69
convergence claim, and is not a census of the later i67 CPU change.

| selected report class | off | prototype |
|---|---:|---:|
| ENUM-GAP | 25 | 23 |
| APPLY-DROP | 7 | 7 |
| APPLY-DROP-ORDER | 4 | 4 |
| DOMINATED-CREATURE | 3 | 3 |
| DOMINATED-HASTE | 4 | 4 |
| ORACLE-GAP | 109 | 109 |
| UNMODELED | 0 | 0 |
| CAPPED | 1 | 1 |

Here UNMODELED describes the oracle's audit scope. It is distinct from the
resource solver's own unsupported verdict; the Vernal Bloom limitation in §59
and the other model gaps remain open.

There are 57 decks per arm without a report in this selected set. Other raw
classes remain visible: prototype totals include PHANTOM1,456,
DROP-COVERED1,268, DOMINATED-LAND1,743, CONTINUATION-DIFFERS475,
DOMINATED-LIFE397 and HIDDEN-INFO7. Their absence from the selected table is
not absence from the run. The existing driver stores only placeholders for
non-selected raw examples; complete class counts are preserved in
`logs/mana-proto-a/conv387.json` alongside every deck's selected/all counts.

The historical tally helper hard-codes an arm named `augd`, while the unchanged
manifest uses `augideal`. Its empty `augd` output is not an on-arm result. The
published summary validates every actual manifest job and groups its actual
arm name; no missing arm is presented as clean.

Six prototype APPLY-DROP observations are CycloneT5 alternatives at seed
30010002/global game index10002. Each explicitly reports **no failed mana
payment**. Probe398's ordinary off/on traces retain the same final fingerprints
as census387 and already win T5: Ponder, Cyclone, Street Wraith into Emrakul,
then the extra turns end at opponent life -11. All those turns retain the T5
label. The six T5 alternatives cannot improve this sampled win-turn result.
This is a scoped usefulness finding, not a payment repair, universal dominance,
provider prune or oracle waiver. Lifecycle/reveal departures in other cases
remain open. The six raw reports and both retained full traces are in
`logs/mana-proto-a/cyclone398.json`.

### 60.1 Heavy discovery completes without establishing convergence

All six discovery373 games complete with parent exit 0. Both arms win T6 and
have equal digests within each AA, EDF and Galadriel pair. AA holds the three
pure life-gain spells in both arms, following the user's doctrine. Its off/on
reports still contain two opaque combo macros each and 98/68 capped decisions.
Galadriel reports 236 UNMODELED observations per arm because payment enumeration
was capped. EDF retains three PHANTOM and seven DOMINATED-LAND reports per arm.
All report classes and representative details are in `heavy373.json`.

AA consumes 2,257.6/4,637.1 CPU seconds in this expensive oracle diagnostic,
with 29,629 aggregate route-trial replay warnings retained in the log. Those
warnings need attribution; they are not independent proof of an illegal normal
game. These are not normal-game CPU estimates. The one-game discovery cannot
close the omitted heavy populations, and repeating it without a concrete new
risk would be poor use of development time. No limits or allowances change.

## 61. The fresh EDF losses expose the user's untapper policy directly

The already-completed normal traces in probe377 provide two concrete cases:

| game | selected early play | visible resources |
|---|---|---|
| 1020669 T2 | Cloud, then Eladamri's Call | two one-mana lands; Cloud costs and returns two; Emiel is in hand but its blink costs three; no Training Grounds |
| 1020480 T4 | Drake, Drake | two lands worth five total; each Drake costs and returns five; the hand contains only those two Drakes and no outlet is on the battlefield |

These are the kinds of early payload expenditure the user wants held. The
first cannot bank mana through the currently available Cloud/Emiel loop. The
second adds bodies without increasing available mana or assembling a visible
loop. Existing provider ordering does not itself exclude those setup plays.
`edf402-doctrine.json` retains the exact trace frames and checked card data.

The initial proposal was a separate `OffersCastNow` restriction. The implemented
experiment below uses the collected-action hook, which receives the resolved bill
and is shared by search, rollout, depth zero and execution.
It must preserve profitable untaps, potential land/Aura improvements, zero-
initial-gain Drake combo starts, Cloud with Training Grounds, and human/global
unpruned inspection. Positive-mana noncombo plays remain allowed for now, per
the user's qualification. This is a candidate strategy restriction, not a new
payment verdict or proof that these normal losses are already fixed.


## 62. EDF holding experiment: collection checks pass, one selected loss recovers

`MTG_EDF_HOLD_EARLY_UNTAPPERS` is a default-off per-job provider experiment,
independent of A. `RestrictsCollectedActions` / `CollectedActionAllowed` hold a
neutral or negative hand-cast untapper unless it can profit through a visible
blink outlet or a conservative same-turn improvement remains possible. The
refund includes tapped and enchanted lands; the bill is the collected action's
resolved cost. Unknown hand/board cards, hand Auras/reducers, possible land drops,
profitable other payloads and reachable tutor outlets preserve the option. Human
and global-unpruned inspection keep every legal cast. No new order search,
payment verdict, default or ground truth changes.

The actual collector test first fails on the two intended neutral cases (33
assertions, two failures). After implementation it passes 37 assertions; fresh
unpruned and human processes pass 10 and 39 respectively. The full unit suite
passes **4,831 cases / 3,854,087 assertions**. Forty baseline jobs / 160 games
retain exact means, digests, work, win turns and final fingerprints. Four new
plain controls also match frozen i67. Diagnostic412 repeats all 168 games with
full off-arm statistics: every result and work count matches409. See
`edf405-red.json` and `edf409-policy.json`.

| selected game | old plain / hold | A plain / hold |
|---|---|---|
| Cloud1020669 | T4 / T4 | T5 / T4 |
| Drake1020480 | T7 / T7 | unwon / unwon |

Cloud's held result has the old final fingerprint. Drake's neutral T4 casts are
removed, but on T5 the hand-Aura escape allows **Drake → Drake → Overgrowth**;
both cards are still spent before any yield improvement and search work rises.
This exposes the experiment's boundary: collection preserves *possible*
improvements without knowing what the selected plan uses. It is not a full
line-level usefulness restriction. The failed normal result remains counted;
no extra order is justified by this experiment.

Fresh four-arm quality and CPU measurement remains pending. The planned cohort
is 1040000–1040999, chunked 25 in one pool, with the ordinary play profile and
budgets. Use current PGO, verify parity, and retain every slower game before
judging the policy. Do not infer population quality from these two selected
regressions or expand the implementation solely to force their recovery.


## 63. Fresh EDF holding sample: a small gain, little CPU relief

Frozen i68 PGO (`d8a2e0a87`, src `f7467409c53d772170c38dd3f2a1e62de8abff01`)
passes compiler parity on all 48 jobs/168 games against Release: means, digests,
work, win turns, final fingerprints and per-game wins are exact. PGO training
completes 360 jobs/9,526 games. `pgo414.json` retains the owning exits and binary SHA.

Fresh411 completes 160 interleaved 25-game jobs in one 32-worker/RSS40 pool:
**1,000 games per arm**, gi1040000–1040999, ordinary play profile/budgets. Every
expected job/index and all 4,000 physical outcomes are verified. No source or
policy changes occurred in this frozen binary during the run.

| arm | loss-penalized mean | thread CPU seconds |
|---|---:|---:|
| old / plain | 4.092 | 1551.175 |
| old / hold | 4.091 | 1550.436 |
| A / plain | 4.091 | 2543.710 |
| A / hold | 4.090 | 2528.326 |

Holding improves only 1040810 (T7→T6) in both payment arms, with no worse games.
Its CPU change is −0.05% in old and −0.60% in A: little practical speed benefit.
Under hold, A has two earlier games and one later game versus old, mean −0.001,
at **+63.1% CPU**. Combined versus original defaults: three earlier, one later,
mean −0.002, **+63.0% CPU**. This small sampled edge is insufficient evidence for
adoption or a general claim of strategic dominance.

Every changed win turn remains in `edf411-fresh1000.json`, including 1040818:
old T7/A T8 in both policy states. Normal and d8/b0 four-arm diagnostics424 are
running on frozen i68; their result is pending. The earlier selected Drake loss
also remains open. The new sample does not erase the earlier whole 69-deck failures.
No more expansion of this collector rule is justified solely by these selected
cases. Continue resource coverage rather than tuning the hand-Aura escape to
force their recovery. Defaults, ground truth and the mana-clean ledger remain
unchanged.


## 64. Canonical untap-land host correction, before A's amplifier model

The new resource fixtures exposed a separate engine error. `UntapLandHostsOfUncached`
looked only at lands with attached Auras, so a bare Forest under Vernal Bloom
never improved Arbor Elf's output. With Forest, Arbor Elf and Bloom on the board,
the ordinary engine dropped Melira after casting Scavenging Ooze despite four
real mana being available. Isolated red422 has three intended failures in 11 assertions:
no host class, no bonus and the dropped second cast.

The canonical helper now scans eligible lands when a global bonus is live,
retains its Aura-host shortcut otherwise, and tests the land's current subtype.
The latter preserves Arbor's restriction when a printed Forest becomes an Island.
The existing bonus credit determines amount, colour and controller eligibility;
there is no new card-specific yield estimate or environment flag.

Green423 passes both the canonical case and EDF policy checks (58 assertions).
Controller and islandization negatives pass. The full suite passes **4,832 cases /
3,854,108 assertions**, excluding only the deliberately red, unimplemented
resource-amplifier test. All 48 jobs/168 normal games retain exact means, digests,
work, win turns, final fingerprints and per-game play digests versus i68.
The canonical source gets its own commit before A's representation changes.
`untapper427-canonical.json` preserves every result; current Release is frozen i69.

All 11 resource-amplifier expectations are now cleanly red: each positive
ordinary engine witness passes, while A returns UNMODELED. These cover existing
and declared amplifiers, later land drops, ETB returns, preserved Arbor growth,
fixed colours, Gauntlet choices/basic restriction and Nissa's controller scope.
No A amplifier model or new coverage claim is included in this correction.


## 65. Fixed global land-tap bonuses now enter the resource-time model

Current working source i70 compiles fixed global land-tap bonuses into typed
lanes. Existing bonuses use the canonical qualification/credit visitor. Declared
amplifiers add timed yield arrivals to qualifying lands; later lands receive the
resolved prefix's bonuses. The same growth path updates preserved untappers and
new hasted untappers born after the amplifier. No cast-order search or new
choice kind is added. More affected lands can increase the existing tap-window
allocation choices; the live extension remains at its previous setting.

An optional third argument to the canonical visitor exposes snow provenance
without changing existing two-argument callers. Triggered bonus mana belongs to
the bonus ability's source; Liliana's granted ability belongs to the land.
The resource model also keys snow changes and future-land amplifier/controller/
choice inputs. Bare-bill snow fixtures test this representation; they do not
prove complete mixed-snow execution or every virtual untapper face. See
[Comprehensive Rules 106.3 and 107.4h](https://media.wizards.com/2026/downloads/MagicCompRules%2020260417.pdf).

After the isolated canonical correction, red426 has 11 intended model failures
in 82 assertions, with all positive ordinary engine witnesses paying. Focused
checks now pass **4 cases/218 assertions**, including complete strict and both SAFE
certificate applies, fast-gate consistency and warm memo colour/snow mutations.
The full suite passes **4,834 cases/3,854,288 assertions**, no excludes. Board-cache
and prefilter checks pass 180 assertions. Four normal full-key-check games have
zero key/verdict mismatch. Evidence: `global436-model.json` and the diagnostic
trace in `s8/global439-trace.log`.

All 48 normal comparison jobs/168 games keep exact win turns, final fingerprints
and play digests. Only the 16-game native Hydras job changes search work:
268145→257135 units. The remaining work counts are exact. Current Release and
unit binaries are frozen as i70, separately from canonical-only i69.

### 65.1 Remaining model and execution boundaries

- Legendary amplifier replacement is explicitly UNMODELED; counting both Nissas
  would be wrong. Replacement/departure profiles remain necessary.
- An unresolved amplifier colour or an unbound chosen type of a declared land
  remains UNMODELED.
- Virtual untappers still omit native host colour/snow faces. Their valid ordinary
  colour remains usable, with omitted supply explicitly recorded so failure is
  Unknown. A newly enabling land for an initially uncompiled untapper is also
  explicit omitted supply. These require host-profile/receipt work, not a card waiver.
- Gauntlet's separate power boost of power-scaled mana dorks is not a land bonus
  and remains omitted supply.
- The mid-line land fixture uses an explicit literal sequence. Native positive
  land slots count watcher casts; this test adds no live ordering option.

### 65.2 The new coverage exposes substantial query cost

In the selected Release comparison, native Hydras 1020858 rises from 3.532 to 19.558
CPU seconds, while off stays 1.849→1.850 seconds. Results, fingerprints and units
are exact for that game. This is an isolated diagnostic, not a whole-deck CPU
estimate, but it is a concrete cost problem. Restoring blanket UNMODELED would
hide the new representation. Before another long population run, investigate an
exact shortcut for static unrestricted resource pools and pure consumer bills,
validated against the full compiled solver on every fast answer. No such cut
is implemented yet. Full quality/CPU convergence and adoption remain open.


### 63.1 Normal reproduction identifies a profitable early Drake

Probe441 reproduces 1040818 old T7/A T8 and both final fingerprints on frozen i68 PGO.
Opening hands and mulligans are identical; the games match through T4. On T5 A
casts Overgrowth and a profitable Drake, while old holds them until T6. Both
still draw Mariposa from Conservatory on T5. Later land and draw choices diverge,
and old's T6 Drake supplies a later burst. Full traces are retained in
`edf441-normal.json`. This is a concrete lead for the user's provisionally
allowed positive-mana/noncombo class, not a general dominance proof or grounds
to expand the current collector rule. Diagnostic424 remains running; no
exhaustive recovery claim is made. Normal probes 441 use the remaining small
lane capacity because their equivalents are queued behind 424's long deep jobs.


## 66. Static G/generic shortcut tested and removed

A bounded exact shortcut reused compiled board/candidate summaries for unrestricted
initial supply and fixed G/generic consumer bills. It excluded arrival effects,
untaps, coupled/restricted sources, Snow demands and prefix-dependent costs. The
candidate passed 4,835 unit cases / 3,854,406 assertions and every selected live
fast-answer comparison (four Hydras games, zero key/verdict mismatches). All four
outcomes, digests and work counts were identical.

It did not address the measured cost: selected 1020858 native CPU was
18.296 seconds on i70 and 18.607 on the candidate; off was 0.823/0.816.
1020621 native was 4.876/4.895. The candidate is removed. Its exact non-debug patch
is retained at `logs/mana-proto-a/static451-rejected.patch`; no shortcut, flag,
strategic prune or permanent unsupported-case waiver remains from it.

Fixture setup initially named unavailable Signets (444/445) and left an Overgrowth
host unpinned (446). Final 448 fixed those fixtures and passed 118 focused
assertions. Those intermediate failures do not constitute a model regression.

## 67. Profile-guided reuse of compiled enabler effects

A user-space CPU sampling profile of published i70 on native Hydras 1020858
recorded 1,711 samples with zero lost samples. Inclusive samples place
`IsEnabler` at 10.17%, `BuildLineCore` at 13.85%, the augment probe at 4.56%,
and the old sequential cross-enumeration memo path at 24.84%. `RunFlow` accounts
for 0.94% self samples. These overlap and must not be added. The earlier plan
to focus on static arithmetic before key construction missed a substantial
repeated compilation cost; a flow-only optimization would also have a small ceiling.

The retained candidate i72 caches **only** a step's compiled enabler-effect bit
for the current resource board. It uses the canonical board/step inputs, including
whether any declared step enables the scaled-prefix compiler. Pairwise haste
relationships still inspect the actual whole line. Land/Aura classifications
already known to be true return directly. The cache is discarded when the
resource board part changes; it does not retain another population of board
models. No verdict, order, search budget charge or strategic restriction changes.

`MTG_RESOURCE_BOARD_CHECK=1` now recomputes every enabler-cache hit as well as
checking the existing board cache. A new warm-cache fixture changes whole-line
haste partners and a board haste grant, then restores the original query. Its
first version used power-scaled Marwyn, whose hasted supply is explicitly omitted
by the existing model; using fixed-yield Elvish Mystic tests the intended modeled
transition without changing that coverage boundary.

Validation: full459 passes all 4,835 cases / 3,854,304 assertions with the diagnostic
on and zero enabler/board mismatches. Normal458 matches i70 in all 48 jobs /
168 games, including every per-game win, play digest and work record. Key460's
four selected Hydras games match those same results/work with every fast answer
checked and every enabler-cache hit recomputed; all kcx counts are zero.

The first isolated Release measurement reduces native 1020858 from 18.296 to
16.502 CPU seconds; off is 0.823/0.801. Native 1020621 is 4.876/4.758. Across three trials, the
median is 17.316→16.502 seconds (4.7% lower); the off control median is
0.789→0.803 seconds. The other native game is 4.686→4.758 seconds, with its off
control 3.349→3.432. Thus the gain is specific to the expensive case, and the
first trial overstates its repeated median. Reversed-order measurements and
exact identity checks are retained in `logs/mana-proto-a/enabler462.json`.
This is a selected development diagnostic,
not a whole-deck CPU or quality claim. Full mana convergence and adoption remain
open, and the fresh EDF later-game deep diagnostic remains running.


## 68. Fixed land arrivals no longer receive life-growth slack

The scalar candidate summary added `CapOf(arrival) + 1` for **every** yield arrival.
The extra unit covers a life-scaled creature's `max(1, life)` floor after a prior
life gain. Fixed land bonuses have no such floor. Counting a declared Bloom's
four +G land arrivals as eight units widened both the prefilter and the walk.

The separate i73 change removes that extra unit only for land arrivals. Other
creature-growth slack stays conservative, and the walk still retains the entire
legacy credited bound. This is a tighter upper bound on represented supply;
no order, source shape or strategically disfavored line is removed.

Red466 confirms both intended failures: four arrivals were counted as eight,
and the scalar prefilter passed Bloom + Jumbo even though the full model already
proves its eleven-unit bill unpayable against at most ten units. In the same
state Bloom + Ooze completes its strict/both-SAFE certificate. Green467 passes
both the new fixture and the existing payable-subset walk-credit tests (290
assertions, including life growth, untaps, rituals, Treasures and land Auras).
Setup465 only corrected a const certificate in the new fixture before red466.

Full470 passes **4,836 cases / 3,854,322 assertions**, with no exclusions and board/
enabler-cache checking on. Normal469 retains every outcome and play digest in all
48 jobs / 168 games. Seven native jobs use slightly less charged work; every
other job's work is exact. Bruna, EDF and Hydras remain represented in those
reductions; they are retained explicitly in `land472.json`. This requires a fresh
held-out quality comparison before adoption, despite the unchanged selected play.

Verify471 recomputes every selected prefilter refusal, every fast verdict and
every enabler-cache hit: four games finish with pfu=0, kcx=0 and no board/enabler
mismatch. All outcomes, digests and work match their normal runs.

| Selected Release game | i72 CPU seconds | i73 CPU seconds |
|---|---:|---:|
| Hydras 1020858 off | 0.832 | 0.832 |
| Hydras 1020858 native | 16.744 | 5.630 |
| Hydras 1020621 off | 3.547 | 3.571 |
| Hydras 1020621 native | 5.268 | 4.221 |

The costly native case uses 66.4% less CPU and asks 1,059,873 gates instead of
1,876,072. All four selected physical results and charged work are exact. This
identifies substantial avoidable work from a loose bound, without restoring the
old blanket unsupported amplifier answer. These are isolated development
measurements, not whole-deck CPU or full-gamut quality convergence. Current PGO
must be regenerated and checked before the next long population measurement.

## 69. Current PGO parity and refreshed completeness census

PGO473 finished with its own exit 0 on source `6c7648925`, tree
`5ffacb55b2185403441259f1170ec94eb0938c96`. Training completed all 360 jobs /
9,526 games. The frozen i73 PGO binary SHA256 is
`be2c81c605f7b12b92bad259aed2d9053c8c9982496e8256423b67d21d1da939`.
Parity477 also exits 0: all 48 jobs / 168 games exactly match i73 Release
means, digests, charged work and every per-game wins/units file. Both stages
used the available 32 workers and a 40 GB RSS cap. `pgo477.json` records these
checks; this is compiler parity, not a new held-out quality result.

Census475 then completes all 140 jobs / 1,126 games over the same 66 decks and
oracle settings as census387. Both driver and engine exit 0. Every job reports
its expected game count. All raw class totals **and every per-deck class count
are exactly unchanged** from census387, including the off control.

| Selected report class | off | A with ideal ordering |
|---|---:|---:|
| ENUM-GAP | 25 | 23 |
| APPLY-DROP | 7 | 7 |
| APPLY-DROP-ORDER | 4 | 4 |
| DOMINATED-CREATURE | 3 | 3 |
| DOMINATED-HASTE | 4 | 4 |
| ORACLE-GAP | 109 | 109 |
| UNMODELED | 0 | 0 |
| CAPPED | 1 | 1 |

The 57 decks per arm without a selected observation remain a scoped count,
not clean 69-deck convergence. Heavy AA, EDF and Galadriel coverage remains
separate. `conv475.json` retains all classes, including the nonselected life,
land, hidden-information and continuation reports. No usefulness finding or
policy preference silently removes a report from this measurement. The global
bonus fixtures establish mechanic support, but add no measured recovery in
this particular full-game sample.

Fresh whole476 has now started on that same frozen binary. It uses new seed /
game indices 1060000–1060999, normal shipped profiles and budgets: 69 decks ×
1,000 games × two payment arms, plus four supplemental 1,000-game jobs for
independent AA/EDF holding-policy comparisons. Main holding flags are explicitly
off. The 16-worker exception retains the previous measured whole-population
memory limit: 32 workers exhausted the 40 GB cap, while 16 succeeded. Normal
cache settings are preserved. The manifests and launch scope are retained in
`logs/mana-proto-a/inplay/whole476-fresh69-i73/`.

This run is **in progress**. It has no current whole-population quality or CPU
conclusion. Earlier normal-settings failures, incomplete coverage and the EDF
deep diagnostic remain open. No defaults, ground truth, ledger or adoption
change follows from these checks.

## 70. The shared life-budget boundary has concrete counterexamples

Authored-board audit480 uses frozen i73 Release with the resource shadow,
sample interval 1 and certificate checking enabled. Its one-slot / 2 GB runner
exits 0 on all six scenarios. The three-mana spell is Staff of Domination;
the resource model returns Payable in all six cases.

| Sources and starting life | ordinary engine payment | A's whole certificate |
|---|---|---|
| Three Sunbaked Canyons, life 2 | refuses | tap refused: life cost cannot be paid |
| Three Sunbaked Canyons, life 4 | pays | passes |
| Three Canyons + Mountain, life 3 | pays | script short: an additional `{1}` payment |
| Two Forests + three Canyons, life 2; Nourish then Staff | pays the whole line | passes |
| Two Ancient Tombs, life 3 | pays | dies at −1 life |
| Two Ancient Tombs, life 5 | pays | passes |

This proves the open resource-model defect: objective prices on painful mana
do not enforce a shared life budget. It also distinguishes a life cost that
cannot be paid from an executable damaging payment that fails the complete
certificate's survival requirement. The ordinary gate can admit a line whose
subsequent payment fails; its admission alone is not proof of execution.

The positive controls constrain a repair. A blanket low-life source exclusion
would lose the completing Nourish-first line. Two Tomb activations deal four
damage while supplying four mana, of which Staff needs three; a fixed fee
cannot be charged solely by the number of flow units spent. Existing per-unit
life objective values therefore cannot simply become a feasibility bound.
Any feasibility dependency on current life also needs that value in the
resource memo key, in addition to the existing life-gained counter.

The painless-alternative control is separately unresolved. The ordinary engine
completes it, but A's witness encounters an extra internal `{1}` payment. It is
not counted as a passing life-budget repair or evidence for a general waiver.
The initial setup479 expected an illegal viewer verdict and exited 1 because
the viewer admitted the line; the payment and certificate observations still
exposed the defect. Final480 deliberately asserts admission and inspects the
actual engine-payment/certificate results instead. A secondary Worn Powerstone
probe481 retained the same failure shapes in its four completed cases; its
input-generation error is not a six-case completion claim.

`logs/mana-proto-a/life480.json` retains all observations and exact scenario
inputs, with standalone scenarios under `life480/`. No C++ source, strategic
prune, new live choice search, default or ledger changes follow from this audit.
The next implementation must represent activation fees and ordered life
availability, preserve the funded/prior-gain controls and complete both SAFE
contexts. This is a newly demonstrated open boundary, not additional recovered
mana coverage.

### 70.1 The extra Canyon call is an optional attempted tail

Gdb486 exits 0 on the same frozen binary and painless-alternative scenario.
The `{1}` call stack reaches `ApplyPlanDirectBody`'s optional sacrifice-draw
chain (`TurnSolver.cpp:89848–89854`), after the declared cast. The ordinary
engine cannot pay this attempt and breaks the chain; it does not drop the
already resolved declared spell. The strict certificate reports the attempted
call past its script's end. This identifies a certificate boundary for an
unlisted optional tail, not a newly demonstrated required mana fee. No generic
failed-call waiver or new fee compiler is added. The main Canyon/Tomb shared
life-budget counterexamples remain unaffected.

## 71. A fresh Bruna loss reproduces and recovers at the same depth without a budget

Whole476 is still running. Its first 14 complete main deck pairs expose Bruna
1060587: old payments win T5, native A wins T6. This is an individual discovery
observation; incomplete decks contribute no whole-population quality claim.

Frozen i73 PGO replays484 and485 each finish four games with their own exit 0.
Both normal repetitions reproduce the main run's exact win turn, final
fingerprint and work. At normal settings Bruna uses the shipped depth 7 /
20 ms profile. A has 28 binding budget checks, versus zero for old payments.
That counter alone does not establish the cause, so485 also holds depth fixed
at 7 and removes only the budget.

| Settings | old | A | final fingerprints |
|---|---:|---:|---|
| Normal d7 / 20 ms | T5 | T6 | differ; exact main-run reproduction |
| d7 / unlimited | T5 | T5 | equal |
| Required d8 / unlimited | T5 | T5 | equal |

The same-depth unlimited comparison recovers the lost turn. The actual `[play]`
banners verify both explicit settings, including `ignore_play_profile=true`;
the deep input was corrected while the launcher still awaited memory admission,
before any engine banner. The original queued manifest and correction record
are retained. No failed or mislabeled deep run contributes evidence.

The normal traces share their keep and turn-one Birds line. The first action
difference is turn two: old payments cast Glittering Wish before Azorius
Chancery, while A casts Lightning Greaves before Chancery and waits until turn
three to Wish. Old deploys Troyan on T3, Colossification on T4 and wins in T5
combat. A develops a different Greaves/Sage/Bruna line and wins on T6. The d7
unlimited A trace restores the Wish/Troyan/Colossification sequence and T5 win.
This supports investigating budget-driven branch selection; it is not proof
that a Greaves option can be pruned on every board.

`bruna484-485.json` retains all eight records, actual settings, manifests and
the four complete485 traces. The normal loss remains counted. Recovery in a
diagnostic does not repair shipped-profile quality, authorize increasing its
budget, or establish the unfinished 69-deck result. No code, default, ledger
or ground-truth change follows.

## 72. Offline life-prefix refinement prototype

The new `ResourceLifeBudgetPrototype` is an offline experiment: it is neither
registered as a solver nor called by admission or execution. It fixes cast
order and the existing resource choices, runs the ordinary costed flow and
checks the selected physical taps against life available at each prefix.
An already funded witness returns after that one flow. A violating prefix
branches only by removing a paid face or postponing a required tap until a
later guaranteed life gain. Every new flow consumes a search unit; budget
exhaustion returns Capped. There is no cast-order trial or lossy cap.

The fee belongs to the physical activation, including surplus or Aura mana.
Separate taps before and after an untap incur separate fees. A painless face
can remain when its painful face is excluded. The certificate omits unused
paid taps that were formerly forced merely to precede an untap, and each
positive result still requires complete strict and both SAFE proofs.

Focused491 passes **2 cases / 121 assertions** on the frozen i74-life Release
binary. The fixtures cover the two measured failures and funded controls,
paying with a creature when the land-only witness would die, painless modes,
Nourish-first versus borrowing future life, repeated Tomb taps and budget
exhaustion. A new essential-delay case casts Sol Ring, Nourish, then Staff:
excluding Tomb makes the line unpayable, while delaying its tap until after
Nourish completes it. The prototype finds that witness without changing order.

The Aura-only test first fails exactly one of 102 assertions: the certificate
spends life but the prototype reports zero. Fee compilation now distinguishes
a genuinely free base face from a mana bonus. An initial optimization pass also
searched already funded witnesses to improve the fee objective; it was removed
after measuring needless branches. The ordinary per-unit payment preferences
remain an objective, while feasibility charges the fixed activation fee once.

The 13 focused invocations use one to seven flows in total. Funded ordinary
witnesses use one; repaired witnesses use three or four. These are isolated
fixture counts, not a measured live invocation rate or whole-deck CPU result.
`life491.json` retains all counters, binary hashes and validation status.
Full492 passes all **4,838 cases / 3,854,443 assertions**, with no exclusions,
board checking enabled and zero resource/enabler-cache mismatches. Independent
control493 completes all 48 jobs / 168 games, exactly matching i73 Release
means, digests, work and every per-game wins/units file. Both own exits are 0.

This does not close life coverage. Other life effects and alternative existing
resource assignments are not exhausted, so a failed prototype search returns
Unmodeled, never Unpayable. It has no memo; eventual live integration must key
current life and every new feasibility dependency. It was initially surfaced for review as extra resource-choice work. The user
subsequently clarified that alternative payments are ordinary payment solving;
review concerns additional game-search branches that can affect quality.
No default, ledger, ground-truth or live solver change follows.

## 73. Fresh completed deck pairs still fail quality; all sampled losses recover without a budget

At this historical snapshot, whole476 remained incomplete. Its first 39 complete main pairs contain twelve
later games. Four fully measured 1,000-game deck pairs already have worse means:

| Completed deck | old | A |
|---|---:|---:|
| Gods | 5.541 | 5.542 |
| Jumbo Cactuar | 4.089 | 4.091 |
| Landfall Elementals | 4.352 | 4.354 |
| Unpredictable Cyclone | 4.737 | 4.738 |

These completed comparisons contradict the per-deck quality requirement even
while other decks are unfinished. They do not supply a whole-population CPU
result. The independent AA/EDF holding arms are reported separately below.

Bruna1060587 is already classified in §71. Normal495 replays the other eleven
later games in both arms: all 22 games exactly reproduce the main run's win
turn, final fingerprint and work. Deep496 completes 22 paired d8/b0 games;
every A game recovers the old normal win turn or better, with pair-equal final
fingerprints. Budget499 then keeps each shipped profile depth and changes only
the budget to unlimited. All eleven cases again recover, with pair-equal
fingerprints. All three batches have their own exit 0. These diagnostics leave
the normal losses counted and do not authorize increasing shipped budgets.

Jumbo1060295 is a concrete refusal-work lead. The normal A game wins T4 versus
old T3, while its gate records 31,538 asks, zero payments, 759 memo hits and
30,525 scalar prefilter refusals. Trace498 preserves its exact normal win turn,
fingerprint and work. The first action difference is T2: old casts Overgrowth;
A casts Arbor Elf and Zenith for another Arbor Elf. Its T2 trace includes
unpayable Overgrowth/Chariot subsets on two Forests plus Arbor Elf. Spending
the available base mana on growth cannot leave the same taps available to
use that growth. This suggests testing a tighter model-derived bound, with
new sources, untaps, reducers and zero-yield recipients kept explicit. No such
cut is implemented here, and no legal order is pruned.

Zero gate payments do not establish that no new plan reached an ordinary
accept: A also widens the candidate walk. That mechanism and the added query
charges still need separation before assigning the slowdown solely to one
cause. `quality495499.json`, its four input manifests and `trace498.txt` retain
all observations. Setup497 only rejected a nonoverridable per-job trace flag;
successful498 sets the existing trace controls in the process environment.

## 74. Completed fresh AA/EDF holding comparisons

The four arms for each of AA and EDF are individually complete in whole476:
1,000 games per arm, matching seed/game indices 1060000–1060999 and the same
frozen i73 PGO binary. All expected per-game records and job completion counts
are present. These per-deck results do not require unfinished unrelated jobs.

| Comparison | old mean | new mean | earlier / recovered / later / lost |
|---|---:|---:|---|
| AA: hold versus no hold, old payments | 4.841 | 4.833 | 8 / 1 / 1 / 0 |
| AA: hold versus no hold, A | 4.840 | 4.830 | 8 / 2 / 1 / 0 |
| AA: A versus old, both holding | 4.833 | 4.830 | 6 / 1 / 5 / 0 |
| EDF: hold versus no hold, old payments | 4.019 | 4.017 | 2 / 0 / 0 / 0 |
| EDF: hold versus no hold, A | 4.018 | 4.016 | 2 / 0 / 0 / 0 |
| EDF: A versus old, both holding | 4.017 | 4.016 | 2 / 0 / 1 / 0 |

Holding improves both means, while individual later games remain. AA1060048
is later under holding in both payment arms (T6→T7), and EDF1060398 is later
under A versus old while holding (T5→T6). Those specific holding observations
still need normal and unlimited diagnosis. The five AA payment losses under
holding have the same game indices as its five main losses in §73; that index
agreement alone does not replace verification of the holding contexts.

Under holding, A uses 70.0% more thread CPU than old on AA and 40.0% more on
EDF. AA holding reduces old-engine CPU 15.2%, while its A CPU is effectively
unchanged. Charged work falls in both AA arms; fewer work units have not
removed the measured CPU overhead. These are within this single pooled run,
not controlled before/after timing against earlier blocks or compilers.

`holding500.json` retains every move and all four comparisons per deck. The
user's goldfish fuel/untapper policy remains the intended strategy. No 1v1
claim, default switch, adoption or waiver follows from these measurements.

## 75. Complete fresh whole476: five worse deck means and 12.2% more CPU

Whole476 and its analysis both finish with their own exit 0. Every expected
job, game index and completion count is verified: **142 jobs / 142,000 games**.
The main comparison is 69 decks × 1,000 games × two payment arms (138,000
games), with four supplemental AA/EDF holding jobs (4,000 games). Seed and
game indices are 1060000–1060999. Main holding flags are explicitly off.

Both arms use the same frozen i73 PGO binary, SHA256
`be2c81c605f7b12b92bad259aed2d9053c8c9982496e8256423b67d21d1da939`, source tree
`5ffacb55b2185403441259f1170ec94eb0938c96`, and normal shipped profiles and
budgets. The offline i74 life prototype is absent from this binary. The run
uses 16 workers under the documented memory exception: an earlier 32-worker
whole run reached the 40 GB RSS guard. No caches or search budgets were changed.

**Eight deck means improve, 56 tie and five worsen.** There are 40 earlier
wins, 14 later wins, no recovered or lost wins, and 549 changed final plays.
The per-deck quality requirement therefore fails:

| Worse deck | old mean | A mean |
|---|---:|---:|
| Gods | 5.541 | 5.542 |
| Jumbo Cactuar | 4.089 | 4.091 |
| Landfall Elementals | 4.352 | 4.354 |
| Maze's End | 5.336 | 5.337 |
| Unpredictable Cyclone | 4.737 | 4.738 |

Summed main-game thread CPU is **44,664.043 → 50,118.174 seconds (+12.2%)**.
This is a within-batch comparison, not a controlled improvement over an older
seed block or compiler profile. The largest absolute additions are Gods
(+1,208.73 s), Blood Sun (+418.58 s), Cyclone (+392.50 s), EDF (+351.23 s),
Snow (+345.10 s) and AA (+303.03 s). The standalone report retains all 69
decks, including decks with unchanged outcomes but additional CPU work.

`whole476-final.json`, `inplay/whole476-fresh69-i73/results.json`, the completed
scope and full `report.md` retain the evidence. §§73–74 are earlier snapshots;
§76 completes the fresh slower-game diagnostics. Previous quality failures,
heavy-deck oracle gaps and incomplete mechanic coverage remain counted.
No adoption, default, ground-truth or mana-clean ledger change follows.

## 76. All fresh slower games replayed; EDF's extra ramp still loses without a budget

Policy501 reproduces all 18 requested normal contexts exactly against the
parent run's win turns, final fingerprints and charged work. Budget502 and
deep503 each complete 18 games, with actual banners verifying respectively
the shipped depth at budget 0 and depth 8 at budget 0. Pipeline504 has its own
exit 0. AA1060048's holding slowdown (T6→T7 in both payment arms) recovers T6
in both unlimited configurations. All five AA payment losses under holding
also recover the old normal turn; their paired final fingerprints match.
These observations retain the normal losses and the user's holding doctrine.

Diag505 completes eight games with its own exit 0. Maze1060555's normal pair
exactly reproduces old T7 / A T8 and charged work. Both same-depth unlimited
and d8/b0 pairs win T7 with identical final fingerprints. Together with §§71
and 73, **13 of the main run's 14 later games recover the old normal turn at
both shipped-depth/b0 and d8/b0**.

**EDF1060398 does not recover.** In both holding contexts it remains old T5 /
A T6 at shipped-depth/b0 and d8/b0. A second d8 trace pair reproduces the same
turns and fingerprints. This is an additional persistent quality failure,
not a budget-only slowdown and not resolved by the current holding policy.

The normal and d8 traces agree on the decisive T4 difference. Old stacks its
second Overgrowth on Yavimaya Coast and keeps Cloud and Drake in hand. A puts
the second Overgrowth on Mariposa Military Base, casts Cloud and Drake, then
uses Base to draw. It has no combo that turn and wins T6. Old keeps both
untappers until T5 and wins then. The holding experiment intentionally admits
profitable untappers, so it preserves this extra ramp line. This is concrete
evidence for investigating the usefulness of positive-mana, non-combo lines;
it does not establish a universal dominance prune for every such cast.

`policy504.json`, `diag505.json`, their input manifests and retained normal/deep
EDF and Maze traces preserve the observations. All actual settings and job
counts are verified. No shipped search budget is increased to hide a loss.

## 77. User clarification: payment alternatives versus strategic branching

USER, verbatim: "Yes, at this point the only cost of finding a better way to pay
is CPU, which is easily measured. My concern was additional branches that would
impact quality. We may need these under some specific circumstances, but the
user review is to make sure they are actually necessary."

The life-prefix experiment varies payment assignments for a fixed declared
sequence. It may proceed toward integration as payment implementation, with
CPU and correctness measured. The review requirement applies to additional
strategic branches in the game search, such as new spell sequences or retained
extra early-untapper lines. This clarification supplies no approval for new
cast-order DFS, lossy caps, adoption, default changes or ground-truth changes.

## 78. Effective abilities determine activation fees

Before live life-prefix integration, two authored counterexamples expose a
printed-definition mismatch. At life 1, Ancient Tomb changed to an Island by
Spreading Seas plus Forest can pay Mind Stone with U + G. City of Brass under
Blood Sun plus Forest can also pay Mind Stone without damage. The canonical
payer completes both, while offline i74 incorrectly charges their printed
fees and returns Unmodeled. Red506 and its isolated City replay both exit 1
with exactly the intended failed payable assertion.

I75 compiles board pain faces from the effective land definition and omits a
printed fee lost to an Island replacement. The life prototype reads those
compiled base lanes instead of looking up printed card parameters again;
Aura bonus lanes still cannot serve as a free base ability. The board cache
fingerprint includes the land-ability-loss trait now read by that compilation.
No additional cast order, source-choice family or live life solver is added.

Green507 exits 0 with 2 cases / 145 assertions. Full508 exits 0 with all
4,838 cases / 3,854,467 assertions, no skips, board checking enabled and zero
board/enabler mismatches. Normal510 exits 0 with all 48 jobs / 168 games
retaining i74 Release means, digests, charged work and every wins/units file.
This control is not a cross-batch CPU measurement. Setup509 rejected a result
summary passed instead of a manifest before any jobs ran; it is not a test run.

`effective512.json` retains source/binary hashes, both red cases and all green
statuses. This corrects the two measured effective-fee cases; live life-budget
integration and full mechanic coverage remain open.

## 79. Completeness earns some cost; expensive work needs evidence of value

USER, verbatim: "It is also true that ideally we want to reserve additional
effort for where it actually helps improve quality. It may be a mistake to
implement changes that hit CPU heavily and do not move the needle at all,
even over a large set of games."

USER, verbatim: "That said, there is some benefit to completeness, so I'm not
going to push back on adding a small amount of CPU to find additional lines.
It is mostly when they are costly that this ceases to be worthwhile."

USER's reply to the life-prototype review request, verbatim: "You can judge this
based on the criteria I just gave you."

Evaluate coverage gains, quality and CPU together. Rare-line completeness can
justify a small runtime cost even without a visible mean improvement. A costly
path needs stronger evidence of value. Payment refinement itself does not need
review as a new strategic branch; extra game-search branches still need their
necessity and quality consequences reviewed (§77).

A diagnostic partition of whole476 identifies 46 decks with zero changed
win-turn/final-state fingerprints across 1,000 paired games each. Their summed
CPU rises 28,884.729 → 30,986.695 seconds (+7.3%, +2,101.966 s). The other 23
decks account for +3,352.165 seconds. This is evidence to prioritize avoiding
unnecessary model work; it is neither a safe runtime skip predicate nor a full
action-sequence comparison. `cost-partition513.json` retains exact membership
and values. Expensive speculative payment expansion should wait for profiling
and a narrow conflict trigger rather than run on every already-funded query.

## 80. Useful-line coverage and the reverse unrecoverability criterion

USER, verbatim: "As long as we can find examples of cases where the original
solution could not recover those lines at depth 8 budget 0 (unlimited) we do
need to apply a solution. This is in line with the no unrecoverable rule,
except the other way around. (the problem being in the original version and
needing a fix)"

USER, verbatim: "So that is primarily what we are looking for to justify any
notable costs by finding real lines that we need to support. Ideally we can
optimize it if the costs are notable, though."

USER, verbatim: "So, essentially, I'm trying to give us criterion that allows
us to support every useful line, but not necessarily worry about 100% of all
lines, since some are a waste of time to consider. (the Cloud of Faeries line
you mentioned being one of them)"

Coverage targets every useful line. A real useful line missing from the old
engine at d8/b0 requires a solution; absence of a broad mean improvement does
not waive it. Significant cost is primarily justified by such recoveries and
should be optimized. Candidate strategic exclusions require evaluation (§82),
and remain provider decisions distinct from legal payment feasibility.

Witness515 selects four earlier-win examples from whole476 and reruns BOTH
payment arms at **depth 8, budget 0**. All eight jobs finish with their own exit
0, all actual banners verify d8/b0, and all budget-bind counts are zero:

| Deck / game index | original d8/b0 | A d8/b0 |
|---|---:|---:|
| Elves 1060003 | 4 | 3 |
| Accomplished Alchemist 1060196 | 5 | 4 |
| EDF 1060774 | 4 | 3 |
| Merfolk Turns 1060546 | 6 | 5 |

These are selected useful witnesses, not a full improvement census. The Elves
T2 line casts Crossroads, Mystic, Priest and Brigade off two Forests plus
Llanowar: haste makes the new mana sources fund the rest. EDF's T2 line enchants
the untapped Mariposa with Fertile Ground, then uses it to fund Living Wish;
old waits until T3. Their opening hands match, and retained complete traces
show the actual actions and resulting boards. AA chains life gains into its
live Alchemist on T4; Merfolk reaches its extra-turn engine earlier. These
observations do not waive A's five worse deck means or its persistent EDF loss.
`witness515.json`, its input and full compact traces preserve the evidence.

## 81. Selected Gods profile locates work outside the payment gate

Profile514 runs both normal payment arms for Gods1060480 under the same frozen
i73 PGO binary with `perf record -e cpu-clock:u -F 99 --call-graph dwarf,8192`.
Both perf/engine processes and the owning wrapper exit 0. Both games reproduce
the parent's win turn, final fingerprint and charged work. No samples are lost.
These are profiler runs in separate single-game processes, not a new timing
A/B; the parent comparison remains the authoritative within-batch timing.

The A game has only 238 gate asks, all scalar refusals, yet 2,918,888 reported
prefilter/model rebuilds. Its inclusive samples show AugBuildCand at 12.49%,
AugBuild at 9.07%, and BoardPart at 6.87%; these overlap and must not be summed.
String append/hash/allocation samples also rise. This directly supports
investigating candidate/board construction used by the walk, rather than
assuming that gate flow retries explain the whole overhead.

CardParams copying also takes about 19% self samples in BOTH arms. The
GraveyardCastSpellCost copy is a separate lead, not a proved safe refactor:
replacing its modified definition with an alternate base changes how the
existing cost routine reads splice defaults, printed pips, X and alternative
costs. Do not make that substitution without checking those semantics.

Inclusive unwinds have an unresolved root and finite stack capture, so self
samples are the safer attribution; the profile is one selected game, not a
whole-deck cost split. `profile514.json` and compact self/children reports
retain all statuses and limitations. No optimization or heuristic skip was
implemented from the profile alone.

## 82. Evaluate the Cloud exclusion; matched counterfactuals support a trial

USER, verbatim: "Though the line like the Cloud of Faeries line discussed are
still worth evaluating as useful or not. I don't want to skip this step as it
is important to ensure we can be confident in the engine."

USER, verbatim: "I mean, I expect it to be excluded, but our process should
evaluate that rather than assume."

Do not label the early Cloud line resolved merely from that expectation. The
first controlled evaluation uses EDF1060398 and the external-play replay
protocol, driven by Codex. An authored common prefix reproduces the player's
hand, draw sequence and board through the T4 decision. The second Base enters
tapped with rad counters, matching the original line's entry mode. Four
counterfactuals then hand the actual resulting board to A at T5 with d8/b0:

| T4 action after the land drop | Aura host | resulting win turn |
|---|---|---:|
| Overgrowth; hold both untappers | original Base | 5 |
| Overgrowth; hold both untappers | Coast | 5 |
| Overgrowth; cast Cloud, keep Drake | original Base | 6 |
| cast Drake, then Overgrowth; keep Cloud | original Base | 6 |

All four runs complete with engine exit 0. Separate T5 decision snapshots
verify the requested Aura host, payload locations and retained hand. Thus
holding is better in this case even with A's split Aura placement; merely
changing that placement is not required to recover T5. Early payloads spend
an entry untap needed by the later draw/land/combo sequence. This supports a
provider prune TRIAL, not a universal dominance proof or an adopted prune.
Training Grounds and actual combo-start uses remain required controls.

The evaluation also catches two misleading comparisons. Initial variants
without the rad entry mode win T6 even while holding, because their future
mills/draws differ; they are not matched evidence against holding. A proposed
Cloud-plus-extra-draw variant does not execute the optional draw and has the
same T5 state as Cloud alone, so it is not counted as another complete legal
line. The uncapped menu's real indices are used; no array position is treated
as a plan index. `cloud516.json`, its complete menu, replay runner and full
compact traces retain the experiment. No provider, payment gate or default
is changed by this evaluation.

## 83. Empty-menu shortcut rejected after a focused CPU screen

A proposed early return from ResourceAugmentWalkExtra for an empty action menu
passed the three focused walk-bound cases (299 assertions). A serial Release
screen on Gods1060480 retained the exact win turn, final fingerprint, digest
and 314,183 charged units. However, both versions still performed 2,918,888
model rebuilds and 1,123 candidate builds. Thread CPU was 69.627s versus
68.136s; this small timing difference is not attributable to the shortcut
when the targeted counts do not move. The shortcut was removed. No wider
validation was spent on it. `empty518.json` retains the negative experiment.

The next exact optimization target is the full CardDefinition copy inside
flashback pricing. Any replacement must preserve the existing default-splice,
printed-colour, X, spectacle and surge semantics; passing an alternate base
alone would not do so. This work changes payment computation, not the
strategic candidate set. Cloud's measured usefulness classification in §82
remains a separate provider-policy trial, with no universal prune claimed.

## 84. Remove repeated flashback definition copies with exact pricing

The selected profile's CardParams copies led to a contained change in
GraveyardCastSpellCost: pass the replacement mana cost to the internal pricing
routine instead of cloning CardDefinition on every price. All four direct
cost reads use it: initial base, default splice, colour-reducer matching and
the X guard. Spectacle and surge selection still run. NoncreatureSpellTax,
CanRevealForAdditionalCost and Hinata's helpers were audited; they read the
unchanged types, name, parameters and board, not this cost. No mutable cache
or precomputed definition projection is added.

The two new focused cases pass 2,907 assertions. They compare the old clone
calculation for all current flashback definitions on plain, reducer/tax and
other-controller boards, plus targeted default/explicit splice, differing
hand/flashback colours, X, surge and spectacle checks. Build519 failed on a
test-macro typo; build520 succeeds after that correction. This is preservation
of existing pricing behavior, not a change to cost rules or card policy.

Cost521 uses the frozen i75 and i77 Release binaries, one worker, serial
old/new/new/old, with the same normal Gods1060480 A flags and the old EDF deep
pair occupying the other two small slots. Thread CPU is 68.948/68.998s old and
48.734/48.363s new: means 68.973s and 48.549s, a 29.6% reduction. All four
runs retain the exact win turn, fingerprint, digest, charged work and
nontiming resource counters. This is a selected-game development result;
it does not replace whole476's PGO measurement or estimate all-deck savings.
`cost521.json` retains every run and binary identity.

Full523 completes with exit 0: all 4,840 cases / 3,857,392 assertions pass,
no skips, with RESOURCE_BOARD_CHECK enabled and no board/enabler mismatches.
Control522 also completes with exit 0: 56 jobs / 176 games retain all means,
digests, per-game outcomes and charged work exactly. This includes the prior
48-job/168-game control plus all eight sides of the four useful d8/b0
witnesses, whose actual settings and zero budget binds are verified. It uses
32 workers (current nproc) and RSS cap32; it is not a cross-batch timing
comparison. Source cdbe3dd6a, src00645ef180d1151829b4a84df6e0fd3c5299d1a9,
is pushed on the private prototype branch. No adoption or default change.

Separate correctness audit lead: the old clone makes colour-reducer matching
read the flashback cost's pips (notably Mystic Retrieval's red flashback and
blue hand cost), while Card::ColorCount still reads the original colour mask.
This performance change deliberately preserves that calculation. Check the
shared spell-colour reduction contract separately before changing it; do not
mix a potentially play-changing correction into this equivalence result.

## 85. Guarded live life-payment repair; no new strategic branches

I78 connects the existing fixed-order life refinement to certificate-bearing
resource queries. A conservative bound counts each scripted tap once, plus
pinned Phyrexian payments; it includes paid Aura hosts even when their bonus
supplies the spent units. It is cached with the ordinary resource witness.
When that bound is below current life, the ordinary path returns immediately.
Otherwise strict replay checks the actual witness first, so prevented damage,
suppressed abilities and earlier life gains do not cause a speculative reject.
Only a dying or refused-tap witness reaches refinement. Unrelated script-shape
failures retain their existing diagnostics.

The refinement keeps the already selected cast order and fixed bills, including
conditional prices carried in Pins. It tries alternative payments using the
existing life-prefix prototype. A positive result proves both its fixed query
and its step-index mapping back to the original complete query with strict and
both SAFE applies. No repaired verdict is stored in the model-only memo. Every
memo hit rechecks the bound against current life; the original resource entry
is retained so an exhausted refinement cannot poison a later funded query.
Queries without certificates remain optimistic. Reserve, unresolved
continuation and unmarked-old-plan recovery boundaries are unchanged.

The new registered-solver test fails on i77's unexecutable Canyon-only witness
and passes on i78 using two Canyons plus Mystic. Seven subcases cover that
repair and repeat, changing life around a model memo hit, life gain before a
later tap, Purity's prevention, existing ideal-order mapping, budget exhaustion
and retry, and actual final-plan script installation in both apply contexts.
Build525 failed on constness in the new test; corrected build526 gives the
intended red result. Builds527–529 and focused checks pass; final build531
also preserves conditional Pins bills. Full532 passes all **4,841 cases /
3,857,482 assertions**, no skips, with RESOURCE_BOARD_CHECK enabled and zero
board/enabler mismatches. `life536.json` retains statuses and binary hashes.

Control533 completes all **56 jobs / 176 games**, 32 workers (current nproc),
RSS cap32. Every mean, digest, per-game outcome and charged unit matches i77's
control522; the eight sides of the useful d8/b0 witnesses retain exact play,
actual settings and zero binds. No life check or retry fires in that sample.
The new per-game `life=` counters record checks, repairs, additional flows,
proved repairs, check ns and repair ns, including physical work on memo hits.

Cost534 uses i77/i78 Release in serial old/new/new/old order, one worker, on
three cases with frequent certificate calls (two EDF and one FiveColour).
Old CPU totals are 8.041/7.436s, new 6.539/6.087s; every per-game digest and
unit is exact. This screen shows no observed overhead. Its apparent speedup
is not evidence of an algorithmic saving and is not an all-deck PGO estimate.
No big job overlaps timing; the old EDF deep pair occupies the other small
slots. `cost534.json`, input and runner retain the scope.

Life535 repeats the six existing authored scenario audits in both binaries.
The low-life Canyon and Tomb cases change from invalid Payable certificates
to Unmodeled exhaustion; funded Canyon, funded Tomb and gain-first controls
retain valid witnesses. The separate Canyon/Mystic Staff **ScriptShort**
frontier remains unchanged and unresolved. It asks for an additional internal
payment; it is not relabelled as a solved life-budget case. These are authored
mechanic checks, not additional game wins, a clean-deck census or an
Unpayable proof. `life535.json` retains scenarios and representative records.

| contained change | measured recovery | existing-case rework | remaining limit |
|---|---|---|---|
| guarded life-certificate repair | registered solver and actual final-plan caller produce a completing Canyon/Mystic payment; reordered and gain-first proofs pass | one shared memo-entry bound and post-model wrapper; source/order compilers unchanged, 176-game exact control | incomplete life events return Unmodeled; internal payments, reserves, continuations and old unmarked plans remain open |

Source f255733ac (src cf2b6f27c43b3e1a7792861617914500901ede29) stays on
the private prototype branch. No new strategic order/plan branches, default,
ground truth, mana-clean ledger or adoption change. The broader quality and
coverage requirements remain unmet.

## 86. Selected rad entry fixes a fidelity failure; matched exclusions remain evaluated

EDF1060398 had remained T6 in A versus T5 in the original payment arm even at
d8/b0, with the holding policy either off or on. Root537 reproduces that result
on frozen i78. Root538 adds FD replay and proves a different diagnosis from the
previous early-ramp interpretation: the search predicts T5, but execution
realizes T6, with no estimated leaf. The committed T1 line reaches T4 without a
fresh root search. In search apply both untappers remain in hand; execution
casts both. The resulting T5 Cloud action then has no Cloud left to cast.

Isolate539's first two actual games show that disabling the plan certificate
recovers T5, whereas disabling node hosting alone retains T6. Its third case
exits before any game because S10 is not job-overridable; this is a setup
failure, not another game result. Proof540 pinpoints the pre-land certificate
failure: Mariposa Military Base is already tapped. Execution instead drops the
land successfully and asks for the remaining plan's proof on the actual board.
That post-land query can choose completing payments.

The resource model had used only the card's default tapped-entry predicate.
It lost Plan::rad_mode, the explicit choice to put Base in tapped and gain rad;
mode 0 and mode 1 also shared a model key. I79 carries that pin from the Plan
or explicit land descriptor, models optional-rad tapped entry when the ability
is present, and includes the mode in optional-rad land step keys. Blood Sun's
ability suppression still removes the optional replacement. A newly tapped
land becomes available after a modeled untap, not before it. There is no
change to the global entry predicate, cast order, strategic branches or payer
policy, and no new lever or provider prune.

Build541 succeeds; its new red test reports 13 failed assertions, including
both the real mode/key failures and an invalid standalone PlayLand application
fixture. Main plans never contain that raw action, so its execution expectation
was removed; the descriptor's rad pin is still bound. Build543 leaves only
that invalid fixture's four failures, with the actual Plan-mode, Blood Sun and
later-untap controls already passing. Final build545 and the corrected focused
case pass all 37 assertions. Full547 passes **4,842 cases / 3,857,519
assertions**, no skips, with RESOURCE_BOARD_CHECK enabled. Source 47c0a95db
(src5936c66c0ddf730b11edd2a910ecb000d9b617eb) is pushed on the private branch.
`rad550.json` retains binary identities and every check's scope.

Rad546 serializes the old 12-target batch and the new 68-job/188-game batch,
using 32 workers (current nproc), RSS cap32, FD_ORACLE and no additional FD_TRACE
replays. Every previous 56-job/176-game control summary, digest and all 112
per-game outcome/unit files remain exact. This includes the four useful d8/b0
witnesses. All target unlimited games and all useful witness sides have zero
budget binds; pfu/kcx/unscoped remain zero throughout the new batch.

| EDF1060398 context, each holding off and on | i78 original arm | i78 A | i79 original arm | i79 A |
|---|---|---|---|---|
| normal d5/b20 | T5 | T6 | T5 | T5 |
| shipped depth d5/b0 | T5 | T6 | T5 | T5 |
| d8/b0 | T5 | T6 | T5 | T5 |

All six old A target games report predicted T5 / realized T6. The new batch has
**zero FD divergences across all 188 games**. All six original-arm targets
retain exact results and work. A's normal charged units change 18,109→18,172;
unlimited units change 13,023→15,139 as the correct line becomes executable.
Every new target has the original arm's T5 result fingerprint and digest.
This is a measured correctness recovery, not a cross-batch CPU comparison or
a claim that all deck means now pass. Full target traces and manifests are
retained with the compact diagnostics.

Cloud548 repeats the evaluated exclusion comparison on the final i79 binary.
Codex-play uses the same common authored prefix, actual tapped/rad Base entry,
uncapped T4 menu and T5 handback to A at actual d8/b0. All eight helper calls
complete; all four automatic continuations exit 0. Snapshots verify the hand,
untapper locations, Aura host and same Emiel draw before handback.

| authored T4 choice | T5 continuation result |
|---|---|
| hold both, Overgrowth on the older Base | T5 win |
| hold both, stack Overgrowth on Coast | T5 win |
| spend Cloud, keep Drake | T6 win |
| spend Drake, keep Cloud | T6 win |

This confirms the scoped holding judgment after correcting the engine.
It does not prove a universal untapper prune: positive-mana uses, draw/tutor
continuations, Training Grounds Cloud starts and neutral Drake starts still
need their own useful-line checks before a broader rule. The native game now
selects holding without a provider change, so no strategic prune is needed to
hide this payment-model defect. `cloud548.json`, replay script, exact menu,
T5 snapshots and complete partial/automatic traces retain the comparison.

| contained change | measured recovery | existing-case rework | remaining limit |
|---|---|---|---|
| literal selected optional-rad entry and key | EDF1060398 T6→T5 in all six A contexts, including d8/b0; no new-batch FD divergences | two pin bindings, one model predicate and one conditional step-key field; 176 controls exact | fresh aggregate quality/CPU and the remaining oracle families remain open; no strategic exclusion adopted |

No defaults, ground truth, mana-clean ledger or adoption changed. The optimized
build is being refreshed before the next coverage and whole-deck measurement.

## 87. I79 optimized parity and refreshed census complete; whole-deck refresh running

PGO549 finishes with its own exit 0 on src5936c66c0ddf730b11edd2a910ecb000d9b617eb.
Default suite training completes all 360 jobs / 9,526 games, with 32 workers
(current nproc) and process RSS cap28 to leave room for the old EDF diagnostic.
Frozen i79 PGO SHA256 is
`b59ae3fa4f1e277f97563c18fe042b59d45e7ec5a6a8fdda147b5f8d0db784a4`.
Parity551 also exits 0: all **68 jobs / 188 games** exactly match final i79
Release means, digests, work and every per-game wins/units file. No FD divergence
is reported in that control. This is compiler parity, not an adoption result.

Census552 reuses the exact census475/387 manifest and existing conv.py driver.
Both driver and engine exit 0; all **140 jobs / 1,126 games over 66 decks** are
complete. Every per-deck class count and every aggregate raw class total is
unchanged. Selected counts remain ENUM25/23, APPLY-DROP7/7, ORDER4/4, creature3/3,
haste4/4, ORACLE109/109 and CAPPED1/1 (off/A). Fifty-seven decks per arm have no
selected observation on this sample. Heavy AA/EDF/Galadriel coverage, capped
observations and useful-line resolution remain open; this is no new clean-deck
claim. `pgo554.json`, `parity551.json` and `conv552/` retain scope and checks.

Whole553 is running on that frozen binary. It reuses whole476's 69-deck
1,000-game-per-arm cohort plus the four supplemental AA/EDF holding jobs:
142 jobs / 142,000 games. This is a controlled refresh of an existing held-out
block, not a new independent holdout. Deck/profile hashes and all normal play
settings are preserved; holding is explicitly off in the main comparison.
The same workload previously exceeded RSS40 at 32 workers and succeeded at16,
so that measured memory exception is retained, with process cap28 beside the
live old EDF pair. Fidelity observations are enabled in both arms. Only completed
jobs may contribute; no whole-deck quality/CPU conclusion exists yet. Runners,
analyzer and inputs are retained; no defaults, GT, ledger or adoption change.

## 88. Evaluate the remaining Gold Rush alternative before adding machinery

Mirror555 uses Codex-play and frozen i79 PGO to evaluate the exact
Mirrorwing30024000T2 Gold Rush → Mystic → Turf alternative. The complete deck's
card definitions were read first. Gold Rush costs {1}{G}, creates one Treasure,
and pumps up to one target. No copy engine is on this board. The common prefix
keeps the actual opening and plays Forest13 plus Hierarch39 on T1. The uncapped
T2 menu contains both the disputed word and Mystic → Turf without Gold Rush.
Both return the same Forest13 to hand. External play explicitly permits the
fresh Treasure payment; autonomous policy is unchanged.

Snapshots prove the disputed line really casts both spells and consumes its
Treasure. At T3 both alternatives have Mystic5, Hierarch39 and Turf37, draw
Mirrorwing43, and have the same other hand cards. Retaining Gold Rush leaves it
in hand rather than the graveyard and allows Hierarch's T2 attack: opponent
life19 instead of20. The temporary pump on the tapped Hierarch has expired.

| actual T3 handback, d8/b0 | payment arm | win turn |
|---|---|---|
| spend Gold Rush, deploy Mystic and Turf | A | 5 |
| retain Gold Rush, deploy Mystic and Turf | A | 4 |
| same retained-card board | original | 4 |

All automatic continuations exit 0 with actual settings verified. An untargeted
Gold Rush control reaches the exact same T3 player/opponent/draw snapshot as
the targeted cast; no separate automatic win result is claimed for that control.
This supports excluding this specific new word from autonomous additions.
It does not justify an exception to fresh-mana policy or a new source-birth
fallback solely to clear this report. Complete traces, menu, snapshots and
replay scripts are in `mirror555.json` and associated artifacts.

Mirror556 checks the other two seed30024000 report shapes rather than extending
that finding by assumption. Every automatic continuation exits0 at actuald8/b0:

| matched authored choice | spend Gold Rush | hold Gold Rush |
|---|---|---|
| T2 Mystic with no land drop; handback T3 | T5 | T5 |
| T3 Heroism with no land drop; handback T4 | T5 | T5 |

These are **ties**, not additional measured win-turn gains from holding alone.
The held-card alternatives retain Gold Rush and otherwise comparable permanent
configurations; token numbers differ after the spent Treasure. More directly,
the original arm already wins T4 from both original decision boards via the
retained Turf development and its T3 continuation. After the no-land T2 word,
T3's known Mirrorwing draw cannot be cast from at most four mana; Heroism's
single new haste Soldier cannot win that turn. In the T3 Gold Rush-before-Heroism
word, the Treasure and both mana creatures pay Heroism, leaving only its new
Soldier to attack for at most2. It cannot improve the retained T4 win either.

**Disposition:** the three exact seed30024000 reports do not warrant added
payment/order machinery for this win-turn objective. The T2 Turf case also has
an explicitly worse d8 result. No conclusion is assigned to the other seeds'
reports, or to Gold Rush/copy/cantrip families generally. No report is erased,
provider prune installed, ledger allowance added or prototype adopted.
`mirror556.json` retains the tied comparisons as ties. This applies the user's
requirement to evaluate a suspected wasteful line before excluding it.

## 89. A useful cycling line the original misses at d8/b0; cheap ordering prototype

Whole553's fidelity observations flag Fluctuator1060075 and1060217 in both
payment arms. Fluct557 reproduces1060075 on frozen i79 PGO: normal profile
settings are actuald6/b40, the T1 forecast saysT3 and execution winsT4. It has
zero budget binds. The trace casts two free Hollow Ones before finding Stinger;
those cards no longer fuel the cycling chain. Actuald8/b0 probe558 completes
both original and A games, also T4, equal digest/work and zero binds. At d8 their
forecast is T4 too: this is a missing useful choice, not a claimed d8 fidelity
divergence. A does not add a payment in that pair.

Codex-play559 then proves a **legal T3 win using the original payer**, with the
same opening and T1 Slough / T2 City+Tutor setup. It casts Fluctuator from the two
colourless lands, retains Slough's black for Unearth, cycles the Hollow Ones,
cycles/reanimates Stinger and cycles for20damage. The committed human trace
exits0, records44 choices and winsT3 with16 library cards left. All deck card
definitions were read before play. This is a complete engine-realized witness,
not an assumption that cycling fuel is better or an additional resource-solver
fixture. It meets the user's test for a useful line missed by the original at
d8/b0 and needing a solution.

Build560 tests the smallest provider change first: while Fluctuator is active
and no Stinger is on the battlefield, rank Hollow One cycling before spare
lands. The existing funded-rebuy priority, Unearth/Stinger protections and kept
land rule remain. It still chooses one cycling source and adds no game-search
branches. Cast candidates remain available. The earlier100-game experiment had
been inert; that observation did not prove the alternative useless forever.

Fluct562 uses one frozen experimental Release binary with the flag off/on.
All six games complete. Normal original and d8/b0 original/A contexts change
T4→T3; charged units change16,969(normal) or14,330(deep) to2,180. Flag-off
outcomes/work exactly reproduce the corresponding frozen-PGO controls. These
are selected-game results, not whole-deck CPU savings.

Fluct563 tests disjoint fresh seeds/GIs1171000–1171099 at the normald6/b40
profile, 100 games for each payment arm and each flag:400 games total, all won,
both engine exits0. In each payment arm1171002 and1171021 improveT4→T3, with
none later or lost. Both means change3.56→3.54; charged units per payment arm
change380,046→363,169. This is a quick Release development screen, run serially
flag-off then on with two small-lane workers during whole553. It is not balanced
PGO timing or the larger adoption sample. Legacy job labels retain1060075; the
actual manifest seeds/GIs and per-game records are1171000–1171099.

The initial two-line experiment is retained with its binary hash and patch in
`fluct566.json`. Its follow-up caches the flag read, appends a per-job slot
without reindexing earlier flags, and adds funded-rebuy, active-Stinger and
needed-land controls. **That integration build564 is running; its unit and
control gates have not passed yet.** The lever stays defaultOFF. Resource and
payment algorithms, default policies, GT, ledger and adoption remain unchanged.
Whole553 remains on frozen i79. The larger fresh quality/PGO comparison is still
required, and the five earlier worse main-deck means remain open.

### 89.1 The old EDF deep diagnostic ended at its memory guard

EDF424's completion receipt is now collected: ownexit137, process RSS10GB guard.
Only two of eight job rows completed: original payment at actuald8/b0, holding
off and on, both T7 (222,049,845 /222,049,847 units). The final in-flight pair
was A's two deep contexts; none completed. There is no A recovery or unrecoverable
result from this failed run. All partial artifacts remain retained.

EDF561 rechecks the current frozen i79 binary at shipped d5/b20. All four games
complete with ownexit0: originalT7, A T8 in both holding contexts, no fidelity
divergence. The current loss therefore remains. EDF565 now tests only the two
current A d8/b0 contexts in the small lane, RSS16GB after the measured10GB
failure. Admission requires18GB available and uses two slots. This is a current
binary diagnostic; the older incomplete experiment is not relabelled complete,
and the original completed controls are not rerun. `edf567.json` retains exact
terminal and running scope. No cancellation or budget increase hides the loss.

## 90. Completed i79 quality/CPU refresh: five worse means remain

Whole553 and its complete-job analyzer finish with exit0. All 142 jobs and
142,000 game records are present: 69 decks × 1,000 games per main payment arm,
plus four separate 1,000-game AA/EDF holding jobs. This reuses whole476's
1060000–1060999 cohort; it is a controlled source refresh, not another
independent holdout. Frozen i79 PGO passed all 188 compiler-parity games first.
All 69,000 original-arm outcomes, fingerprints, job digests and work counts
remain exact against whole476.

The main comparison has eight better deck means, 56 ties and five worse means.
There are 40 earlier wins and 13 later wins, with no recovered or lost main-arm
wins. EDF1060398's earlier T6-versus-T5 failure is gone after the rad-entry fix;
the other slower games remain visible.

| Worse main deck | original mean | A mean |
|---|---:|---:|
| Gods |5.541|5.542|
| Jumbo Cactuar |4.089|4.091|
| Landfall Elementals |4.352|4.354|
| Maze's End |5.336|5.337|
| Unpredictable Cyclone |4.737|4.738|

Main-game thread CPU totals 45,112.284s original and 50,893.823s A: **+12.8%**.
This remains a material cost, not an improvement claim based on a selected
Release timing. Different builds and run conditions prevent attributing a
small percentage difference from the older whole476 run to one optimization.

The new analysis separates CPU by outcome/final-state grouping. 63,708 games
have the same win turn and final fingerprint with no paid A gate/consider ask;
their CPU rises 39,984.431→44,378.606s. Another 4,744 same-result games have paid
asks and cost 4,743.399→5,998.427s. The 548 games with a changed win turn or final
fingerprint cost 384.454→516.790s. These groups do not prove equality of complete
action traces or strategic usefulness. Zero paid asks also does not exclude
additional ordinary-paid selections exposed by A's wider walk. They identify
where substantial cost persists despite unchanged final results.

Independent holding comparisons remain separate:

| Deck | original without/with hold | A without/with hold |
|---|---|---|
| Alchemist |4.841 /4.833|4.840 /4.830|
| EDF |4.019 /4.017|4.017 /4.015|

Under A, Alchemist holding gives eight earlier wins, two recovered and one
later; EDF holding gives two earlier and none later. Against original defaults,
combined A+hold has 14 earlier, two recovered and six later Alchemist games;
EDF has four earlier and none later. Better means do not hide these individual
losses or establish a universal dominance rule.

The fidelity observer records 26 forecast/execution disagreements, paired by
seed in both payment arms, including the supplemental EDF holding condition.
There is no A-only disagreement in this sample. These are retained observations,
not 26 established mana defects or a zero-fidelity-error claim. Fluctuator1060075
and1060217 are among them; the subsequent cycling experiment is evaluated
separately from this frozen i79 measurement.

The per-deck adoption criterion still fails. Useful d8/b0 recoveries justify
supporting the missing lines, while the unchanged-result CPU partition and the
five worse means require further work. No adoption, ground-truth or ledger
change follows. Complete data, every moved win and CPU partitions:
`logs/mana-proto-a/whole553-final.json` and
`logs/mana-proto-a/inplay/whole553-refresh69-i79/`.

## 91. Reject the unconditional cycling priority; retain a funded experiment

The proper mixed-job integration of §89's Hollow-first experiment passes its
43 focused cases and all 4,843 unit cases. Its 188 default-off control outcomes
and work remain exact. However, an added check of the seven historical
Fluctuator protection cases rejects the broad rule: seed11504307/GI4306
wins T7 with the original priority and T8 with the experiment, in both payment
arms at normal settings **and actuald8/b0**. The 56-game historical batch
finishes; the other 24 paired contexts keep their win turns. This is a useful
old line that the new priority must preserve, regardless of its two fresh
sample gains.

Complete traces579 explain the loss. The original retains two Hollow Ones
and wins through combat on T7. The experiment cycles one away before that
turn can fund a finisher; it only wins T8. This is an evaluated body-use case,
not an assumption that every early creature is wasted.

The revised default-off `MTG_FLUCT_HOLLOW_FIRST` keeps the original priority
unless the existing exact `FluctKeepPayable` check can fund Unearth or a
Stinger hardcast now. It includes floating mana and keeps the existing
funded-Stinger rebuy, last-Unearth and needed-land protections. The check
asks about a funding opportunity; it does not predict the next draw. It
chooses one cycling source, adds no strategic branches and retains every
existing cast candidate. The per-job slot is appended, preserving old indices.

Final589 validation on the final combined source gives:

- 1060075 remains T4 with the flag off and recovers T3 with it on, under both
  payment engines at normal settings andd8/b0.
- 11504307 retains T7 in all four corresponding contexts. All 28 pairs across
  the seven historical seeds keep their win turns.
- The reused 100-game fresh development sample still has exactly two T4→T3
  improvements,1171002 and1171021, with none later or lost in either payment
  arm. Each mean is 3.56→3.54; work is 380,046→373,955 units. This is verification
  of the previously screened block, not another independent holdout or a
  balanced CPU measurement.
- The 464-game mixed-job screen includes those 400 fresh games, eight trained
  witness games and 56 historical games. The two fidelity observations occur
  only in the flag-off1060075 normal contexts; the repaired contexts have none.

All 4,846 unit cases pass on the final source, and all 188 control outcomes
and fingerprints retain their previous results. The cache repair in §92
changes one A control's work; it is separate from the optional cycling rule.
The experiment remains **defaultOFF**, committed separately as `c7d647c2e`.
An 8,000-game PGO comparison covering standard and real2HG is prepared on a
new 1172000–1172999 block. It has not run at this checkpoint. Any later or
lost game must remain visible and be checked at actuald8/b0. No adoption.

The initial tail577 launch reserved one small-lane slot while requesting two
engine workers. It was terminated(exit130), preserved, and rerun correctly
with two slots. The corrected run finished its engines and failed the known
quality assertion above. None is used for a CPU claim. Final receipts,
source hashes, all failing phases and selected complete traces are in
`logs/mana-proto-a/cache-cycling589/validated590.json` and its directory.

## 92. Live cache verification finds omitted physical-source dependencies

Enabling `MTG_RESOURCE_BOARD_CHECK=1` on the188-game control exposed 505
mismatches despite exact outcomes/digests/work and a passing full unit suite.
The previous i79 PGO reproduces 501 in the isolated Five Colour995356 job,
so this predates the cycling experiment. The separate corrections are:

| missing input | red fixture / correction |
|---|---|
| Controller's graveyard land fuel | A same-size swap between name-only land and nonland changes Deathrite's source availability; key canonical `GraveyardLandFuel` once when needed |
| Equipment host and derived haste | Moving Greaves changes a new mana creature's tap permission; key `equipped_to` and the derived haste bit |
| Dedicated charge/storage counters | Tendo's coloured offer changes through `charge_counters`, outside `CounterList`; key the dedicated source fields while preserving its plain colourless face |

The fuel-only fix passes 27 focused assertions but leaves the live equipment
mismatches. The equipment fix clears that isolated job; the full control then
exposes the four remaining Tendo mismatches. Equipment and charge fixtures
each fail before their respective correction. This progression is preserved,
rather than treating either partial fix as complete.

Final build588 and driver589 both exit0. All 46 focused cases / 4,154 assertions
and all 4,846 unit cases / 3,858,009 assertions pass, with zero skips. The full
unit run, both isolated live targets,464-game cycling screen and188-game
control have **zero board or enabler cache mismatches**. The 188 control also
has zero fidelity disagreements. Every control outcome/fingerprint is exact;
only FiveColour A work changes 58,141→58,039. Every original-arm outcome and
work file remains exact. No new full-game win or all-deck CPU saving is
claimed from these cache corrections.

The cache correction is committed independently as `bb2f19781`. The final
combined source is `c7d647c2e`, src `73a7c1822fe67320d053ff2d886ca48af1bd9c1a`;
all five compiled-source file hashes match their committed versions. PGO592
is now building with 32 workers and the 28GB process guard; compiler parity
and larger quality/CPU measurement remain next.

This does not prove the entire cache or source family complete. The separate
shared finite-fuel constraint and the unverified temporary-power dependency
lead remain explicit in `mana-resource-cache-dependencies.md`. Final receipts,
red tests, intermediate failures and representative full traces are archived
under `logs/mana-proto-a/cache-cycling589/`. Defaults, ground truth, the
mana-clean ledger and the adoption decision are unchanged.

## 93. Evaluate the four remaining unsupported Mirrorwing anchor words

The expectation that a reported line is unhelpful is not its disposition.
Replay575 first reproduces the retained original-engine games and their exact
historical digests/work: seed30024004 winsT4 and30024008 winsT3. Analysis595
then records all four raw reports, the common starting states and an optimistic
bound on each alternative. It adds no authored counterfactual continuation.

On30024008 T2, Forest and Mystic supply two mana. The reported Gold Rush /
Hierarch words, with or without Turf, exhaust it net of their new Treasure.
The existing Mystic is tapped, the new Hierarch cannot tap or attack, and Turf
cannot supply mana this turn. The retained engine actually already casts
Rush → Hierarch → Turf. Neither word can winT2, and the retained game winsT3.

On30024004 T3, even allowing the Mountain in hand supplies at most three base
mana. Two Rushes plus Mystic exhaust that mana; one Rush plus Mystic leaves
at most one, insufficient for Fists or Heroism. Neither a copy magnet nor
Heroism is already on the battlefield. There is no haste, and the optimistic
ready-Hierarch / Rush / Draught / exalted attack is only five against20 life.
Neither word can winT3, and the retained game winsT4.

These four exact words do not justify extra ordering or payment machinery for
this objective. Together with the30024000 review, all seven unsupported
mirror363 anchor words now have scoped usefulness evaluations. This does not
resolve the eleven already-payable queries, other seeds, or the legal fidelity
of every target/pin. No provider prune, raw-count waiver or ledger edit follows.
Full traces and exact bounds: `logs/mana-proto-a/mirror595/retained-analysis.json`;
the readable disposition is in `mana-strategic-exclusions.md`.

## 94. PGO parity and the larger funded-cycling comparison

PGO592 completes on source `c7d647c2e`, src tree
`73a7c1822fe67320d053ff2d886ca48af1bd9c1a`, with32 default workers and a28GB
process guard. Its360 training jobs play9,526 games. The frozen binary's SHA256
is `e551f6a064121b050a0438f1b1304c0eec210cfac11db3d320fefa41d695adca`.
Parity593 checks all136 jobs /652 games against final Release589: every
outcome, fingerprint and per-game work file is exact, with zero board/enabler
cache mismatches and the same two known flag-off fidelity observations.

The subsequent single pooled PGO batch plays8,000 games on the fresh
1172000–1172999 block, 1,000 per payment engine × flag × format. The2HG jobs
explicitly use30 starting life and two opponent heads. Results are identical
between the original and A payment engines:

| format | flag-off mean | flag-on mean | earlier | later / lost / recovered |
|---|---:|---:|---:|---:|
| standard | 3.501 | 3.488 | 13 | 0 / 0 / 0 |
| 2HG | 3.459 | 3.449 | 10 | 0 / 0 / 0 |

Every earlier result isT4→T3. Work per payment engine is3,231,482→3,143,900
for standard and3,130,972→3,070,378 for2HG. No fidelity disagreement is
observed in this batch. Apparatus, card data and heuristic defaults are hashed
before and after; this is a fresh larger screen, not another reuse of the100
development games.

Observed thread CPU changes are -0.1% (standard original), +1.0% (standard A),
+2.8% (2HG original) and -7.6% (2HG A). These come from one pooled measurement,
not a repeated balanced timing experiment. They do not establish a7.6%
algorithmic saving or repair A's measured all-deck overhead.

Separately, eight complete replays596 establish a second actuald8/b0 useful
witness:1060217 remainsT4 with the flag off and winsT3 with it on, under
both payment engines at normal settings andd8/b0. Unlimited work falls from
11,900 to2,489. Both1060075 and1060217 therefore meet the user's original-
unrecoverable criterion. We have not individually replayed all fresh gains
atd8. The guarded cycling flag remains defaultOFF; no adoption or apparatus
regeneration follows. Metadata, outcomes and selected full traces are archived
under `logs/mana-proto-a/measure594/`.

## 95. Cache-checked census and current slower-game controls

Census597 repeats the exact66-deck /140-job /1,126-game manifest on frozen
i83 PGO with `MTG_RESOURCE_BOARD_CHECK=1`,32 workers and the28GB guard. The
driver and analyzer both exit0; all jobs finish. There are zero board or
enabler cache mismatches. Every raw class total and per-deck count matches
census552. Original/A selected totals remain ENUM-GAP25/23, APPLY-DROP7/7,
APPLY-DROP-ORDER4/4, DOMINATED-CREATURE3/3, DOMINATED-HASTE4/4,
ORACLE-GAP109/109 and CAPPED1/1. The57 decks per arm without a selected report
in this sample are not57 newly clean decks. Heavy AA/EDF/Galadriel scope
remains separately open.

Quality599 replays all13 later games from whole553 under both payment
engines on that same current binary. All26 outcomes and final fingerprints
exactly match whole553; every original-arm work count is exact. Only
Jumbo A1060337 changes work57,335→57,327, retaining itsT6 result. Thus the
known quality losses persist through the physical-source cache corrections.
This is a selected normal-settings check, not a new whole69 comparison or
proof that all13 current unlimited searches have completed.

The clean census is a sampled cache check, not a theorem about every state:
the subsequent temporary-power fixture598 exposes another dependency absent
from that sample. Preserve the distinction between cache correctness, legal
payment completeness and usefulness. Evidence and runners are under
`logs/mana-proto-a/audit597/`; per-game controls under
`logs/mana-proto-a/measure594/quality599-result.json`.

## 96. Temporary power is a demonstrated cache dependency

The remaining Marwyn lead from §92 is now evaluated. A focused board with
Marwyn and Archdruid in hand asks the same payment before/after a temporary
+2 power bonus, in both directions. The helper clears the line memo while
retaining the board cache and engine-replays every positive certificate.
Red598 fails both transitions (two failures in16 assertions); its diagnostic
also reports four stale board-cache mismatches. A clean census597 had not
sampled this transition.

The fix keys canonical `ScaledDorkCount`, which reads `CombatPowerOf`, only
for owned sources with `mana_per_own_power`. This avoids a second hand-written
list of power inputs. Focus600 passes all21 assertions with no mismatch.
Driver603 exits0: all4,847 unit cases /3,858,030 assertions pass, no skips;
all136 jobs /652 control games keep exact summaries and every outcome/work
file. There are zero board/enabler mismatches and the same two known
flag-off1060075 fidelity observations. Source/test hashes and the frozen
Release binaries are recorded. The build600 completion receipt was already
consumed before context compaction; its successful build log and the fresh
603 test/driver receipts are retained without inventing a second receipt.

This fixes initial-board source identity. It does not prove compound in-line
power growth, establish a new full-game win or measure thread CPU overhead.
The additional canonical read is limited to power-scaled source definitions;
timing remains a separate measurement. Nor does it authorize using every A
negative answer as a legacy-line impossibility proof. The prefilter is
documented as a bound on A's model. Evaluate ordinary engine completions
before moving it ahead of legacy payment checks. Evidence:
`logs/mana-proto-a/power603/` and `mana-resource-cache-dependencies.md`.

## 97. Observe proposed early refusals before removing their work

`MTG_AUGMENT_WALK_CHECK` is a new process-level diagnostic, defaultOFF. It
checks selections above `base_mana_bound` when A widened the walk. This is
the bound immediately before `AugmentWalkExtra`; it already includes A's
haste-family bailout. It does not cover every original-versus-A enumeration
difference, including index changes below that bound.
Every selection still goes through its existing checks. After a predicted
refusal, each emitted main/variant plan is observed before stream compaction;
the replay hook uses isolated `CheckScript` with ordinary engine payments and
blocks recursive A asks. No candidate, ordering or plan is pruned.

The first build604 / driver606 covers the plain DFS and plain legacy paths.
It observes2,133,001 above-old-bound checks and1,294,940 model refusals, with
no native plan emitted from those refusals. That scope omitted the separate
ritual/rock driver and observed list growth after compaction. Those limitations
were identified before using the result for a live cut.

Build608 / driver609 extends the diagnostic to all three walk paths and all
twelve main/variant push sites before compaction. Its164 jobs /680 games
observe2,947,551 checks and1,879,430 model refusals. Again, the existing checks
emit **zero plans** from them. Therefore the engine-replay hook has no emitted
plan to test in this sample; do not report millions of engine payment proofs.
Both drivers exit0. In each, all678 previously recorded controls retain exact
summaries and every per-game outcome/work file. The additional two Gods
targets retain theirT5 outcomes. All4,847 unit cases /3,858,030 assertions pass
with zero skips, and there are no board/enabler mismatches. The two known
flag-off1060075 fidelity observations remain.

This evaluates an optimization lead; it is not a universal proof that the
model covers every engine payment. Its documented negative guarantee is
about A's model. In particular, current in-line power/life growth and compound
activation approximations must not silently become engine-impossibility
claims. A live early cut still requires a sound condition, beyond a clean
sample. No new prune is enabled. A separate computational shortcut that needs
no such negative guarantee is scoped in `mana-nonbinding-walk-bound.md`;
its subsequent implementation and measurements are reported below. Evidence:
`logs/mana-proto-a/walk609/`.

## 98. Attribute the remaining quality losses by existing flags

Probe611 plays all13 known later games under eight existing flag combinations
on frozen i83 PGO:104 complete normal-settings games, engine/driver exit0.
The original, ideal-only and certificate-only configurations keep identical
outcomes, fingerprints and work across all13 targets. This is an attribution
experiment, not a held-out population or a new strategic search branch.

With augment, ideal order and certificates retained, changing only
`MTG_MANA_NATIVE_TAIL` from1 to0 restores Gods1060172 T7→T6 and
Cyclone1060419 T5→T4, matching their original win turns. The other eleven
known losses persist in this experiment. Removing certificates or ideal order
does not provide a general remedy: AA1060761 becomesT5 instead of A'sT4
(originalT3). The useful certificate/order behavior must stay supported.

This implicates the forecast policy in two concrete losses; it does not prove
why each decision changed or justify changing the common provider default.
The forecast remains a single policy beyond the horizon. Before a scoped
provider recommendation, compare original / A native-tail / A full-tail over
the complete reused standard blocks and fresh standard/real2HG blocks. Batch614
is now running those18,000 games for Gods and Cyclone in one32-worker PGO
pool, with arm order rotated in ten-game chunks and same-seed arms allowed
side by side. No result, CPU saving, adoption or default change is claimed
while it is unfinished. Probe inputs/results: `logs/mana-proto-a/quality611/`.

## 99. The complete forecast-policy population comparison

Quality614/630 completes all18,000 games on frozen i83 PGO: two decks,
three1,000-game cohorts and three existing policies. The first32-worker
attempt hits the actual28GB RSS guard (engine137). It retains only complete
three-arm chunks:11,550 games. Resume630 uses16workers after that measured
failure and reruns all three arms of every incomplete chunk, completing6,450
games with engine/driver0. Replayed arms that had previously completed have
identical outcome/work files. No partial killed-job output supplies a result.

The means below score unwon games as9 at an eight-turn horizon. Each cell is
1,000 games; standard and real2HG are separate (20life/onehead versus
30life/twoheads).

| deck / cohort | original | A native tail | A full tail | full versus original: earlier / later / lost |
|---|---:|---:|---:|---:|
| Gods, reused standard |5.541|5.542|5.542|1 /2 /0|
| Gods, fresh standard |5.560|5.560|5.560|3 /1 /0|
| Gods, fresh2HG |5.622|5.622|5.620|4 /1 /0|
| Cyclone, reused standard |4.737|4.738|4.734|35 /33 /0|
| Cyclone, fresh standard |4.720|4.720|4.724|46 /48 /1|
| Cyclone, fresh2HG |4.848|4.848|4.853|52 /58 /1|

Full-tail recovers the selected Gods1060172 and Cyclone1060419 examples,
but is not a general quality repair. Gods1187815 movesT5→T8 in both fresh
formats. Cyclone1187092 movesT8→unwon in both. The complete later/lost lists
remain in the result, including unchanged-mean Gods groups; a tied mean does
not dismiss their individual losses. No policy is adopted or removed.
Before any promising amendment is adopted, its slower games still need the
actuald8/b0 recovery check. No new unlimited verdict follows from this run.

Of4,000 reused original/native controls against whole553, every outcome and
digest matches. Original work is exact throughout; native Gods1060349 changes
3,110→3,109 units with the same unwon outcome/digest. There are23 fidelity
observations: seven conditions appear in all three arms; Cyclone2HG1187844
appears in original/native only. These are observations to investigate, not
23 newly proven mana bugs.

CPU is reported separately per attempt and group with `ab_wall.py`, allowing
same-seed arms side by side and rotating all six orders. Full/native balanced
threadCPU ratios are0.987/1.008/0.989 for the three Gods cohorts and
1.051/1.053 for the fresh Cyclone cohorts. Reused Cyclone splits85/15 chunks
across attempts (ratios1.068/1.093); do not combine these selection-biased
subsets into a whole-cohort timing claim. Small-lane co-runners are recorded.
This is one pooled measurement, not a dedicated repeated CPU benchmark.

Action traces620 separately preserve the selected outcomes/work with zero
fidelity observations. Gods native casts LootingT2; original/full hold it and
deploy MagusT3. Cyclone full reachesT4 by a different action sequence from
the original. Per-game JSON supports these statements; unlabelled interleaved
search lines do not. Evidence: `logs/mana-proto-a/quality614/` and
`logs/mana-proto-a/quality620/`.

## 100. Skip a capacity computation that cannot affect the walk

The defaultOFF `MTG_AUGMENT_NONBINDING_BOUND` prototype bounds the maximum
selection weight from the largest nonnegative cost in each alternative group
plus independent/automatic costs. If that maximum fits `base_mana_bound`,
extra scalar capacity cannot admit a position. It skips only the capacity
model computation; normal gates and A's later payment answers remain intact.
It stands aside for an eligible selection index, land-growth refinement,
metalcraft or any UntapCreature candidate. All three walk paths and the
ritual/rock row bound were checked. No negative model answer prunes anything.

Source review rejects the first guard before engine623: the selection-index
switch is defaultON, so requiring it to be globallyOFF cannot help normal
jobs. That intentional preflight exit75 is preserved. The corrected version
shares the existing eligibility predicate with the index builder instead.

Build625/control626 complete972 games: all680 baseline results/work are
exact against609, and all292 added featureON games retain their featureOFF
win turns, digests, final fingerprints and work. Board/enabler checks are
clean; only the three known flagOFF1060075 fidelity observations remain.
Model builds fall3,694,286→3,546,396 (4.0%); candidate builds fall
213,894→107,868 (49.6%). All4,847 unit cases /3,858,030 assertions pass,
zero skipped, after explicitly rebuilding the current test target in627.

CPU631 is a quick matched-Release screen: four normal-setting cases, four
copies each, both flags in one32-worker pool, rotating order and allowing
same-seed concurrency. All32games retain exact outcomes/work. Balanced CPU
ratios are0.951 for selected Alchemist,1.002 for EDF,0.954 for Worldfire and
1.008 for Gods1060480; aggregate1.000. The dominant Gods model-build count
does not change. Thus this is a narrow measured computation saving, not a
solution to the whole553 CPU increase. Full PGO/all-deck cost is unmeasured.
The prototype remains defaultOFF. Proof and guard details:
`mana-nonbinding-walk-bound.md`; evidence: `logs/mana-proto-a/nonbinding626/`.

## 101. Attribute charged work before trying a price change

Diagnostic632 enables only the existing print-only P16/P17 ledger and full
action traces on51 normal games: all13 known losses under original/native/
full, plus the two adverse fresh seeds above in both formats and all three
policies. Engine/driver0; every outcome/digest/work file matches611 or614,
and every additional population final fingerprint matches. Its197 tagged
P17 decisions give attributable per-pass site costs. No price changed.

The ledger confirms real enumeration charges despite ordinary
`MTG_ENUM_CHARGE` being defaultOFF: canon/compound waves charge through
`CanonWaveBillScope`. For Jumbo1060337, originalT1 P5 costs13,780 units and
provesT5; native P5 costs17,365, reports no win, and calibrates/falls back to
T6. First-decision enumeration charges rise12,383→17,309. For Landfall1060397,
the first decision's enumeration charges rise4,466→12,613, with different
pass completion. These are specific budget mechanisms, not proof that every
loss is caused by charged nonemitting positions. Gods1060172 also changes
forecast/cache behavior; full-tail already changes its continuation policy.

The next scoped experiment may reduce the price of A-added positions that
actually emit no main or variant plan before compaction, while retaining raw
visit counters, callbacks and order. It must remain inert at unlimited budget
and preserve every useful line. Do not use a model refusal as proof of no
engine payment or remove the tail-context cache key without equivalence.
Further reasoning: `mana-budget-quality-attribution.md`; evidence:
`logs/mana-proto-a/quality632/`. No repricing is implemented by this section.

## 102. Price actual nonemitting additions without pruning their callbacks

Source51b388fd5 prototypes `MTG_AUGMENT_NO_PLAN_PRICE`, defaultOFF. All
three walk paths execute their existing callbacks. A position above the
pre-AugmentWalkExtra base receives a price credit only if the callback
actually emits no main or variant plan, observed before compaction. Raw
visits, diagnostic/backstop polls, ordering and payment answers remain
unchanged. The existing finite-budget enumeration price uses the credited
count; no model refusal is treated as an engine-impossibility proof.

Build637 explicitly rebuilds all three targets. Full639 passes all4,847
cases /3,858,030 assertions with zero skips, both bound/price flags enabled
and board verification. Control638 completes243jobs/972games: every680
baseline result/work file remains exact609. All24 explicit unlimited jobs
retain exact win turns, digests, final fingerprints and work; their new price
counters are zero. Board/enabler mismatches are zero. The three existing
flagOFF1060075 fidelity observations remain.

Among292 paired A games,12 finish earlier and none later or newly unwon.
No same-turn final fingerprint changes. Twenty-nine finite games change
charged work. There are274,271 above-base price observations and271,582
credited visits; the rest are not automatically credited. Eight of the13
known later games now regain the original turn:

| target | original | A before credit | A with credit |
|---|---:|---:|---:|
| Alchemist1060115 |4|5|4|
| Alchemist1060505 |5|6|5|
| Bruna1060587 |5|6|5|
| Jumbo1060295 |3|4|3|
| Jumbo1060337 |5|6|5|
| Landfall1060114 |4|5|4|
| Landfall1060397 |5|6|5|
| Maze1060555 |7|8|7|

Alchemist1060761/1060958/1060994, Gods1060172 and Cyclone1060419 remain
later than original. This targeted set does not establish new per-deck means,
and its earlier turns are not newly proven originald8/b0 omissions. The
experiment changes finite spending and remains inactive at unlimited budget.
It adds no strategic order or plan branch.

CPU640 repeats the13 targets and Gods1060480 four times per arm in one
32-worker matched-Release pool, with balanced order and same-seed concurrency.
All112 replays retain638 outcomes/work. Balanced CPU is1.008 overall, charged
units0.913. Individual costs remain visible: Jumbo1060337 CPU0.654,
Landfall1060114 CPU1.534, Maze1060555 CPU1.129. Freed budget can buy extra
search and an earlier win at higher CPU. This is a selected development
screen, not a PGO/all-deck estimate. Broader quality and cost remain owed.
No default, ground truth, mana-clean ledger or adoption changes. Proof and
evidence: `mana-budget-quality-attribution.md`, `logs/mana-proto-a/price638/`.

## 103. Defer payload clearing while retaining exact candidate initialization

Source98179ab7a adds defaultOFF `MTG_AUGMENT_LAZY_CAND_RESET`. AugBuild
resizes its candidate vector and resets validity only. AugBuildCand then copy
resets the complete summary before its first use or early return. Every
payload reader first initializes a state0 entry. Cached summaries, changing
vector sizes and landed-context copies retain that invariant. No model field,
key, bound, verdict, certificate, plan, price or work counter changes.

The Gods1060480 lead has about2.9M context rebuilds and1.1k new candidate
builds. The second number excludes cache hits and early one-step nonanswers;
it does not prove that most contexts return board-hard. The benefit must be
measured independently of these counts.

Build643 explicitly rebuilds all targets. Full645 passes4,848cases /
3,858,055assertions with zero skips, board checks and all three prototype
flags enabled. Subsequent test review finds that a warm complete summary
could mask a missing payload reset. Distinct physical boards and fresh-build
counter checks strengthen that one test. Explicit test rebuild646 and the
focused replay pass1case/29assertions. Production code remains identical to
full645; no new full-suite assertion total is invented after this test change.

Gate644 completes401jobs/1,556games. All972 price638 baseline outcomes and
work files are exact, as are584 lazyON copies against lazyOFF, covering both
price modes and every explicit unlimited witness. Final fingerprints and
price counters match. Board/enabler mismatches are zero. Five known cycling-
flagOFF1060075 fidelity observations remain; no new failure is hidden.

CPU647 fixes priceON and compares only the reset flag on14 selected cases,
four copies/arm, in one32-worker matched-Release pool. Order is balanced and
same-seed arms can overlap. All112 replays match644 outcomes/work. Balanced
threadCPU is0.994overall and0.981on Gods1060480. This is a small selected
result, not a demonstrated PGO/all-deck saving or a resolution of whole553's
12.8% overhead. The prototype remains defaultOFF. Proof and exact receipts:
`mana-lazy-candidate-reset.md`, `logs/mana-proto-a/lazy644/`.

PGO648 now uses the canonical whole-suite training route on frozen source.
Parity649 will replay all1,556 Release controls and add1,168 boundON copies
to verify the three flags together before broader quality/CPU work. That
compiler/combined gate is pending. Existing-flag diagnostic650 separately
tests holding the remaining Alchemist cases, decision-cache isolation and
the two adverse full-tail seeds. Neither a favorable result nor adoption is
assumed while these jobs are unfinished.
## 104. PGO and the combined flags preserve all control results

The canonical PGO648 build completes on source98179ab7a /srcfb18ab50,
including whole-suite training:360jobs/9,526games,32workers. Build-script
own exit is0. Frozeni91 SHA256 is
`abd384d656d572bf78a0fccb4323475dcd22f9217ed50a5129825e6204df5755`.

Parity649 completes717jobs/2,724games in one32-worker pool. It replays all
1,556 Release644 games and adds1,168 boundON copies, covering the bound,
price and reset combinations. Every outcome, digest, work file, final
fingerprint and price counter comparison passes. Board/enabler mismatches
are zero. Nine known cycling-flagOFF1060075 fidelity observations remain.
This establishes compiler/combined parity, not a CPU improvement.

The engine's own exit is0; the original driver's exit is1. Its final
statistics checker incorrectly required `walk_price` on original flagOFF
records, where the field is legitimately absent. Analysis-only654 fixes
that checker, normalizing only missing original fields to0/0/0 while
requiring the field on every A game. Its own exit is0, without replaying
any game. Both failed and repaired receipts remain archived. Evidence:
`logs/mana-proto-a/pgo649/`.

## 105. Existing-flag diagnostics narrow the remaining quality problems

Diagnostic650 completes46 normal-setting games, engine/driver exits0,
with action traces and decision ledgers. Every known638 control result and
work file is exact; there are no fidelity observations. This is an
attribution experiment beside a build, with no CPU comparison.

Holding Alchemist life-gain fuel plus the new price restores1060994 toT5
(originalT5, A_baseT6). Holding alone leaves itT6. The other two targets
remain later in both holding modes:1060761 originalT3/A_trialT4;
1060958 originalT5/A_trialT6. Their action traces locate different choices:
0761 casts Stroke instead of the fetched Galvanic after Weather;0958
plays Ezuri rather than Boar onT3. These observations are not yet causes.

Between-decision cache isolation does not restore Gods1060172 (T6→T7)
or Cyclone1060419 (T4→T5). This rules out clearing those caches alone as
an adequate repair; it does not rule out a cache/context defect within a
decision. Full-tail mode restores those two targets, but still makes
Gods1187815T5→T8 and Cyclone1187092T8→unwon in both standard and real2HG.
It is not a general repair. Evidence: `logs/mana-proto-a/diagnostic650/`.
No adoption, defaults, ground truth or mana-clean ledger changes.

## 106. Evaluate a reported line before deciding it needs support

User criterion: useful lines matter; expected uselessness is a hypothesis
to test. A legal payment witness by itself neither demonstrates an earlier
win nor justifies removing a strategy. Preserve the raw report and record
what objective was tested, the exact board, an alternative, and the limit
of the conclusion. If usefulness remains unknown, keep it open. A useful
line the original cannot recover at actuald8/b0 requires a solution.

Codex-play658 replays Merfolk Turns seed30005001 to the retainedT4 board,
with exact physical board IDs, hand IDs and opponent life verified against
native271. CSV: `0,1,4,0,-1,-1,0,194,-1,-1,0,-1,-1`.
The ready Dockhand/Banneret/Mihail have5power; opponent life is17. Only
one accessible Sovereign can buff those three to8. Newly cast bodies and
Mihail/Pilgrimage tokens are sick. Library top Banneret#46 is followed by
Vial#2, which Mihail cannot cast; no accessible draw, tutor, haste or
extra-turn source bypasses that block. Therefore this exactT4 state cannot
win beforeT5, even granting unrestricted mana for accessible spells.

Handing that board to currenti91 normal search with original payer winsT5;
the trial payer also winsT5. Both exit0. No d8/b0 negative claim is needed:
the original already reaches the established lower bound. TheseT4 reports
are evaluated as not demonstrating a missing faster win for this witness.
They are not deleted, counted as legal-payment agreement, or generalized
to a prune of Mihail payments/scaled sources in other states. The underlying
mechanism remains open where a useful counterexample exists.

Evidence: `logs/mana-proto-a/merfolk658/`. The first `t1` exploratory
invocation accidentally used the distinct Merfolk deck; its output is
retained and excluded from this conclusion. `turns-t1` and subsequent
replays use Merfolk Turns. A queued2-slot/8GB-per-slot attempt was stopped
before engine launch; completed probes use one small slot/3GB. No viewer
server or reference file was created or modified.

Whole651 is now measuring the combined prototype on177,000games in one
matchedPGO pool:69reused standard decks plus holding controls, and fresh
standard/real2HG cohorts for8affected families. Original-Hollow controls
separate Fluctuator's funded rule from the payer. Its16workers are the
recorded RSS exception to freshnproc32. No population quality or cost
verdict is claimed until all groups and controls are analyzed.

## 107. Current-source full-game unlimited recovery of the four remaining targets

Recovery661 and663 use frozeni91PGO in two successive two-job small-lane
pools, at actualdepth8/budget0 with ignore_play_profile. Both engine/driver
exits are0, all four actual settings are checked, inputs remain unchanged,
and there are no fidelity observations. They retain the normal native-tail
policy; the Alchemist jobs hold life-gain fuel, as the user requested.

| target | original normal | trial normal | current trial full-game d8/b0 |
|---|---:|---:|---:|
| Alchemist1060761, holdON |3|4|3|
| Alchemist1060958, holdON |5|6|5|
| Gods1060172 |6|7|5|
| Cyclone1060419 |4|5|4|

The Alchemist d8/b0 play digests also match the original normal controls
exactly. Gods' earlierT5 is not labelled an original-d8 omission: this table
compares its current unlimited result to the original normal target. These
results establish current full-game recovery for the four selected losses;
they do not resolve the finite-budget losses or prove all future651 slower
games recover. The separate EDF565 older-source deep pair remains unfinished.

Alchemist660 first authors the retained0761 prefix and hands itsT3 board to
search. Normal search winsT5 in both payer modes from that cold handoff,
whereas actuald8/b0 findsT3. That normal handoff does not reproduce the full
native game's originalT3/trialT4 behavior and is not used to attribute those
native losses. The subsequent full-game661 results above are the stronger
recovery evidence. Human proposal counts are not native search-menu counts.

Evidence: `logs/mana-proto-a/recovery661-663/`. No source, defaults, strategy,
ground truth, mana-clean ledger or adoption changes.

## 108. Grove's oracle gap is a missing mana mode, not a strategic exclusion

Eight Anti-Lifegain ORACLE-GAP reports per payer remain in the retained
census. Their source definition lists onlyR/G despite its own rules text
including a separate colorless ability. The existing ordinary generic payer
already uses that no-gift mode; manual taps and oracle source enumeration
read the incomplete produced list.

Test664 is explicitly rebuilt, build exit0. Its focused run exits1 on the
missing manualC face, missing literal-C oracle payment and refused manual
C tap. This is a red regression test, not a passing validation. The proposed
data change appendsC afterR/G, retaining the colored-first preference for
beneficial drips. Repository cards remain unchanged while whole651 runs.

Staged-data experiment665 first reproduces all eight gaps per payer on the
exact retained20-game manifest with currenti91PGO. It then supplies a separate
corrected data copy through --cards-json. Both batches/drivers exit0. The
staged copy removes all eight ORACLE-GAP and both CONTINUATION-DIFFERS
observations in each payer; the four DOMINATED-LAND observations remain.
All20 win turns and play digests are identical. Work changes only at gi95004,
8,119→8,054 in both payers; totals48,565→48,500 per payer. Board/enabler
checks find zero mismatches. This run did not enable the separate FD oracle.

Card data is process-global, so the two data inputs require separate pooled
processes; both payers share each pool. No cross-pool CPU comparison follows.
The larger affected-deck check670 has completed staged-data1,000games per
payer with FD checking enabled and engine ownexit0. Its separate analyzer
waits for all matching original-data Anti-Lifegain chunks of whole651; no
quality verdict exists yet. The initial preflight incorrectly assumed those
chunks were complete and failed before any engine ran; its receipt is retained. Apply the actual data
correction only after whole651 analysis is terminal, then obtain the green
focused test and inspect every affected quality change. Evidence:
`logs/mana-proto-a/grove665/`; plan: `mana-grove-colorless-mode.md`.

## 109. Evaluate the four retained Lookout-haste improvements

The current census's four Niv DOMINATED-HASTE reports all concern the same
seed30005001T3 decision. Replay671 checks both payers under frozeni91PGO,
matching the four physical starting permanents, six-card hand and20opponent
life. Both winT4 with identical digest/work, engine own exit0 and zero FD
observations. The native line draws/casts Signet and Lookout onT3 and Parun
onT4, then wins through combat's draw loop.

The reported alternate payments give the sole new, unpaired2/1 Lookout
haste. The four paid casts cost7. An optimistic best third land plus the
Signet's net unit bounds supply at8, leaving at most1; the remaining Parun
requires six colored pips. Lookout can attack for2 against20 and cannot draw
through soulbond without a partner. The Canal witness leaves Signet untapped
but without a feeder, so the conclusion does not assume all sources tapped.
None of these four exact outcomes can winT3 or beat the retainedT4 kill.

This is a scoped usefulness evaluation, not a new legal-payment theorem,
provider prune or oracle waiver. It does not close useful haste choices on
other boards or justify dropping an explicit queried payment. No extra
strategic branch is warranted solely to clear these four reports. Evidence:
`logs/mana-proto-a/niv671/`, `mana-strategic-exclusions.md`.


## 110. Unpaid companion fees were silently labelled complete

The retained Beasts reports exposed a completeness-reporting bug: both apply
worlds skipped an unpaid companion hand-entry fee without recording a dropped
action. The oracle therefore treated the resulting line as complete. The fix
reports the actual failed fee at both existing failure sites; it changes no
payment, ordering or state transition; complete-line checks now see the failure.
Missing-companion/stack cases
are outside this scoped fix.

Build666 initially failed on a test macro's arity; corrected build667 exits0
and the new regression exits1 on the missing drop. Build668 exits0, the focused
funded/unfunded test passes in both worlds (1case/74assertions), and full669
passes4,849cases/3,858,133assertions with one intentional Grove skip. The full
no-skip suite remains owed after the independent Grove data correction.

Frozeni92Release SHA256:
`feb13f46fb5811e100f98c5e88d638ec168422b9554ca72f16709b147fa29e93`.
Source/control669 completes with ownexit0. All680 control games exactly match
walk609 outcomes, play digests, work and final fingerprints. Its two cyclingOFF
Fluctuator1060075 FD observations exactly match that prior control; no board or
enabler mismatch occurs. The retained20-game old/new Beasts oracle pools also
have exact outcomes/digests/work/finalFP, zero FD and zero board/enabler mismatch.
These comparisons do not support a cross-build CPU claim.

All report classes remain visible (counts per payer):

| class | old original / trial | corrected original / trial |
|---|---:|---:|
| DECISION |90 /90|90 /90|
| PHANTOM |322 /322|374 /374|
| DOMINATED-LAND |163 /179|163 /179|
| ENUM-GAP |2 /0|2 /0|
| CONTINUATION-DIFFERS |90 /90|4 /4|
| ORACLE-GAP |43 /43|5 /5|
| APPLY-DROP |0 /0|236 /236|
| DROP-COVERED |10 /10|10 /10|

The236 payable dropped-fee witnesses occur onT5,200 at seed30012005 and36 at
30012008. Original normal play already winsT5, but exact-root comparison674
is still pending before a scoped usefulness verdict. The five surviving gaps
are seed30012003T5 outcomes with different Migloz pump/Forest13 use; they stay
open. This is not a Beasts mana-clean verdict or a companion prune. The larger
2,000-game affected-deck comparison673 is running with frozen original card data.

Evidence: `logs/mana-proto-a/companion669/` preserves all three raw pools,
byte-verified archive members, source patch/hashes, red/green build receipts and
full unit output. Current repository Grove data is still unchanged for651.


## 111. Companion witnesses evaluated; affected Beasts quality and work checks

Affected-deck673 completes2,000 exact source-matched Beasts games,1,000 per
payer, with engine/analyzer ownexits0. Every outcome, play digest and final
fingerprint matches whole651. FD, board and enabler mismatch counts are zero.
Work changes in3 original and71 trial games: original22,087,342→22,087,540
(+198), trial22,169,034→22,171,583 (+2,549). These are cross-run observations,
not a CPU measurement or a wholly attributed source effect.

Selected control679 separates compiler, source and board verification in six
five-game pools, required because binaries and the static check reader are
process-global. All30games preserve play. Turning board verification off/on
changes no selected work, and old Release/PGO counts match. The three selected
original work differences and trial1060350's decrease also occur on the
unchanged old binary. Their historical/main-pool work differences remain an
accounting investigation. Conversely, trial1060008's20,947→21,051 follows the
fee-reporting fix in both verification settings. Completeness checks consume
these reports (CheckScript), so this fix is not universally work-neutral.
The full population cannot be attributed from these five selected games.

Forensic674 completes six exact replays of seeds30012003/5/8, both payers.
All match669 play/work, and each reportedT5 root matches physical permanent
IDs/taps/attachments, hand names and own life. All retain the nativeT5 win.
The236 APPLY-DROP witnesses per payer occur at those exactT5 roots (200 at
30012005,36 at30012008). From aT5 decision none can win beforeT5, already
achieved by the ordinary retained line. These reported alternatives therefore
do not justify extra strategy or payment machinery for an earlier goldfish
win. This is a scoped objective evaluation, not a companion-wide prune or
legal-payment closure. Raw reports remain visible.

Print-only675/676 now shows exact temporaryP/T and oil differences. Rebuilt
focused test passes1case/74assertions; corrected diagnostic676 has engine0,
exact retained play/work/finalFP and zero FD/cache mismatch. Its first invocation
put --cards-json before --batch, causing CLI rejection before any game; that
failed receipt is preserved. The five surviving003 gaps show engine Migloz
pump0/0/oil5 versus oracle+2/+2/oil3, with Forest13 tapped by the oracle. Both
full same-card oracle outcomes pump. This is a continuation-choice lead, not
proof of an illegal engine payment or a general oracle waiver. ItsT5 usefulness
is bounded by the retainedT5 win too; the independent checker distinction stays
open until actual continuation identity is established.

Evidence: `logs/mana-proto-a/followup673-679/`, including every archive member's
verified hash and all control axes. No strategy, defaults, GT or ledger change.

Follow-up681 replays the exact five ten-game chunks on unchanged frozeni91PGO,
with2workers. All50 outcomes/digests match651, while four work differences
persist: original0087 21,823→21,689;0209 15,527→15,577;0647 14,347→14,629;
trial0350 17,788→16,689. Trial0008 remains20,947 on the unchanged source.
Thus chunk size alone does not explain these observations. Worker/cross-job
cache accounting remains open; do not infer source neutrality or a CPU delta
from matching outcomes. Evidence: `logs/mana-proto-a/chunks681/`, ownexit0.

## 112. Four additional fresh-sample slower witnesses recover at actuald8/b0

Completed paired groups in the still-running651 pool exposed four further
slower games. Recovery678 runs their eight exact normal replays and four
prototype full-game depth8/budget0 continuations in one12-job frozeni91PGO
pool, with original scratch cards explicitly pinned. Engine/driver ownexit0;
all normal outcomes/digests/work match651. Actual d8/b0 CLI banners are verified,
with zero FD, board or enabler mismatches.

| fresh standard target | original normal | prototype normal | prototype actuald8/b0 |
|---|---:|---:|---:|
| Alchemist1199101, holdingON |5|6|5|
| Alchemist1199728, holdingON |4|5|4|
| Alchemist1199914, holdingON |4|5|4|
| Jumbo1199785 |3|4|3|

Every deep play digest matches the corresponding original normal win. Alchemist
1199101 has a different final fingerprint at the same winning turn, retained in
the evidence; the other three final fingerprints match too. These checks prove
recovery for the four selected witnesses, not full651 convergence, original-d8
omissions, finite-budget repair or a whole-deck quality verdict. All four finite
losses remain counted. Evidence: `logs/mana-proto-a/followup673-679/`.


## 113. Staged Grove data preserves all affected-deck outcomes

Check670 and its reference-dependent analysis finish with ownexits0, all200
jobs/2,000games present. Against exact original-data651 chunks, all win turns,
play digests and final fingerprints match. Work changes in41games per payer,
with total3,706,983→3,704,532 per payer (-2,451). All82 changed work records
remain explicit; this is not a cross-pool CPU estimate or a claim that every
work difference has been isolated from verification settings.

The two FD observations, both1060984 (realizedT6/predictedT5), exactly match
the original-data controls in both payers. Board and enabler mismatches are
zero. The initial failed preflight and all raw results are preserved and
byte-verified in `logs/mana-proto-a/grove670/`.

Actual Grove data remains unchanged until whole651 and its frozen-input
analysis finish. The next step is the verified C-after-R/G correction,
fresh focused green and full no-skip unit suite. Neither this staged check
nor its20-game oracle predecessor claims adoption, defaults/GT changes or
whole-prototype convergence.


## 114. Remaining Merfolk and Mirrorwing oracle clusters evaluated before adding machinery

Native replay683 runs both payers on Merfolk30005001/gi5001 and
Mirrorwing30024006/gi24006 under frozeni91PGO, original card data and the
census's baseline performance settings. Engine/driver/analysis ownexits0;
no FD, board or enabler mismatch. Both Merfolk games winT5 with matching
play digests; both Mirrorwing games winT4 with matching digests.

The traces match all printed root permanent IDs/taps/attachments, hand names
and own life in the retained reports. The Merfolk reports occupy two roots:
fourT4 reports already bounded belowT5 by report106's ready-damage/library
argument, and48T5 reports where the original already wins that turn.
Mirrorwing's six reports share aT4 root where the original already winsT4.
None of these exact alternatives can beat the retained earliest win.

The Mirrorwing reports differ in which land Gruul Turf's continuation returns
(Forest versus Rootbound Crag), a checker/continuation-identity lead, not an
established missing payment. The six reports are retained; the finding does
not waive legal Karoo choices, remove an explicit human payment or declare
its independent checker complete.

The109 ORACLE-GAP reports per payer in the historical66-deck audit597 sample
now have scoped evaluated dispositions:

| cluster | retained reports/arm | evaluated disposition |
|---|---:|---|
| Anti-Lifegain/Grove |8|Real missingC data mode; staged oracle/2,000-game validation passes; actual data fix waits for651analysis.|
| Beasts |43|38were silently dropped companion fees; reporting corrected. The actualT5 fee/pump witnesses cannot improve nativeT5; independent pump checker remains open.|
| Merfolk Turns |52|FourT4 alternatives cannot win beforeT5;48T5 alternatives already have a nativeT5 win.|
| Mirrorwing |6|ExactT4 root already has nativeT4 win; bounce-choice checker lead remains open.|

This is a review of that retained sample, not a new census, legal-payment
agreement, clean-deck count, mana-clean ledger update or proof about every
state of these cards. Heavy/capped populations and useful counterexamples
on other boards remain open. It gives no reason to add expensive machinery
solely to clear these sampled counters. Evidence:
`logs/mana-proto-a/useful683/`, plus reports106/108/110–113.


## 115. Audit the canonical playable-exile hand and report skipped checks explicitly

Goblins30145005 exposed an observer input mismatch. AuditDecision runs before
TakeTurn merges playable exile cards into the searched hand. Its old report
printed4 cards; the native viewer snapshot already exposed11. Normalization
uses the executor’s canonical MergeStagedIntoHand on an isolated copy, with
logging and observers suppressed. It does not change the native state, payment,
menu or search. The stage diagnostic verifies7 held cards and hand4→11.

Explicit build688/i94 passes4,849 unit cases/3,858,133assertions with the
then-intentional Grove skip. Normal690 preserves all680 native control
outcomes/digests/work; its two known Fluctuator FD observations are unchanged.
Initial687 failed before editing and built unchanged source; that no-op is
retained and is not fix evidence. Initial689 reached the3GB RSS guard and
exited137 before a completed game. Retry691 uses a64MB physical plan cache,
finishes both nativeT3 wins and keeps exact outcomes/digests/work versus686.

The normalized audit sees835plans per payer instead of207. It reports348
PHANTOM and142 DROP-COVERED observations per payer, with no selected gap.
However, only400 mana-gate candidates were checked per arm and1,246 were
skipped by GATE_MAX. That is incomplete evidence, even though the old class
summary said CAPPED0. The subsequent print-only correction emits CAPPED for
both configured menu truncation and gate-check exhaustion, without changing
limits or search. Fresh697 reports1,246 skipped checks and CAPPED1 per payer,
retaining exact native wins/digests/work. Fresh explicit build694 and full696
pass4,850cases/3,858,151assertions,0skips; the Grove data correction is included
and separately evidenced in grove696.

This repairs the audit’s input and truthfulness. It does not establish a clean
Goblins deck, waive the five historical ENUM reports, or justify adding their
chains. The native already winsT3 from the exact canonical merged root, so
those exact additions cannot improve its goldfish win turn. Other boards and
the skipped corrected-audit candidates remain open. Archive
`logs/mana-proto-a/staged688-697/` verifies380 members, including failed attempts,
all raw classes, original cards pinned, source hashes and patches.


The separate MAX_PLANS=10 probe700 finishes both games with exact native
wins/digests/work versus691. It emits two menu-truncation and two gate-limit
CAPPED observations. Archive `logs/mana-proto-a/capped700/` byte-verifies11
members. A small printed menu limit does not imply the independent gate audit
completed; both active limits are reported.

## 116. Full177,000-game PGO comparison: quality bar still fails

Whole651 and its analyzer are COMPLETE, engine/analysis ownexit0:17,700
matched ten-game jobs/177,000games in87groups, frozeni91PGO source98179ab7a,
source treefb18ab50ddd361b49c4938f94a7524a75787c9e6. All71,000 reused original
outcomes/digests match their historical controls.26 work-only differences
remain explicit; matching play does not establish work identity. The16worker/
28GB exception follows measured32worker RSS failures, not an arbitrary CPU cap.

With the funded Hollow policy held equal, the69 reused standard deck means
are8better/58tied/3worse. There are43 earlier and6 later individual wins,0new
or lost wins. All69 means are retained in `logs/mana-proto-a/whole651/main69-table.md`.
The changed fixed-policy means are:

| deck | original | A | earlier | later |
|---|---:|---:|---:|---:|
| Alchemist |4.841|4.835|9|3|
| Beasts |4.996|4.995|1|0|
| Bruna |4.777|4.775|2|0|
| Dragonstorm |4.299|4.298|1|0|
| Displacer Flicker |4.019|4.017|2|0|
| Elves |4.219|4.194|25|0|
| Gods |5.541|5.542|0|1|
| Maze’s End |5.336|5.337|0|1|
| Merfolk Turns |5.480|5.478|1|0|
| Treasure Hunt |4.004|4.002|2|0|
| Cyclone |4.737|4.738|0|1|

The combined payer+Hollow-policy result is9better/57tied/3worse. Fluctuator’s
12 earlier reused wins,9 earlier fresh standard wins and10 earlier fresh2HG
wins are fully reproduced by the original payer with that policy. Payer-only
Fluctuator outcomes/digests/finalFP are exact in all three cohorts. Do not
attribute those gains to the new payment solver.

Balanced same-pool CPU for fixed-policy main69 is1.105 (+10.5%), units1.001.
The wall script’s6,900 “pairs” are equal ten-game chunks (69,000 paired actual
games), with3,451 base-first and3,449 trial-first. Its printed6,370/7,038CPUms
are per chunk: approximately637/704ms per actual game. Relative ratios are
valid. Earlier +12.8% is a separate source/run, not a controlled compiler or
optimization effect estimate. Every group’s same-pool timing view is archived.

Fresh1,000/arm cohorts retain their own settings, including actual30life/
2heads: AA standard4.865→4.863 and2HG4.907→4.905, each5earlier/3later;
EDF standard4.032→4.034 (2earlier/2later),2HG4.038→4.041 (1earlier/2later);
Jumbo standard4.058→4.059 (1later),2HG4.072tie. Gods, Landfall, Maze and
Cyclone tie in both fresh formats. No fresh loss is cancelled against another
deck. All later witnesses are explicit in the archive’s all-later.json.

There are52 forecast/execution divergence observations, all retained. The
fresh EDF normal losses include two severe predictedT4/realizedT7 cases and
two predictedT6/realizedT7 cases, split across standard/2HG. These require
execution/continuation investigation; d8 recovery alone does not clear them.
No no-FD/clean-population claim is made.

Verdict: continue the private prototype; adoption FAILS because three main
deck means worsen and individual quality/FD findings remain unresolved.
Support useful original-d8 omissions already demonstrated elsewhere, but do
not buy extra machinery merely to erase a sampled counter. Whole651 archive
byte-verifies35,595 members and preserves all raw results, analysis, input
receipts, source/binary hashes and derived views. No defaults, GT or ledger change.


## 117. Remaining selected d8 replays: eight recover, Maze remains open

Recovery695 finishes27jobs/27games on frozeni91PGO with original cards pinned:
18 exact normal controls and9 full-game actualdepth8/budget0 prototype games.
The actual CLI settings are verified. All normal wins/digests/work match651;
no board/enabler mismatches occur. Eight targets recover or beat the original
normal win, with their actual format/holding settings preserved:

| target | original normal | A normal | A actuald8/b0 |
|---|---:|---:|---:|
| AA1060994, holdingOFF |5|6|5|
| Maze1060884 |6|7|7|
| AA1199101, actual2HG |5|6|5|
| AA1199728, actual2HG |4|5|4|
| AA1199914, actual2HG |4|5|4|
| EDF1199239, standard |4|7|4|
| EDF1199992, standard |6|7|5|
| EDF1199239, actual2HG |4|7|4|
| EDF1199992, actual2HG |6|7|5|

AA1199101 recovers the original play digest but has a different finalFP;
1199992 EDF beats the original normal win rather than matching its digest.
All raw fingerprints are retained. The four normal EDF FD observations exactly
match651 (including both severe239cases); none is emitted for the9deep games.
Recovery does not fix those normal executions or clear their reports.

Maze isolation699 adds seven exact actuald8/b0 probes. Originald8 also winsT7
with the same digest/work as A. All three CPU optimizations off, each one off,
and native-tailOFF still chooseT7 (tailOFF alone changes work). Both engines
commit aT1 forecast whoseT6 land is duplicate Manor Gate; the original normal
line instead plays Simic Guildgate then Cliffgate and winsT6. This is a real
retained useful earlier line and a depth-dependent search-quality finding;
it is not yet a demonstrated payment-model refusal. Do not waive the failed
recovery requirement or “fix” it with speculative cache salts.

Evidence `logs/mana-proto-a/recovery695-699/` verifies114members. Initial695
launch126 used a non-executable lane-script path and failed before an engine;
corrected bash launch is the measured run. No adoption or aggregate claim.

## 118. Additional Elves and Mirrorwing witnesses have explicit objective bounds

Native684/685 verifies12 root/class/arm groups across eight correctly selected
native games. The initial684Elvesg0 pair is a different game, retained and
excluded; corrected685 uses exact30000001/gi1. Goblins hand provenance is
checked against both the old4-card prefix and canonical11-card691diagnostic;
its six physical permanents/taps/attachments match. No FD/cache mismatch.

At Elves30000001T3, two Forests plus Priest’s initial two-mana yield provide
net at most4: every additional Elf costs at least1 and raises one Priest tap
by at most1. Shepherd and Clancaller’s six-mana activations cannot be funded.
Warcaller’s1+2K bill therefore permits at mostK=1. Even generously granting all
three other lords, WarcallerK1 and keeping both ready1/1s for combat gives at
most10damage against20life. No accessible haste/draw/untap removes that bound.
The retainedT4 win is earliest for these exactT3orders; its threeT4 creature
resource reports are already on that winning turn.

At Mirrorwing30024003T3, the only own permanent is Gruul Turf. The hand can
add Forest for3total mana. The exact Gold Rush/Anger/Fists words have net
cost at least2, leaving at most1; Heroism, the deck’s haste-producing token
spell, costs3. The possible1mana Elf is summoning sick. Those exact words
cannot winT3; ordinary native winsT4. The30024004T4 order witness is already
on its retainedT4winning turn. Cantrips may legally target the opponent under
the actual engine; no obsolete card annotation is used as an illegality claim.

Goblins’s exact mergedT3root already has its nativeT3win. Its old five reports
therefore cannot improve that turn, but the corrected oracle is capped; this
is no claim that every corrected-audit alternative was checked. These are
scoped objective evaluations, with no new provider prune or legal waiver.
Evidence `logs/mana-proto-a/useful684-685/` verifies42members.

## 119. Long historical EDF unlimited replay completes on its original source

EDF565 retains full two-job/two-game completion, both .wins/.units files,
final game records and traces. Its original waiter’s engine-own-exit receipt
was not retained; the archived result says unknown, without inferring exit0.
Launch output verifies FD enabled and actuald8/b0, holdOFF andON, seed1040818.
Both winT7 with finalFP17585995970440440117 and equal per-game play digests.
No FD observation is emitted. Units251,309,919/251,309,917; wall30,583,059/
30,609,654ms and CPU28,481,958/28,490,582ms (about8.5h wall each).

This is frozen oldi79PGO, src5936c66c0ddf730b11edd2a910ecb000d9b617eb,
SHA256b59ae3fa4f1e277f97563c18fe042b59d45e7ec5a6a8fdda147b5f8d0db784a4.
It recovers the historical normalT7 versus A T8 target. It is neither a
current-source recovery nor a CPU comparison. The9raw members are byte-verified
in `logs/mana-proto-a/edf565/`; no repetition solely to manufacture an exit receipt.


## 120. Fresh EDF severe loss isolates a host-sensitive execution disagreement

Trace704 retains four exact normal control games, original/A on standard
1199239 and1199992, with the existing FD, EDF-turn and executor-tap diagnostics.
All wins/digests/work match695; engine ownexit0. At239, original’sT3 line casts
Cloud and Displacer, then winsT4. A adds Eladamri’s Call toT3, tutors Cloud and
shuffles; the returned forecast still claimsT4, but even its print-only direct
replay has noT4kill and native execution reachesT7. The actual early Call
must not be excluded before this scoring/recording disagreement is understood.

Host-isolation706 runs both finite trial targets with BP_NODE on/off in one
four-game pool, engine ownexit0. Base controls remain exact. NodeOFF restores
239 toT4 with the original normal play digest, and removes its severe FD.
992 staysT7 with a different digest and its same one-turn FD. Thus the two
losses are not one proven mechanism, and disabling the host globally is not
an established repair. No board/enabler mismatch occurs.

Initial705 put the process-global NO_BP_PREFIX_CACHE flag in per-job flags;
the parser rejects it before a game. Its ownexit1 and failed artifacts remain
retained. Corrected706 uses only the supported BP_NODE job lever. Evidence
`logs/mana-proto-a/edf704-706/` retains all attempts and native traces.

Source inspection identifies a testable lead: capturable applies suppress
AddedPlanPaymentScript when a plan could host a breakpoint, while complete
replays can repair its payment. An ordinary prefix that drops Call can then
score a different hand/library than the returned complete certificate applies.
This is a hypothesis until a reduced captured/complete-state test demonstrates
it. A fix must keep the same payment/continuation in both paths and measure
cost; it must not simply remove the extra Call line. Canonical PGO703 is still
building the preceding clean source, so no C++ edit is made during that build.


## 121. Exact main-sample Alchemist holdOFF recoveries verified

Recovery710 finishes6jobs/6games, engine ownexit0, frozeni91PGO with original
cards pinned. Four normal controls are exact651 in wins/digests/work. With
holdingOFF exactly preserved, prototype actuald8/b0 restores1060761T3 and
1060958T5, including original normal play digest and finalFP. These are the
main-sample configurations; earlier661’s holdingON checks did not prove them.
Actual CLI depth/budget banners are verified, FD/cache mismatches zero.
No finite loss is removed from the means. Evidence `logs/mana-proto-a/recovery710/`.

## 122. PGO compiler parity preserves the corrected Grove source

Canonical PGO703 completes with its own exit0 after whole-suite training
(360jobs/9,526games). Source tree a06a7cfdf15aed33b86ff0ca639757ed352ef6e9,
frozen i96PGO SHA25695e157349a2c4db0addbfcc676cd5a09ae7a14f28e81bce1748891cb341aa44b.
Parity712 compares 680 controls on Release and PGO: all1,360 games retain exact
wins, digests, work and final fingerprints. Both stages retain the same two
known Fluctuator FD observations. No quality or CPU gain is inferred from
compiler parity. Archive pgo703-712 verifies670members.

## 123. Captured prefixes now retain the payment context used by complete execution

The native EDF1199239 regression uses the actual deck, profile and exhaustive,
eval and value sidecars, original/A in the same thread at d5/b20. Red729
(originalT4/A T7, ownexit1) reproduces the real loss; earlier reduced fixtures
that did not reproduce it remain explicitly unsuccessful. Diagnostic718-723
retains actual returned plan pins and source traces. The scoring path excluded
capturable plans from certificate repair, although complete execution repaired
them. This could score a prefix that dropped Call while returning a line
whose complete execution actually cast Call and shuffled the library.

Build731 removes that exclusion. Both deferred snapshot sites retain the
remaining SAFE script and its abandoned state; resume reinstalls it while
respecting an existing declarative hook on the same board. An exhausted SAFE
hook remains present because it suppresses recursive certificate selection.
No new flags, limits, menus or strategic branches are introduced. This is a
payment-execution correctness fix, not an exclusion of the extra tutor line.

Fresh focused732 is green, ownexit0, no FD. Full735 passes4,851cases and
3,858,156assertions,0skipped. Native733 completes eight actual-format games:
1199239 returnsT4 in standard and2HG with the original play digest, removing
its severe FD; both original controls retain exact695wins/work. The separate
1199992 case remainsT7 versusoriginalT6 with its one-turn FD in both formats.
Normal734 preserves every win/digest/finalFP across680 controls. Four A jobs
change only work; all original work remains exact. The two known Fluctuator
FD observations remain, board/enabler mismatch counts are zero. No wall/CPU
ratio between different compiler sources is claimed. Archive payment731-735
verifies370members. Adoption still fails; remaining losses are not waived.

Rework accounting: this revisits the shared certificate integration guarded
in §30.7; it is integration rework, not a new payment mechanic. The historical
0% mechanic-rework headline must not be extended to this correction. The
680-game control supplies its actual cross-deck result rather than assuming
that a localized change cannot disturb another caller.

## 124. The second EDF flag conflates a shallow estimate with a deeper probe

Native737/738 retains exact695 old/A outcomes and work at1199992, ownexit0.
Print-only FIT and pass traces explain the apparently missing future phase:
A's constant probe completes depth2 with no win, then FIT actually searches
depth1 and estimatesT6. The return reports depth2. AIEngine therefore labels
the shallow T6 estimate verified even though its line contains onlyT5. The
original probe really finds an in-windowT6 line and records both turns.

This narrows the prior execution-disagreement diagnosis. The A T7 versusoldT6
quality loss is real; this particular flag is not yet evidence that a verified
T6 continuation was lost in execution. The FIT horizon needs to report the
actual pass that produced its returned line, including a capped pass or an
anytime partial. Native-boundary regression741 is built against unchanged production source
before that fix. Its later red/green results are recorded in §125.

Nine existing-lever isolations740 complete with engineown0: idealOFF, certOFF,
allthreeCPUoptsOFF, eachCPUoptOFF and nodeOFF stillT7. Full-tail generation
restoresT5. This is a mechanism lead, not a general forecast-policy recommendation
or a population result; Gods/Cyclone's broader §99 results still apply.
No extra ordering, strategic prune or default is added. Evidence edf737-740
retains54verifiedmembers.

## 125. Correct proof horizons retain useful-line and quality distinctions

Red741 explicitly builds the native1199992 boundary test against unchanged
production source: ownbuild0/test1,7of9assertions pass. The failures are exactly
reporteddepth2 versusactualFIT1 and T6 falsely falling inside that horizon.
Correction743 tracks the actual pass depth for a complete, capped, retried or
kept anytime line, including a climbing pass. The existing deferred second
pass may still replace it, carrying that pass's own depth. No payment logic,
menu, policy default, strategic branch or budget is added. This is shared
proof/commitment accounting; it can affect which existing line is returned.

Initial744 fails an overconstrained test precondition insisting the return
stayT6: correctly unverified FIT now permits the existing deferred pass to
returnT7 atdepth2. Final747 retains the original failing horizon check and
checks the actual returned line in either case; all9assertions pass. Full748
passes4,852cases/3,858,165assertions,0skips,own0. Both failed attempts remain
archived rather than relabelled green.

Native745 finishes eightgames with original695 wins/work exact. Both239
formats stayT4/exactoriginaldigest. Both992 A games remainT7 versusoldT6,
with changed play/work but no FD. Normal746/analysis750 finishes680controls:
every outcome/digest/finalFP matches734; only the original/A Fluctuator
1060075 work changes16,969→17,725. Its two prior FD observations disappear.
Zero board/enabler mismatches. Initial746 compared summaries with734 but
rawfiles with712; repaired750 compares all data with734, retaining the
initial script/metadata and rerunning no games. No broad CPU claim follows.

Actuald8/b0 replay749 independently finds1199992T5 with both original and A
in standard and2HG, ownengine0/noFD. CLI banners explicitly verifydepth8/
budget0. Thus the740full-tailT5 example is useful, and the original already
recovers it with unlimited depth8. It is not evidence of an original payment
coverage miss or justification by itself for notable new search costs. The
finite A loss stays open; this finding does not exclude its usefulT5line.
Evidence horizon741-750 verifies401members; exact source and frozen binary
hashes are retained. No adoption, GT or mana-clean ledger change.

## 126. Maze884 isolates two existing search defects, not a refused payment

Current-source754 retains the original/A actuald8/b0 T7 failure. Existing
first-exitOFF restoresT6 with the original normal digest, using34,588units
versus205,199; this is a single mechanism experiment, not a CPU population.
Its finite A T6 initially looked like a source recovery. Serial755 source
controls correct that interpretation: exact unmodified jobs remainoldT6/A T7
on i91, i98 and i99.758 reproduces the finite difference by worker history,
with or without an explicit first-exit=true override. No source-fix recovery
is attributed to that default-equivalent override.

755originald8 with existing verification reports5MATERIAL inwin falseNOWINs:
storedT6depth1 says no win; freshT6depth2 findsT6, propagating throughT5–2.
Game-line verification reports0disagreements. Both cachesOFF also restoresT6.
Print-only756/759 retains the exact stored/query hand, battlefield and library
orders: those printed zones agree. The native originald8 regression756 fails
CHECK7<=6, ownbuild0/test1, establishing a useful original-unlimited miss.
No cache disable, key salt or line exclusion is introduced.

Source inspection finds a last-ply boundary fold that suppresses Manabond/
Burgeoning choices when the next leaf is constant. Those events occur in the
current round and can trigger Maze's End's off-main win; deeper search still
fans them. This is a testable explanation for depth-dependent false proofs,
not yet a validated repair. Evidence maze754-75567members and the subsequent
aspiration756-764 archive retain every attempt. Priorf8f9Windows completes
SUCCESS with ownwatch0/view0; latest5106Windows remains independently watched.

## 127. Previous-decision aspiration now belongs to one game

760 runs two identical finite A games on one fresh worker: firstT6/26,646units,
secondT7/28,690units.758's two-worker case givesT6 for both original/A instead.
The repeated-native-worker unit761 reproduces both differing win and work
counts, ownbuild0/test1 (3of5assertions pass). The aspiration seed/win/turn
were function-local thread_locals and were not cleared by game start. A seed
match could therefore reuse an earlier game's bound. WarmT1's pass trace
contains an extra failed bound atT6; coldT1's trace does not.

762 moves those three values into the existing game-owned lifecycle reset
and the existing observer stash/swap. The observer fingerprint also covers
them. Within-game aspiration stays enabled; no menu, branch, budget or policy
default changes. Focused762 is green, all5assertions. Four serial native764
games (old→A and A→A) now allT6 with the same digest and26,646units.
NoFD. This is a lifecycle correctness fix rather than a strategic prune.

760's attempted _xab control changed the value_profile file but not the
actual deck key printed by P16. Its unchanged6/7 result is therefore not a
measurement of aspirationOFF and does not refute the red/green fix. The raw
attempt remains archived. Aspiration756-764 verifies88members, including
all source/build/test receipts and explicit unresolved d8 red756.
Full no-skip validation remains owed after the separate boundary correction;
do not push the unresolved red756 regression as a validated batch.

## 128. Current-round crossing choices cannot be folded into a constant future leaf

CrossingLandUncoveredPending reused EchoEdgeFoldHere: a last-ply constant
next-turn leaf suppressed Manabond/Burgeoning choices. Those choices occur
before the next turn, and their land puts can enable Maze's End's current-round
off-main activation. Thus a depth1 node omitted a useful win that depth2
searched; its depth-free no-win cache entry was false. Stored/query diagnostic
zones759 agree, so adding a speculative state-key salt would not repair the
identified window mismatch.

Correction766 removes that edge fold from the existing crossing-land axis
and its census exemption. Human/playout scopes and provider menus stay the
same; caches and horizon exits remain enabled. This restores strategic
which-land branches on the last searched turn. Their necessity is measured:
the useful T6win is missed by original actuald8/b0, not merely a legal line
with no demonstrated benefit. No new cast ordering or payment search is added.

Exact red756 now passes all3assertions. Standalone causality772 on aspiration-
fixedi101 still givesT7/205,199units for both old/A actuald8/b0. With crossing
repairi102,767 givesT6 and the original normal digest in both arms,8,875units.
Both ordinary and verifier runs agree. This work reduction is for the one
witness, not a population CPU claim. The earlier win preempts the previously
visited bad subtree: inwin verifier has0hits to recheck/0MATERIAL, so this is
not a general cache-clean census. Crossing unpinned searched-frame/overflow
counts are0; no FD, board or enabler mismatch occurs.

Full769 passes4,854cases/3,858,173assertions,0skipped,own0. All680control
wins/digests/work/finalFP in768 match i99/746 exactly; no FD/board/enabler
mismatch. These gates also validate lifecycle762 alongside the boundary fix.
Evidence crossing766-772 verifies374members, including separate-control772.
The two red regressions were retained and resolved, not skipped or published
as a green intermediate. No adoption/default/GT/ledger change.

This corrects shared search lifecycle and boundary coverage, not A's resource
equations; count it as existing-engine rework. Historical651's quality/CPU
figures remain source-specific. Rebuild canonicalPGO and measure corrected
source before a new readiness or cost claim. The adjacent end-step/morph
fold consumers are listed separately for evaluation in
constant-leaf-boundary-fold-review.md; no universal fold verdict is inferred.


## 129. Evaluate current-round end-step choices before folding them

The adjacent-fold review produced supported-card comparisons, rather than
assuming that every extra line was useful or redundant. These are constructed
legal states, not population-frequency measurements.

Grace775 has Abiding Grace and Sanguine Bond on the battlefield, Kami of False
Hope in the graveyard, and the opponent at one life. Returning Kami is the
retained default; gaining one life wins immediately. The original crossing
recognises the loss but advances the counter from turn 3 to turn 4. Using the
shared OpponentHasLost predicate before advancing fixes that timing. The
actual depth-8 unlimited search then finds turn 3 in both main-phase modes.
Direct and delayed-cast Grace also pass with that timing-only source; even
the direct depth-1 test passes through the existing main-plan Grace pins.
Those results do **not** demonstrate a default-source Grace-fold depth-8 miss.

The boundary still needs to handle Grace entering through Replenish: the
main-plan fan counts Graces already out or explicitly cast, and does not count
Replenish's returned enchantments. The correction separates current-round
Grace from next-upkeep Emeria, keeping Emeria's future-leaf fold. The Replenish
fixture actually executes in788. It was declared in786 but hidden after an
early-return subcase;786's green run is not Replenish evidence. An additional
isolation control790 disables the existing main-plan Grace axis on timing-only
source and exposes the uncovered boundary path, including a delayed-cast
actual8 miss. This explicit axis-off diagnostic is not a default-source or
population claim.

Soulstoke780 uses Awakening, two tapped basic lands, Incandescent Soulstoke,
and Maelstrom Wanderer plus Sunspine Lynx in hand. The opponent controls ten
nonbasic lands. A main-phase put cannot pay; Awakening untaps the lands at the
opponent's upkeep. The default Wanderer put adds a body without its cast-only
cascade. The alternate Lynx put is lethal on entry. Timing-only source still
reports turn 4 at actual depth 8/unlimited in both main modes, although the
explicit legal crossing wins on turn 3. This useful miss supports restoring
the existing current-round FaceUp/put menu at a constant future leaf and
removing its census edge exemption.

Intermediate782 recovers that win. Full784 and all680 controls783 pass, with
exact control play/work/final fingerprints. However, focused census786 still
reports two unpinned searched crossings. GDB787 traces an actual FSLineTail
crossing: combat can tap Soulstoke, making the pre-crossing candidate test
false even though Awakening will untap it. The stricter788 state gives the
opponent twelve life, so the attack's two damage and Lynx's ten are both
necessary; holding Soulstoke cannot substitute. Intermediate source again
misses turn 3 at actual8 in both modes. The corrected pre-check anticipates
the existing upkeep untap for an otherwise eligible tapped source. The
crossing then learns the actual menu after resolution. It does not copy the
whole state, change a payment/order policy, or introduce a new menu.

Fixture mistakes are retained:778 fails compilation for a missing include;
779 crashes on an absent Thunderblust definition before meaningful engine
checks. Corrected780 uses the supported Wanderer and guards the hand lookups.
The red fixtures, intermediate greens and nonzero census remain explicit.
Final i105/789 passes all 122 focused assertions, including the stricter
attack-then-untap win and Replenish. Its searched-frame, real-end-step and
unfanned census counts are zero. Full792 passes 4,856 cases / 3,858,295
assertions with zero skips, own exit0. All680 controls791 preserve every
win/digest/work/final fingerprint against validated i104, with no FD, board or
enabler mismatch. Native Maze793 retains T6 / original digest / 8,875 units
for original and A at actual8, with and without verification. As in128,
there are zero inwin hits to recheck; this is not a general cache-clean claim.
The Grace-axis-off control790 changes from failure on timing-only source to
success on i105. Archive endstep775-793 verifies all771 members, including
exact red788 and final789 test inputs and the failed/intermediate attempts.

This restores existing strategic choices on the last searched turn; it adds
no cast ordering or provider menu. The useful default-source Soulstoke8
misses justify that coverage, rather than counting every legal line as a
benefit. Population CPU and quality still require a new frozen PGO run;
exact control work counts are not a claim of zero CPU cost. No adoption,
default, ground-truth or mana-clean ledger change.


## 130. Current-source PGO and useful-line controls

Canonical PGO796 completes all360 training jobs /9,526 games with own exit0
on published1b05d4c21, source tree20e72b128f62a0ed40a05cf092beed9f1229f502.
Frozen i106 SHA256 is0cedd23746154d83c40034ccb708c0ebb4837ef4f1d6a5d4b53e78df788d5bf3.
Compiler parity797 passes1,360 games with exact wins/digests/work/final
fingerprints. Native799 additionally matches14 jobs per compiler, deliberately
on one reused worker: finite EDF239/992 in standard/2HG, native Maze8 and EDF9928.
All engine/driver exits are0; no FD, board or enabler mismatch. The allocator
warning in the PGO log is the same PutBackPickAt warning retained in703, not a
new failure. Training is profiling, not a legality tier.

Coverage800 rechecks report80's useful witnesses on that corrected source and
current A flags, all actualdepth8/budget0 from the CLI banners:

| Deck / game | Original | A |
|---|---:|---:|
| Elves1060003 | 4 | 3 |
| Alchemist1060196 | 5 | 4 |
| EDF1060774 | 4 | 3 |
| Merfolk1060546 | 6 | 5 |

The Alchemist and EDF same-policy holding controls preserve these differences.
All12 games finish, no FD/board/enabler mismatch. These are selected coverage
examples, not population means or a CPU saving claim. Evidence pgo796-800
verifies778 members, including source, compiler controls and complete traces.

Matched whole798 has started177,000 games /87 groups on this binary, preserving
the exact whole651 manifest, paired policies and balanced ten-game arm order.
All cohorts reuse the earlier seeds; fresh_* names are historical labels,
not new held-out evidence. Fresh nproc32 is recorded; the measured16-worker
memory exception retains the earlier32-worker RSS failures and successful16-
worker pool. Per-deck quality, every later/lost/FD result and canonical
ab_wall CPU analysis remain pending. No adoption/default/GT/ledger/tier run.

A separate source review checks mana-only payoff taps before assuming a new
search site is needed. Grove's no-spell sweep already exists, but red802
finds a useful 2HG effect-scaling miss: manual coloured tap winsT3; sweep
leaves one life; actual8 search reportsT4. Its one-head control passes. The
correction and input reachability are recorded in
grove-sweep-opponent-scaling.md and scope803. Engine source and whole798's
frozen binary remain unchanged; that defect is not resolved yet.


## 131. Evaluate utility before exclusion; partial regret review

The user's expected exclusion is not a utility verdict. Replay806 evaluates
Gods1060172's early Magus rather than classifying its no-win handback as wasteful.
Declining its optionalT3upkeep activation, then handing back at actual8/0, winsT6.
The existing MAGUS_UPKEEP=0 diagnostic restores searched main activation and
winsT5 from the same forced early-Magus prefix with the original payer. Default
handoffs with both payers had stoppedT2. This is provider-policy sensitivity;
not proof that the body is useless, that a new payment caused the finite fork,
or that a blanket policy change is beneficial. Detailed limits and exact CSVs
are in gods-early-magus-continuation-review.md. No policy adoption.

Native finite805 exactly reproduces the complete live798 Gods pair (oldT6/A7),
including digests and work; actual8 recovery804 gives bothT5, same play digest
and83,547units. Partial809 inspects only completed paired chunks while the
population is running. Two further slower pairs, Cyclone1060419(old4/A5) and
Jumbo1199785(old3/A4), recover the old turn at actual8 in810. Their old/A play
digests match within each case; work differs slightly. NoFD/board/enabler
mismatch. This is a selected backstop review, not completed means or a waiver
of the per-deck quality criterion. Every later/lost/FD remains owed at completion.

Grove807 separately builds the scaling correction and fixture isolation in the
small lane while whole798 keeps its immutable i106. Its results remain pending.


## 132. The authored Staff frontier is Canyon reactive dig

Before adding internal-payment machinery, GDB815 traces life535's extra1
payment to the DigContDemandScope around sacrifice_draw_cost in the reactive
land-dig tail. The board in that preserved input is three Canyons and Mountain,
not a Mystic. Current i106 counterfactual817 reproduces ScriptShort with either
Staff or same-cost Grafted Wargear on the Canyon board; Staff with Cities of
Brass passes. All three actual engine exits0 and cast validations accept,
with ownlife1/opponent20. The one-mana request is Canyon's draw cost, not an
omitted Staff self-untap. The remaining Canyon cannot both tap for its sacrifice
cost and supply that1; this attempted tail payment is unpayable.

No useful offensive win route exists in this exact Staff/Mountain-only state.
This report does not justify developing compound Staff machinery. It also does
not close genuine paid dig continuations or compound Staff in other states.
The strict report remains raw; no oracle waiver or prefix-as-whole certificate
is introduced. Detailed source, objective bound and limits are in
mana-reactive-dig-certificate-frontier.md.

Attempt816's third fixture uses absent Mana Confluence and fails, driver1;
its engine exit was not retained. Those outputs remain explicit and supply no
control result. Corrected817 uses supported City. GDB815 finishes normally,
debugger own0. Archive frontier815-817 preserves exact inputs, raw GDB and
counterfactual outputs, including the failed control. This evaluation corrects
a prior attribution; it adds no source or strategic branch.


## 133. Zero paid admissions is not a branch attribution

Current native805 Gods1060172 A reports1872gate asks, all prefilter refusals,
zero successful admissions and zero certificate payments. The finite loss is
not thereby explained as an added playable branch; widening/index/cache
contexts still need separate attribution. FD_TRACE819 preserves both exact
win turns/digests against805 and the live pair. Old work remains95897; Awork
becomes146427 versus146481, a54unit difference. The checker exits1 on that
mismatch, engine exits0. Analysis820 records observer perturbation without
replay; it does not call819 work-identical. BothT2 traces initially forecastT6
through Loot, then differ in the shallow returned forecast and committed plan.
Neither is an actual8 miss (804bothT5).

The existing native-policy cache-key placement follow-up remains a bounded
experiment to try after807/813. No source change implements it yet, and these
traces do not prove a cache cause. Archive trace819-820 preserves the original
failed check and repaired analysis, plus the last published1b05 Windows green
(watch own0) and fresh reference808 own0/145trees safe. No adoption or new site.


## 134. Shipped-depth unlimited and forecast control retain their limits

Scope822 rechecks current Gods1060172 at actual depth6/budget0: original/A
bothT5, digest e4bb269dc8446c67,83,547units, matching804's actual8 result.
Existing full-tail finite policy givesT6 with the original play digest, but
95,174units versus original95,897. Its323positive consider answers mean this
is not a pure cache-domain control. Do not infer identical menus or a cache
cause merely from its recovered turn. All three games/driver finish own0,
with zeroFD/board/enabler mismatch. Evidence archive scope822 verifies14members.
The common key placement proposal remains an untested follow-up; the second
NativeManaTailActive bit is a diagnostic context field, not another production
key. No provider policy or strategic site is added.


Completed named-deck outcome blocks within still-running798 now confirm the
finite quality targets: Gods1000pairs5.541old versus5.542A, only0172later;
Cyclone1000pairs4.737old versus4.738A, only0419later. Neither has an earlier
win in its block. partial826 preserves the scoped read; it is not completed
whole-population/CPU/FD analysis. The Maze block has not produced outcomes
yet in this run, so no current Maze mean follows. These two +0.001 deficits
still fail the per-deck quality criterion despite unlimited recovery.


## 135. Grove sweep scaling recovers the original useful2HG miss

Validated i107 multiplies the existing sweep's gift by opposing heads, matching
the ordinary coloured tap and preserving the existing source argument. Red802's
legalT3 kill was missed by original actual8 asT4; focused807 now passes all20
assertions for onehead/2HG. Test isolation explicitly scopes ScriptedSweep,
original-payer arms and setup/value restoration. Fresh full813 passes
4857cases/3858315assertions, zero skips. Build/focused/full/controls exit0.

Affected811 runs160games per source binary on AntiLifegain/ModernRWBurn,
both formats and payers. Serial single-worker reuse is deliberate. All win
turns stay fixed; onehead play/work/finalFP are exact. Four2HG AntiLife seeds
(1060009/10/15/18) change digest/finalFP in both payers. Only09changes work,
21351→21167 per arm. NoFD/board/enabler mismatch. No earlier population win
is claimed from these20seeds; the authored original8 miss justifies the fix.

Trace828 replays every changed seed before/after with exact source play/work.
Openings, decisions, combat damage and all board fields except opponent life
are exact. Plague Drone reverses Grove's gift; the sweep now applies the proper
extra1loss per opposing head. Attack log oppLife fields report those corrected
totals; they are not different attack choices. Review828 and analysis827 retain
every changed record. No new strategic branch or A-model rework.

Engine SHA c711e5279fa32408e65be2b1c20476a7ec4410d96110b6ca8510d2a885c31f0f;
exact source/base patch and test hash are in i107-source.json. Archive
grove807-828 verifies87members. whole798 still runs on frozeni106 from1b05,
with unchanged actual card/profile inputs. Scope803's reachability review is
not a patched population/CPU claim. No adoption/default/GT/tier/ledger change.


## 136. Reject canonical policy-key placement without a selected benefit

New-contract red831 builds0/test1, with four expected failures among19assertions;
this is not a claim the existing policy separation is unsafe. Trial832 tags
augmented generation instead of native forecasting at the common key base,
retaining two separate domains and the tag's numeric value. The actual-native
bit remains diagnostic. Build/focused19assertions pass, own0.

Probe833 compares38selected games per binary (i107/i108 Release): native finite
andactual8 cases, bothformats, four useful original8 omissions and holding
contexts. **Every win/digest/work/finalFP is exact**, including original
controls and the adverse Gods/Cyclone finite games. NoFD/board/enabler mismatch.
This does not improve quality or work; no population CPU benefit is measured.
The cosmetic relabelling is rejected and both own patches are reversed.
Restore835 canonically rebuilds default artifacts to published52fc; build/test own0. Both restored binaries are byte-identical i107, and production C++/tests match HEAD.

## 137. A common-state original8 miss remains useful despite the initial root

836 lets original8/0 choose allT2 actions after the actual finite T1City/pass
prefix: it wins6. Existing main-phase Magus witness wins5 from that common
choice point. Separate snapshots under default/main policy match turn/phase,
me/opponent, draw/events and upcoming library. Both use original payment.
Earlier initial-root8 already5 viaT1Loot does not resolve a later different
state's useful missing continuation. This now meets the user's state-level
useful-original8-miss criterion, not an additional initial-root game gain.

A scoped hold-until-main choice for exactly one ready Magus is proposed for
user review, as required for new strategic choices. No site or provider policy
is implemented pending that review. The repository heuristic-optimization
workflow governs the restriction; any solution needs useful-line recovery,
quality and frequency/CPU evidence. Details and exact CSVs are in the updated
Magus continuation review. This line cannot be classified as wasteful.

## 138. Complete i106 population: recoverable regrets, quality gate still fails

Whole798/analysis814 finish own0 on frozen PGO i106, source1b05/tree20e72,
177000games/17700ten-gamejobs/87groups. The manifest replays651; every cohort
is reused, including historically named fresh_* groups. No newheldout claim.
Fresh nproc32;16workers is a recorded memory exception after the prior32worker
RSSguard137. RSS28GB. Later Grove source is not attributed to this binary.

With cycling policy fixed, main69 is7better/59tie/3worse decks and42earlier/
7later/0lost/0recovered games. Rawcombined policy is8better/58tie/3worse.

| deck failing the finite mean criterion | original → A | later games |
|---|---|---|
| EldraziDisplacerFlicker | 4.019 → 4.020 | 1060207:4→6;1060317:4→5 |
| Gods | 5.541 → 5.542 | 1060172:6→7 |
| Cyclone | 4.737 → 4.738 | 1060419:4→5 |

Fixed-policy better decks: AA4.841→4.836,Beasts4.996→4.995,
Bruna4.777→4.775,Dragonstorm4.299→4.298,Elves4.219→4.194,
Merfolk5.480→5.478,TreasureHunt4.004→4.002. Every other comparison
context, including its later games, remains in whole798/result.json.

Canonical balanced main69 timing uses6900paired ten-gamejobs,3451base-first/
3449trial-first: **CPU1.101,wall1.101,units1.001**. ThreadCPU per ten-game job
is6119ms original versus6739msA (approximately612ms versus674ms per game). This is +10.1%CPU on this reused population, rather
than a projection from charged units. The quality failures prevent adoption.

All-regret825 finishes38actual8/b0 games across19comparison contexts: everyA
case recovers normalold and is no worse than original8. ZeroFD/board/enabler
mismatch. This meets that recovery backstop and does not waive finite means.
Historical original control comparison to553 has18digest-only changes plus
227additional work-only changes among71000games; no win-turn change. Do not
claim exact original controls or assign all differences to payment changes.

Thirty forecast observations occupy17contexts:26paired old/A and4A-only
(EDF207,EDF317standard/held,Niv0001). Burn/AntiLife leaf_est4 observations
are leaf estimates. Fidelity838 replays all17contexts with bothpayers:
34games preserve every source win,digest and work, reproducing all30FDs,
with zero board/enabler mismatch. Each full native trace is retained.

Archive whole798-complete verifies35819members, including complete raw798,
825backstops and838replays. Source/binary/card/profile receipts remain attached.
No adoption/default/GT/tier/ledger changes.

## 139. Three forecast mismatches localize to the breakpoint-node path

FD839 replays the three A-only standard contexts on the same frozeni106 with
existing FD_TRACE. All wins,digests and units exactly match838. In bothEDF
cases the diagnostic's complete replay of the returned verifiedT4 line also
fails to winT4. This is evidence of an invalid executable proof; it does not
identify Aura selection, rad counters, route memo or a payment model as cause.

Existing prefix-cache-OFF840 leaves allthree outcomes/digests andFDs unchanged;
EDFunits also exact,Nivunits change. Existing breakpoint-node-OFF842 instead
restores EDF207/317T4 andNiv0001T5, with noFDs. This localizes the next check
to resumed child versus complete-plan application. Turning the node off is a
diagnostic, not a proposed adopted fix or evidence the choices are unnecessary.

Allthree engine/driver exits0. The initial839 launcher tried to execute the
nonexecutable box_lane script and failed before starting an engine; the corrected
bash launch is retained. Archive utility836-node839-842 verifies153members,
including the separate common-state Magus evidence. Rejected key831–835 archive
verifies247members; restored production source/binaries match52fc/i107.

## 140. A repaired node prefix loses its certificate on complete replay

Temporary diagnostic843/846 compares EDF207T3 resumed and whole applications
with identical starting state and plan. Both with and without recorded actions,
the resumed child casts Cloud and both Wishes; whole application retains Cloud
and one Wish. Thus attaching records alone is not the source of this mismatch.
Diagnostic engine/driver0; its extra applies can perturb caches/work and are
not quality or CPU evidence. Exact source patch/build/binary receipt retained.

Audit847 identifies the payment context: the marked base's whole-main query
returns payable and supplies a checked certificate. The child with bp_choice0
has a listed-payable prefix but receives Unmodeled("breakpoint continuation"),
so complete replay loses the prefix repair. Snapshot SAFE context keeps the
resumed child repaired. The base and child then execute different cast prefixes.

Next experiment: for the plan-certificate query only, solve the listed bills
and retain mandatory strict whole-apply plus both SAFE replay checks. A child
whose continuation adds a bill must still fail the complete script checks.
No added strategic choice, broad resource-model closure or stored payment-tape
field is proposed. Temporary hardcoded diagnostic source has been reverted;
red848 builds a focused empty-child certificate test against original source.
No positive fix result claimed yet. Separate Niv causation is still unproved.

## 141. Listed-bill child prototype repairs both EDF regressions; one guard still owed

Baseline red848 builds current source and fails precisely the new empty-child
certificate requirement:14assertions/1failure, with the base certificate passing.
Candidate850 clears the continuation marker only in the plan-certificate query;
strict whole-apply and both SAFE contexts still have to consume the complete
script. Focused850 passes the new case; one older blanket-refusal expectation
now fails because that drawn-Forest continuation adds no payment. It is corrected
as an intentional new positive, with both SAFE checks retained.

New852 negative initially used physical library IDs overlapping the hand ID;
it did not express a new card and is retained as a failed fixture. Corrected854
uses distinct IDs and proves that Preordain's continuation casting Sol Ring
returns ScriptShort for its one-bill prefix certificate. Allthree focused cases
pass45assertions. No unknown continuation bill is certified by that test.

Replay851 restores EDF1060207 and1060317 toT4, both with their prior actual8
play digests, and removes bothFDs. Niv1060001 remainsT6/predictedT5 with its
original digest. No same-cause Niv fix is claimed. BP trace853 shows prediction
casts the second Lookout while execution tucks it with Brainstorm; its inputs
are being investigated separately.

Control855 finishes680games/164jobs, bothpayers, own0: allwin/digest/finalFP
exact versus791; twelveA-EDF work counts change. Original controls are fully
exact. ZeroFD/board/enabler mismatch. This is not a same-pool CPU measurement;
Grove is inert on these19provider/format contexts per803. Population798 metrics
remain frozeni106, and no new mean is inferred from the two selected repairs.

Fresh full856 runs4859cases/3858344assertions/0skips and finds one failed
assertion: a pre-existing recorded-land-tail test changes its continuation rank
to unresolved0 and expects no certificate. The prototype must preserve the
recorded-tail restriction, since strict replay's computed continuation is not
proof that arbitrary attached records match. All4858other cases pass. The
planned correction keeps nonempty records outside this port unless the existing
HasRecordedLandTail contract holds. Re-run focused/full andcontrols after it.
No final-green source or adoption is claimed. Temporary Niv diagnostic857 is
building independently; do not ship it or edit C++ during that build.

## 142. Niv's put-back disagreement reads a depleted land left by nested resolution

Diagnostic857/859 (source52fc+fix854+temporaryproviderlogging) finishes build/
engine own0. During the exact FD-predT4 replay and real execution, the first
Brainstorm sees identical hand, board and ranking. At the second Brainstorm,
both see the same hand and total available mana, but only prediction retains
the zero-counter Sandstone Needle:

| second Brainstorm input | prediction | execution |
|---|---|---|
| hand IDs, in order | 42,43,58,19,4 | 42,43,58,19,4 |
| available / ordinary float | 4 / 1 | 4 / 1 |
| Sandstone Needle#46 | still on battlefield | sacrificed |
| provider put-back ranking (hand indices) | 4,3,2,1,0 | 4,2,3,1,0 |

Prediction keeps Lookout#58 and casts it; execution puts it back. The local
card data explicitly sacrifices Needle when its last depletion counter is
spent. DepletionSbaAtResolution already documents a residual: nested casts
on the same state defer the sweep while a parent may hold battlefield references.
Here the first Brainstorm's inline continuation reaches the second Brainstorm
before the parent returns, so its census still includes the dead mana source.
This is not evidence that the provider's put-back ranking needs tuning.

Investigate a safe cleanup boundary before an inline cantrip continuation.
Avoid unconditionally removing the parent-resolution guard: cascade/ETB parents
can retain battlefield indices. A possible lexical design marks a cast frame
reference-safe only while it is at that completed-resolution continuation
boundary; cleanup proceeds only if every enclosing frame on this same state
is safe. Search copies keep their existing independent cleanup. A non-marked
cascade parent would still defer cleanup and remain an explicit residual.
No such change is implemented or validated yet; do not claim general closure.

Temporary debug857 source is reverted. A guard-edit preparation attempted to
match an entry guard as a unique string, but it occurs twice; the assertion
failed before writing. The following build860 therefore only restores the
production artifacts after the Niv diagnostic, with candidate850 and no new
record guard. Its own terminal status is still owed. Apply the guard within
PlanCertificateScript specifically after this build; do not edit C++ mid-build.

## 143. Guarded child certificate fix is validated independently of Niv

Final861 retains nonempty recorded continuations outside the port unless the
existing HasRecordedLandTail contract holds. This preserves the failed856
boundary. Four focused cases pass67assertions. Fresh full863 passes all
4859cases/3858344assertions/0skips, build/focused/full own0. Its binary was
frozen before the separate red865 Niv fixture was added.

Final862 pools680controls plus the three FD contexts into683games/167jobs,
with native traces. All680 control win turns,digests andfinalFP remain exact;
all original work is exact and the same12A-EDF work counts change. EDF207/317
winT4 with their earlier actual8 digests and noFD; Niv0001 retains6/pred5.
Zero board/enabler mismatch; engine/driver0. No new population mean or CPU
claim. Archive child861-863-validated verifies1030members.

Separate Niv fixture865 builds0 and fails three expected assertions among54:
rollout hasLookout58 on the battlefield while the executor does not, and its
hand/library differ. Failed864 used nonexistent Library.clear and started no
test; corrected865 assigns Library{}. Diagnostic archive niv857-865-diagnosis
retains all raw states, source patches and that failure. Niv cleanup work is
independent; it is not included in the validated861 source change.

## 144. Nested depletion checkpoint validated; finite Niv improves, depth8 already recovered

867 marks a cast frame reference-safe only while its completed primary resolution
is suspended at an inline cantrip decision. Depletion cleanup requires every
same-state enclosing frame to be safe. An active cascade/ETB parent still vetoes
erasure; that known residual is not closed. Ordinary first-cast resolution timing
is preserved. Focused147assertions pass, including the existing Fungus Aura-host
control, exact Niv hand/library replay and the old-depletion-OFF causal control.
Fresh full871 passes4860cases/3858403assertions/0skips, own0.

Pooled870 finishes716games/200jobs, own0:680controls plus34paired FD-context
games and2actual8 Niv games. All680 control wins/digests/finalFP remain exact;
all original work is exact, with the same12A-EDF work changes from861. Of the
34FD-context games, only five change: threeEDFtrial contexts improve toT4;
Niv1060001 improvesT6→T5 under both original andA. Neither payer loses a game.
AllfourA-only FD observations disappear. The other26paired observations remain;
some are leaf estimates or rollout forecasts, so classify the actual proof and
committed horizon before treating them as execution defects.

Baseline872 checks priori113 actual8/b0, bothpayers. It already winsT4. Newi114
also winsT4 with identical per-game digest263ba8eca54e869e andfinalFP. Original
work312853→312725;A407528→407282. Thus no new original8-unrecoverable Niv line
is claimed. This corrects finite prediction/replay and improves normal play.
No population mean, same-pool CPU conclusion or adoption follows.

Archive nested867-872-validated verifies1141members, including the complete
716game raw/traces, old8 backstops, source/build receipts and analyze873. The
older Grove52fc Windows run48990079401 passes, watchown0/6291collected.
d488child-certificate push is complete; Windows48997809296 remains watched by
functions6469. No new strategic choice, defaults/GT/tier/ledger edits.

## 145. Native Gods budget localization and corrected chunk timing labels

875 displays11 main plans,5 action lists and5 post-apply states at the common
Gods1060172 T2 root in each arm. The displayed blocks match, not a proof of
full hidden Plan/state equality. PlanDump evaluates copies: original remains
native play/work exact; trial retains native win/digest with68fewer units.

Print-only876 runs one pooled process/one small slot to attribute otherwise
untagged root records. Both native wins/digests/work are exact: originalT6/
95897units andA T7/146481units. T2's first four passes have identical reported
units/results; both then run a second ladder. Its H1/H2 match. Last H3
completes in original (36199units/36025leafunits, result6) and overruns inA
(33331units/33230leafunits, attempted result7). This identifies a finite-budget
boundary; it does not yet establish why work differs or prove equal deeper
menus. Final root pass differs only at two pass/no-spell tails (6 versus9).
Both actual8/b0 roots still win5; no finite-mean waiver follows. Descendant
rollout diagnostic879 completes native-exact:4173 printed records match before
the first difference (#4174). This is not full hidden state/menu equivalence.

Analyze878 also catches an absolute timing label error in138: ab_wall divides
by jobs, and whole798 jobs contain10games. Printed CPU6119ms/6739ms are per
ten-game job, approximately612ms/674ms per actual game. All ratios (balanced
CPU1.101/wall1.101/units1.001) and every raw archive remain unchanged.
The tool now prints paired jobs/per-job; rerunning the canonical whole798
fixed-policy view is text-identical after only these label substitutions.
No strategy, enumeration, payment or numeric measurement logic changes.

## 146. Canonical PGO parity passes; Gods reaches its priced ceiling

Canonical874 completes own0 on25c/sourcea1b470:360trainingjobs/9526games.
Frozen i115 SHA1a30b02ff7fd29b46e1720f55489f49774da4c320ad3cfe8037bedf99ef12563.
Compiler877 compares all716normal870 games: every win/digest/work/finalFP
exact, zero board/enabler mismatches, same26paired forecast observations.
These are compiler controls, not a new population mean or CPU comparison.

Existing turn census881 preserves both nativeGods0172 wins/digests/work.
The commonT2 census key matches; contended=0. Summing recorded kinds at the
compiled prices gives original44,606,870,738ns andA45,000,159,467ns against
the existing45,000,000,000ns priced ceiling. Original completes; A reaches
that ceiling. This identifies the binding mechanism, not the source of all
extra work or an equivalence argument for removing policy-key separation.
The raw type counts and P16/P17 passes remain in analyze884/root881.

Diagnostic882 removes only the existing priced ceiling for both initial-root
games: both win5 with identical digest and63708units. It changesT1 search
also, so it is not a matchedT2 counterfactual or a proposed global ceiling
change. No cross-process CPU claim.

Existing-policy screen883 now measures upkeep-only/main-only Magus on1000
reused Gods games per payer/policy (4000total), separate processes because
the flag is process-static. It adds no timing branch; extra timing choice
remains under user review. Quality/CPU/adoption verdict pending completion.

## 147. Cyclone's extra applies need classification before any exclusion

885 reproduces Cyclone1060419 on current canonical i115: originalT4/34755
units, A T5/56556units. Both wins/digests/work match frozen whole798 with
the same three performance flags enabled. The older normal870 control omits
those flags and is not the correct work comparator. An initial comparison
to that control fails; it is not an engine failure.

At T1, leafless P3 costs7495 versus7576 units. All81 extra units are in
fs_bp_wave, with identical reported FS node/leaf counts. After calibration
and FIT, original has81 units left and runs H1/H2, findingT4. A reaches18000
and stops at FIT's T5 line. This identifies a budget boundary, not a prune.

Existing wave probes887 preserve both native games. Temporary print-only
888 adds per-pass work kinds/prices and FS/lookahead wave deltas under the
existing P17 flag; no seed/card hardcoding or new behavior. It builds own0,
is frozen as i116, then exact source bytes and default Release i114 are
restored. 889 engine exits0; its initial strict driver exits1 because Gods A
work changes146481→146374. All four wins/digests/finalFP remain exact, and
both Cyclone work counts are exact. Analyze892 preserves that limitation.

Cyclone T1 P3 has4607→4688 wave applies: retired1066→1064, duplicate resulting
states2838→2921, surviving candidates703→703. Equal counts do not prove equal
menus. A duplicate resulting state can also follow a failed apply; do not
label the queried legal line useless from these counts alone. No pricing
change, strategic exclusion or new branch follows.

## 148. Existing Magus policy screen is incomplete after memory failures

883 completes the2000-game upkeep baseline on i115,1000 per payer: means
5.541 original and5.542 A. Every win/digest matches whole798; only1060728
work changes115427→115426 in both payers. This is a current Gods baseline,
not a new all-deck population measurement.

The existing main-only policy reaches the28GB RSS guard at32 workers; paired
chunk resumes890 and893 also exit137 at16 and8 workers. All raw attempts
remain. Only420 fully completed paired games,210 per payer, supply retained
witnesses. Completion selects this subset: no policy mean, CPU ratio or
overall quality verdict is valid. The proposed extra timing choice remains
under user review; no new site or provider setting is adopted or rejected.

Completed witnesses show both directions. Main-only gives1060172 T5 under
both payers versus native6/7;1060023 moves5→8, and1060192 moves6→unwon.
These are finite-setting observations, not new original8 omissions. The
previous commonT2 original8 miss remains the separate useful-state proof.

Single-game897 isolates original main-only1060052: own0,T5,3135714units and
190011ms thread CPU. It fits the12GB guard (two small slots at6GB per slot);
no cross-process timing delta is inferred. Earlier895 was stopped only to
correct a lane-cap mistake (2×12 had requested24GB), owned exit143, not a
source failure. Read-only gdb attach was blocked by the host; no host setting
was changed. The broad unfinished screen supplies no permission to dismiss
useful main-phase timing.

## 149. Refresh the raw census without hiding evaluated or skipped cases

896 completes the exact reused597 manifest on i115:66decks,140jobs,1126games,
32 requested workers, engine/driver/analyzer0, no board/enabler mismatch.
Heavy AA/EDF/Galadriel remain separately open. Per-payer selected counts are:

| class | original | A |
|---|---:|---:|
| ENUM-GAP |20|18|
| APPLY-DROP |243|243|
| APPLY-DROP-ORDER |4|4|
| DOMINATED-CREATURE |3|3|
| DOMINATED-HASTE |4|4|
| ORACLE-GAP |63|63|
| CAPPED |14|14|

54 decks per arm have no selected report in this sample. This is not a
clean-deck count or a ledger update. Against597, AntiLife's eight oracle gaps
disappear after the already validated Grove mode repair. Beasts'236 new
dropped-fee reports per payer exactly match the complete raw669 witnesses;
its five pump reports differ only by the explicit676 P/T/oil diagnostics.
Analyze900 checks those exact multisets, without normalizing other details.

Current-source901 replays all six Beasts roots: physical IDs/taps/attachments,
hand names and life match896, and all retain the nativeT5 win. Thus these
exact236 fee alternatives and five pump-report roots retain the evaluated
same-turn objective bound. Legal payment and the independent pump-checker
discrepancy are not closed by that bound. Raw reports remain visible.

Goblins' five old ENUM-GAP reports are absent while a gate-limit CAPPED report
appears. This is not evidence of a fix. The other newly visible gate caps are
Jumbo6, Melira1, Modern RW Burn3 and Stompy2. Existing gate-limit-zero899 is
auditing those five decks with other query/decision caps retained. No result
or exclusion is inferred while it runs. Maze's pre-existing cap remains open.

Archives pgo874-gods875-882 (480 verified members) and diagnostics885-901
(693 members) preserve the canonical build, red/perturbed diagnostics and
completed/incomplete measurements. No defaults, GT, ledger or adoption changes.

## 150. Finish the five-deck gate-cap follow-up

899 completes all10 jobs/92 games on canonical i115, with the gate limit set
to zero and the other query/decision limits retained. Every native win, digest
and unit count matches896. No selected issue, CAPPED or UNMODELED report remains
in these five decks' output. Goblins' five historical reports are still absent;
this observation does not identify a fix or prove complete coverage. The raw
nonselected classes and both attempts remain in the evidence.

## 151. Evaluate the Maze cap against the retained objective

908 replays both i115 payer arms at the exact T6 root reported by896: physical
land IDs, taps, attachments, hand and life agree. Both retain a native T6 win.
The capped query is Amulet of Vigor plus Maze's End(x5) on that T6 board, so it
cannot improve the turn-to-win objective over the already retained T6 lethal.
This evaluates its usefulness independently of payment-search completion.

The raw cap remains a768MB board-memory limit. It establishes neither legal
payment infeasibility nor a no-win result. This objective bound applies only to
the two witnessed roots; no general Maze prune, oracle waiver or ledger change.

## 152. A useful filter-fuel miss survives actual8/unlimited

902/907/909 preserve Cyclone0419's native win, digest, work and final fingerprint
while observing admitted payment queries. Of39 payable queries,26 ordinary
applies drop an action and22 certificate replays pass. These are query witnesses,
not live fallback successes. Multi tracing shows Brainstorm/Curator candidates
are offered. Duplicate resulting-state counts alone cannot dismiss them.

Authored fixture913 isolates a useful opportunity. At T6, two Steam Vents are
tapped, Cascade Bluffs is ready, Cyclone and a mature Curator are on board, and
UU floats. Hand contains Visions of Beyond, Curator and all four Emrakuls;
library starts Brainstorm, Curator, then Islands. Opponent life is16.
Engine-verified prefeeding U into Bluffs yields UUU and a searched T6 win:
Visions draws Brainstorm; Brainstorm puts an Emrakul back; cycling Curator
lets Cyclone cast it. Original and A from the unfunded common state both winT7
at actual depth8/budget0. This is a useful original-engine payment omission,
with no population-frequency or whole-deck improvement claim.

Failed hypotheses are retained. Ponder fixture910 gives funded/original/A T7;
911 fails preflight because Serum Visions is absent from the card database.
914/916 initially fail to isolate the child because applying the opener also
runs its continuation. Frontier capture917 obtains the correct post-draw board, but its reconstructed
child omitted the definition pointer that marks a searched cycle seed. Thus
trace918 ordinary=1 checked only the cast and cannot establish that the complete
child pays. Candidate919 adds own inline traits and still gives original/A T7;
its production change is removed. Fixture923 restores the searched cycle marker
before evaluating the child certificate. It passes: native drops Curator, while
the existing strict/both-SAFE certificate repairs both bills with two entries.
Candidate925 carries that verified script in ContPins for search and committed
replay, restricted to no-land continuations. Its full-header build is running;
no recovery or population claim follows until validation completes.

## 153. Carry a verified payment through the existing continuation record

925 builds and passes the authored useful-line test:1case/27assertions, own0.
At actual8/budget0 the original remainsT7 and A now findsT6. Committed executor
replay puts Emrakul onto the battlefield. The fixed selected child actions are
unchanged; this adds no strategic branch or cast-order search.

PrepareContinuationPins asks the existing AddedPlanPaymentScript only for an
A-added no-land child. A successful strict/both-SAFE repair rides the existing
ContPins record and installs the same SAFE scope in search, recorded replay and
re-derived execution. Recorded replay restores the enclosing payer once the
script is consumed. Complete ordinary child payments retain their native payer.

The final candidate930 also refuses a script when whole-plan normalization
would change the inline child's existing order. Land entry and changed orders
remain outside this port. The payment hook is heap allocated only for a repair,
and plan caches account for the stored script and tap-vector payloads.
929 was intentionally canceled to make the hook cold before broad validation;
its owned compiler termination/exit1 is recorded separately from test failures.

930's final fresh build, cleaned regression (including the extra-turn trigger),
full931 and716-game control932 are pending. Frozen926/i117 is an intermediate
build; the final freeze will be i118. No full-suite, population, CPU or adoption
claim is made from the focused925 result.

## 154. Validate the continuation port before refreshing measurements

Engine commit27ba2a3fa79d76b60f67bc8baf3835c3fb69bde6, src tree
0f099bd014074cb31dc886b61be19c382bf1c30e, contains the final930 port.
Fresh build930 and focused regression pass (1case/22assertions); full931 passes
4861cases/3858425assertions, zero skips. Both owned exits are0. The regression
also checks the committed Emrakul's pending extra-turn trigger.

Control932 completes200jobs/716games on frozen Release i118, engine/driver0.
Every win, play digest and final fingerprint matches870. Original work is exact;
seven A jobs change work only: five EDF contexts and two Alchemist contexts.
The complete multiset of26 forecast observations is unchanged. This adds a
useful authored original8/b0 recovery without changing this control population's
played outcomes. It is not a new mean, CPU ratio or completeness verdict.

Release i118 SHA256:
`5f1b3ccac6732ce7001d7d14ec284b3f4d218f968609b2b9788a6e3b72b41ed5`.
Archives queries899-918 (58verified members), continuation919-926 (23), and
continuation930-932-validated (1134) retain the failed hypotheses, intentional
build cancellation, final source/test patches and all control evidence.
Canonical whole-suite PGO935 and same-source parity936 are next. No adoption,
defaults, GT or mana-clean ledger changes.

## 155. Measure the useful continuation repair's incremental cost

Canonical PGO935 completes whole-suite training (360 jobs/9,526 games), own exit0,
on engine27ba/src0f099bd0. Frozen i119 SHA256 is
`1294a720969ce1e8b5d3b2515ee4688e10465d58d4695bad2b923dd8a6d97bd4`.
Parity936 retains all716 same-source Release outcomes, digests, work counts and
final fingerprints exactly, engine/driver0.

CPU939 runs four serial old/new/new/old PGO blocks, 716 games each, using fresh
nproc32 and the heavy-run lock. All four engines exit0. The original driver
exits1 on its final block because one complete mana-play record follows an
interleaved fd-diverge prefix and the anchored parser misses it. Analysis941
recovers that intact raw span, checks all716 metrics per block and every raw
win/work file, and completes with exit0. The failed driver metadata and original
logs are preserved; no completed block is rerun or rewritten.

| control group | games per source | new / old thread CPU |
|---|---:|---:|
| all |1432|1.00219|
| original payer |812|1.00016|
| A |620|1.00422|

Each source retains its own control outcomes, digests, work and final
fingerprints. This is approximately +0.22% overall and +0.42% under A on the
fixed control population, with block variation larger than these differences.
It is not a precision causal estimate or an all-deck CPU refresh. Together with
the useful original8/unlimited T7→T6 witness in §154, this supports retaining
the small continuation payment repair. It does not waive the remaining quality
or coverage gates.

## 156. Remove an ordering optimization that did not help its targets

Walk940 retains the original Gods0172 result/work and observes19 selections
above the old ceiling: all model-refused, none emitted or engine-complete.
This motivates a trial; it does not prove a generally safe negative cut.

Experiment942–947 moves the conservative resource bound ahead of native checks
only in the A-expanded part of all three walks. Corrected945 passes focused
tests; full946 passes4861cases/3858455assertions, zero skips. Finite947 completes
six games: original, Aoff and Aon for Gods0172 and Cyclone0419. Every outcome,
digest, work count and final fingerprint is unchanged. A still takesT7/146481
units andT5/56556 respectively. Reduced gate-query counts alone are no measured
CPU saving. The flag, helper and experiment-only tests are removed by the exact
hash-checked reverse patch; no broad experiment or new prune follows.

The canceled942 build, failed943 CAPTURE syntax, absent-card944 preflight,
corrected945 and complete946/947 remain archived. The reconsideration condition
and safety limits are in `mana-early-walk-bound-evaluation.md`.

Read-only diagnostic948 disables existing policies on frozen validated i119.
Disabling the native selection gate changes neither original target. Turning
off A's native-tail policy restores GodsT6/CycloneT4. This repeats the historical
§98 lead; §99 already evaluates18,000 games and rejects a global policy flip.
It is not new policy justification or proof that differently scoped cache keys
can merge. Gods tailOFF has323 consider-site admits despite zero gate-site
admits, explaining why it can probe A-marked plans; zero gate admits cannot
establish zero A generation. No marker bug is demonstrated.

Source/tests are restored to validated27ba. Restore949 installs its previously
built i118 Release/test executables; experimental objects require build.sh
before any new build evidence. PGO/parity/CPU/walk/diagnostic evidence is in
`logs/mana-proto-a/pgo935-context949/` (2776 verified members); rejected experiment
evidence is in `logs/mana-proto-a/bound942-947-evaluated/` (43). No adoption,
default, GT, ledger or new population-mean claim.

## 157. Evaluate a suspected drawn-land continuation before extending the port

The no-land guard in §154 is a coverage boundary, not evidence of a useful miss.
Diagnostic950/952 authors a T6 Brainstorm/Cyclone board with Cascade Bluffs drawn
by Brainstorm. Original and A both recoverT6 at actual depth8/budget0. Removing
the other drawn land does not establish a gap either: corrected955's original
and A searches both still winT6. The legal executor prefix casts Brainstorm,
plays the drawn Bluffs and prefeeds it; its actual8 continuation also winsT6.
Thus this authored case supplies no necessity evidence for extending the port.
The native win is already on the current turn, which bounds any alternative
under this objective. Its initial UU can pay Brainstorm's U and Curator's U
cycling without the filter; the successful prefeed is optional here.

Failures are retained separately. Build950 succeeds, but its test launcher
incorrectly executes a nonexecutable shell script directly; corrected952 invokes
the lane through bash and passes13assertions. Refined953's manual prefix pays,
but its assertion incorrectly expects three blue mana after feeding the only
remaining U into Bluffs. The canonical output is UU, and Curator cycles forU.
Corrected955 passes23assertions, including the manualT6 result and both actual8
searches. These are fixture/launcher errors, not engine defects.

The diagnostic test is removed and the validated i118 test executable restored.
No production extension, strategic exclusion or general land-child verdict
follows. Archive `drawn-filter950-956-evaluated` verifies28members and retains
each fixture, build, raw outcome, exact removed patch and receipt. Reference954
checks all145 worktrees safe. Source272a Windows938 passes build/unit/viewer
checks, watch own0. Evidence-only7d086ab74 is correctly path-filtered from CI;
the unnecessary discovery watcher is intentionally stopped143, not a failed CI.

Current-source EDF refresh957 is next: all four historical1000-game cohorts
per payer,8000games total, same chunk orders and validated i119 PGO. Its means,
regrets and CPU remain unmeasured until the complete pool is collected. This
checks the deck-level effect of the selected EDF certificate repairs; it does
not refresh the other deck means or provide a new independent holdout.

## 158. EDF's complete refresh improves all four means and exposes a new mismatch

957 completes800jobs/8000games on validated i119 PGO, engine/driver0, fresh
nproc32 and28GB RSS guard. Every1000-game payer/cohort cell completes. These
are exact historical798 cohorts and ten-game chunk orders, not new holdout seeds.
All4000 original-payer outcomes, digests, work counts and final fingerprints
remain exact against798. A changes650 games:584work-only and66play/fingerprint
changes, including nine earlier wins and none later or lost versus its old source.

| EDF cohort | original | current A | earlier / later / lost versus original |
|---|---:|---:|---:|
| reused standard |4.019|4.015|4 /0 /0|
| reused standard, holding |4.017|4.013|4 /0 /0|
| historical fresh standard |4.032|4.030|3 /1 /0|
| historical fresh real2HG |4.038|4.037|2 /1 /0|

Wins remain999/999/998/997 per1000 for both payers in these four rows. Unwon
games score9. EDF's former reused mean deficit is repaired on current source;
this does not refresh the other deck means. The two later contexts are both
1199992: original6/A7 in standard and2HG. Current-source960 checks all four
actualdepth8/budget0 jobs with profiles overridden and the same flags: both
payers win5 in both formats, with no forecast or board/enabler mismatches.
That recovery does not erase the finite losses.

Canonical ab_wall on the one matched pool reports balanced A/original thread
CPU1.413 overall; per-cohort ratios1.413/1.420/1.435/1.378 in table order.
This is a material EDF cost, not the small incremental continuation-only cost
in §155. Work ratio is1.022 overall. Reported14720/20794CPUms are per ten-game
job (approximately1472/2079ms per actual game), not per-game values. No
cross-run timing comparison or all-deck CPU refresh is inferred.

The broader population finds two new A-only forecast observations at1060992,
holdingOFF/ON: predicts5 fromT3 and executes6, with the same played win as
before. The three previously repaired A-only EDF observations disappear; eight
paired840/846 observations remain. Total EDF observations11→10 is therefore
not a simple closure count. All raw reports are retained.

Exact ten-game replay958 completes40games and preserves every outcome, digest,
work count and final fingerprint, reproducing both new observations. FD_TRACE959
on one affected game also keeps all play/work/finalFP exact. It records a
verified T3 depth3 line throughT5, including a queued Kitchen activation and
recorded Displacer casts atT5; replay does not execute the Kitchen activation.
Additional actual-tap/untap/certificate diagnostics961 retain play/finalFP and
the observation but change work64064→64063. Do not call that trace work-neutral.
Requested Aura hosts and Kitchen's availability need isolated comparison; no
cause, legalT5 witness or original8 omission is established yet.

Archive `edf957-961-validated` verifies1705members, preserving the complete
pool, canonical timing views, each trace, unlimited checks and passed Windows938.
The drawn-filter950-956 negative evaluation is archived separately (28members).
No new strategy, provider prune, source fix, adoption, defaults or GT change.

## 159. Isolate the new EDF observation before assuming a useful missing payment

The T3 printed plan requests both Auras on Brushland9; actual replay attaches
Trace there and retargets Overgrowth to Hub5. This alone is not a transition
defect. Fresh focused962 compares the identical native explicit plan in rollout
and executor: both agree. Exact physical IDs963 reproduce the actual hosts
(Overgrowth5/Trace9) in both worlds. Enabling the actual A flags in964 still
agrees; the T3 plan is unmarked, as in the original trace. Each fresh build and
focused run exits0 with13assertions. The diagnostic is removed, and the validated
i118 test executable is restored. No new Aura rule or production fix follows.

Read959's complete replay separately from its returned search score: T3 returns
a verified depth3 line winning5, but the diagnostic complete ApplyPlanDirect
replay throughT5 still has opponent20 and only Cloud on our battlefield. The
line is not currently a demonstrated legalT5 witness. A scored/resumed answer
and a complete apply disagree; this does not yet identify which state or payment
context caused that disagreement. Kitchen remains tapped in realT5 replay and
its queued draw does not run. A useful original8 omission cannot be claimed
from the returned score alone.

Existing plain-cantrip BP_NODE OFF diagnostic966 preserves win/digest/finalFP
and the mismatch, with work64064→64032. This changes searched generation and
does not disable every possible breakpoint host. It is neither a fix nor an
adoption recommendation. Before adding a payment path or excluding a strategy,
obtain an engine-checked legalT5 continuation or establish why this proof is
invalid on its complete starting board.

Archive `aura962-965-evaluated` verifies20members; `edf966-refs967` verifies9.
Reference954 checks all145 worktrees safe;967's fresh primary follow-up also
passes, own0. Production source/tests match validated27ba. No local job remains
running, no new source or CI-triggering change, and the goal remains ACTIVE.


## 160. A useful same-state EDF miss exposes an executor payment mismatch

Exact968–978 capture EDF1060992 at its actual T5 main, with the same pending
recorded plan and physical board reached by957. The complete ordinary apply
leaves opponent20 and drops Kitchen. Audits600/6000 cap; neither supplies a
negative verdict. Suppressing the child in a copy of this plan yields an
existing seven-entry prefix certificate. Applying the complete original plan
under that prefix plus ordinary suffix payments winsT5. Original actualdepth8 /
budget0 from the identical T5 state scoresT6; A scoresT5, but its ordinary
committed replay still fails. This is a useful original8 omission, not a line
excluded as wasteful. Earlier initial-root histories do not waive it.

The executor initially also fails under the explicit prefix. The exact tap
receipt succeeds in isolation. Temporary976/977 diagnostics identify the
mechanism: executor Wild Growth temporarily marks Hub5 tapped while its SAFE
script explicitly requests that same host. Rollout already skips that heuristic
for an explicit script. Candidate978 mirrors rollout's EngineStepSpan: explicit
payments may tap their host, and ordinary/scripted-engine payments retain the
host reservation and unreserved retry as one payment step. The full captured
executor then winsT5 under the prefix. Temporary logging and capture accessor
are removed; no new cast order, strategic branch or prune is introduced.

Fresh979 builds engine and unit target; the isolated three-mode payment
regression passes1case/41assertions. Full981 passes4862cases/3858466assertions,
zero skips. Control982 completes200jobs/716games, engine0: every win, digest,
work count and final fingerprint is exact932; the same26 forecast observations
remain, with no board/enabler mismatches. This is Release development validation,
not a population mean or CPU measurement. Normal1060992 still needs its verified
prefix retained across the recorded child before the earlier win is recovered
in ordinary play. Do not report the small host fix as closing that gap.

Archives: `edf968-978-diagnosis` verifies63members and preserves red attempts,
capped audits and the full diagnostic; `host979-982-validated` verifies1133members
and preserves the cleaned patch, fresh build, full units and every control.
The user's exclusion process applies equally to anticipated negatives: compare
the suspect line against a retained same-state alternative, preserve raw legal
reports and document the scope. An expected exclusion is not an evaluation.


## 161. Complete prefix repair recovers EDF1060992 in normal committed play

Engine **adb758cff117e2cec0286e27b4b67bc3f47f13b0**, src tree
**05d13aa249401592b75f83181f08d1891bbc930e**, follows the host fix205074f8a.
It repairs the useful same-state original8/budget0 miss established in §160.
No new cast order, strategic branch, flag or Plan/Action data member is added.

The ordinary whole apply and existing complete certificate are tried first.
For a selected recorded child, the fallback certifies the empty-child main
prefix, then observes only the engine's existing suffix payments. It requires
the derived records to match every Action field. Payment traits and line holds
are compared by value, including their sequences; continuation-pin and site9
segment identities remain strict, so this port may conservatively refuse them.
Failed prefix entries, abandoned hooks, failed payments, drops, death or record
mismatch refuse the candidate. The observed suffix is converted to explicit
engine steps and the complete script must pass strict whole replay and BOTH
SAFE contexts with exactly every entry consumed. An incomplete prefix never
becomes a complete certificate by itself.

Offline987 proves the exact T5 plan with7prefix entries and325existing engine
suffix steps. Integrated988/992 and the final996 regression prove the actual
committed executor now winsT5 without an externally installed script. Negative
cases alter the recorded action, payment hold, traits and a tap receipt; all
refuse. A second existing land-child case now has its own whole proof and real
executor replay. No new child choice is searched by this repair.

986's first compilation failed on a two-argument CAPTURE macro. Full993 then
found one obsolete boundary assertion expecting all selected land children to
be unsupported. Corrected996 checks that child through strict replay and the
actual executor, retaining altered-land rejection;2cases/51assertions pass.
Final full997 passes4863cases/3858495assertions, zero skips, own0. Production
and Release binary are SHA-exact992 throughout the test-only correction.
All red attempts remain archived, including988's copied driver-scope erratum.

Control994 completes204jobs/756games in one nproc32/RSS28 pool, own0. All716
prior control982 outcomes, digests, work and final fingerprints remain exact.
Only EDF1060992 changes in the extra40-game chunk: holdingOFF andON both6→5,
work-2 each. Every other754 game, including every original-payer game, remains
exact. The two new A-only forecasts disappear; the other26 raw reports match982
as a multiset. No board/enabler mismatches. These are Release development checks,
not refreshed EDF means, all-deck quality or CPU measurements.

Archive `prefix986-997-validated` verifies1204members, preserving both complete
control traces, fresh builds, full units, failed attempts and exact patches.
Canonical PGO/parity and incremental CPU measurement are next. The query and
whole replay costs are retained to support a demonstrated useful original8 miss;
no claim that this overhead is free or population-neutral is made yet.

## 162. Magus has a visible reason to hold, but the original timing proposal was not isolated

The user requested a clairvoyance test and concrete line details before adding
a timing branch. The original policy comparison used clairvoyant8/budget0
search and changed Magus timing onT3/T4/T5, with two Magi on the later turns.
Its main-policyT3 draws a second Magus before dredging; default upkeep dredging
mills that card instead. That hidden-order sensitivity prevents treating the
faster replay alone as a blind-policy justification.

990 forces first-Magus activation inT3upkeep, provider-ranked discards, then a
natural draw. Original8/budget0 from the resulting identicalT3 state wins6 under
upkeep future policy and5 under existing main future policy. Delaying the first
T3activation is therefore not required for the oldT5 witness. These diagnostic
choices used the earlier revealed trace; CLI reveal omission does not make them
blind. A receipt erratum preserves the overly strong original wording.

A separate991 tactical fixture establishes a nonclairvoyant reason to decline:
one known Replenish, four ready lands, one ready Magus and visible lethal Gods
in the graveyard. Activating with a one-card hand draws two then discards all
three, necessarily losing Replenish for any hidden order. The engine cannot win
thatT5 under upkeep policy; main timing casts the known payoff and winsT5,
opponent-8/ownlife16. It uses the exact60-card deck composition, but is authored,
not an exact-seed reachability or population proof. The original seed's later
main sequence also casts Replenish before consuming the second activation;
its needed fourth land still depends on draws.

Full details are in `gods-early-magus-continuation-review.md`. Archive
`magus990-991-reviewed` verifies34members. No new timing site/provider policy,
frequency/CPU estimate or adoption follows. Narrowly evaluate optional
activation using visible hand/payoff/source information before a revised review.


## 163. Canonical PGO preserves play; the focused repair has a small measured cost

Canonical1001 on engineadb758cff / publication80505c686 /src05d13aa2 completes
with own0. It uses fresh nproc32, the standard360-job/9526-game training pool,
and the full PGO+LTO build. The exact manifest and all360 training outcomes,
digests and work counts match935's default-policy training. This is training
identity, not held-out quality or final-fingerprint evidence. Frozen i129 SHA
**590ebeb95ec0320a0dada4394b77bda6fc2aab008fb2ed9b7e9f812b3a037480**.
Compiler parity1002 then completes all756 games, preserving every Release994
win, digest, work count and final fingerprint, with no board/enabler mismatch.

CPU1003 runs four serial756-game blocks in old/new/new/old order, comparing
canonical i119 with i129. Each uses nproc32/RSS28 and matches its own source's
outcomes, work and final fingerprints. All four engine exits and the final
driver exit are0; no metrics needed recovery from interleaved output. The
reference scan finishes before timing starts. Total exposure is3024 games,
1512 per source. These are selected controls, not a representative population.

| Fixed-control group | new / old thread CPU | observed change |
|---|---:|---:|
| All756 |1.002509|+0.25%|
| A-enabled |1.004458|+0.45%|
| Non-augment |1.000496|+0.05%|
| Unchanged716 controls |1.002077|+0.21%|
| EDF40 target chunk |1.007421|+0.74%|

The overall per-actual-game numbers are1033.74→1036.33CPUms, not the printed
per-ten-game-job timings. Total blockCPUms are781186/784654/782284/781830.
Variation within these four blocks is comparable with the small observed
increase, so the ratio is a fixed-control point estimate, not a precision
causal claim. The target chunk includes the two source6→5 recoveries; its timing
is not a pure per-node overhead measurement. No all-deck CPU or mean refresh.

The user's criterion supports retaining this private payment repair: a useful
same-state original8/budget0 omission now executes, with small measured cost
on the controls and no strategic widening. Adoption remains separate. The
historical whole-prototype CPU+10.1%, material EDF+41.3%, finite Gods/Cyclone
mean deficits and heavy/capped coverage remain open; these incremental numbers
do not erase them.

Archive `pgo1001-cpu1003-validated` verifies2828members, including canonical
training, parity, all four timing blocks and scripts, plus full refs1005:
all145 checkouts safe, own0 at22:06UTC. Windows985/1000 are still pending in
the archived1007 snapshot, not passed. No C++ build or local measurement remains
running. CI watches remain owned; no adoption/default/GT/ledger changes.


## 164. Cyclone's opening gap is duplicate applications, with retained same-state alternatives

Current canonical i129 still reproduces Cyclone1060419 originalT4/34755units
versus A T5/56556units under the exact root885 manifest. Existing whole-game
shape observer1008 preserves these numbers, but its process-global top families
do not isolate the opening decision. It is not a timing/unit measurement.

Temporary1009/1011 add print-only per-pass wave records under existing P16/P17
and FSW_TURN, using the already-computed post-apply key. They do not add key
reads, policy, pricing or pruning. Both fresh engine/unit builds exit0 and restore
exact production source after freezing the diagnostic binaries. The first trace
truncates descriptions because int8_t land_slot inserts NUL into a printf string;
1011 casts it to int. Both focused unit runs pass2cases66assertions. An initial
positional doctest filter was ignored and started the full suite; that agent-owned
optional run was terminated143. It is neither a full-suite pass nor a production
failure; full997 remains the production suite evidence. The erratum is retained.

Canonical control1012 verifies the current P3 gap is **86**, not the historical
81 from earlier source. Corrected diagnostic1013 has exact wins/digests/work,
every P16 pass row and every P17 count versus canonical i129. P17's first
elapsed-nanosecond field per pass is intentionally excluded from count equality.
All wave epochs are ordinary decision epochs, not observer-isolation epochs.
No diagnostic timing is used for CPU conclusions.

OpeningP3 old4607 applications consist of1066retired,2838post-state duplicates,
703fresh states. A4693 consist of1069retired,2921duplicates,703fresh states.
There are73matching node-key labels and133parent fingerprint labels per arm.
The entire86-row difference is confined to four T3/depth1 nodes:

| Node label prefix | Old / A applications | Extra duplicate / retired | Observed post keys old / A | Fresh keys old / A |
|---|---:|---:|---:|---:|
|10836953059196818190|351 /410|58 /1|71 /71|51 /51|
|12957578479237960124|165 /175|8 /2|38 /38|25 /25|
|5171823326460037266|232 /241|9 /0|54 /54|35 /35|
|6140959838319916795|750 /758|8 /0|93 /93|45 /45|

Within **each** node both the whole observed post-key sets and fresh-key sets
are equal. Every A duplicate's key appears in the original wave at that node.
This evaluates retained same-node alternatives under the existing post-state
dedup contract, rather than assuming the extra lines are waste from their names.
The trace labels and action-kind/name summaries are not a new full-content
equality proof or permission to fold payment-policy contexts before execution.

A concrete dropped-cast pair is node12957578479237960124:18164538791473437226.
Both start with hand IDs30,27,33,4,10,8 and ready battlefield IDs45,46.
A base1, slot0/rank1, `land=Cascade Bluffs: Ponder + Brainstorm`, records
Brainstorm then cycling Curator of Mysteries, drops one cast and is a duplicate.
Original base25, slot0/rank0, `land=Cascade Bluffs: Ponder`, records the same
named continuation, drops nothing and is fresh. Both reach existing post-key
18044630113280570543:17089006229927196252. The retained alternative does not
need the failed parent cast. Raw pins/record equality and complete state
equivalence would still be required for a new pre-apply identity rule.

The finite ladder explains why this small amount of work matters here:
original P3 costs7495, leaves enough work after calibration/FIT to reachH2 and
findT4; A P3 costs7581 and stops afterFIT atT5. This is a measured spending
boundary, not an unrecoverable original line or an argument to change budgets.
No generic rank cap, native-tail flip, cache-policy merge or provider prune is
introduced. A cheap pre-apply equivalence test remains unproved. The existing prefix cache
is keyed by parent base and breakpoint slot (compound slots have their own
identity). BpPrefixSnap contains more than GameState: the output record, script
cursors, remaining line cost, cycle traits, entry keys, pass count and optional
remaining SAFE script, including exhausted-hook presence. A replacement cache
cannot use only a board key and named continuation to erase those distinctions. Preserve the
useful payment recoveries while treating these four nodes as a specific
redundancy target; a broad search rewrite is not justified by this single case.

Archive `cyclone1008-1015-reviewed` preserves the incomplete first trace,
corrected trace, canonical controls, builds, patches, focused tests, interrupted
test erratum, analysis and reference receipt. No C++ source changes remain.
Finite Gods/Cyclone means and heavy/capped payment coverage stay open; no
adoption, default, ground-truth or clean-deck ledger changes.

Fresh refs1015 exits0 at22:45UTC: all145 checkouts safe, no warnings.
Windows985/1000 remain live pending in snapshot1016; no Windows pass claimed.
