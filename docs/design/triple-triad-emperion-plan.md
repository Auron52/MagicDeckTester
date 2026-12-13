# Platinum Emperion life integration — read-only site audit

Source reviewed: triple-triad-codex HEAD00f1a2e06. Root owns all source edits/builds/runs.
Manifest: `triple-triad-emperion-life-sites.csv`, beside this document: every one of the159 input matches classified, plus the missed multiline shock/MDFC payment (160 rows). Coordinates are from this source snapshot, not stable future offsets.

## Scope/counts

55 damage-result mutations;16 non-damage losses;14 payments including the missed shock;2 mixed mana-tap damage/payment sinks;3 gain primitives;1 life-setting effect;1 exchange;1 committed mana-cache delta replay. These require lock-aware behavior.49 snapshots/restores,4 initializations,1 key normalization,1 sticky-death sentinel remain raw.4 projections need legality/value updates, not event helpers.2 semantic-undo sites require actual-delta bookkeeping.6 matches are comments/comparisons/event calls rather than mutations. The CSV records every original match and its handling category.

## Shared primitives / placement

Add a small `core/LifeChanges.h` (GameState + CardDatabase only, no SpellEffects dependency) so HandEntry, DamageEvents, DamageReflection, LandSearch, Combat and both casting worlds can share it. Add a declarative CardParams boolean such as `controller_life_cant_change`, loaded normally. Query the LIVE battlefield for permanents currently controlled by the affected player; use current permanent identity/definition. No active-player-only assumption, provider route, deck-presence stamp, or starting-deck flag may suppress this query: opposing/stolen/copied Emperions must work. A lock-mask snapshot may cache a query only for one simultaneous event, not across state changes.

Suggested separation:

- `LifeTotalLockedNow(state, player)` and `SnapshotLifeLocks(state)`.
- `CanPayLifeNow(state, player, n)`: n==0 allowed; n>0 requires sufficient life AND no lock. Keep existing survival-only menu pruning separately; the rules allow paying exactly the total, followed by normal loss at SBA.
- `TryPayLife`: validate, then debit; return success. Callers MUST preflight before the first cost mutation, not discover failure after mana/tap/sac/discard/counter changes.
- A low-level `ChangeLifeNoEvents(state, player, signed_delta, optional_event_lock_mask)` returning ACTUAL signed delta. No damage prevention, damage records, gain/loss triggers, or SBA hidden inside this arithmetic helper; caller timing stays explicit.
- Existing GainLife / OpponentGainsLife remain event-level front doors: query lock BEFORE replacements and before gain counters/watchers. Existing life-loss event sinks route arithmetic through the low-level helper and pass ACTUAL loss to existing flags/watchers at their original timing.
- Player damage wrappers continue to return/count DAMAGE DEALT, even when actual life delta is zero. Keep poison/toxic, lifelink, damage reflection, damaged-this-turn, Tamanoa and combat-damage hooks. Only the life-loss flag/watchers are conditional on actual life lost.
- Life-setting effects compute a gain/loss difference and respect lock. Exchange preflights all required changes and commits both sides atomically; no partial toughness/power/other-life write.

Do not automatically fire FireOppLifeLossWatchers in the low-level arithmetic helper: current callers deliberately defer those triggers until an ability, simultaneous event or payment commits. Mechanical replacement plus retaining old unconditional watchers would create false life-loss triggers under lock.

## Positive payment: early gates to edit

