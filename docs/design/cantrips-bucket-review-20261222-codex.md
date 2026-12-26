# Cantrips bucket prototype independent review — 2026-12-22

Owner: Codex `/root/cantrips_bucket_review`; same-type backup: parent `/root`.

Objective: independently audit the private bucket prototype's retention policy and
provider/consumer plumbing, report concrete new defects, and deliver this document.
This is read-only for source and tests. The prototype remains unadopted.

Stage: review complete; two new source-proven defects delivered to parent for repair.
Reviewed target:
`.claude/worktrees/cantrips-buckets-prototype`, tested commit
`d866c51d095f6a9a5d049df96076d27bf327f702`, source tree
`784260d20b4030d09daf824c44c993dee1121455`, test tree
`97f72220e9b8a2d7cb23f67c27a7037da7f8dce6`; documentary HEAD `db8e35bac`.

Continuity: active-turn status notifier functions cell `3`, armed and verified
2026-12-22, every 25 minutes. No long build or simulation is authorized or running
for this review; no process PID or completion waiter applies. Host-termination
wakeup is unavailable; parent owns takeover if this owner becomes inactive.

Evidence inputs: `build/scratch/cantrips-bucket-prototype/` delivery patches and
verification receipts, plus the reviewed source consumers. Completed suites are
not rerun. Parent supplied a current all-223 reference scanner receipt at
`triage/reference-safety-receipt.json`; no new reference activity is in scope.

Known existing issue excluded from new findings: the Ring fresh-loot hand test
loses an affordable lethal Bolt to the strict three-mana floor with two board
mana and the land drop spent. Its four original assertions fail in native and
rollout. A lethal exception remains user-owned and unapproved.

Scope exclusions: parent owns PRIMARY frozen runtime, no-trade study,
integration, and quality measurement. `/root/cantrips_validation_repair` owns the
private TurnSolver/ManaOracle validation-exception repair. No source, test,
runtime, script, card, default, deck, profile, matrix, GT or control-mode writes.

Next action: parent repairs the private prototype, adds the concrete assertions
below, and owns all builds, integration and quality measurement. This review
does not certify any subsequent source edits. Backup coverage was explicitly
acknowledged by `/root`; its active overall goal is `01a29b50`.

## Verdict and new findings

The tested prototype needs repair before integration. These findings are derived
from the pinned source and were independently confirmed by parent; no engine
probe, source/test edit, build, or repeated suite was performed for this review.

### 1. Retained capacity subtracts represented exile cards after the seven-card cap

`src/ai/DecisionProviders.cpp:89758` computes
`max(0,min(7,total_hand_size-1)-represented)`. An eight-card actual hand plus two
staged representations therefore allocates only five retained slots, although
cleanup discards one actual card and retains seven. Quotas and fallback order
are calculated for the wrong hand size. Staged cards remain legally protected
by the wrapper; the defect changes which actual card it sheds.

Concrete assertion shape, using the existing `CS`, `CBHand`, and `CC` helpers:

```cpp
CBArm arm;
auto s = CS(); s.players[0].lands_played_this_turn = 1;
CBHand(s,{"Guttersnipe","Guttersnipe","Guttersnipe",
          "Island","Island","Island","Island","Ponder"});
const CantripsProvider p;
auto plain = p.CleanupDiscardShedOrder(s,nullptr);
CHECK(s.players[0].hand[plain.front()].m_name == "Guttersnipe");
for (int number : {800,801}) {
    auto c = CC("Opt",number); c.m_is_staged = true;
    s.players[0].hand.push_back(c);
}
auto represented = p.CleanupDiscardShedOrder(s,nullptr);
CHECK(s.players[0].hand[represented.front()].m_name == "Guttersnipe");
```

The final check fails by source inspection: capacity five protects the primary,
three Islands and Ponder; the remaining ranking appends two extra threats then
the fourth Island, so reversing it sheds the Island first. Capacity seven
protects the second threat and fourth Island, so the third threat is first to
shed. Adding exile representations must not change that decision. Cover both
ordinary and human/unpruned full rankings, and validate returned physical
indices against the original hand.

Related capacity limitation: `ChooseNonCleanupDiscardIndex` at
`src/core/SpellEffects.h:28015` reuses this hook for Ring loot. Its ten-card
post-draw actual hand retains nine, while the hook caps at seven. With three
Guttersnipe, six Islands and Ponder, that can likewise shed an Island before a
third threat. Ring's owned full fan is preserved, so this is a ranking/default
issue rather than a missing Ring option. A repair should distinguish the actual
retained count for cleanup and noncleanup; merely moving the subtraction does
not address the latter context.

### 2. Opponent Portent target scope is missing outside owned resolution

