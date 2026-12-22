# Life-resource audit — 2026-12-22

## Ownership and handoff

- Objective: read-only adversarial Stage 5 verdict on whether a life-only mana-payment difference can change a goldfish win; distinguish legal constructed input from normal-payer reachability.
- Owner: Codex `/root/cantrips_life_audit`; same-type standby `/root/continuity_backup` acknowledged repository/tool access and 30-minute monitoring at 06:16 UTC.
- Current stage: sourced read-only verdict complete and handed to root; implementation/execution belongs to root. Concrete Codex goal completed after document commit and verification at 06:22 UTC. Reference-safety scan completed successfully; no source/build/game execution was performed.
- Active-turn status timer: functions cell 3, armed 06:16 UTC, 30-minute recurring notifications. Verified yielded/running response; stopped after this bounded audit completed. This timer does not survive a finalized/closed conversation; standby supplies active-session coverage only. No claim of durable overnight continuation.
- Commands/processes: read-only `rg`, `sed`, Python JSON/HTTP requests only; no owned build or engine process. Root reports PGO PID 1312120 and unit PID 1313155 active; do not touch them.
- Frozen source reference supplied by root: `a7bb2d71` (code `7cbda1aae`, life lever `9e53dc447`). Known counter UB (`kKinds=9` versus new kinds 9/10) belongs to root/performance agent; no pre-repair performance claim here.
- Owned file: this document only. All source, other docs, shared index changes, long runs and root integration belong to other agents.
- Next action for root: add the small constructed outcome fixture below against the repaired-counter source, execute it, then interpret the independently owned life-guard measurement. No test/build/game was executed by this audit.

## Verdict

A life-only difference can change a goldfish win: life can buy a Phyrexian spell whose cast trigger is lethal. A concrete 3-versus-2-life example exists entirely with implemented cards. This refutes the universal claim that all life-only changes are win-clock inert. It does **not** establish a default-engine or Cantrips game regression: the constructed state deliberately supplies a legal painful payment, and the default payer already has a separate fix for that exact payment.

The original candidate with Probe already in hand is insufficient to establish best-play harm: cast Probe before the expensive payment and win in both states. Use Wall of Blossoms to draw Probe only after the first payment. Likewise, casting a {1}{G} creature with no draw leaves Probe accessibility unexplained. Devoted Druid is absent from the current card database and is unnecessary here.

## Verified card facts

Read the local `src/cards/data/cards.json` entries before reasoning. Fetched live named-card JSON with `curl -sS -A MagicDeckTester/1.0` on 2026-12-22; Python urllib and browser API access failed, whereas curl succeeded. Read live mana cost, type line, Oracle text and P/T for all six cards below.

