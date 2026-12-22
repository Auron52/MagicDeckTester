# Cantrips whole-look Scry prune — bounded Codex review

## Ownership and handoff

- Objective: read-only correctness review of candidate `c59653b399c16c7487b3fbb939784c8286108263` (src `2258506bcf97ee1d17b92fb87f060b54f2aff398`, test `58c3ff43b4c403ff01bb0f58f20067b5a968f097`).
- Owner: `/root/cantrips_scry_prune_review`; same-type backup: `/root`, explicitly acknowledged 2026-12-22.
- Stage: bounded static review complete; report delivered for root's independent execution and repairs. No engine PASS or adoption verdict is claimed.
- Allowed file: this report only. Root owns every source, test, script, deck, card, default, ground-truth, reference and other document file; root's build PID `137885` / session `67017` must remain untouched.
- Verification commands: read-only `git show`, `git diff`, `rg`, and numbered file reads. No builds, simulations, or executable fixtures were run by this reviewer.
- Timer: active-turn 25-minute notification cell `4` was armed and verified running before substantive review; retire it on completion. Root's acknowledged 25-minute timer 431 also checks ownership/progress. No detached job or autonomous post-turn guarantee is claimed.
- Goal: bounded review objective in thread `01a29e2f-5d12-7483-8bb0-4b59ffb3d6f0`; mark complete after this report is committed and delivered.
- Next action: root reproduces the two constructions below on its frozen build, then repairs in a new source checkpoint and measures the separate flags. Root retains ownership of full tests/A-B, reference-safety scan, integration and push. Reviewer stops after delivery.
- User-owned strict-floor lethal question remains pending; this reviewer will not implement a policy answer. Known Ring-combat four-assertion failure is baseline context, not a new discovery.

## Findings

Reviewed the isolated `c59653b39` diff and the shared provider, owned-resolution, Ring Scry, disposition, arm/cache, and visible-state payment consumers. Applicable authoritative guides read: `analyze-deck.md` Stage 2d, `mtg-ai.md`, `mtg-rules.md`, and `coding-conventions.md`. Findings are static deductions, not executed failures.

### 1. P2 correctness: actual opponent Ring Scry bypass is missing

`src/core/UpkeepPriority.h:207` sizes Ring Scry from `top->controller_index`'s library, but does not set `g_look_target_opponent` around `TopDispositionCandidates` at line 211. Resolution likewise goes through `EffectHandler.cpp:1956` to `ScryTopForPlayer` (`SpellEffects.h:61589`), which calls `ChooseTopDisposition` at line 61604 without an owner scope. Neither `EffectHandler::Resolve` nor `GameEngine::ResolveStack` switches the active player for this trigger.

Consequently, with the ordinary default `g_look_target_opponent == false`, an opponent-controlled Ring Scry passes `cantripsbuckets::OwnLook()` (`DecisionProviders.cpp:89746`). The new `ScrySingleCandidate` hook at line 89791 then narrows this opponent library to one answer ranked against the active player's battlefield and fixed hand (`Retain` line 89534 and `TopDispositionPick` line 89822). This violates the claimed opponent bypass; it is not an inherent tradeoff of a correctly scoped deck heuristic. The preexisting bucket order/default could already rank this path incorrectly; this commit additionally removes every alternative kept set when its new flag is enabled.

Minimal fixture for root, using the existing test helpers (not added or executed by this reviewer):

```cpp
CBArm arm(true, true, true);
auto s = CBOnline(); // player 0: Gutter, three mana, drop spent, empty hand
s.stack_rules_observable = true;
CL(s.players[1].library, {CC("Island",601), CC("Ponder",602),
                          CC("Opt",603), CC("Mountain",604)});
StackEntry e;
e.type = StackEntry::EntryType::Triggered;
e.trigger_kind = StackEntry::TriggerKind::RingScry;
e.source = CC("Galadriel of Lothlórien",900);
e.controller_index = 1;
e.chosen_x = 3;
s.stack.push_back(e);
const auto menu = CollectUpkeepResponses(s, UpkeepResponseScript::Control::PaymentOwned);
// Filter RingResolve. Contract: all 16 dispositions of the three distinct cards.
// Current static result: one, retaining {1,2} from player 0's quota state.
```

Use no live Galadriel permanent, so its scry watcher does not introduce a separate chain. Applying the emitted receipt reaches the same wrong scope and can bottom opponent Island #601 because player 0 already has enough mana. A robust regression must exercise this real host and `ScryTopForPlayer`, compare enabled/disabled menus, check physical destination and both players' untouched state, and check scope restoration. Merely setting the global by hand does not test the caller. The new test at `test/unit/test_cantrips.cpp:2026` does exactly that manual setup, so it cannot catch this defect.

### 2. P2 policy/quality: `plan.core` drops the fallback buckets before the new singleton

`Retain` captures `out.core` at `DecisionProviders.cpp:89709`, before appending the permitted second payoff at line 89710 and extra mana at line 89716. `TopDispositionPick` keeps only the prefix through `core` for Scry/Surveil at line 89829. With the previous full kept-set fan, this was only the default candidate; the new return at `SpellEffects.h:61332` makes it the entire decision.

Thus a small or empty fixed hand plus no offered chain cards can bottom every looked card even when a second threat is the only useful retained option. The USER's latest fallback says: “If there aren't enough available then we keep the second threat and then more mana.” The singleton does not incorporate that fallback. This is a provider policy mismatch/quality loss, not an illegal Scry operation or an engine greedy pick.