The owned receipt counter correctly sets `g_look_target_opponent` in
`src/core/UpkeepPriority.h:183`, and resolution correctly scopes the target in
`src/core/SpellEffects.h:61661`. Two other consumers consult the new policy
before that scope exists:

* Legacy action fan, `src/ai/TurnSolver.cpp:115934`: its call to
  `ReorderKeepShuffleOnly(state)` sees the default false opponent flag, even
  for `act.player_target == 1`. The full permutation branch is skipped and only
  `ponder_keep = 0/1` variants are emitted. Resolution itself uses the neutral
  opponent order, but its other five legal receipts were never admitted.
* Blind resolution chooser, `src/ai/AIEngine.cpp:2202`: it always reads
  `state.ActivePlayer().library` and calls `TopDispositionCandidates` without
  target ownership scope. `src/core/EffectHandler.cpp:1432` calls it before
  `ReorderTopOrShuffle`. In an owned state with the prune enabled, it counts two
  own-library candidates, then its trials actually index the opponent's full
  seven-candidate list. Only ordinals zero and one are evaluated. Use blind
  setup `blind_salt >= 0`, or `MTG_SEARCH_BLIND_UNKNOWN=1` with
  `MTG_SEARCH_BLIND_SALT=0`; `MTG_SEARCH_BLIND_CHOOSER` defaults on. The earlier
  informal message's `MTG_SEARCH_BLIND=1` was shorthand, not the actual lever.

Concrete legacy test shape: `CBArm(true,true)`, `CS()` with
`stack_rules_observable = false`, `opponent_library_dealt = true`, spent land
drop, three untapped Islands, one Portent in hand, and three distinct cards in
each library. Leave `g_look_target_opponent = false`, `MTG_PONDER_AXIS=1`
(default), `MTG_PONDER_PARTIAL=0` (default), autonomous play, and full pruning
enabled. Filter `TurnSolver::EnumerateMainPlans(s,true)` to single-Portent
actions with `player_target == 1`; apply each plan and assert all six opponent
orders plus shuffle are reachable. Repeat with prune off and unpruned mode to
establish the full-menu oracle. A separate blind chooser trace must show
`count=7`, selecting the actual target library and honoring explicit targets.

The repair must preserve the M3 lazy-fan invariant at
`src/ai/TurnSolver.cpp:115981`: one invocation cannot mix materialized own
keep/shuffle entries with an opponent full-order lazy block while claiming
`extra` is empty. Exercise both `EnumerateMainPlans` and the sequence/lazy
consumer with own- and opponent-target Portent plans present in the same menu.
Parent is handling that integration detail. The nearby cantrip attribution
counter at `src/ai/TurnSolver.cpp:89685` also lacks target scope, but it is
diagnostic only and is not an additional decision-loss finding.

## Reviewed evidence and limits

* Retain is provider-owned, scans offered/fixed cards and visible board only,
  and returns physical indices. Brainstorm counts only `PutBackEligible` cards
  before allocating `n-2`; the shared per-card default converts those indices
  into the same class order for reference and fast pick paths
  (`SpellEffects.h:62066`, `62188`, `62391`). This avoids allocating a separate
  threat/mana quota to each duplicate. No additional ordinal mismatch was found
  in the pinned Brainstorm path.
* Human/unpruned bypasses exist in the provider prune function, owned Brainstorm
  count, owned reorder menu, and scry-order hook. Scry keeps every kept set and
  prunes only within-set ordering; the provider supplies no firm ScryVerdict.
  Existing tests cover full menus, physical put-back defaults, duplicate lands,
  and every owned Ponder ordinal, including shuffle.
* `DiscardOrderTestLever` (`SpellEffects.h:677`) reads its new active flag through
  `heurarm::Flag` before the cached CSV parse. The CSV value remains process
  wide; activation is thread/job local. Enum/name additions align. Existing
  pooled arm test alternates activation `0,1,0,1,0`, with staged/required-piece
  protection; this review found no additional restoration defect there.
* Delivery and verification receipts pin both source/test trees and binary
  hashes. Existing results: baseline 57 cases / 96,822 assertions PASS; bucket
  16 / 1,930 PASS; CSV 23 assertions PASS; human/unpruned menu checks 377
  assertions each PASS. Full default retains the known four Ring failures and
  `all_checks_passed=false`. These passes do not cover either new test shape.

The current Cantrips list has no staged-exile producer; finding 1's staged case
is a provider contract corner state rather than a measured shipped-deck
regression. Legacy and blind Portent findings are path-specific and do not
invalidate the existing owned-neutral Portent test. No quality/adoption verdict
is inferred from this read-only audit.
