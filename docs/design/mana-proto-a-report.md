# Prototype A (resource-time solver): spike report

Status 2026-12-10. Branch `wip/mana-proto-a-20261210` (on the harness `0ab75bbd7`). Code:
`src/ai/manasolve/ResourceSolver.{h,cpp}` (~1,850 lines), `test/unit/test_manasolve_resource.cpp` (10 cases, every
payable verdict replayed by the H4 checker). One engine change, certificate-only (see "Flexibility"). Nothing changes
play: every shadow run below reports play identity IDENTICAL across its arms.

Runs (all `scripts/mana_shadow.py --solver resource`, logs under `logs/mana_shadow/<run>/report.md`):

| run | what | binary |
|---|---|---|
| `a2-sea200` | Sea 200 games, oracle + site (sample 64) | after the certificate fixes |
| `a4-sea-warm` | Sea 10 games, site arm, `--sample 1` (every call shadowed: warm memo / cache, the cost a real caller sees) | + order bound, board cache |
| `a5-five20` | Jumbo, Niv, Elves, EDF, AA, 20 games each, oracle + site | + activations, Arbor/Satyr, scaler growth |

The coordinator's caveat applies to the site numbers: until the harness fix for R4/R5 lands, a refusal at `gate`,
`apco` or `consider` is unconfirmed (those queries omit the land drop the enumerator credited). The oracle shadow
(H2) and the `spwf`, `sps`, `ops` sites are unaffected.

## 1. Residual misses, grouped by root cause (the main deliverable)

Every group is local: one effect function, one choice, or the certificate builder. None needs the model to simulate
anything in general. Sizes are estimates of new/changed lines.