| Family | Earliest shared / paired legality surfaces | Commit sink / important ordering |
|---|---|---|
| Mana Confluence/Horizon Canopy and other `tap_is_life_payment` | `dmgev::CanPayManaTapLife` DamageEvents.h183+, used by ManaPayment685/2470/19032 and SpellEffects.cpp3753/5332 | ArmedManaTap200 and unarmed ManaPayment754 / SpellEffects.cpp5540. Reject BEFORE tap/mana/mana-tap marks; damage mana sources remain usable. Review cache replay7665. |
| Shock/MDFC untap entry | SpellEffects.h LandWouldEnterTapped57488, LandCanChooseUntapped57569, LandShockPayPinned61552; provider BounceReplayEntersUntapped DecisionProviders.cpp6950 and other land-mana projections | ApplyLandUntapPayment57583-57584 is a MULTILINE write omitted by original scan. Hard legality must constrain provider/entry pins; an illegal payment forces the tapped branch, except another rule such as Blood Sun/Gond removes the cost/tap requirement. |
| Immediate fetch on land play | ai/LandPlay.cpp fetch branch BEFORE leave_zone/graveyard/landfall; FetchResolvesOnPlay / FetchCrackOnPlayPinned admission | PerformFetch SpellEffects.h63098 is too late as sole guard. Cannot pay1 does NOT prohibit playing the fetchland: enter/hold it normally, with crack unavailable. Do not sacrifice/remove it or shuffle. |
| Held fetch / Blighted / quest search | TurnSolver37559 source admission; PermAbilitySourceLive SpellEffects.h45577; apply gate BEFORE caller mana or tap | ApplyLandSearchActivationPinned LandSearch.h1353 must preflight before quest-counter subtraction, life debit1367 and sacrifice. Guard passive-opponent fetch branches SpellEffects.h3767/3834 before sacrifice too. |
| Phyrexian spells / redirect / Pod | TurnSolver60648+ twin emission including LifeOnlyPhyrexianCast; subset/payability accounting; cast guards AIEngine11820 / TurnSolver83367; Pod AIEngine7683 / TurnSolver88092 | debit AIEngine11956 / TurnSolver83519 and Pod7687/88096. Existing cast guards follow some ritual/ETB tap-ahead mutations; place lock preflight before those too. Keep the full mana-paid variant. |
| Toxic Deluge X | AllCreaturesMinusXLifePayable SpellEffects.h43455, AllCreaturesMinusXCandidates43578+, paired cast guards | PayAllCreaturesMinusXLife43466. Under lock only X0 survives (not no spell); direct scratch assignment43603 is a projection after legal-X gating. |
| Street Wraith / life cycling | CyclingLifePayable57767 and all cycle probes, before mana or discard | PayCyclingLife57791. Do not pay mana then silently suppress life while still discarding/drawing. |
| Westvale tap-token cost | TapTokenSourceLive10377 before FireTapTokenActivation53286 taps source/pays mana | debit53303; no token, tap or mana expenditure if life cost is forbidden. |
| Athreos optional opponent payment | ResolveAthreosDeath18364 survival/payment branch | Locked opponent cannot choose pay3; take the return-card branch. This is a cost decision, not simply prevented loss. |
| Alternative cost requiring a player to gain life | CollectActions alt-life emission49159; CastSpellFromHand BEFORE free-bank/card/cost mutations; apply_one counterpart BEFORE spell commit | ApplyAltLifegainPayload2501 (AIEngine11764 / TS83655) is currently late. If a required recipient is life-locked, cost cannot be paid. Preserve ordinary mana-paid cast. Each-other-player/2HG partner gain also needs legality. |

The early guard must exist in offer/projection AND actual execution. Mutation-site guards alone create impossible mana plans or partially paid casts. Stale plans must fail without partial cost changes.

## Event ordering / special cases

