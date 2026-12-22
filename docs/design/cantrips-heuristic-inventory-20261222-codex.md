# Cantrips heuristic inventory — 2026-12-22 Codex

## Ownership and evidence boundary

Objective: inventory inherited, global and provider decisions affecting the original
60-card, 17-name Cantrips list for analyze-deck Stages 5e/5g/6a; identify remaining
evidence. This is a read-only source audit, **not** a policy proposal, measurement
or approval. Owner `/root/cantrips_heuristic_inventory`; same-type backup `/root`
acknowledged repository/tool access at 12:15 UTC and owns the full pipeline.
Owned branch `wip/cantrips-heuristic-inventory-20261222-codex`, persistent worktree
`.claude/worktrees/cantrips-heuristic-inventory-20261222-codex`; only this document
belongs to this agent. Source/profile/matrix/references/other agents' documents
are outside ownership. User deferred Docker compaction; control-mode untouched.

Inspection HEAD `70e3bde6e765bcdbe1d81bc411aadce365e7aaaa`, source tree
`c5ed25910d223138f3fe8d10b24df4d8f9b31d66`. Primary is intentionally old for the
no-trade study. Actual card entries read first, then analysis-Cantrips.md,
implementation/disposition handoffs, CLAUDE.md and authoritative analyze-deck,
heuristic-optimization, MTG rules/AI skills. No builds/simulations launched.
Verified active-turn 25-minute timer: functions cell2 (armed12:14UTC); root cell229
also covers status. These do not promise closed-host survival. Worktree creation session3043 completed.
Current stage: **complete**. Static checks pass, including all five bracket notes
verbatim and both latest USER quotes. Mandatory reference safety command
`python3 scripts/check_references_safe.py`, PID58579/session99242, completed rc0:
222 checkouts/worktrees scanned, every modified/untracked reference protected on
origin or autosave. Active PID waiter cell42 completed; timer cell2 is stopped on
delivery. No owned process remains. This doc-only result is committed/pushed on
the named private branch; parent integrates the document and owns measurements. Next: deliver this document to root; parent owns
remaining measurements and user policy approval.

## Route and assumptions

`CantripsProvider : DeckProvider : GenericProvider` overrides **only** `Name` and
`Certificate` (`src/ai/DecisionProviders.h:470`). No authored judgment hooks, no
Burn/Hinata/Niv inheritance. Certificate `NotAssessed` explicitly needs a bound
covering cast damage, tokens, mana and Ring combat. Route is parameter-derived
from independent cast-damage or metadata-rich token payoffs
(`DecisionProviders.cpp:40098`, route40833). No override does **not** mean no
heuristic decisions.

| Assumption | Actual scope/source | Consequence |
|---|---|---|
| Passive opponent; known library | Goldfish opponent does not block/cast; own library and deterministic shuffle are known. Portent can target dealt opposing library. | Results do not establish hidden-information competitive policy. 2HG cast damage and Ring loss scale per opponent. |
| Second main | `GoldFishRunner.cpp:85` enables it from Fiery's `etb_ring_tempts>0`. | **Not first-main-only**. Main placement searched; any later order/range policy remains user-owned. |
| Owned stack | `GoldFishRunner.cpp:1699-1710` stamps stack ownership for Portent/Ring/cast damage/token keywords/instant DrawSpell+scry. | Actual deck opens cast/response/pre-draw windows. Broad non-owned instant expansion was rejected. Do not extrapolate tested Cantrips scope to arbitrary pools. |
| Depth/budget/horizon | Finite search, provider policy beyond depth/d0; attack and mana-payment exemptions. | Final results must name profile/depth/work budget; budget0 is unlimited. No exhaustive keep/value artifact generated here. |
| Cross-pool combat/priority | Ring level4 loss and delayed blocker-sac use direct shared combat hooks (`Ring.h:119`,196). Goldfish declares no blockers. | Focused tests exist; arbitrary cross-pool response/trigger ordering and a complete interactive opposing-block host are **not certified**, nor legacy unrelated inline cast-draw trigger ordering (analysis ledger final scope). |

## Ordering and fallback (not pruning)