An independent missed-lethal construction has no missing-mana-floor conflict. The relevant actual `cards.json` entries were read: Guttersnipe costs `{2}{R}` and triggers for instant/sorcery casts only; Gitaxian Probe is a `{U/P}` Sorcery with draw 1 and a modeled life-paid branch; Opt is an Instant with Scry 1 then draw 1. My initial FI-cast lethal sketch was invalid (an enchantment does not trigger Guttersnipe), was corrected by root, and is withdrawn. The corrected construction is:

- Player 0 is in postcombat main, with a tapped Guttersnipe, four lands (one already tapped to cast Opt, the remaining three can pay `{2}{R}`), spent land drop, life above 2 and Gitaxian Probe as the only fixed-hand card.
- Opponent life is 4 **after** Opt's Guttersnipe trigger has resolved. The stack now contains only the owned Opt spell. Combat cannot supply extra damage this turn.
- Library begins Guttersnipe #601, Island #602, Island #603, then further nonlethal land filler; there is no draw replacement or other payoff.
- All three flags are enabled. Every threat/mana quota is satisfied by the board, the looked Guttersnipe is not Chain/Bolt, and `core == 0`. The singleton bottoms Guttersnipe #601 and Opt draws Island #602.
- With only `MTG_CANTRIPS_SCRY_PRUNE=0`, the existing full-set menu offers keep `{0}`. Opt draws Guttersnipe #601; cast it using the remaining `{2}{R}`, then cast Probe for 2 life. Both Guttersnipes trigger for 4 total lethal damage before Probe's draw. With the singleton, Probe produces only 2 damage from the original Guttersnipe and draws land filler; the opponent survives at 2.

Root can construct this with `CBOnline()`, add a fourth land, tap one Island and the original Gutter, set postcombat main/opponent life 4/fixed-hand Probe, set the library as above, then `CBStack(s,"Opt")`. Require the alternate arm to select the actual `{0}` receipt and both arms to resolve/cast through normal owned APIs. This is a static construction of a removed current-turn winning line, not an executed result, empirical rate or turn-average claim. The payoff triggers for Probe, never for casting the second Guttersnipe itself. Second-payoff and extra-mana fallback should also be bounded explicitly if the intended scry policy keeps them only under a defined shortage. Do not implement a new lethal threshold on the strength of this review. The existing strict-three-mana Ring/Sleight failure remains separately open and unchanged.

## Mechanism checks without additional findings

- The new base virtual returns false (`DecisionProvider.h:876`); only Cantrips overrides it. Its generic early return is limited to Scry/Surveil and requires the provider's declaration, so Reorder/BottomPick/ExileThenReorder and other providers keep their existing paths.
- The base host explicitly bypasses `HumanPlayActive()` and `DecisionUnpruned()` at `SpellEffects.h:61328`; Cantrips also inherits those gates through `Prune()`. Cantrips' explicit opponent global bypass is correct when callers actually establish it. The human chooser continues to enumerate its independent legal menu.
- `MTG_CANTRIPS_SCRY_PRUNE` is read through `EnvOn` with default false and a documented default at `DecisionProviders.cpp:89793`. Both appended `HeuristicArm` enum/name entries agree (`HeuristicArm.h:1290`, `2522`); the size assertion and `SlotOf` cover mapping. The read uses `heurarm::Flag`, allowing each pooled job to override the cached environment default. Existing arm comparisons/hashes iterate the full array/COUNT, so the appended slot participates.
- Normal owned spell counting at `UpkeepPriority.h:175` and pinned resolution at `ChooseTopDisposition` (`SpellEffects.h:61049`) both use the same function against the live state. The new Opt/Preordain fixtures correctly check physical draws for missing-versus-satisfied board mana, and their expected library fronts follow the actual Scry-then-draw operation.
- The allocator itself uses offered cards, eligible fixed hand, public battlefield, life, land-drop state, and a scratch board affordability check (`ManaPayment.cpp:12556`). No new library census, post-shuffle prediction or search over hidden suffixes was introduced by this patch. Singleton indices come from one deduplicated physical index ranking and remain legal. The intentionally lossy choice still requires separate quality/cost measurements.
- Bucket ranking can be disabled independently while the new scry prune remains enabled; in that arm it singles the baseline provider pick through `TopDispositionPick`'s fallback. That is consistent with independent-lever diagnosis, but measurements must describe the actual three-flag combination.

## Test contracts still missing

The appended three tests cover the main happy paths but do not close the two findings above. Also add or execute meaningful checks for: a real controller/target bypass rather than manual global assignment; owned Ring Scry and an actual Surveil destination; fresh live menus after a response changes hand/board quota satisfaction; zero/one-card libraries; no-chain second-payoff/extra-mana fallback; the `buckets=0, prune=1, scry=1` combination; and an unset-arm/default-off receipt rather than only explicit false overrides. These are scoped contract checks, not grounds for unrelated suite expansion.

`CBArm`'s new default `scry=false` intentionally masks the process environment in every preexisting helper-based fixture. That preserves their older menu expectations, but means an environment-on full test run alone does not exercise the new singleton in those older fixtures. Root's explicit on/off engine A-B and recovery checks remain necessary. Current test `CHECK(options.size() == 1 || bypass)` correctly proves singleton count in ordinary mode but makes no full-width assertion in bypass modes; count the exact expected Opt/Preordain width there if claiming that real-host bypass contract.

## Disposition

No changes to source, tests, defaults, policies or fixtures were made. Two constructions were sent to root during review; execution is root-owned and still required. This report does not certify whole-deck convergence, fix the known four strict-floor assertions, settle the USER's lethal question, or adopt the new default-off heuristic.