| Card | Relevant verified fact | Live source |
| --- | --- | --- |
| Brushland | Separate painless {C} and damaging {G}/{W} modes; colored mode deals 1 damage to its controller. | [Scryfall](https://scryfall.com/card/bro/259/brushland) |
| Wild Growth | Enchants a land; its mana trigger adds an additional {G} when that land is tapped for mana, including its {C} mode. | [Scryfall](https://scryfall.com/card/mkc/195/wild-growth) |
| Wall of Blossoms | {1}{G}, 0/4 defender; its own entry draws a card. Local `etb_self_draw=1`. | [Scryfall](https://scryfall.com/card/tdc/277/wall-of-blossoms) |
| Gitaxian Probe | {U/P}; payment can use {U} or 2 life; sorcery that looks at a player's hand and draws a card. | [Scryfall](https://scryfall.com/card/nph/35/gitaxian-probe) |
| Guttersnipe | Cast trigger on your instant/sorcery deals 2 damage to each opponent. Local `cast_trigger_instant_sorcery_damage_each_opponent=2`. | [Scryfall](https://scryfall.com/card/hoc/196/guttersnipe) |
| Voyaging Satyr | {1}{G} 1/2 with a tap ability untapping a target land. A copy deeper in the deck can justify the no-trade capability without supplying a live untap in this position. | [Scryfall](https://scryfall.com/card/cn2/195/voyaging-satyr) |

## Exact legal constructed position and continuation

Use our postcombat main phase, empty stack, our life 3, opponent life 2, no floating mana. Our hand contains only Wall of Blossoms. Our library begins with Gitaxian Probe and has at least one additional card; any Voyaging Satyr is deeper in the library. We control Brushland enchanted by Wild Growth and a tapped Guttersnipe. Every other mana source is tapped; no live untapper or other activated way to draw, untap or deal damage exists. The land drop is already spent. No damage prevention, life lock, replacement draw, cost modifier or other watcher is present.

This is a legal goldfish position independent of opponent actions. For example, cast Growth before Guttersnipe enters; over enough earlier turns, seventeen damaging Brushland activations leave us at 3 and nine unblocked Guttersnipe attacks leave the opponent at 2. Make the ninth attack this turn, leaving Guttersnipe tapped; the Wall has not been cast yet. Prior red-producing sources can now be tapped. Their earlier play or arbitrary mana use supplies no current alternative kill. This is a card-rules reachability description, not an executed shuffle or optimal prefix.

1. Cast Wall of Blossoms for {1}{G}. Compare two legal payments from exactly the same initial position:
   - Painful: Brushland produces {G}, deals 1 damage to us, Growth adds {G}; spend {G}{G}. Our life becomes 2.
   - Painless: Brushland produces {C}, Growth adds {G}; spend {C}{G}. Our life stays 3.
2. Both end with the same sources tapped, no floating mana and Wall on the battlefield. Wall's ETB draws Probe. The complete positions differ only by our life total.
3. At 3 life, cast Probe by paying 2 life, leaving 1. Guttersnipe's trigger resolves above Probe and deals lethal 2 to the opponent. Probe need not resolve or draw.
4. At 2 life, paying 2 life is a **legal Magic payment**, but it leaves us at 0: we lose to state-based actions before Guttersnipe's waiting trigger is put onto the stack. The engine instead refuses/omits that losing Phyrexian branch. We have no {U}, no attack left and no other accessible kill this turn. Waiting fails to reproduce the preserved-life line's current-turn win.

The distinction in step 4 matters: `life > 2` is the engine's survivable-action admission condition, not the rule for whether a player can legally pay life equal to their total.

## Rules timing

The [current official Comprehensive Rules](https://media.wizards.com/2026/downloads/MagicCompRules%2020261106.txt), effective 2026-11-06, were opened from the [Wizards rules page](https://magic.wizards.com/en/rules).

- CR 605.3b/605.4a: Brushland's mana ability and Growth's triggered mana ability resolve immediately; Growth's additional green can pay this same bill.
- CR 118.3/118.3b and 119.4: paying life subtracts it; equal-total life payments are permitted. Two life can therefore pay Probe at life 2.
- CR 601.2g–i: mana activation and all payments precede the completed cast event. Guttersnipe triggers after the Probe payment.
- CR 117.5, 704.3 and 704.5a: check state-based actions before putting waiting triggers onto the stack; a player at zero loses. Guttersnipe does not rescue the player who just paid to zero.
- At life 1 after the successful cast, there is no own-life loss; the cast trigger goes above Probe, resolves first, and reduces the opponent to zero.

## Refinement domain and limits

`manaoracle::RefinePayment` is public (`src/ai/ManaOracle.h:375`); the existing constructed life tests are `test/unit/test_mana_oracle.cpp:1627` and `:1655`. Build the painful `post` with `ApplyEnginePreTap` naming Brushland's green face and `PayCostFromFloat`. For Wall the public refine call must use **for_creature=true**, creature_ability=false; the existing simple tests use false because their bill is abstract. Set `deck_has_land_aura=true`, attach Growth by actual card number, and set/stamp `deck_has_mana_untapper=true`.

For these input boards the sole usable source class has maximum net output 2. The bill is 2, with zero pre/post float, so `suffix_max[0] == made == 2`. Neither source face gains life/energy, and its maximum net is positive. With life guard disabled, the bound can skip the otherwise valid same-tap, same-float, +1-life improvement. With the strict life guard, the spent life veto retains refinement. Direct acceptance ranks the higher-life candidate as strictly better (`src/ai/ManaOracle.cpp:3778–3811`); the no-trade test does not reject it because no float is traded for a source.

The **automatic caller's structural domain also permits this input**. `PayRefineAfter` (`src/ai/ManaPayment.cpp:14048`) counts newly tapped sources and requires at least one. Its `spent` term independently accepts decreased life/energy; `newly >= 2` applies only to the **surplus-float** trigger. Thus a single painful Brushland tap is enough. Battlefield size, graveyard size, opponent life and opponent-lost-life flag are unchanged **during payment**: Wall has not entered and its ETB has not happened. `PayRefineSnap::Take` (`:11812`) records pre-payment life, pools, taps and ledger; `can_snap` (`:14764`) requires an outermost payment, no nested refinement/float-only probe, unarmed damage events, and no seed split. The example can meet those conditions.

These conditions prove caller eligibility **if the payer made the supplied painful choice**. They do not prove that it makes that choice by default. `PainlessAuraPipColor` (`src/ai/ManaPayment.cpp:1922`, default ON) already substitutes Brushland's free {C} when the Aura covers the green and the generic spends the spare unit. `test/unit/test_mana_payment.cpp:1192` explicitly asserts this exact {1}{G} payment is painless; its historical painful variant disables `PAINLESS_AURA_PIP` and refinement. Manual pre-taps also sit outside an ordinary payer's fresh-tap snapshot. Do not call either a demonstrated default full-game failure.

This fixture mixes cards to test a global payment claim. It is not the shipped Cantrips list: Cantrips contains Probe and Guttersnipe but no Brushland, Growth or Wall. No search, engine replay, build or benchmark was run for this audit, and no performance result depends on it.

## Meaningful next fixture, without search

Use the public boundaries already exercised in `test_mana_oracle.cpp` and `test_cantrips.cpp`; do not assert only a fabricated final life integer.

1. Build the position above with distinct card numbers and a tracked Wall in hand, Probe first in `Library`, and an extra card behind it. Set `own_death_live=true` and `stack_rules_observable=true`. Use actual card definitions and a Generic provider (or a stamped constructed deck including the Satyr); no card-specific provider is required.
2. Save `pre`; produce a separate painful `post` using `ApplyEnginePreTap` then `PayCostFromFloat`. Require life 2, Brushland tapped and zero float. Under an RAII-restored `heurarm::t_arm`, ask `RefinePayment(pre,post,wall_cost,true,false,option)`.
3. For a found refinement, replay `PerformPayTaps` on a fresh copy of `pre` **without spending the bill yet**. For a skipped refinement, replay the original painful pre-tap on fresh `pre`, also leaving its bill floating. This allows an actual `AIEngine::CastMainSpell` Wall action to pay its normal cost from that float, leave the hand and enter through the real engine. Do not cast a fake zero-cost Wall or draw Probe manually. Resolve the Wall and ETB through `GameEngine` / `MtgTestSeam::GeResolveStack`.
4. Require Wall on the battlefield, Probe in hand, no floating mana, equal tapped-source identities, no damage to opponent from the creature cast, and life respectively 3 or 2. Initially Probe was unavailable; no alternative hand spell/untap/attack can hide the consequence.
5. Form a real Probe `Action` (`CastFromHand`, definition/card name/hand identity, `phyrexian_life=2`). `AIEngine::CastMainSpell` must succeed at life 3 and fail at life 2. On success require life 1, Probe removed from hand, Probe spell below the `InstantSorceryDamageEachOpponent` trigger on the real stack. Resolve via `GeResolveStack`; require opponent life 0, `OpponentHasLost`, no own loss and the unresolved Probe spell still on stack. On refusal require Probe still in hand, no trigger or spell added and opponent life still 2.
6. `CastMainSpell` itself calls `CheckPriorityStateBasedActions` after an owned cast (`AIEngine.cpp:11930`); `GeCheckSba` is also available. The refused branch does **not** execute Magic's legal losing cast, so its assertion verifies engine admission. If independently testing the CR timing itself, separately construct the ordinary cast receipt at life 0 and require `SelfHasLostUnderModel` plus no trigger resolution; do not treat that synthetic receipt as an executed legal cast. The existing Cantrips cast-trigger fixture at `test_cantrips.cpp:174` shows how to verify a real queued lethal trigger above an unresolved draw spell.

Expected mode matrix for this **constructed** pre/post input:

| Bound mode | Life guard | Refine finds painless payment | Outcome after Wall draw |
| --- | --- | --- | --- |
| OFF | 0 or 1 | yes | surviving Probe cast wins now |
| ON | 1 | yes | surviving Probe cast wins now |
| ON | 0 | no | Probe's life-paid cast refused; no win now |
| DIAG (bound flag 0 or 1) | 0 or 1 | yes | surviving Probe cast wins now |

DIAG with guard 0 should additionally attribute the found improvement to its life-only diagnostic. DIAG with guard 1 should take the resource veto. Exercise the modes without clearing the memo between each switch, as the existing memo-isolation test does, then restore arms and clear caches on exit. This is an **outcome fixture after a supplied legal payment**, not a claim of automatic payer reachability. A separate optional automatic-caller test can disable only `PAINLESS_AURA_PIP`, keep ordinary automatic refinement enabled, and establish the historical payment/caller chain; label that deliberate override explicitly.

## Root execution follow-up (06:43UTC)

The read-only audit above is historical; root supplied the fixture and the
performance agent executed it after the counter repair. Separate test-only
commit490639d26 passes all seven modes through actual Wall and Probe casts and
Guttersnipe resolution. Counter+life fixtures2cases/247assertions PASS; full
focused37cases/1,818assertions PASS. DIAG prints life_only=1/life_guard=0 for the
supplied payment. Normal-payer reachability remains deliberately unclaimed.

Safe source treec008b1b0a25fc622d722c2a2b202e2c7bb400096; preserved binary
build/scratch/cantrips-analysis-20261222/perf-audit/repaired-only/mtg-cantrips-test,
SHA2563abd9d16e73a9e92520300b482865394b3bb72eb285e5866fbf0763a35cb556a.
Adjacent source-receipt.json records the private worktree and test blob.
Logs repaired-only-new-fixtures.log and repaired-only-tests.log are one level
above the preserved binary. Reproduce with
`--test-case='Cantrips: constructed life-only*'` in that private worktree.

## Capability guard assessment

A fixed low-life number is not a general solution. At least the budget for reachable Phyrexian payments matters; repeated payments, a later draw or a life-total payoff can move the consequential boundary above 2. The simplest useful refinement is an inexpensive **per-deck capability stamp**, computed once from mainboard plus reachable sideboard/generated-card capabilities, with conservative defaults for unstamped scenarios. Retain the life-spent veto when a deck can spend life on useful non-mana actions or read its life total. Probe is identified from parsed Phyrexian mana metadata, not a name list; explicit life-cost parameters and life-total readers also belong in that classification. Existing main/sideboard stamping patterns already exist in `GoldFishRunner::StampDeckTraits`.

Do **not** directly use `deck_life_inert` as that certificate. Its stamp (`GoldFishRunner.cpp:1961`) covers life-total/lifegain payoffs but omits Phyrexian and other life-payment affordability. `deck_reads_life_total` (`:1901`) is narrower still: its reader list is not a spendable-life capability. `own_death_live` is a separate loss-model flag, not proof that future life purchases are absent. A capability guard also needs a separately justified handling of repeated damaging mana taps/own death; this audit does not certify such a global extension.

Such a stamp could avoid restoring the life veto on every life-only change while preserving it for Probe-capable decks. It may retain savings on some of the original eight decks; whether it preserves their measured saving is **not yet measured**. The original eight include life-total payoff decks, so a faithful capability guard cannot assume all eight are life-inert. First report the capability classification per deck and the fraction of life-veto calls it would retain, using the already planned DIAG census; then measure the scoped arm in the same repaired-counter pooled batch methodology. The current independent three-arm life study and the no-trade ceiling/yield proof remain root-owned and are not resolved by this example.