| Hook/path | Behavior for this list | Source / limit |
|---|---|---|
| `ScryKeepOnTop`, `SituationalCardRank`, `TopDispositionPick`, `KeepReorderTop` | Keep nonlands, lands only below2 own board lands. Nonlands otherwise tie. Ponder/Portent default wanted-first, shuffle if none wanted; scry keeps in look order. | `DecisionProviders.cpp:2789`,3110; `DecisionProvider.h:910`,2875; `SpellEffects.h:60674`. Candidate0/tie/d0/horizon, **not** firm scry prune. Ignores hand lands/colors/castability/payoff saturation. |
| `LookTakeRanking` | Sleight defaults to situational rank, stable look order. | `DecisionProvider.h:333`; `SpellEffects.cpp:1657`. Full distinct-choice fan; cap=-1. |
| `PutBackRanking` | Brainstorm orders from own cleanup shed order, appends omitted indices. Candidate0 puts back two expendable cards, less expendable on top. | `DecisionProviders.cpp:5189`; header1005. Full ordered identity-class fan; single-candidate false. No Cantrips readiness/scoring/fan-cap opt-in. |
| `CastOrderRank`, cheapest within tier | Clean sets: creatures10, Manamorphose ritual15, others20; tie cheapest first. Cantrip/other breakpoint sets opaque, not simply static-rank sorted. No tier2 promotion (provider false; global IDEAL_ORDER defaultoff). | `DecisionProviders.cpp:10769`,10835,10963; header1979,4501. Actual order/mining evidence required before authoring Cantrips ranks. |
| Response menu | `RankedUpkeepResponses` stamps order only; pass/resolution before spell/activation entries. | `UpkeepPriority.h:41`,238. Full searched host versus permitted first-only d0/horizon must stay distinct. |
| `ManaSourceRank` | Scarcity-first payer: mono10/dual20/filter25; fixed Karoo U+R bundle; live-payment scarce-color hold may preserve sole U/R provider across draw breakpoint. | `DecisionProviders.cpp:11441`,11518,11646,11720,11835. Payer order; **no game-search mana axis**. Manamorphose prices ≤25 concrete pairs before draw with line reservation. Inspect real split/same-color and post-draw U/R demand. |
| `ShouldAttackWith`, `LegendKeepIndex` | Attack all eligible (true); default legend survivor oldest/first. | `DecisionProviders.cpp:10117`; header5118. Search legend fans exist. One printed Talrand avoids duplicate printed copies, but designated Guttersnipe/Drake can meet a same-name body, so live legend tests remain relevant. |
| `BounceLandCandidates` | Boilerworks ranks spare Karoo/aura, tap/replay tempo and color coverage under existing user bounce rule. | `DecisionProviders.cpp:7699`. Sort keeps legal list; separate narrowing below. Bracket's “prefers tapped” is incomplete modern doctrine. |
| `LandEntersUntapped` | Shared shock heuristic unchanged: Steam Vents normally pays when entry context allows, legally affordable and life remains>0. | Header5710; `SpellEffects.h:60092`,60195. Human entry chooser offers choice. Sulfur Falls subtype test is rules execution. Do not claim every autonomous entry is searched. |

## Actual narrowing and inherited limits