| # | group (decks) | what is missing | representative repro | fix location | size |
|---|---|---|---|---|---|
| R1 | Breakpoint continuation (Elves 2274, AA 1412, Jumbo 624, EDF 66 records) | the plan holds casts drawn mid-line that the query does not list. A refuses soundly when the listed steps cannot pay; it cannot certify a payment it cannot see | Elves `30900001` T1 `land:Forest\|Allosaurus Shepherd` | NOT the model: the caller asks a second query on the post-draw board for the continuation (the draw is hidden information) | harness/caller; ~0 in A |
| R2 | Self-funding repeated activations (AA Crab Umbra 371 MISS + 155 Staff UNMODELED; EDF Displacer K>1) | K activations of an untapper share ONE position, so activation k's untap cannot pay activation k+1 (sound under-approximation) | AA `30900002` T4 `Arbor Elf\|Staff of Domination\|Crab Umbra` | `BuildLine`: expand an activation step into K sub-positions; `EffectOfActivation` emits one re-tap per sub-position; `BuildCertificate` already has the script form (one entry per activation, as for tap-aheads); Staff's "{1}: untap this" is one more bill per sub-position | ~60, local |
| R3 | Optional triggered payments (Elves Leaf-Crowned Visionary 144+, Jumbo/AA tutors' fetched creatures, ~600 shape-only certificates) | a "may pay {G}" trigger on cast asks the payer for one more payment; the per-step rule does not know it, so the derived script is one entry short (`ScriptShort`, shape-only, not a false payable) | Elves `30900010` T3 `land:Forest\|Elvish Archdruid` | new `EffectOfTriggerPayment` (an optional bill after the step) + `StepPayment::payments` += 1 | ~30, local |
| R4 | Energy (EDF Aether Hub, 111) | `energy_per_colored_tap`: {C} free or a colour for one energy, energy a shared pool | EDF `30900000` T6 `land:Brushland\|Eldrazi Displacer\|Shivan Gorge` | `PainFaces`-style alternative faces + one shared-capacity node in `RunFlow` (all energy lanes through one node of cap = energy) | ~35, local |
| R5 | `{T}` ability of a land played this turn (EDF Mariposa / Conservatory / Shivan Gorge "already tapped", ~25 certs) | `EffectOfActivation` spends the source's tap, but finds the source by board number only; an in-line land has a synthetic number | EDF `30900000` T6 `land:Mariposa Military Base\|Mariposa Military Base` | `FindSrc`: also match `Source::cert_num` | ~3, local |
| R6 | Life-scaled dork grown in the line (AA Stroke of Genius 181, Alchemist 31) | Accomplished Alchemist grows with life gained (Nourish); `CastGrowsScaledDork` is false for it, so the growth arrival is not emitted | AA `30900001` T4 `Nourish\|Stroke of Genius(x4)` | `EffectOfScalerGrowth`: a lifegain cast is a yield arrival of the life gained | ~10, local |
| R7 | Wirewood Lodge (Elves 19 MISS + 28 shape) | "untap target Elf" auto-targets the best tapped Elf; A only spends the Lodge's tap | Elves `30900011` T4 `Wirewood Lodge` | `EffectOfActivation` UntapCreature: an `UntapEvent` of 1 restricted to Elf creatures (the untap-select candidate filter gains a subtype) | ~20, local |
| R8 | Cavern of Souls coloured face (Elves 13 certs) | the coloured face is creature-only and needs `Tap::creature_route` in the certificate | Elves `30900002` T1 `land:Cavern of Souls\|Joraga Warcaller` | `BoardSourceOf` (`colored_creature_only`: {C} + creature-only colour as alternative faces) + `BuildCertificate` sets `creature_route` | ~20, local |
| R9 | Wild floating units in multi-payment lines (Sea apco 476, tfcs 0 after the fix) | the certificate's stash is typed and cannot hold a `wild` unit back | Sea `30900001` T6 `Worn Powerstone\|Overgrowth\|Utopia Sprawl` | `BuildCertificate`: hold wild back by converting it first (a typed PreTap is impossible); or ask H4 for a `stash_wild` field | ~15, harness + A |
| R10 | `{0}` equip (Jumbo Lightning Greaves, 161 shape-only) | the engine still makes an empty payment; the per-step rule says 0 entries | Jumbo `30900014` T3 `...Lightning Greaves` | `BuildCertificate`: `payments = 1` for a zero-cost Equip | ~3, local |
| R11 | Untap-select vs the engine's ETB untap choice (EDF Drake / Cloud) | rules let the player choose which lands untap; the engine untaps the highest-yield tapped lands. A folds identical lands and names no copy; a mixed-land choice the engine would not make fails its certificate | EDF `30900002` T3 `land:Adarkar Wastes\|Cloud of Faeries\|Peregrine Drake\|Eldrazi Displacer` | `BuildLine` untap-select domain = the engine's order (a one-option domain), or the engine gains a scripted untap choice | ~15, local |

Fixed during the spike (each was one function): the three certificate-token failures of the handoff (painland faces were
summed into a phantom second unit: now `Lane::alt`; Karoo names one letter; fed filters tap after their feeders), fixed-
colour Aura bonuses folded into filter combos (`Lane::role -1`), in-line card numbers (hand copy, fetch's library copy;
the memo now keys them), Auras on filter hosts, Auras as order-search enablers, unpinned Utopia Sprawl (the provider's
pick), wild floats in single-payment lines, the tap-ahead entry of ETB untappers (script-form certificate), bare `tfcs`
payments, Arbor Elf / Voyaging Satyr (the engine's re-tap model), scaler growth (a yield arrival through the aura-window
choice), activations (re-tap, blink, Pod victim, `{T}` abilities), and fed-filter activation candidates at Aura arrivals.

## 2. Confusion against the oracle and agreement with the engine (§9.3 items 1-2)

Sea 200 games (`a2-sea200`), H2 oracle shadow, 26,575 plans:

| solver says | oracle pays | oracle refuses | oracle no-new | none |
|---|---|---|---|---|
| payable | 5,907 | 0 | 0 | 0 |
| unpayable | 0 | 32 | 20,636 | 0 |

Agreement with the engine: 26,575 / 26,575 (100.00%); 0 refusals the engine pays; 0 unmodeled.

Five decks (`a5-five20`), H2: see that run's report for the full table. Headline per deck: Jumbo 2,321 agree-payable,
186 refusals of oracle-paid plans (groups R1-R3, R10), 0 unmodeled outside R1; Elves R1 dominates; EDF R4/R5/R11;
AA R1/R2/R6.

H3 sites, Sea (`a2-sea200`, sample 64): `tfcs` 100.00% (973 R9 unmodeled, now modelled), `spwf` 96.98%, `sps` 91.56%,
`ops` 93.15%, `apco` 99.89%, `gate` 99.24%, `consider` 50.55% (the consider "payable" is a colour-feasibility ADMIT,
not a payment; see the caveat above). Every disagreement at `spwf` / `sps` / `ops` is A paying a subset the site
refuses, and every such payment carries a certificate that the engine replays (`pass`): candidate gains, 3,093 +
694 + 227 sampled calls. The 15 `spwf` / 1 `ops` refusals of a site-payable subset were checked with
`MTG_RESOURCE_TRACE` (which replays the engine's own apply on every refusal): the engine's own apply drops the line in
all but the `ops` Overgrowth / Wild Growth / Kiora shape, which was a missing fed-filter candidate (fixed).

## 3. Certificate soundness (§9.3 item 3)

Sea 200 games: 0 false payables in H2 (3,833 certificates pass; the 2,074 `-` are verdicts with no plan to replay);
H3 site certificates: 0 failures after the fixes above. Five decks: the remaining certificate failures are shape-only
(R3, R10: `ScriptShort`, one entry short because the engine makes a payment the per-step rule does not know about) or
R5 / R8 / R11 (a tap the engine refuses). No group is a flow-model error: every one is a certificate-token or
missing-effect issue in one function.

## 4. Flexibility record (§9.3 item 5)

All in `src/ai/manasolve/ResourceSolver.cpp`; compare §5.1 (land Auras ~14 sites / ~700 lines, filters ~10 sites /
236 lines, Sprawl ~6 sites / 250 lines today).

| mechanic | functions touched | lines |
|---|---|---|
| Land Auras (Wild Growth, Overgrowth, Fertile Ground, Trace, Sprawl) | `AuraBonusNow` (on the board, 19), `EffectOfLandAura` (in the line, 43), the aura-window choice: its construction in `BuildLine` (~6) and its two branches in `GroupsFor` (plain host ~20, filter host ~12), `BuildCertificate` (`aura_colors`, ~4), `Search` (moot window for a fed filter, ~5) | ~110 |
| Filter lands, ramp filters, Signets, any-colour filters | `FilterShape` (12), the filter-mode choice in `BuildLine` (~25) and `GroupsFor` (~35), `BuildCertificate` (combo, feed colour, tap order: ~30); one certificate-only engine change: `ApplyPreTapImpl` honours `PreTap::feed_color` for a hybrid filter (12 lines; play never sets the field) | ~115 |
| Utopia Sprawl's colour | `EffectOfLandAura`'s colour branch (pinned colour, else the provider's `EtbChosenColor`, ~10); on the board, `AuraBonusNow` reads `LandAuraProducesFor` (1) | ~11 |

Later additions followed the same shape: Arbor Elf / Satyr = one function (`UntapperLanes`, 21); scaler growth = one
function (`EffectOfScalerGrowth`, 22) that REUSES the aura-window choice (a yield arrival); activations = one function
(`EffectOfActivation`, 51); pain = one function (`PainFaces`, 18) plus one flow feature (alternative faces, `Lane::alt`,
~15 in `RunFlow` / `CapOf`).

## 5. Extra search, for the USER's review (§9.3 item 7)

Measured on Sea 200 games (`a2-sea200`, the cold per-call cost; shares are of the solver's own time) and on the warm run
(`a4-sea-warm`, every call shadowed):

| site | what it decides | fires (share of queries) | leaves median / p99 / max | share of solve time (cold) | why not direct |
|---|---|---|---|---|---|
| order-search | the realised order of the line's ENABLERS (lands, rocks, Auras, reducers, untappers), only when the anchor order fails and the caller asked NearestPayable | 10.1% | 1 / 23 / 719 | 20.9% | order is a permutation, not a flow quantity. ALTERNATIVE ADDED: an order-free relaxation bound (one flow) skips the search whenever no order can pay; it cut this site from 46.9% of queries / 42% of time to 10.1% / 20.9%. Further alternative planned: a topological "enablers as early as their own cost allows" first leaf |
| aura-window | when a land Aura host (and now a growing scaler) taps: before, between or after its arrivals | 20.8% | 2 / 36 / 2,352 | 18.6% | the host's yield is a step function of its tap time; exclusive (one tap). ALTERNATIVE PLANNED for the tail: dominance -- tapping after all arrivals dominates whenever the host is not needed before the last one (one flow test decides) |
| filter-mode | a filter's free {C} vs fed mode, and at which paying position it is activated | 7.6% | 1 / 32 / 784 | 4.7% | the feed is a gain edge (2 units for 1), not plain flow |
| untap-select | which lands a Drake / Cloud ETB untaps (folded by identical land class) | EDF only | -- | -- | a fixed-charge choice for multi-unit lands (§ deviation). R11 may reduce it to the engine's one option |

Each choice is a DFS with the relaxed flow as the bound at every node; a capped budget answers Capped, never a guess.

## 6. Cost (§9.3 item 6)

Per call, Sea (`ns` median / p99 / max):

| site | cold (sample 64) | warm (sample 1) | memo hit (warm) | today's site (median) |
|---|---|---|---|---|
| tfcs | 8.7us / 31.8us / 1.5ms | 4.3us / 22us / 3.0ms | 90.9% | 1.3us |
| spwf | 20.3us / 134us / 5.1ms | 3.2us / 85us / 6.2ms | 76.8% | 263ns |
| sps | 30.4us / 559us / 4.1ms | 1.3us / 7.6us / 148us | 100% | 2.1us |
| apco | 13.4us / 44us / 3.0ms | 2.8us / 30us / 301us | 62.5% | 189ns |
| gate | 19.4us / 104us / 4.0ms | 2.2us / 28us / 6.2ms | 91.9% | (inline) |

Whole-game CPU estimate (H5: game CPU - site time + outer calls x the solver's median at each site): **+128% from the cold
medians, -31% from the warm medians**. The warm figure is the one a real caller would see (every call goes through the
solver, so the memo and the board-part cache stay warm); the cold figure is an upper bound (a 1-in-64 sample never hits
the cache). The truth for a migration is closer to the warm one but depends on how the callers batch their questions.

Cost structure: a cold query is dominated by building the board model (one `HumanPreTapOfferFor` per permanent); the
board-part cache (validated with `MTG_RESOURCE_BOARD_CHECK=1`: 0 mismatches on Sea 200) and the memo (the full model +
line key, including the in-line cards' numbers) make repeat questions on one board cheap. Memo hit rate (warm) 62-100%
by site. The cost is dominated by typical small queries, not a tail; the tail (p99 / max) is the order search and the
aura window on unpayable lines.

## 7. Verdict against §9.4

- Every residual group is local (one effect / choice function or the certificate builder), with small fix sizes (3-60
  lines). R1 is not a model gap (the continuation's casts are not in the query).
- Certificate false payables: 0 on Sea in H2 and at the sites; the five-deck certificate failures are each one of
  R3 / R5 / R8 / R10 / R11.
- The effect model stayed in one place per mechanic throughout (land Auras, filters, Sprawl, Arbor, scalers, activations
  each added or fixed in one function).
- Cost: the warm estimate is below today's sites; the cold one is not. The dominant extra search (order search) has a
  bound in front of it and a planned first-leaf improvement.