1. **Earthquake / Pyrohemia:** PerformDamageEachCreatureAndPlayer SpellEffects.h25656 removes creatures through PerformDamageAllCreatures BEFORE applying player damage. Snapshot BOTH players' life locks before that creature pass and pass the snapshot into player life-result writes / dmgev::DealDamageEvent. A killed Emperion still prevents life change from that SAME simultaneous event. Damage dealt and Tamanoa/lifelink quantities remain real. Other multi-recipient damage helpers need the same event boundary if they remove a creature before applying player damage. Later death triggers and later damage events re-query the live board after Emperion is gone.
2. **Worldfire:** ResolveExileAllAndSetLife6881 performs exile before set-life. Do NOT use the pre-exile lock snapshot. Re-read lock after exiling permanents: an exiled Emperion no longer stops the following life assignment. Exile/other clauses still happen when a separate surviving lock would block only the assignment.
3. **Tree exchange:** ResolveExchangeLifeToughness45476 currently writes base toughness BEFORE life handling. Preflight the entire exchange against the live lock and gain prohibition before that write; if a required life change is blocked, leave the Tree's exchanged value unchanged. Do not use a protected SetLife helper only after changing toughness.
4. **Replacement order:** GainLife11447 and OpponentGainsLife2406 must short-circuit a locked recipient BEFORE Rhox/Bilbo/Tainted Remedy replacement chains. An impossible gain is not replaced with loss. Effects that replace something else with gain/loss still replace the original event, then yield no life change. Damage prevention is separate: Emperion must not pretend damage was prevented or enable a prevented-damage gain.
5. **Dependent drain:** Gray Merchant16904 must gain the actual life LOST, not nominal devotion*heads when recipient is locked. Drain ability46505 differentiates dependent 'gain equal to life lost this way' from an independent fixed 'you gain N' clause (e.g. fixed gain still happens even if opponent loses zero). Loss watcher arguments everywhere must be actual loss, never nominal damage.
6. **Semantic undo:** DamageEvents.h395 temporarily restores previously charged tap pain before chronological replay410. Preserve this as raw undo, NOT GainLife. But the undo amount must be the original ACTUAL life delta; the recorded damage amount may be positive while delta is0 under Emperion. Do not reuse the prevented-damage bit for life-lock suppression. BrowbeatFlipPrePings45172 similarly withdraws already-counted pings, not a gain event; it must not add life for damage that never changed life. Ordinary 49 rollback restores remain exact and unconditional even if the restored board contains Emperion.
7. **Cache/model parity:** Mana cache SpellEffects.cpp7665 replays an aggregate self-life delta and key/candidate eligibility may exclude nonmana permanents. Include live lock influence in key/eligibility or replay individually with source-kind validation; never reuse a previously payable positive-life mana activation under a new lock. Damage-event value projections1081/1084/1090, Toxic Deluge's scratch life43603, land untap projections and payability summaries must mirror the new rules. Raw initialization, key normalization ManaOracle815, UnSwept restoration6910 and sticky death sentinel DamageEvents173 are not in-game effects.

## Focused checks for integration

- Own and opposing/stolen/copied Emperion with all deck stamps false; controller change swaps protection immediately; removal ends it immediately.
- Gain/loss/set blocked; gain counters and life-loss watchers remain unchanged; Tainted Remedy does not replace a forbidden gain; damage, lifelink of the OTHER controller, toxic and damage triggers still happen.
- Earthquake kills Emperion and leaves its controller's life unchanged for that event; a subsequent event changes life. Worldfire exiles it then sets life normally. Exchange fails without changing the other exchanged value.
- Each payment family above: forbidden positive cost leaves hand/land source/mana/taps/counters/graveyard/shuffle count unchanged. Fetchland can still enter and stay held; shock enters tapped; zero-life/X0 works. Fixed mana-paid alternatives remain offered.
- Invigorate/other mandatory-gain alternative cost rejected for locked recipient before committing cast; ordinary mana-paid spell remains legal.
- Mana-cache warm/cold and locked/unlocked transitions agree; payment rollback and tap-pain chronological replay neither invent a gain nor add back damage whose life delta was0.
- Real EffectHandler/Combat and TurnSolver counterparts produce identical life deltas, damage records and trigger events for those fixtures.

Live sources refreshed2026-12-10:
- Scryfall named API: https://api.scryfall.com/cards/named?exact=Platinum%20Emperion
- Official Oracle rulings mirrored by Scryfall: https://api.scryfall.com/cards/71b03143-9e85-4061-88e6-ad621f75ec3b/rulings
- Tree rulings: https://api.scryfall.com/cards/4f55dae2-e6b4-4498-8abd-86d9717691f4/rulings