| Surface | Removed/pre-decided space | Required evidence |
|---|---|---|
| `SearchesFixedBurnTargets=false` | Autonomous Bolt defaults opponent face rather than full legal player/creature target axis. Human/unpruned full. False `PrunesOwnFixedBurnTargets`/`PrunesPassiveBurnTargets` does not undo separate false opt-in. | Header360. Default versus `MTG_UNPRUNE=fixedburntarget`, per-game. Inspect friendly burn/Ring/legend interactions; viewer full menu is not autonomous full search. |
| `BounceSearchCandidates` | Excludes Karoo/aura when another return exists; one user-rule tapped/replay/color-safe pick; same-name/replay folds; final max**3**. | `DecisionProviders.cpp:9338`,9400,9465; header5043. `MTG_UNPRUNE=karoobounce` bypass returns full ranked legal set. Turn-axis host also uses width3 (`TurnSolver.cpp:111733`,118421): establish whether oracle truly opens >3 distinct returns. Human all legal. |
| Cantrip-first | Stable partition may-precede→cantrips→rest constrains represented relative order. Manamorphose allowed ahead as funding; Talrand/Guttersnipe/Fiery as payoffs; Bolt generally after cantrips. | `TurnSolver.cpp:42429`,42528,42596. `MTG_NO_CANTRIP_FIRST=1` off arm, plus full-order oracle. Payoff permission is necessary, not proof of every useful interleaving. Nearby Guttersnipe “NOT REPRESENTABLE” comment predates live param check. |
| Probe Phyrexian dominance | Mana/life twins offered (`LifeOnlyPhyrexianCast=false`); jointly payable mana twin can prune life subset, with exceptions. | `TurnSolver.cpp:27798`, `MTG_PHY_DOMPRUNE` defaulton; human bypass. Cantrip draws introduce uses of freed U after initial enumeration: compare flag0 and inspect Probe→new spell continuations. Card-note weak-dominance claim alone is not Cantrips proof. |
| Cleanup | `CleanupDiscardCandidates` is **full hand ranking**, eligible high-MV first, required pieces/staged last. But inherited `CleanupDiscardSearchWidth=1` + default `MTG_DISCARD_NODE=1` retire legacy trial loop; real/rollout cleanup normally takes front absent searched pin. Multi-shed pins first only, rest ranking. | `DecisionProviders.cpp:5131`; `SpellEffects.h:703`,866; header4115; `AIEngine.cpp:770`,13509,13547; `TurnSolver.cpp:96278`,114611. Full returned list does **not** prove actual full-hand search. Census/labels/inverse-bound owed; no bucket authored/adopted here. |
| Ring loot | Owned searched receipt previews draw and enumerates every legal physical hand card; each receipt independent. Unpinned d0/horizon uses cleanup ranking with **nullptr required-pieces**, reversible by NONCLEANUP_SHED_WORST. Physical pin wins; human all legal; staged excluded. | `UpkeepPriority.h:193`; `Ring.h:146-194`. Own resolver, **not** `ChooseNonCleanupDiscardIndex`. Opponent view adjusted before rank. Cleanup labels/traces do not establish this site's quality. |

Other relevant inherited defaults are neutral: `ShouldCastDrawEngine=true`
(`DecisionProviders.cpp:9539`), `ClassifiesMainPhases=false` (header3789),
`MayDeferToPostCombat=false`, `RestrictsMain2Casts=false` (header3867-3890),
`LandDropCastOrderRank=-1`, `PreferHoldLandDrop=false`, `LandPlanTieKey=-1`
(header2847: generic develop-first tie, not a restriction). `CastOrderActionRank`
passes through, `CastOrderTotalByName=false`, `ArrangeCastOrder` is a no-op
(header2011-2031); equal rank/cost casts therefore retain plan order. Thus no Cantrips main-phase
whitelist or declared land slot. At d0, `LandDropAfterDrawEngine=false` and
`LandDropAfterHandLandTutor=false` (header2818-2829) favor ordinary land-first;
searched play has its own held-drop plans. `MayDeclineAttack=false` (header2795)
means no attack/hold fan here; attack exemption and passive opponent justify the
normal attack-all assumption, but Ring-trigger benefit makes its scope explicit.

No matching cards for tutor/fetch/X/cycling-source/Vial/equipment/sacrifice/pump or
foreign archetype hooks. Generic activated `ShouldConsiderDig` is **not** Sleight's
`dig_look/dig_take`; do not mislabel it a Sleight prune. Default firm scry/order,
reorder, putback and cantrip-plan restrictions inactive: ScryVerdict=-1,
ScryKeptOrder=false, ScryChainSingleCandidate=false, ReorderSingleCandidate=false,
ReorderKeepShuffleOnly=false, PutBackSingleCandidate=false, CantripPlansActive=false,
CantripFanCap=-1, LookTakeSearchCap=-1. Identity/name/class folds preserve
interchangeable outcomes; Ring object identity must remain represented in keys.

## Bracket notes — verbatim frozen-source inventory

Five entries below carry brackets. Ponder/Brainstorm “one per plan” describes only
legacy non-owned axes (`TurnSolver.cpp:115862`,116008 now gates them on
`!stack_rules_observable`). Cantrips instead creates fresh full-width SpellResolve
for **each** receipt (`UpkeepPriority.h:145-188`), backed by actual repeated solves
`test/unit/test_cantrips.cpp:336` and final implementation ledger receipts.
Brainstorm's blanket main-only/empty-stack and “this deck does not play main2” are
also stale for this owned pool. Scope the historic text, do not infer a certified
broad non-owned repair. Parent notified; no DB mutation by this audit.

### Ponder

> [Modelled as cast_reorder 3 then draw 1 (NOT scry -- Ponder cannot bottom cards): keep all three on top in a chosen order and draw the first, OR shuffle the library and draw fresh (ReorderTopOrShuffle, shared by the executor and the rollout; the shuffle is the deterministic ShuffleAfterSearch, so the search knows the post-shuffle library -- the engine-wide known-library simplification). The DISPOSITION is SEARCHED: the Ponder order axis (TurnSolver PonderOrderAxis, under MTG_PONDER_AXIS, default ON) fans one plan variant per disposition -- every order of the looked-at cards plus the shuffle, 3! + 1 = 7 with three cards (TopDispositionCandidates; index 0 is the provider's default = the base plan, its duplicate dropped) -- pinned through g_scripted_reorder_choice and consumed at the reorder itself, so an earlier scry look in the same plan cannot eat it. ONE Ponder is varied per plan; a second Ponder in the same plan resolves by the provider's default disposition (generic: wanted cards first by ScryKeepOnTop, shuffle only when none is wanted). A deck provider may narrow the fan only by its own rule -- ReorderKeepShuffleOnly (keep-in-the-rule's-order vs shuffle) or ReorderSingleCandidate (the rule's pick alone); the generic provider does neither. HUMAN PLAY: no plan fan; the `reorder` decision (g_play_top_chooser) at resolution offers every order and the shuffle.]

### Izzet Boilerworks

> [Karoo bounce land: enters tapped, makes 2 mana ({U}{R}: ONE OF EACH colour per tap, never two of either -- ManaPayment's Karoo bundle), and on ETB returns one of your lands to hand (BounceKarooLand prefers a tapped land so no mana is lost this turn; the returned land must be replayed, the real tempo cost).]

### Sulfur Falls

> [Check land: enters untapped iff a controlled land has subtype Island or Mountain (checkland_subtypes, evaluated in the shared LandWouldEnterTapped predicate so enumeration pricing and the real drop agree -- the Rootbound Crag / Clifftop Retreat precedent). Only basic-typed lands count: Spirebluff Canal, Cascade Bluffs, Ferrous Lake and the depletion lands have no land types, so they do not enable it. Fully modelled.]

### Gitaxian Probe

> [draw_spell draw 1. PHYREXIAN MANA MODELLED (the Birthing Pod machinery, no new params): the parser bakes {U} into the flat pips (MV 1) and records ManaCost::phyrexian metadata; CollectActions' phyrexian post-pass emits a pay-2-life twin with the cost stripped to {0} (Action::phyrexian_life; plan_signature #P keeps the branch), so mana-vs-life is a real search branch (paying life frees a blue source for Niv-Mizzet). Life-gated at emission and at both apply sites: the twin exists only at life > 2, so it never pays to 0. SubsetPhyrexianDominated prunes a life-paid subset whose full-mana twin is jointly payable (weak dominance, off in human play). 'Look at target player's hand' is information only: the dealt opponent hand (every non-legacy deck deals the opponent a library and hand) is not read by any card or decision here, and the search is clairvoyant about our own; nothing changes state, so it is not modelled (goldfish-inert, PROVISIONAL). 'Target player' is a bare player target: always legal, never a decision.]

### Brainstorm

> [draw_spell draw 3 + put_back_from_hand 2: the shared ResolvePutBackFromHand (SpellEffects.h) runs INSIDE the resolution in both worlds (EffectHandler::ResolveDrawSpell, TurnSolver apply_one's DrawSpell branch), right after the three draws and before anything else -- the draw breakpoint, and every 'whenever you draw' trigger, which waits for the spell to finish resolving (CR 603.3) and so finds the two cards on top. WHICH two and in WHAT order is SEARCHED (Plan::putback_choice): one plan variant per candidate of PutBackCandidates -- every distinct ordered selection of hand cards, identical copies folded (identity class: same card, same staged/impulse state, same side of the live m1_hand snapshot), PROVIDER-ORDERED by DecisionProvider::PutBackRanking (default: the deck's cleanup shed order; candidate 0 = the two most expendable, the less expendable on top). Donate autonomous play now uses a bucket-ranked single-pair cap with a next-draw amendment for uncastable combo pieces; human and unpruned play retain the full fan. The fan width is an upper bound on the resolution's candidates (the predicted post-draw hand; a same-plan shuffle/tutor uses the class-blind bound); a too-wide index clamps onto the last candidate -- a sibling's exact apply, declined before it runs by the put-back fold (PutBackFoldMemo, MTG_PUTBACK_FOLD). Inside a breakpoint continuation the pin rides ContPins. ONE put-back is pinned per plan; a second Brainstorm in the same plan takes the provider default (the Ponder axis's shape). HUMAN PLAY: the `dig` chooser is asked twice ('Brainstorm (put back: top)', then '(put back: second)'); mandatory, -1 takes the default. INSTANT TIMING (PROVISIONAL fold): cast only in a main phase with an empty stack. Against a passive opponent nothing happens between windows except our own steps: an upkeep (pre-draw) Brainstorm is weakly dominated by the main-phase one (the main-phase cast can reproduce its exact hand and library -- put back the would-be draw step card and the same second card, in the same order -- and also sees one more card); an end-of-turn/opponent's-turn cast equals a cast at the end of our own turn, i.e. a post-combat main, which this deck does not play (main-2 placement is a USER question); combat adds information only through a combat-damage draw trigger (Curiosity on an attacker, a Tandem Lookout pair), where a post-combat Brainstorm could differ -- but with those pieces out the Niv-Mizzet loop is already live. 'In response' windows gain nothing (our own spells only).]

## Additional global enumeration ordering

`EnumGroupCap()` inherits12 (`DecisionProvider.h:3730`), with provider situational
rank determining the first tranche. This is not safely described as “at most12
unique card names”: hand-index groups and payment alternatives must be counted
from actual enumeration. Default `MTG_GROUP_WAVES=1` restores deferred tranches
while budget remains, and every tranche at unlimited budget
(`TurnSolver.cpp:65652-65677`,110055). Thus the default searched route is budget
ordering, while disabling waves creates actual loss of coverage. Breakpoint waves
similarly defer spending and must not be confused with a permanent beam. No claim
that either is inactive for Cantrips without census. The default plan-space bound
262144 also defers excess groups through these waves (`TurnSolver.cpp:65890`);
record actual tranche/candidate counts before attributing a slow game to judgment. `MTG_UNPRUNED`/groupcap oracle
also changes budget allocation, so a fixed-budget loss in the wider arm is not
proof the narrower rule is correct; d8 b0 movers establish recovery.

## Required measurements and suggested later commands (NOT run here)

Parent should perform these after final exact-source optimized build/profile and
cost admission, through the root-owned heavy lane. Keep same deck, list, profile,
format, seed+game_index, budget and executable on both arms. Do not regenerate
mulligan/value artifacts. Use all available CPUs for actual batch runs and record
source/test stamps. No reference or primary checkout mutation is needed.

1. **5e accuracy:** default vs full cast-order oracle (`MTG_SEARCH_ORDER=1`), full
   unpruned reference (`MTG_UNPRUNED=1`) and isolated
   `MTG_UNPRUNE=fixedburntarget` / `MTG_UNPRUNE=karoobounce`. Compare with/without
   cantrip-first (`MTG_NO_CANTRIP_FIRST=1`) and Probe prune
   (`MTG_PHY_DOMPRUNE=0`). Separate each mechanism from global budget churn. Count
   actual reached karoo ranks: provider bypass is not sufficient when pin stride3
   remains. A >3 legal target fixture can establish that coverage without a batch.
2. **5g mining:** ≥2 disjoint seeds, first300 games/seed to establish cost, then
   ~500/seed if useful ORDER support remains sparse. Inspect ORDER, INCLUSION,
   LAND/FETCH reports; repeated cantrip breakpoints and payoff-before-cantrip may
   make static ranks inappropriate. Leave high-conflict/setup cards searched.
   Do not auto-encode any mined rule. Parent's source correction or later behavior
   change must be reflected in frozen receipts.
3. **Discard:** `scripts/analyze_deck.py decks/Cantrips/Cantrips.cod
   --discard-analysis` is the established evidence route after profiling. Collect
   real `MTG_TRACE=discard` and `MTG_SHED_STATS=1`; legacy label config is
   `MTG_DISCARD_NODE=0 MTG_DISCARD_TRACE=1`. Count **cleanup and Ring loot separately**,
   plus d0 vs searched depths. Invert cleanup with `MTG_SHED_WORST`, Ring/horizon
   with `MTG_NONCLEANUP_SHED_WORST`; latter cannot alter physically pinned in-window
   loot and measures only fallback's downstream influence. Zero delta is headroom
   evidence on observed sites/seeds, not an implemented or approved bucket policy.
4. **User-owned later work:** only after labels/rates/bounds exist, parent authors
   best-shot complete quota-first/net-board policy, reports rationale and doubts,
   measures held-out noninferiority and obtains user approval. Current inherited
   setting is not an agent decision to “leave generic.” This inventory intentionally
   neither authors nor adopts buckets/order/ranges.

Example exact engine commands for **later** use (run from parent's final frozen
worktree; `BIN` must be its matching optimized PGO binary, not this doc tree):

```bash
MTG_DUMP_WINS=1 MTG_FD_ORACLE=1 "$BIN" decks/Cantrips/Cantrips.cod \
  --profile decks/Cantrips/Cantrips.profile.json --games 300 --seed 2002 \
  --depth 5 --budget-ms 3000 --threads "$(nproc)" 2>logs/cantrips-default.stderr
MTG_DUMP_WINS=1 MTG_FD_ORACLE=1 MTG_UNPRUNE=fixedburntarget "$BIN" \
  decks/Cantrips/Cantrips.cod --profile decks/Cantrips/Cantrips.profile.json \
  --games 300 --seed 2002 --depth 5 --budget-ms 3000 --threads "$(nproc)" \
  2>logs/cantrips-fixedburn-full.stderr
```

The sample above demonstrates flags; parent should pool independent jobs through
its manifest/lock rather than spawn competing big processes. Process-global
`MTG_UNPRUNE`, `MTG_SEARCH_ORDER`, PHY_DOMPRUNE and NO_CANTRIP_FIRST require the
appropriate homogeneous engine invocation unless an existing per-job slot exists;
never put an unknown flag in manifest `flags` (parser rejects it). Outputs may be
interleaved with multiple workers: pair `[win]` rows by game index, never line order.
A single-thread output is useful only for a specific ordered-trace repro, with that
exception recorded.

Cleanup and Ring inverse arms already **are per-job flags** (`HeuristicArm.h:47`,95)
and belong in one pooled batch. An example pair (repeat per depth/seed/format):

```json
{"jobs":[
 {"name":"ring-rank","deck":"decks/Cantrips/Cantrips.cod","profile":"decks/Cantrips/Cantrips.profile.json","games":300,"seed":2002,"depth":5,"budget_ms":3000,"max_turns":15,"flags":{"MTG_NONCLEANUP_SHED_WORST":false}},
 {"name":"ring-inverse","deck":"decks/Cantrips/Cantrips.cod","profile":"decks/Cantrips/Cantrips.profile.json","games":300,"seed":2002,"depth":5,"budget_ms":3000,"max_turns":15,"flags":{"MTG_NONCLEANUP_SHED_WORST":true}}
]}
```

Use the same parent-approved max_turns on every arm (15 above is an explicit
example, not a new final-setting decision). Standard and 2HG jobs must carry their
actual starting_life/opponent_heads. For a pooled mining manifest with≥2 seeds,
300–500games/job and matched profile, invoke:

```bash
MTG_DUMP_EWINS=1 MTG_SEARCH_ORDER=1 MTG_DUMP_EWINS_TURN=0 \
  "$BIN" --batch logs/cantrips-mining-manifest.json --threads "$(nproc)" \
  >logs/cantrips-mining.out 2>logs/cantrips-mining.ewins.jsonl
python3 scripts/analyze_earliest_wins.py logs/cantrips-mining.ewins.jsonl
```

`mine_heuristics.sh` documents the same Stage5g recipe but currently hard-codes
`build/Release/mtg` and loops seeds serially (`:47`,58); do not accidentally run a
stale Release binary or silently use it for a long run. The parent can use the
matching PGO direct manifest route above without editing the script.

For each slower/lost searched game, record first differing executed decision and
`MTG_ORDER_TRACE=1`, `MTG_TRACE=search`, `MTG_FD_ORACLE=1` classification. Reproduce a
batch indexN from seedS with seedS+N and game-indexN (or N%10 for legacy opponent
spawn-only recipe; do not substitute seedS). Recheck at `--depth 8 --budget-ms 0`.
An unexplained slower searched game is unresolved evidence even when mean improves.
All proposals need with/without per-game A/B, cost benefit, held-out confirmation
and the applicable user sign-off; no unmeasured width/cap or lossy beam adoption.

## Status at delivery

Static inventory complete. Accuracy A/B, mining, site-rate/label analysis and
held-out discard/order evidence are **UN-RUN by this agent** and remain parent
workflow, not user questions. Parent has resolved the stale bracket scope finding
with metadata-only commit `cfa738376049ed347a80b505a47d7292c60d98d6` (source
`e3a012a5055ea78c55f941f6811072fc51018025`): rules-text prefixes/all other fields
parse-identical, Ponder/Brainstorm notes scope legacy axes and describe owned
per-receipt priority. Verbatim old notes above are preserved as c5ed audit
provenance; **do not report this documentation defect as still open**. No behavior
change invalidates this source-path inventory, but measurements must use root's
final stamp. Full Cantrips correctness/performance/admission is not claimed here.

## New user direction received during finalization (supersedes policy-preparation notes)

Parent relayed this USER instruction verbatim after the initial inventory commit:

> Please continue autonomously overnight, continuing with Cantrips if the other work finishes. For Cantrips I suspect we'll need significant prunes. We should also have a discard heuristic we use as part of those prunes for the cantrip spells just like in other decks. I recommend that we ensure we have a bucket for at least one Guttersnipe (best in goldfish) or Fiery Inscription between battlefield and hand with Talrand as backup for this spot. Then we keep enough land for this turn and next turn if we already have enough cantrips in hand to use up our remaining mana or up to 3 mana total whichever is greater. (note that while going off and are close to winning it is probably worth skipping out on keeping mana for next turn in an attempt to squeeze out enough cantrips, so this is the case we need to be careful of) I recommend prioritizing "free" cantrips like Manamorphose and Gitaxian Probe. Lightning Bolt can also be solid, particularly if we have an even number because that saves us casting 3 spells, but I figure in a good chunk of cases we would want mostly cantrips (and particularly good ones like Brainstorm, Ponder and Preordain) filling the rest of the space since we need to keep the chain going once we land our threat. If we have extra space or limited keep options we can keep a second card that triggers on cast to reduce the number of spells we need to win.

This is now the user's keep-policy framework. The earlier generic “unapproved
bucket preparation” wording records the pre-instruction evidence boundary; it is
**not** a reason to ask the user to restate or reapprove the given framework.
Root owns translating it to measured provider behavior after baseline/evidence;
this agent's assignment remains doc-only hook mapping. No source implementation
or activation/adoption has occurred here. Root remains active overnight owner,
with the host-continuation limit stated above.

### Concrete reuse map for root's implementation/evidence stage

Build one Cantrips-local, const visible-information helper that returns retained
physical cards/role deficits/total shed order from **board + hand + currently
revealed candidates**, with current usable U/R mana, life/payoff damage and chain
capacity. Guttersnipe/Fiery quota is **shared net of board and hand**, Talrand fills
its backup role; second payoff is overflow/opportunity, not a second required
copy. “Free” Probe must still account for life, Manamorphose for its upfront
{1}{R/G}; near-lethal land-reserve relaxation is the explicitly flagged uncertain
state, so preserve strategically distinct candidates while measuring it. Do not
read unrevealed library to decide that a chain will succeed.

| Consumer | Existing hook(s), minimum wiring | Important implementation check |
|---|---|---|
| Cleanup and Ring fallback | `CleanupDiscardCandidates` + `CleanupDiscardShedOrder`, route preferred shed order through `CleanupDiscardRankingWithOrder`; Ring already calls candidates with nullptr. | Return1 for heuristic decision if that is adopted; retain full shed order for other consumers. Audit `CleanupDiscardShedStable` whenever quota/state changes after shedding; required/staged protection stays shared. Ring searched physical menu remains separate until explicitly narrowed through a provider decision interface. |
| Brainstorm | `PutBackRanking`; optional `PutBackRankingPerCard` for fresh quotas after first selected card. `PutBackSingleCandidate` only if measured single-pair policy warrants it; full strategy plans can instead use scored hooks below. | Putback is delayed redraw, not discard; order next2 cards for actual known next draws and visible shuffle opportunity. Avoid treating the currently resolving Brainstorm as still held/fuel. |
| Sleight | `LookTakeRanking` from shared keep desirability; `LookTakeSearchCap` is the explicit narrowing hook. | Mandatory take1; bottom unchosen, no draw event. Cap1 is a real prune and needs isolated A/B. No activated-dig gate. |
| Opt/Preordain | `TopDispositionPick` for whole revealed set, `ScryKeepOnTop`/`SituationalCardRank` for shared fallback ordering; measured `ScryVerdict` and `ScryKeptOrder` can restrict alternatives. | Per-card firm verdict cannot alone allocate one open quota among duplicate revealed cards: both look individually needed. Evaluate whole kept set, or retain ambiguity. No new permanent global cap. |
| Ponder/Portent | `TopDispositionPick`, `KeepReorderTop`, `ReorderKeepShuffleOnly` (rule's chosen order vs shuffle). `ReorderSingleCandidate` only where user rule/evidence settles both. | Ponder draws1 now; Portent draws next upkeep and may inspect opponent library: own keep buckets are not an opponent-library policy. Human/unpruned stay full. |
| Shared reorder/putback strategy pruning | `CantripReadinessOf` + `ScoreTopDisposition` order outcomes; `CantripPlanOf`, `CantripPlansActive`, `CantripFanCap` keep best fulfillment per genuinely distinct plan (`DecisionProvider.h:1137-1192`). | Existing scored-plan machinery covers reorder/putback, **not** Sleight/scry wholesale. Keep shuffle branch and preserve near-lethal reserve-vs-chain ambiguity; don't replace distinct plans with arbitrary topN. `CantripOrderKey` must include every read state/arm; verify cache by MTG_CANTRIP_RANK_CACHE_VERIFY. |

Existing Donate examples at `DecisionProviders.cpp:89150-89220` demonstrate one
bucket helper shared across TopDispositionPick/KeepReorderTop/ScryVerdict/
ScryKeptOrder/PutBackRanking, and explain the duplicate-open-slot caveat.
Cyclone-style scored-plan hooks provide richer strategy separation when needed.
Borrow interface patterns, **not another deck's quota/ranks**. Each consumer
restriction needs its own lever/evidence attribution; changing cleanup ranking
also changes inherited Brainstorm/Ring fallback, so isolate the arms before
claiming which consumer improved. No change to cast order, main placement, mana
allocation or reference files follows automatically from this keep-policy request.

### Final user clarification — exactly three buckets (authoritative)

> So it is 3 buckets: Up to 1 threat, 0-3 mana, (depending on whether we have played a land drop) and 3-7 cantrips/bolt filling in the rest of the space if possible. If there aren't enough available then we keep the second threat and then more mana.

This supersedes any inferred unconditional three-mana floor in the earlier
instruction. There are exactly3 buckets: up-to1 primary threat net of battlefield,
0–3 mana depending on board and land-drop state, chain cards/Bolt filling remaining
space (3–7 when available). Only after shortages, keep second threat and then extra
mana. Earlier free/quality preferences and caution around near-lethal mana reserve
remain applicable. Root saved the same ruling in the main analysis ledger. The
hook map above is unchanged; its helper must implement this exact three-bucket
framework rather than invent additional mandatory role buckets.

Final narrow handoff: only this document changed; source tree remains c5ed. No
builds, simulations, source/profile/matrix/reference edits, or heuristic adoption.
Root has the shared keep-policy hook map and exact latest three-bucket direction.
This narrow goal can complete independently of parent’s ongoing Cantrips goal.
Await a fresh bounded prototype followup before taking source ownership.

### Latest user clarification — total mana and small hands (final authority)

> But we always make sure that we have 3 mana and a threat. It is only when we already have these out and have already spent our land drop that we start freeing up all of the space for more cantrips and bolts. Importantly here, we want to use this rule for Brainstorm and such, so it needs to function well even when we have a smaller hand. That is where it becomes crucial that we keep very few lands and other threats.

This resolves the preceding mana-floor ambiguity: protect one threat and **three
TOTAL mana across battlefield and retained hand**, not three hand lands. Once both
are on the battlefield and this turn's land drop has been spent, their hand-space
quotas can fall to zero. Before the land drop, retain the needed current drop.
Exactly three buckets remain; apply them to the **actual smaller post-effect hand**
(including Brainstorm after putting two back), not a fixed seven-card template.
Earlier free-cantrip/quality/Bolt preferences and the user's near-lethal caveat
remain evidence targets. Parent's top analysis ledger contains the same full quote.
The shared helper's inputs/retained-set simulation in the hook map must reflect
this final authority; earlier numerical interpretations in this historical audit
are superseded. No source policy implementation or activation by this agent.

Clarification followup ownership: root remains same-type backup; 25-minute active
ownership timer functions cell51 is armed during this doc-only followup and stopped
on delivery. Prior reference scanner completed rc0 before the initial push; this
followup changes only the same document, with no reference/source edits.
