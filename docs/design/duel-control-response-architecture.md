# Duel response architecture for a counterspell deck (WP-C4 + WP-C5 design)

Status: DESIGN ONLY (2026-12-24). No code changed. Written for the Counterspells analysis
(`docs/design/analysis-Counterspells.md`, "Shared work packages"), and read against the integrated duel tip
`.claude/worktrees/duel-stage3-final` at `2fb1076b4` (every `file:line` below is from that tree).

It is a concrete slice of `docs/design/duel-stack-priority.md`:
* its **S2 "the exchange"** (section 3.4), limited to what a counter war needs: spells, the abilities cast during an
  exchange, the existing windows and S1 points, and the existing Force of Vigor sites;
* the **M-lane menu work** that a control deck needs: own-state instants on the opponent's turn, flash creatures,
  graveyard casts, modal spells;
* the shared fixes **C1, C2, C3, C8 and C9** from the ledger, which attach to both.

It does NOT design WP-C6 (hold-vs-deploy, response-aware planning: `duel-stack-priority.md` G9 / S7 / Q1), the active
side's general instant-speed menu (G6 / S4, beyond the answers a counter war needs), or the full S3 wire. Where this
design needs one of those, it says so.

Contents: 0 summary · 1 current state (with four defects found) · 2 requirements · 3 the exchange (WP-C5) ·
4 the split route · 5 own-state instants on the opponent's turn · 6 flash creatures and composite casts ·
7 graveyard-source casts · 8 the modal shape · 9 where C1/C2/C3/C8/C9 fit · 10 the human side ·
11 staged plan · 12 correctness vs lossy · 13 USER questions.

---

## 0. Summary

* **One recursive exchange replaces the depth-2 window.** `SearchResponse` (`DuelChannel.cpp:2255`: the responder's
  option, then the active side's answer, every leaf scored) becomes `SearchExchange`: a search over a small
  driver-side stack of objects, with priority passed per CR 117.3b-d. Every node offers pass first; pass wins ties.
  It ends when both players pass in succession with nothing above the window's own object (or with an empty stack in
  a step window). Each act spends a card, mana, life or a permanent, so the tree is finite. With the depth capped at
  two acts, the exchange must reproduce today's windows byte for byte. That is the first gate.
* **Each stack object has four effects, split by state and by time:** a cost in the active state, a cost in the
  responder's state, an effect in the active state on resolution, and an effect in the responder's state on
  resolution (`resolve_owner`, new). Today the responder's own-state effects sit inside `pay`, which applies even
  when the object is countered. That is the C3 bug, and it is wider than Remand (defect D1 below).
* **Cards on the stack live in a stack zone, not the graveyard.** A new `Player::casting` zone exists only during an
  exchange. Today a responder's counter goes to its graveyard the moment it is cast, so a Snapcaster at a deeper
  level could target a counter that is still on the stack (defect D2).
* **Composite casts are sequences of stack objects.** Gearhulk, then its enters trigger (target chosen when the
  trigger is put on the stack), then the free recast. Snapcaster, then its trigger, then a flashback cast from the
  ordinary graveyard-source menu. Each object can be answered separately, so the `inner_spell` field that the Gearhulk
  draft proposed is not needed.
* **Choices made during resolution by the other player** (paying a tax, Fact or Fiction's split) are choice nodes
  inside the exchange, decided by that player. The WP10d driver-made "pay {N}" answer becomes one of these nodes.
* **Budget.** Levels 1-2 are always searched, as today. Level 3 and deeper are admitted in WAVES BY DEPTH while the
  per-leaf forecast share stays above a price floor. A level that is not admitted scores as "both pass from here"
  (the horizon policy). At `--budget-ms 0` everything is admitted. That is the price shape, not a gate.
* **Information.** Each REAL decision is searched by the player who makes it, on its own information: the other
  side's hidden zones are sampled K times, the same K samples for every candidate, and the minimax value is computed
  per sample and then summed. Deeper counters in the opponent's hidden hand are modelled by those samples. This is
  `duel-stack-priority.md` 3.5 made concrete.
* **Split route.** The exchange keeps running in the responder's process, as `window` does now. It gains one nested
  request, `window_x_op`, so that the active side's library operations (a draw from its answer, a Memory Lapse to its
  library top) happen on its REAL state and its real hand is re-fetched. Today those operations are scratch-only
  GAPS (defect D3).
* **Modal spells.** Cryptic Command, Archmage's Charm and Sublime Epiphany share one data-driven mode list and one
  resolver, used by the executor, the rollout and the duel menus. Only SOUND folds are on by default (target
  identity, illegal-mode removal, and variants proven to give the same state). Every lossy narrowing is default OFF,
  needs a lever and an A/B, and needs the USER's agreement.

---

## 1. Current state (code-read at `2fb1076b4`)

### 1.1 The window and its search

* `GenericWindowY` (`src/duel/DuelRunner.cpp:2230`) builds the responder Y's menu (`BuildWindowMenu`, `:2091`, on
  Y's own state with this turn's earlier responses applied). It then builds the active side X's answers to each
  answerable option (`build_answers`, `:2287`, calling `DuelCounterMenu` = `opresp::Answers`, plus the driver-made
  "pay {N}" tax answers and the Chain Lightning copy-backs). Finally it calls `SearchResponse` (`DuelChannel.cpp:2255`),
  which computes the best y of the minimum over x, with every leaf scored by `FovForecast`.
* `apply_pair` (`DuelRunner.cpp:2399`) applies one leaf in this order: Y's `pay_active`; X's `pay_active` and
  `resolve`; Y's `resolve` unless X countered it; one creature SBA (`SbaKillDeadCreatures`); then
  `ctrlinject::MoveCounteredSpell` (`ControlInject.h:156`, which supports graveyard, hand and LIBRARY TOP). The
  continuation (`cont`, `:2480`) resumes X's turn, and Y's `pay` closures are queued as owner ops for Y's state after
  the turn.
* NC (`y_blind`): Y's choice is searched on `NcModelOf(X)` (`:2130`), with the answers that model holds; X's real
  answer is then searched by X (`answer_search`, `:2560`, under `XBlindY`). A human X is asked (`AskActiveAnswer`,
  `:1154`, `duel_answer`); a human Y picks from `duel_window`.
* **One level.** `DuelResponse.h` (`Responder::DuelCounterMenu`): *"an answer is never itself answered"*. The
  stack-priority gap table calls this G4 (no answer to an answer) and G5 (one action per window).

### 1.2 The menus

* Counters (`src/ai/duel/OpponentResponses.cpp` section 5, `:1174`): `CtrKind { None, Hard, Drown, Remand, Sink,
  Charm }` (`:1196`), read from `cards.json` parameters by `HandCounterKind`. Hexcatcher, Wanderer and
  Ranger-Captain are matched by name. `CounterOptions` (`:1312`) builds the responder's options and `AnswerOptions`
  (`:1548`) the active side's. Both pay the PRINTED cost: `CanPayLive(own, unusable, d->card.m_mana_cost)` and
  `AvailableManaPool(act).CanPay(cost)`.
* Own actions on the other side's turn (section 6, `:1716`; `OwnActionOptions` `:2089`) ALREADY exist for:
  * cycling at the end step (`:2131`; it uses `EffectiveCyclingCostFor`, and the USER-owned `MTG_DUEL_CYCLE_NEEDS_REPLACER`
    prune applies only to decks with a cycling-draw replacer);
  * simple instant draws and tutors at the end step (`IsInstantDraw` `:1860`);
  * Sink into Stupor;
  * a generic flash creature after attackers and at the end step (`IsFlashCreature` `:1877`, a vanilla put).

  So `duel-stack-priority.md` row 14 (draw-go) is partly built. The Miscalculation draft's statement that duel
  cycling exists "only in our own main phase" is stale: Miscalculation's end-step cycling already works through
  `OwnActionOptions` (a). What is missing is the shapes below.

### 1.3 Four defects found while reading (all correctness)

* **D1 (C3, wider than Remand): resolution effects in `pay`.** `pay` is applied even when the object is countered
  (`DuelRunner.cpp:2777` queues it unconditionally; the probes do the same at `:2577` / `:2615`). It holds resolution
  effects in three places:
  1. Remand's draw (`OpponentResponses.cpp:1349`);
  2. every section-6 instant: `CastOwnInstant` (`:1914`) resolves the spell inside `pay`, so a countered end-step
     Brainstorm still draws and puts back;
  3. the flash creature (`:2251`): `PutFromHand` runs in Y's state inside `pay`, while the X-state projection is only
     added in `resolve`. A countered flash creature therefore stays on Y's battlefield, and the next projection
     brings it into X's state.

  All three are reachable today wherever X holds a counter (Cyclone's Remand and the other WP10d counters).
* **D2: a cast card reaches the graveyard on casting.** `CounterOptions`' `pay` moves the card hand -> graveyard at
  once (`:1345-1347`). The answers do the same (`:1588-1591`), and Remand's `back_to_hand` relies on it. With deeper
  levels or graveyard casts, a Snapcaster / Gearhulk / Mystic Sanctuary could target a card that is still on the
  stack. A countered flashback card would also have to be exiled from the graveyard rather than from the stack.
* **D3: the active side's library operations are scratch GAPS in the split.** The window runs in Y's process on a
  scratch import of X, whose library is SAMPLED (`DuelSplit.inc:352-360`: *"the active side's library above all ...
  is named in gap"*). `AnswerOptions` gives X's draw-answer a `resolve` that calls `TrickDraw(g, 0, draw)` in X's state
  (`OpponentResponses.cpp:1602`). In the split that draws a sampled card, and the result is a GAP (the duel is not
  comparable). A counter deck as the active side draws through Dismiss, Cryptic and Charm all the time.
* **D4: X's answer is priced on Y's budget.** `FovForecastMs` (`DuelRunner.cpp:1044`) reads `r.y_cfg` for every
  window decision, X's `answer_search` included. Under the levers fix (`:2106`, *"the menu is the RESPONDER's
  decision, so it reads the responder's per-job levers"*), each decision should read its DECIDER's settings. That
  matters once X makes several real decisions per exchange.

### 1.4 Split and human, today

* Split: `LocalPeer::Window` (`DuelSplit.inc:1725`) runs `GenericWindow` in Y's process on `ScratchX`. X's real hand
  arrives through the nested `window_hand` request once Y's choice is fixed. The reply is a self-checked state patch
  (`StatePatchOf`) plus `countered`, `spell_targets`, `after`, `added` and `x_dmg`. X's provider is instantiated in Y's
  process (`Y.resp.x_menu`, `:1344`).
* Human: `duel_window`, `duel_answer`, `duel_owner_choice` (`tools/play/duel.js:27`, `index.html:2629`). Only an Ask
  without an `active` state crosses the split (`DuelSplit.inc:2868`).

---

## 2. Requirements

From the rules (MTG Rules skill):
* CR 117.3b: after a resolution, the ACTIVE player gets priority. 117.3c: after casting a spell or activating an
  ability, the same player gets priority. 117.4: all players pass in succession -> the top object resolves, or the
  step ends if the stack is empty. 117.3d / 704.3: state-based actions are checked before each priority.
* 601.2c: targets, modes and X are chosen on casting. 608.2b: on resolution every target is rechecked; if ALL of them
  are illegal the spell does nothing (a modal spell with an untargeted mode does nothing either). 700.2: a mode must
  have legal targets to be chosen.
* 701.5: a countered spell goes to its owner's graveyard unless the counter says otherwise (hand, library top).
  702.34a: a flashback card is exiled ANY time it would leave the stack (resolved, countered, Remanded,
  Memory-Lapsed). Gearhulk's rider is different: "if that card would be put into your graveyard this turn, exile it
  instead", so a Remanded recast goes to hand.
* 118.9a: an alternative cost (Force of Will's pitch, flashback, "without paying its mana cost") never combines with
  another. 601.2f: cost reductions apply to the total cost after an alternative cost is chosen (so a flashback cost is
  reduced by Medallion), and never to a tax payment or to an activated ability's cost.
* 603.3: a trigger is put on the stack the next time a player would receive priority, with its targets chosen then.
  506.4: a permanent that changes control or leaves the battlefield is removed from combat. 400.7: an object that
  changes zones is a new object.

From the repo rules (CLAUDE.md):
* NO GREEDY in the search window. Pass ("do nothing more") is always offered, at every node. Providers only restrict
  and order.
* COMPLETENESS at large budget: every legal line must be findable at `--budget-ms 0`. A budget may only re-price work.
* No unbudgeted-only code. Collapse wasted search unconditionally when the collapse is sound. A lossy prune needs data
  plus the USER's agreement.
* `split == inproc`, and the duel default identity holds where a package claims to be play-neutral.

---

## 3. The exchange (WP-C5)

### 3.1 Objects and zones

`duelresp::Option` (`src/ai/duel/DuelResponse.h`) gains the following fields. Every default reproduces today's
behaviour.

```cpp
// WHAT KIND OF STACK OBJECT IT IS (Sublime's "counter target activated or triggered ability" reads it; a
// counterspell needs Spell). Special = a mana ability or special action: never on the stack (answerable = false).
enum class Obj : std::uint8_t { Spell, Activated, Triggered, Special };
Obj obj = Obj::Spell;                    // derived: spell_def != nullptr -> Spell, else Activated, unless set
// A COUNTER's target: the exchange object it counters (0 = the window's own spell / trigger, k = the k-th object
// pushed in this exchange). -1 = "the window's object" (today's meaning, which the menus migrate away from).
int counter_target = -1;
// THE RESPONDER'S OWN STATE AT RESOLUTION (C3): draws, a put-back, its own permanent entering or bouncing, a grant.
// Never run if the object is countered or fizzles. `pay` keeps ONLY costs (CR 601.2h).
std::function<void(GameState& owner)> resolve_owner;
// For an ACTIVE side's object: its effect in the RESPONDER's state on resolution (today `pay` on an answer carries
// Remand's back_to_hand; it moves here). Run only if the object resolves.
// (Same field: resolve_owner is "the responder's state on resolution" whoever controls the object.)
// WHERE THE CARD GOES WHEN IT LEAVES THE STACK (D2 / 702.34a / Gearhulk). The driver moves it; no closure does.
enum class Leave : std::uint8_t { Graveyard, ExileAlways /*flashback*/, ExileIfGraveyard /*Gearhulk*/, None /*copy, ability*/ };
Leave leave = Leave::Graveyard;
int card_number = 0;                     // the card in its controller's `casting` zone (0 = no card: ability, copy)
// LEGALITY RECHECK ON RESOLUTION (608.2b), in the state the effect applies to. Empty = untargeted (always resolves).
std::function<bool(const GameState& active, const GameState& owner, const ExStack&)> targets_legal;
// RESOLUTION FOLLOW-UPS (section 6): objects this one puts on the stack when it resolves (an enters trigger, the free
// recast), built from the post-resolution states. Each returned option is a CHOICE of its controller (a trigger's
// target, which instant to recast and its modes): the driver makes it a choice node, never a pick.
std::function<std::vector<Option>(const GameState& active, const GameState& owner)> on_resolve_push;
// RESOLUTION CHOICES OF THE OTHER PLAYER (section 3.5): a tax payment, a Fact or Fiction split.
std::function<std::vector<ResChoice>(const GameState& active, const GameState& owner)> res_choices;
```

**The `casting` zone (D2).** `Player` gets `std::vector<Card> casting`: the cards of that player's objects currently
on an exchange's stack, in either state.
* When an object is cast, its `pay` / `pay_active` moves the card hand -> `casting`. This is one shared helper,
  `CastToStack(g, number)`, which replaces `TakeFromHand(...)` + `graveyard.push_back` in every builder.
* The DRIVER moves the card out on resolution, using `leave`: to the graveyard, or to exile; with `None` (an ability
  or a copy) there is no card.
* The driver moves it out on a counter using the counter's destination, overridden to exile by `ExileAlways`. For
  `ExileIfGraveyard` only the graveyard destination becomes exile.
* Invariant (asserted at every leaf and after every real exchange): `casting` is empty on both sides. It is added to
  the state hash / TT key and to `StatePatchOf`. It is never read outside an exchange.

**The exchange stack** is driver-local, not `GameState::stack`:
`struct ExObj { const Option* opt; int ctrl /*0 = X, 1 = Y*/; int ordinal; bool gone; }`. Object 0 is the window's
own object (`site.spell` or `site.object`). Its effects are the engine's, run by the continuation, exactly as
today.

### 3.2 Nodes and priority

```
Node { Xstate, Ystate (owner, player 0 there), stack (ExObj list), holder ∈ {X, Y}, passes ∈ {0,1}, acts, path }

Root of every window = { holder Y, passes 1 }:
  AfterCast / EtbTrigger / S1 trigger points: X cast or triggered object 0 and passed. That is the own-object fold
  (stack-priority Q4, default kept), and the reason X never has a level-0 menu.
  Step windows: X held priority first (117.3a) and passed, because G6 gives X no step menu.

Expand(node):
  cands = [PASS] ++ Menu(holder, node)          // provider-built, restricted/ordered only; PASS always first
  PASS:  passes+1 == 2 ?  ResolveTop(node) : Node{.., holder = other, passes = 1}
  act a: Pay(a) in both states (pay_active on X, pay on Y), push ExObj{a}, Node{.., holder = same, passes = 0}  // 117.3c

ResolveTop(node):                               // both passed in succession (117.4)
  if stack holds only object 0 (or nothing): LEAF (continuation + FovForecast, section 3.6)
  top = pop
  if !top.targets_legal(...): Leave(top) as countered-on-resolution (608.2b; no effect, no draw)
  else:
     choices = top.res_choices(...)  -> a CHOICE NODE of the deciding player (section 3.5), then:
     apply top.resolve (X state) and top.resolve_owner (Y state);
     if top is a counter: mark stack[counter_target].gone, move its card (dest, leave override) -- if that object
       is object 0, set the window's `countered` exactly as today;
     Leave(top);  SBA (creatures, both states' life loss) -> game over => LEAF (terminal)
     push top.on_resolve_push(...) as a CHOICE NODE of top's controller (one child per returned option, plus
       "decline" where the ability is a "may")
  Node{.., holder = X, passes = 0}              // 117.3b: the active player gets priority after a resolution
```

* **Re-priority (117.3b) is in.** After Y's counter resolves, X gets priority, and Y may act again before object 0
  resolves. Today's window cannot express that (G4).
* **Stacking (117.3c) is in.** After acting, Y keeps priority and may add a second object before X can respond
  (two Hexcatcher sacrifices, or Miscalculation and then Counterspell). That closes G5 inside an exchange.
* **A counter at a lower object.** A counter may target ANY opposing object on the stack, not only the top one.
  Menus get the whole stack (section 3.4).
* **Gone objects.** An object countered while still on the stack is marked `gone` and skipped when the stack
  reaches it. A counter whose target is gone fizzles (608.2b): Dismiss then does not draw.

### 3.3 Termination and the structural bound

* Every act spends a resource: a card leaves hand or graveyard (into `casting`), a permanent is sacrificed or tapped,
  or mana is paid. The provider contract: a menu never offers an action whose cost is already paid in this exchange.
  A unit test fuzzes this: for every act, the resource vector `(hand + graveyard-castables, untapped sources,
  untapped tappers, sacrificeable permanents, life)` strictly decreases.
* Resolution strictly shrinks the stack. Follow-ups come only from resolving objects whose card was spent, so the
  total number of objects is bounded by the cards and permanents involved.
* Hard assert (it ABORTS, it never truncates): objects per exchange <= `2 * (|hand_X| + |hand_Y| + |graveyards| +
  |battlefield|) + 8`. A hit is a provider bug, reported with a repro. This is not a cut: any legal exchange stays
  under it.

### 3.4 The menus (the provider interface)

`duelresp::Responder` gains one method, which both roles use. The existing two become its level-1 / level-2 special
cases.

```cpp
struct ExchangeCtx
{
    duelhook::Window window;  const duelhook::PrioritySite* site;
    bool holder_is_active;                 // X (the active side) or Y (the responder) holds priority
    const GameState* active;               // X's state at this node (Y's projections; read only)
    const GameState* owner;                // Y's state at this node (read only). For X-held nodes: Y's MODEL when the
                                           // decider is X under nc (the menu never reads what its holder cannot know)
    struct Item { int ordinal; int ctrl; Option::Obj obj; const CardDefinition* def; int number; int chosen_x;
                  SpellFacts facts; std::vector<int> target_nums; bool gone; };
    std::vector<Item> stack;               // bottom (object 0) .. top, PUBLIC information only
    int level;                             // acts so far in this exchange
    std::function<bool(int n)> other_can_pay;   // today's payer_can_pay, per node
    bool human;
};
virtual void DuelExchangeMenu(const ExchangeCtx& c, std::vector<Option>& out) const;
```

* **Default implementation, in `DuelBase` and card-driven:**
  * Y at level 0 with only object 0 on the stack -> `DuelResponseMenu` (today's menu, unchanged);
  * X with one Y object on top -> `DuelCounterMenu` (today's answers). `CounterCtx::answering` = that object.
    `counter_target` is set to it;
  * everything else -> `opresp::ExchangeMenu`. This is the counter family generalised over the stack: every castable
    source (section 7) whose counter / modal-counter variants have a legal target among the opposing objects, the
    tax counters, Hexcatcher / Wanderer sacrifices, and Sublime's counter-ability mode against `Obj::Activated` /
    `Obj::Triggered` items. Each target object is a separate option.
  * For Y at deeper levels it ALSO includes the non-counter instant-speed options that `DuelResponseMenu` gives at
    this window (Y can answer X's counter with a flash creature or a draw spell, legal at any priority).
* Copies of a card are one option (an identity fold). Two counters at the same target with the same destination,
  cost and rider are one option (identity). Counterspell and Dismiss differ (Dismiss draws), so they stay separate.
* A deck class that overrides the menu (Enchanted Evening) overrides `DuelExchangeMenu` too, or inherits the
  card-driven default.

### 3.5 Choices made during a resolution

`struct ResChoice { int decider /*0 X, 1 Y*/; std::string what; int n; std::function<void(GameState& X, GameState& Y,
int i)> apply; std::function<std::string(int)> describe; }`. When the object resolves, the driver opens a CHOICE NODE
of `decider`: max for Y, min for X (the zero-sum read used today), with the candidates in provider order and
candidate 0 the default. Its children continue the resolution.

* **Tax payment.** "Counter unless its controller pays {N}" (Miscalculation, Hexcatcher, Wanderer, Mana Leak). The
  decider is the target's controller, with candidates {do not pay, pay}, offered only when it can pay; otherwise only
  "do not pay". This replaces the driver-made "pay {N}" answer (`DuelRunner.cpp:2317-2331`). Ordering rule (it keeps
  the cap-2 identity, and it is "pass wins ties" applied to payment): at the min node of the decider immediately
  above, a "pass then pay" line ranks AFTER the decider's acts, exactly the position today's pay answer has (after
  the counters).
* **Fact or Fiction.** The decider is the OTHER player (16 splits, name-multiset folded: a sound identity fold), then
  the caster picks one of 2 piles. Both are choice nodes.
* **Existing `OwnerChoose` choices** (Brainstorm's put-back, Long-Term Plans, a cycling scry, Cyclone's free cast)
  stay as they are: searched at the real resolution, the provider default in probes. Migrating them to exchange
  choice nodes is owed under the same completeness argument (they run inside the window today), but it moves Cyclone,
  Snow and Mill duel play. It is its own package (R9b) with its own A/B.
* **Admission.** A choice node is admitted with the wave of the level it sits in (section 3.8). When it is not
  admitted, candidate 0 plays, which is the horizon policy. At unlimited budget every choice is searched.

### 3.6 Leaves, the scorer and the real application

* **Leaf** = "both passed with only object 0 left" (or an empty stack in a step window), or a game-over SBA. The leaf
  runs today's continuation (`cont`, `DuelRunner.cpp:2480`): object 0 goes back on the engine stack unless it was
  countered, with targets remapped (`remap_spell_targets`) and pins dropped (`drop_spell_targets`). It is then scored
  by `FovForecast`, with `probe_owner_ops` = the Y-side closures along the path (Y's costs, `resolve_owner` of the
  objects that resolved, and X objects' Y-side effects) in path order.
* **Transposition (a sound fold, default ON).** Leaves are memoised on `hash(Xstate) ^ hash(Ystate) ^
  hash(continuation inputs)`, with the same K seeds. Equal positions get equal scores by construction (same state,
  same seeds, deterministic forecast). Commuting acts (two independent stacked objects) and different routes to the
  same end state then share one forecast. The hash covers `casting` (always empty at a leaf), flashback grants, mana
  pools and the remapped object-0 targets.
* **Two passes per decision.** (1) Enumerate the admitted tree (menus only; cheap next to a ~2 CPU-s leaf) and count
  the distinct leaves after transposition. That count becomes `fc_n`, so `FovForecastMs` prices every leaf of this
  decision. (2) Score.
* **The real application** replays the chosen real path on X's real state and queues Y's ops (`owner_ops`), exactly
  as `apply_pair` does now, with the `casting` moves, counters, fizzles, follow-ups and choices along the path. The
  per-pair bookkeeping (`added_perms`, `x_window_dmg`, `GameOverCheck`, the play events, `chain_next`) runs per path.

### 3.7 Information sets and K samples (how the opponent's hidden counters are modelled)

`duel-stack-priority.md` 3.5, made concrete. The REAL exchange is a sequence of real decisions:

```
node = root (holder Y)
loop:
  decider = node.holder (or a choice node's decider)
  if decider is human: ask (section 10) else:
     for k in 1..K:  sample_k = the OTHER side's hidden zones sampled (NcModelOf / XBlindY, nc_known pins kept,
                     hand size exact); build the decider's subtree on (own REAL state, other side = sample_k)
     value(cand) = Σ_k minimax_k(cand)          // the same K samples for every candidate (common random numbers)
     choose argbest (ties: pass, then menu order)
  apply the choice to the real states; node = its child; stop at a leaf
```

* **Deeper counters in the opponent's hand** come from the samples. At an opponent node inside sample k, the menu is
  built from sample k's hand with the opponent's provider class. So if the sample holds a Counterspell and the mana is
  up, the counter war is searched. Public knowledge (a card revealed by being cast and Remanded, a Mystic Sanctuary
  top card, an FoF pile) stays pinned through `nc_known`.
* Per-sample minimax gives the opponent in sample k knowledge of its own sampled hand, which is correct: it is its
  hand. It is the K-sample expected-value design the USER ruled for (*"we sample all unknown cards at once a certain
  number of times"*).
* Inference from passes (*"if they had it they would have used it"*) is the nck design's scope B. Priority passes in
  an exchange are a new evidence source for it, not a mechanism here.
* **D4 fix:** every decision is priced and levered by its DECIDER: `FovForecastMs(decider_cfg)` and
  `ScopedSideFlags(decider_cfg)`. The scorer itself stays the existing whole-position forecast, read zero-sum
  (unchanged and stated).
* With nc off (`y_blind` false), the decider reads the other side's real zones, as the joint search does today.

### 3.8 Cost and the budget rule

* Leaves dominate cost: about 2 CPU-s each, times K (`duel-stack-priority.md` 1.6). Interior nodes cost one menu
  build each.
* **Depth waves (the price shape, inert at unlimited):**
  * wave 1 = every root candidate answered only by pass (today's level 1);
  * wave 2 = plus the other side's acts at level 2 (today's window). Waves 1-2 are ALWAYS admitted, as today;
  * wave k >= 3 = plus the nodes at act depth k, and the choice nodes inside them.

  Wave k is admitted while `leaves(<= k) * kExchLeafFloorMs <= share`, where `share` is the decider's window share
  (`PlayBudgetMs / (2 * fov_turns)`, the current formula without the leaf divisor). A node beyond the admitted wave
  scores as "both pass from here" (the horizon policy, never a pick). At `--budget-ms 0` every wave is admitted.
* `kExchLeafFloorMs` is a PRICE constant (MTG_DUEL_EXCH_LEAF_FLOOR_MS, a numeric setting, not a boolean lever).
  It is never read at an unlimited budget, and raising the budget admits more depth monotonically. It is the
  `MTG_EQUIP_ROUTE_NODE_UNITS` shape. It still moves budgeted play, so it is validated as a play change (section 11,
  R5).
* **Turn-complete:** an exchange is part of the current turn, so its waves are admitted before the forecast's
  next-turn depth. The forecast's own `fov_turns` are priced after the exchange (USER 10-06 preference).
* **Sound collapses, ON:** the empty-menu fold (no menu -> no node), the own-object fold at the root (stack-priority
  Q4), copy identity, counter-target identity, the transposition memo, the tapped-before-untapped sacrifice
  dominance (as today), and the name-multiset fold of FoF splits.
* **Census (logging only):** `duelcensus::OnExchange(window, levels_admitted, leaves, transposed, max_level)`, plus a
  `[duel-exch]` log line per real exchange with its path. This is what sizes the wave constant before it is tuned.

### 3.9 The other response sites

* `FovCounterStep` (the active side's answer to a Force of Vigor in combat, cycling and end-step sites,
  `DuelRunner.cpp:1174`) becomes an exchange rooted at "Y's chosen Force on the stack, X to act" (holder X,
  passes 0). The same counter war then covers Cyclone's Remand against EE's Force (R3b).
* `CycleResponse` / `EndStepResponse` keep their own Force-target searches. Only the answer part moves.
* `ChainCopy` stays a driver-built menu. Its copy-backs are X objects with `resolves_after`, which in exchange terms
  is a follow-up of Y's copy (`on_resolve_push` with decider X), so the special `resolves_after` path is deleted in
  R3b.
* ALWAYS-SWEEP and `wins_ties` (EE) apply at the ROOT node only (Y's first choice), exactly as today.
* `race_ties` likewise applies at the root only.
* S1 points (`PrioritySite::Kind::CastTrigger / InlineTrigger`) get an exchange with object 0 = the trigger
  descriptor. `GenericWindowY`'s early-out `site.kind != Window -> return false` (`:2238`) is lifted for responders
  whose `DuelExchangeMenu` names that kind (C9, section 9). Engine sites already read `site.countered`.

### 3.10 The cap-2 identity (the first gate)

With `cap = 2`, the following restrictions hold: Y acts at most once (at the root), X at most once (only on top of
Y's object), there is no re-priority after a resolution, and there is no stacking. Under them the leaf set and order
are today's `{pass} ∪ {(y, pass), (y, x)...}`, and the tax-pay rule of 3.5 puts the pay leaf where today's pay answer
is. LIFO resolution matches `apply_pair`.
* SBA placement: answers' resolve effects (counters, draws, indestructible) never change creature SBAs, so per-resolution
  SBA equals today's single SBA. A unit test asserts this on every cap-2 path in the D run.
* D1 is fixed in a separate package (R0) BEFORE this gate. That way the identity compares like with like.

`cap` is a constructor argument used only by the gate and the unit tests. It is not a manifest key or a lever. The
play default is uncapped from R5 on, and the cap-2 path is deleted then (*"delete, don't lever"*).

---

## 4. The split route

Two options:
* (a) Keep the window in Y's process, as `window` is now. X's real decisions are made there, with X's provider
  instance, X's settings (D4) and X's real hand, fetched through `window_hand`.
* (b) Build stack-priority S3 now: `priority` / `act` / `resolve` messages, a model of the other side in each process,
  and no hand transfer.

**Design default: (a) for WP-C5, then (b) as S3 later.** (a) reuses the wire, and it is the smallest step that makes
`split == inproc` hold. That is a design fork, so it is listed as USER question U1.

Changes for (a):
* **`window_x_op`**, a new nested request (Y's process -> X's process, inside `window`), for X's REAL-state library
  operations during the exchange:
  `{ "op": "draw", "n": k } | { "op": "lib_top", "card": num } | { "op": "lib_bottom", "card": num }`.
  X's process applies the op on X's real state on X's thread, through its own primitives. It replies with the real
  card numbers drawn and X's new real hand. Y's scratch applies the same op with those numbers (`HandSwap` + pool
  re-derivation, as `window_hand` does). This closes D3. A draw from an empty library is reported back, and SBA
  decides the loss as usual.
  * Ordering: the op is applied when the REAL path resolves the object, never during the search. Search copies
    draw from the scratch's sampled library, which is the decider's information set (X's real decision in Y's
    process searches on X's real hand plus a sampled library, as X would).
* **`window_hand` re-fetch:** after any `window_x_op`, the next X real decision re-fetches nothing, because the op's
  reply carries the hand.
* **The reply** keeps its shape. The patch now carries `Player::casting` (always empty at the end, asserted) and the
  X hand after the ops. `countered` covers object 0 only. X's countered answer cards move inside the patch (graveyard
  / hand / exile); a library-top move is a `window_x_op`.
* **`human_ask` (nested, existing):** every real X node with a human X crosses as an Ask without `active`
  (`duel_priority` frames carry the human's own state, section 10), so the existing restriction holds.
* **Protocol version** bumps (wire 5 -> 6). A peer that does not know `window_x_op` refuses the duel (fail closed).
* **Gates:** SP (`split == inproc == peer_fb`) on gap-free duels, and the new GAP kind `window_xop_unsupported` must
  count 0. A codec unit plus a recorder test cover each new message.

---

## 5. Own-state instant casts on the opponent's turn (WP-C4 item 2)

The shape: the responder casts an instant whose effect lands in ITS OWN state, and the active side may counter it.
The examples are end-step draw-go (FoF, Charm draw, Cryptic draw + tap/bounce, Sublime, Miscalculation cycling) and
the existing Brainstorm / Long-Term Plans / cycling options.

* **One builder, `OwnInstantOptions`,** replaces the per-kind blocks in section 6 (b) and is fed by the castable
  sources (section 7) and the modal variants (section 8). Each option:
  * `pay` = `CastToStack` + `PayMana(effective cost)` + `FireOnCastTriggers` (costs only);
  * `pay_active` = `TapProjections(TapsOf(...))` (unchanged);
  * `resolve` = the X-state part (a bounce of X's permanent, tapping X's creatures, a steal) or empty;
  * `resolve_owner` = the Y-state part through the REAL resolver: `EffectHandler::Resolve` on Y's state, with the
    entry's pinned modes / targets / choices. That is `CastOwnInstant` minus its first half;
  * `spell_def` / `spell_number` / `card_number` set, so X's counters see it.
* **Windows.** `OwnActionWindows` (`:2308`) adds EndStep (and the modal windows of section 8) when the hand or the
  graveyard-sources hold such a card. The bits are cheap over-approximations; each window re-checks.
* **Held counter mana is not committed** (USER 2026-12-22 Q15 follow-up). The end-step window's `own` state already
  has the turn's earlier responses paid. If nothing was countered, the mana is free, and draw-go is just an option
  beside pass. No penalty and no forced hold: the search decides.
* **The END-STEP-ONLY restriction for pure card-selection spells** (FoF, Brainsurge-like) is a WINDOW choice, not a
  prune of an offered option. The same spell earlier in X's turn reaches the same cards, with less information and
  less mana held. That is a dominance under the duel model (X's turn cannot gain from our having drawn earlier), the
  same argument the existing face-burn prune states. It is sound only while the spell's result cannot change X's turn.
  So spells with an X-state part (Cryptic tap/bounce, Sublime bounce/copy, Charm steal) are offered in every window
  where that part matters (section 8.4). This follows the existing section-6 statement style and needs no lever.
* **Miscalculation cycling** is already offered at the end step (section 6 (a)). Cycling at AfterCast "to dig for an
  answer to X's next spell this turn" is a legal line, but the existing window bits offer cycling at AfterCast only
  when a replacer is threatened. Widening that is a completeness item. It is included in R6 as a WINDOW bit (the
  AfterCast bit while a cycler is in hand), plus the census to price it.

---

## 6. Flash creatures and composite casts (WP-C4 item 3)

* **Generic family, `FlashCastOptions`.** Any creature card castable at instant speed (the Flash keyword, a "may cast
  as though it had flash" grant, or a Vial / Soulstoke put, which are already separate) is one option per window
  where it matters: after attackers (a blocker), at the end step (it untaps with us), at AfterCast (to fuel a
  follow-up, below), and at the draw step / beginning of combat (an ETB that affects X's turn).
  * `pay` = `CastToStack` + mana (effective cost) + cast triggers;
  * `resolve_owner` = the creature enters Y's battlefield and its ETB triggers are COLLECTED. This fixes D1: today
    `PutFromHand` runs in `pay`;
  * `resolve` = the projection enters X's state (`PutResolve`);
  * `on_resolve_push` = the collected enters triggers that use the stack, as follow-up objects (`Obj::Triggered`,
    with the choice of the trigger's target as a choice node of Y).
* **Hexcatcher by name.** Its FLASH half becomes the generic family. Its sacrifice-counter ability stays the existing
  named builder (it is not in `cards.json`; USER-approved partial) and becomes an `Obj::Activated` object, so stacking
  two sacrifices (G5) and Sublime's counter-ability mode fall out.
* **Composite = sequence (each object separately answerable):**
  * **Torrential Gearhulk:** object A (the creature spell) -> resolves -> its trigger T (Y chooses the target: a
    graveyard instant x its cast variants, or "decline"; the variants come from section 8's enumerator with the cost
    cleared and `leave = ExileIfGraveyard`) -> T resolves -> the recast B is put on the stack, CAST (cast triggers
    fire; counted as cast) -> priority. X can counter A (no trigger; Gearhulk to Y's graveyard), counter B (A stays),
    or, with Sublime, counter T.
    * Hexcatcher (noncreature only) can reach B but not A, and Spell Snare (MV 2) can reach only an MV-2 B. The
      draft's `inner_spell_def` field was a one-level workaround for exactly this; the sequence makes it unnecessary.
    * Target-at-trigger, cast-at-resolution: the draft's "collapse target and cast into one choice" is unnecessary
      too. The choice is made once, when T goes on the stack, and the late-bind check at resolution (the target left
      the graveyard -> T does nothing) is the 608.2b recheck.
  * **Snapcaster Mage:** object A -> its trigger T (Y chooses the graveyard instant/sorcery: a choice node) ->
    resolves -> `Player::flashback_grants` += that card's number (Y state; `resolve_owner`). The flashback cast is then
    an ordinary graveyard-source option (section 7), available at Y's next priority in this exchange AND at later
    windows this turn. The grant lives until cleanup, so the duel needs no separate "inner spell".
* **Free casts must target a real stack object.** `FreeCastHasLegalTargets` (`SpellEffects.h`) rejects every counter
  today. The exchange passes the stack (`ExchangeCtx::stack`) to the variant enumerator, so a recast counter's legal
  targets are the opposing objects actually on the stack. In goldfish the stack has no opposing spell, so the result
  stays false, as it is today.
* **TurnSolver (own turn, C7):** the drafts' `gy_free_cast` rider and the Snapcaster post-pass stay as drafted (the
  executor and rollout twins). They are outside the duel window but share section 7's source list and section 8's
  variants.

---

## 7. Graveyard-source casts (WP-C4 item 4, WP-C7)

* **`CastSource`** (`opresp`, used by EVERY builder in sections 3.4, 5, 6 and 8):
  `{ card_number, zone {Hand, Graveyard}, cost (effective, caster-aware: C1), alt {None, Pitch, Flashback, Free},
  extra_pay / extra_pay_active, leave (Graveyard | ExileAlways | ExileIfGraveyard) }`. The enumerator
  `CastSources(own, purpose)` lists:
  * hand cards (`alt None`, plus `Pitch` for Force of Will: 1 life + exile a blue card; one option per DISTINCT
    pitched name, a sound identity fold);
  * graveyard cards with a granted or printed flashback (`Flashback`, cost = flashback cost reduced by Medallion
    (601.2f), `leave ExileAlways`, never combined with Pitch (118.9a));
  * the Gearhulk follow-up (`Free`, `ExileIfGraveyard`).
* **Full modes and targets, no default mode.** A source is expanded through section 8's variant enumerator, exactly
  like a hand cast. Today the Lurrus route builds a bare action, so a flashed-back Cryptic would take a default mode:
  a greedy pick that the shared enumerator removes.
* **Exile-by-cast-mode.** It is the object's `leave` field and the driver's move (3.1). Every goldfish/rollout site
  that tests `from_graveyard && def.params.flashback_cost` (the Snapcaster draft counts about 11) reads the entry's
  `cast_with_flashback` / the new `exile_if_to_graveyard` instead. That is the drafts' C7 work in TurnSolver /
  AIEngine / EffectHandler, kept as drafted.
* **Graveyard readers.** A deck with a graveyard-cast source sets the deck-trait bit (`GyR_GyCastNames`, or the new
  shared `GyR_InstantSorceryNames` for Snapcaster, Gearhulk and Sanctuary), so the sacrifice / land-identity folds do
  not merge states that differ in castable graveyard cards.

---

## 8. The modal shape (WP-C4 item 5)

### 8.1 Data

`CardParams`:
* `std::vector<ModalMode> modal_modes` (PRINTED order; an unknown string is a load error, fail closed);
* `int modal_choose_min, modal_choose_max`;
* per-mode amounts: `modal_draw`, `modal_steal_max_mv`, `modal_target_player_draws`.

`enum ModalMode { CounterSpell, CounterSpellUnlessPays, CounterAbility, BounceNonland, BouncePermanent,
TapAllOppCreatures, YouDraw, TargetPlayerDraws, TokenCopyOwnCreature, GainControlNonlandMvLe }`.

| card | modes | choose |
|---|---|---|
| Cryptic Command | CounterSpell, BouncePermanent, TapAllOppCreatures, YouDraw | exactly 2 |
| Archmage's Charm | CounterSpell, TargetPlayerDraws (2), GainControlNonlandMvLe (1) | exactly 1 |
| Sublime Epiphany | CounterSpell, CounterAbility, BounceNonland, TokenCopyOwnCreature, TargetPlayerDraws (1) | 1..5 |

* Do NOT reuse `modal_choose_n` (Unite the Coalition: modes may repeat), and do not set
  `counters_target_spell_to_graveyard` on these cards (it would make `CastableOnItsOwn` false and hide the non-counter
  modes). `CastableOnItsOwn` = true when some legal subset has no counter mode.
* Boros Charm (`boros_charm_modal`) and Drown in the Loch keep their params. Migrating them to this shape is optional
  later work, only after a byte-identity check.

### 8.2 One variant enumerator, one resolver

* `struct ModalPlan { uint8_t mask; int counter_obj; int counter_ability_obj; int bounce_num; int copy_num;
  int draw_player; int steal_num; }`, carried on `StackEntry` (executor), on the `Action` / `CastRiders` (rollout), and
  in the duel option's closures.
* `EnumerateModalPlans(def, ctx)` (in `SpellEffects.h`, shared by `TurnSolver::CollectActions`, the duel builders and
  the graveyard sources) does three things:
  1. emits every subset of size min..max in which each chosen mode has a legal target (700.2);
  2. takes the target product per mode;
  3. applies the SOUND folds (8.3).

  `ctx` carries the duel stack for the counter modes. In goldfish the stack is empty, so the counter modes drop out.
* `ResolveModalSpell(state, entry, def)` walks the modes in printed order, rechecks each target (608.2b), does nothing
  if ALL chosen targets are illegal, and otherwise applies each mode:
  * CounterSpell: in the duel it is the driver's counter move, keyed by `counter_obj`; in goldfish it never occurs;
  * BounceNonland / BouncePermanent: generalised `BounceNonlandToOwnersHand`, for own or opposing permanents, tokens
    cease to exist, auras are swept, and a creature is removed from combat (506.4);
  * TapAllOppCreatures;
  * YouDraw / TargetPlayerDraws: the draw path. An opponent's draw in the duel is the new channel message Draw;
  * TokenCopyOwnCreature: `CreateTokenCopyOfCard`, then `FireOwnEtbTriggers` (so a Gearhulk copy re-triggers);
  * GainControl: C8.

  The executor (`EffectHandler`) and the rollout (`apply_one`) call this one body, in lockstep, as with
  `ApplyBorosCharm`.
* **The duel split of one plan:** `resolve` = the X-state parts (bounce or tap X's permanents, a steal, removing our
  own projection when our own permanent is bounced); `resolve_owner` = the Y-state parts (our draw, our own bounce to
  our hand, a token copy entering, a grant). The counter part is `counter_target` / `counter`. `targets_legal`
  implements the 608.2b all-illegal rule across both states and the stack.

### 8.3 Keeping it tractable: SOUND folds only (default ON)

1. **Target identity:** permanents equal in full state (name, token-ness, controller, tapped, damage, counters,
   attachments, sickness, combat status) are one target, never folded by name alone. The two players are distinct.
2. **Illegal modes removed:** no legal target -> not a variant (this is the rule, not a prune).
3. **Uncounterable spell:** CounterSpell variants against it are not generated. Targeting it is legal, but the mode
   does nothing, so `{C, Y}` is identical to `{Y}` where `{Y}` is a legal subset (Sublime: always). For Cryptic,
   `{C, Y}` with C doing nothing is kept, and it is folded with `{T, Y}` ONLY when T is provably a no-op AT RESOLUTION:
   X has no creature, and no flash or put source that can add one before then (public: no untapped Vial, no
   instant-speed creature in X's list with mana up). Otherwise both are kept.
4. **Outcome identity:** two plans whose four effects are proved equal by a declarative key are folded. The key is
   the mask with the no-op modes of rule 3 removed, plus the folded targets. Closures are never compared.
5. **The counter target:** each opposing stack object is its own variant, except two objects that are identical by
   rule 1 (two copies of one spell from one controller with equal targets and modes). Those are equal only if neither
   has resolved, so the fold is applied per node.

**What is NOT sound and stays OUT unless measured and agreed** (each becomes a provider ORDER/RESTRICT behind a
default-OFF `MTG_*` lever, with an A/B on the decks it touches plus a d8 b0 / DPE check, and the USER's agreement):
* Sublime "always include YouDraw while the library holds 2 or more cards" (it removes the no-draw subsets: 15 of 31);
* Cryptic / Sublime "never bounce our own basic land" (the Cryptic draft's candidate; not a dominance: Mystic
  Sanctuary rebuys and Sanctuary re-entry exist);
* Sublime "copy only a creature with an ETB or power >= 3";
* Archmage's Charm "opponent draws only when it decks them" (ledger Q3, tied to the open Stroke of Genius question).
  Default as in the ledger: the same as Stroke; human play sees both.

**Width at finite budget (a price, not a prune).** The provider ORDERS variants (counter subsets first at AfterCast,
draw subsets first at the end step). The exchange's leaf share prices them all. If one card's variants alone exceed
`share / kExchLeafFloorMs`, the variants beyond that rank are admitted in a later variant wave. The wave is inert at
an unlimited budget, and pass plus at least the admitted top variants always branch, so no collapse to one option
happens. Same validation as R5.

### 8.4 Windows for the modal cards

* AfterCast: the counter subsets, plus the non-counter subsets (Cryptic `{B t, T}` before X's creature spell
  resolves, a mana-denial bounce, and so on).
* DrawStep / BeginCombat: tap (a fog before attacks), bounce, steal.
* AfterAttackers / AfterBlockers: bounce an attacker or blocker, tap X's non-attacking creatures, steal an attacker,
  a token-copy blocker (AfterAttackers only).
* EndStep: every non-counter subset (draw-go).
* S1 trigger points (C9): Sublime's CounterAbility.
* `OwnActionWindows` sets these bits while such a card is in hand or castable from the graveyard.
* `TricksOf` (`DuelChannel.cpp:1227`) counts a modal tap/bounce/steal card as a combat trick for X's race lookahead.

---

## 9. Where C1, C2, C3, C8 and C9 fit

* **C1, caster-aware cost.** `CastSource::cost = EffectiveSpellCostFor(def, own_state, caster=0, alt)`: one function
  for hand, flashback and pitch (pitch: no mana). It is used by every builder for both roles: Y in its own state, X in
  the active state for its answers (today `AvailableManaPool(act).CanPay(printed)`). Reductions never touch taxes
  (601.2f), cycling (`EffectiveCyclingCostFor` already exists), or a free cast. A unit test: Medallion + 4 Islands
  holds Memory Lapse + Dismiss. Play moves only where a duel deck holds a spell-cost reducer and a response spell that
  it reduces. A grep of the duel decks' lists for `reduces_spell_*` in R1 names them; the expected set is
  Counterspells only.
* **C2, Memory Lapse.** `counters_target_spell_to_library_top: true` -> `CtrKind::LibraryTop` -> `Counter::LibraryTop`.
  The driver already moves object 0 to the library top (`MoveCounteredSpell` dest 2). For a countered Y object
  (X's Memory Lapse on Y's counter) the move is a Y owner op. For a countered X object (Y's Memory Lapse on X's
  answer) the move is a `window_x_op lib_top` in the split. The card on top becomes public known (`m_public_known` +
  the known-top run), so the NC models keep it. `goldfish_inert` stays.
* **C3, a countered Remand still draws.** This is D1, fixed by `resolve_owner` (R0). It covers Remand, every
  `CastOwnInstant` effect, and the flash creature's entry. It moves duel play: Cyclone (Remand), and every duel game
  where X countered a Y end-step draw or flash creature. It is validated as a play change.
* **C8, the steal message.** `MsgKind::Steal { number, Permanent snapshot }`. `Diff` emits it instead of the
  "unsupported: control change" note (`DuelChannel.cpp:739`).
  * `Apply`, in the owner's state: the permanent leaves the owner's battlefield with NO leave-the-battlefield event (a
    control change is not a zone change) and is held as "controlled by the other side", so it re-projects as the
    taker's.
  * In the taker's state it becomes a real, def-present permanent, with counters, attachments that stay, and
    `gained_control_this_turn` (sickness).
  * When it leaves later, its OWNER gets the card (graveyard / hand / exile in the owner's state, through the
    existing leave messages keyed by owner number).

  This also fixes Kiora, Captivating Vampire and Bolas in duels. In an exchange the steal resolves in X's state
  (`resolve`: the projection's controller flips, removed from combat), and the message crosses after the turn.
* **C9, counter target ability.**
  * Inside an exchange, every object built from an ability is `Obj::Activated` / `Obj::Triggered` (Hexcatcher's
    sacrifice, cycling, Gearhulk's and Snapcaster's triggers, Chain Lightning's copy is a Spell). Sublime's
    CounterAbility targets them with no new priority point.
  * Outside exchanges: the S1 trigger points (`Kind::CastTrigger` / `InlineTrigger`) open an exchange with object 0 =
    the trigger. The engine sites already read `site.countered`.
  * ACTIVATED abilities on X's own turn (equip, Lavamancer, cycling outside the Cyclone site) need G1 points, which do
    not exist yet. Until then Sublime's CounterAbility outside exchanges stays a stated PARTIAL (ledger Q5's
    bracket note).

---

## 10. The human side (play viewer)

Every new decision is a prompt. The viewer runs the duel through the human channel (`HumanSide`, `DuelHuman.h`), in
both routes.

| decision | type | when | options |
|---|---|---|---|
| priority in an exchange | `duel_priority` (generalises `duel_window` + `duel_answer`) | every real node where the human holds priority and its UNPRUNED menu is non-empty | `Pass` (index 0) + the menu, labelled with the target object ("Counterspell -> Dismiss (on your Cryptic)") |
| tax payment | `duel_tax_pay` | the human controls the target of a resolving tax counter and can pay | `Don't pay` (0), `Pay {N}` |
| FoF split | `fof_separate` | the human separates | the canonical splits (name-multiset folded), card images |
| FoF pile | `fof_pile` | the human cast FoF | pile 0 / pile 1 |
| trigger target / recast | `free_cast` (existing; Gearhulk) and `gy_target` (Snapcaster) | a follow-up object of the human's | the candidates + `Decline` where "may" |
| modal variant | inside `duel_priority` labels, and the `main_phase(modal)` plan labels on the human's own turn | as cast | one option per variant (mask + targets) |
| steal target | inside `duel_priority` labels | | |

* **The frame** (`extra_json`): `"stack": [{ "ord", "ctrl", "name", "num", "targets", "modes" }]` top-first, `"level"`,
  and the window. The human's own state only, so it crosses the split as an Ask without `active` (`DuelSplit.inc:2868`).
* **Auto-pass** when the human has no legal action. The MTGO-style stops are `duel-stack-priority.md` Q2 (default ON
  there). The engine's play is the same either way.
* **Human menus are never pruned** (`MenuCtx::human`; the lossy levers of 8.3 are off for a human).
* **Viewer code:** `tools/play/duel.js` (types), `index.html` (`SUBDECISIONS`, labels, a stack panel),
  `tools/play/DECISIONS.md`, and `scripts/audit_viewer_decisions.py` MANIFEST rows for every new param ->
  decision-type mapping. It lands in the PRIMARY checkout before the USER plays (viewer hard rules: never from a temp
  directory or worktree; commit references at once).
* **Engine decisions against a human:** the engine's real decision at each of its nodes is searched on its model of
  the human's hand (3.7). Every human node is asked (USER Q5).

---

## 11. Staged implementation plan

Gates (as in `duel-stack-priority.md` 4):
* **U** = units, fail-without / pass-with;
* **I** = goldfish/control identity 23/23 against the parent binary;
* **D** = the duel default identity (300 duels byte-identical);
* **SP** = `split == inproc == peer_fb` with gaps 0;
* **AB** = a paired duel A/B on the decks that move, flips traced to a taken option;
* **GT** = goldfish smoke/regression acceptance when goldfish play moves.

Each package lives on its own `wip/duel-ctl-<wp>` branch and worktree under `.claude/worktrees/`, under the box rules.
Subagents do not push the shared branch.

| WP | content | files | tests (fail-without -> pass-with) | play it moves | validation | kind |
|---|---|---|---|---|---|---|
| **R0** resolve_owner (C3, D1) | split `pay` into costs + `resolve_owner`; move Remand's draw, `CastOwnInstant`'s resolution and the flash creature's entry into it; the driver runs `resolve_owner` only when the object resolves (real path + both probe paths); answers' `back_to_hand` -> `resolve_owner` | `DuelResponse.h`, `OpponentResponses.cpp` (`:1349`, `:1914`, `:2251`, `:1603`), `DuelRunner.cpp` (`:2577`, `:2615`, `:2777`, `ApplyResponses`) | (1) countered Remand does not draw; (2) countered end-step Brainstorm draws nothing and the card is in the graveyard; (3) countered flash creature is in Y's graveyard, not on its battlefield | duel only: Cyclone (Remand), any deck whose end-step draw/flash met a counter; goldfish none | U, I, AB (Cyclone + every small-set pairing with a counter), SP | correctness |
| **R1** CastSource + caster-aware cost (C1) | `CastSource`, `CastSources`, `EffectiveSpellCostFor(caster)`; every builder iterates sources (hand only for now); answers price the effective cost | `OpponentResponses.cpp`, `SpellEffects.h` / `ManaPayment.cpp` | Medallion + 4 Islands: Memory Lapse + Dismiss both offered (fails today); flashback cost reduced; pitch / tax / cycling unreduced | none until a reducer deck plays (D holds) | U, I, D, SP | correctness |
| **R2** (= ledger Integrator I1) Tier-1/2 counters on R0/R1 | Dismiss draw in `resolve` / `resolve_owner`; Spell Snare exact MV; Miscalculation `CtrKind::Tax`; Memory Lapse LibraryTop (C2) incl. the active-answer Y-side move; Force of Will pitch | per the drafts | per the drafts, plus Memory Lapse to the library top, public and known | duel decks holding these cards (none in the small set except via Counterspells); goldfish none (`goldfish_inert` / param-gated) | U, I, D | correctness |
| **R3** the exchange, capped | `Option` fields (3.1), `Player::casting`, `ExStack`, `SearchExchange` (3.2-3.7), tax as a choice node, transposition memo, per-decider pricing (D4), the census; `cap` = 2 in both routes | `DuelResponse.h`, new `src/duel/DuelExchange.{h,cpp}`, `DuelRunner.cpp` (`GenericWindowY` -> exchange driver), `DuelChannel.cpp` (`SearchResponse` kept until R5), `GameState.h` | units per rule: 117.3b re-priority, 117.3c stacking, a counter at a lower object, fizzle on a gone target (Dismiss no draw), flashback exile on counter / Remand, the tax choice node, termination fuzz, the `casting`-empty invariant, a transposition hit; at cap 2, every unit of today's windows unchanged | none (cap 2) | U, I, **D (byte identity at cap 2)**, SP | completeness (infrastructure) |
| **R3b** fold the special sites | `FovCounterStep` -> exchange rooted at the Force; ChainCopy copy-backs -> follow-ups; S1 trigger points open an exchange when a menu names them | `DuelRunner.cpp`, `OpponentResponses.cpp` | Cyclone Remand vs EE Force unchanged at cap 2; chain copy unchanged | none (cap 2) | U, D, SP | completeness |
| **R4** split wire | `window_x_op` (draw / lib_top / lib_bottom), `casting` in the patch, wire v6, `duel_priority` Ask frame; gap kind `window_xop_unsupported` | `DuelSplit.inc`, `DuelWire.*`, `DuelHuman.h` | codec + recorder per message; X's Dismiss-answer draw in split == inproc (a GAP today) | split only (removes a GAP) | U, SP (gaps 0) | correctness |
| **R5** uncap | remove the cap; depth waves with `kExchLeafFloorMs`; delete `SearchResponse` and the cap path | `DuelExchange.cpp` | a mono-blue fixture: Counterspell / Counterspell / Counterspell war resolves to the last counter; re-priority line found only uncapped | **duel play for every deck with counters**: Cyclone (Remand), Merfolk (Hexcatcher stacking, G5), Mill, Counterspells; EE whenever it meets them | AB on the small set + the decks with counters, flips traced; unbudgeted backstop rows smoke the full exchange; d8 b0 spot checks of moved games; no lever (completeness) | completeness; the floor constant is a price, validated in the same AB |
| **R6** modal shape | `modal_modes` params; `EnumerateModalPlans`, `ResolveModalSpell` (executor + rollout lockstep); TurnSolver variants + plan labels; duel `ModalOptions` / answers / windows / `TricksOf`; the folds of 8.3; the AfterCast cycling window bit (section 5) | `CardDatabase.*`, `SpellEffects.h`, `EffectHandler.cpp`, `TurnSolver.cpp` (CollectActions, apply_one), `main.cpp`, `OpponentResponses.cpp`, `DuelChannel.cpp` | Cryptic `{C,D}` on the opponent's spell; `{T,D}` at the end step; 608.2b bounce fizzle cancels the draw; Sublime counter + copy; the fold units (target identity, uncounterable, no-op T only when provably inert); executor == rollout on every variant | goldfish: none for existing decks (param-gated; I 23/23); duel: decks holding these cards | U, I, D, AB (Counterspells duels) | correctness/completeness; the 8.3 narrowings are separate default-OFF levers |
| **R7** graveyard sources + composites | flashback grants (Snapcaster), Gearhulk trigger + free recast with `ExileIfGraveyard`, `on_resolve_push` follow-ups, `FreeCastHasLegalTargets` over the exchange stack; TurnSolver C7 (gy_free_cast rider, Snapcaster post-pass, exile-by-cast-mode sites) | `Player.h`, `GameState.h` (hash), `SpellEffects.h`, `EffectHandler.cpp`, `TurnSolver.cpp`, `AIEngine.cpp`, `OpponentResponses.cpp` | X counters the recast but not the Gearhulk (Gearhulk stays); Hexcatcher reaches only B; Snapcaster grant used at a later window of the same turn; flashback card exiled when Remanded; no default mode on a flashed-back Cryptic | goldfish: Counterspells only (not in the suite yet); duel: Counterspells | U, I, D, AB | correctness/completeness |
| **R8** FoF, steal, counter-ability | FoF opponent split + pick as choice nodes (real separator searched; the provider rule is the ORDER and the default); `MsgKind::Steal` (C8); Sublime CounterAbility at S1 points (C9) | `SpellEffects.h`, `EffectHandler.cpp`, `TurnSolver.cpp`, `DuelChannel.*`, `DuelRunner.cpp` | FoF reveal is not a draw (Spirit of the Labyrinth), short library; steal of an attacker removes it from combat, comes back to its owner on leaving; Sublime counters an S1 trigger | duel: Counterspells; Kiora / Vampire / Bolas duels (the steal) | U, I, D, SP, AB | correctness |
| **R9** human / viewer | `duel_priority`, `duel_tax_pay`, `fof_separate` / `fof_pile`, `gy_target`, stack panel, auto-pass; DECISIONS.md + audit manifest | `DuelHuman.h`, `DuelRunner.cpp`, `tools/play/*`, `scripts/audit_viewer_decisions.py` | viewer smoke with a human stub at every new type; split with a human stub | viewer only | U, viewer smoke, SP (human stub); lands in the primary checkout | completeness (human) |
| **R9b** OwnerChoose into the exchange | the existing put-back / tutor / scry / Cyclone free-cast choices become choice nodes, admitted by wave | `OpponentResponses.cpp`, `DuelRunner.cpp` | a put-back that matters only to the window is found at b0 | duel: Cyclone, Snow, Mill | AB | completeness |
| **R10** (optional) lossy narrowings | each 8.3 "not sound" item as a default-OFF lever, MEASURED; numbers to the USER | providers | per lever | per lever | AB + d8 b0 / DPE + USER agreement | **lossy** |

**Order and dependencies.**
* R0 -> R1 -> R2 can run now, and the ledger's I1 is R2.
* R3 needs R0 (so that the identity compares like with like) and needs `nck` landed for the K-sample machinery
  (`duel-stack-priority.md` S2's stated dependency).
* R3b and R4 follow R3; R5 needs R3, R3b and R4 (both routes uncap together, or SP fails).
* R6 and R7 can be built in parallel with R3-R5. Their duel menus produce Options in the R0/R3 field shape; at cap 2
  they already give the Counterspells deck its one-level play.
* R8 follows R6. R9 follows R5 + R8. R9b follows R5.
* WP-C6 (hold-vs-deploy) is separate. It needs R5 to have anything to hold for.

**Goldfish GT.** Only R6, R7 and R8 touch the goldfish engine, all param-gated on new cards. Existing decks stay byte
identical (gate I). The Counterspells deck enters the suite only through the suite gate (3x Hinata), which is outside
this doc.

---

## 12. Correctness/completeness vs lossy

* **No lever, validated as play changes and accepted:** R0, R1, R2, R3, R3b, R4, R5, R6 (data + sound folds), R7,
  R8, R9, R9b. Each is either a rules fix (D1-D4, C1-C3, C8, C9, 608.2b, 702.34a) or a COMPLETENESS fix (legal lines
  that are unfindable today: counter wars, stacking, re-priority, graveyard casts with full modes, the opponent's
  resolution choices).
* **A price (budget re-pricing, inert at unlimited, validated as a play change, no USER sign-off needed by the rule):**
  `kExchLeafFloorMs` depth waves; the modal variant waves of 8.3.
* **Lossy, default OFF, lever + A/B + d8 b0/DPE + USER agreement:** the 8.3 narrowings (Sublime always-draw, no own
  basic bounce, copy-only-ETB, Charm opponent-draw-only-if-decking). The existing WP10d tax-counter prune is lossy
  once the exchange exists (U2 below).
* **Stated approximations kept** (not new): X's decisions are scored by the whole-position forecast read zero-sum;
  native objects' cast triggers resolve inline (G2); the active side's broader instant-speed menu is S4 (G6); the
  forecast beyond the window is response-blind (horizon policy).

---

## 13. USER questions (each with the default taken; nothing waits on them)

**U1. The split route for counter wars: keep the exchange in the responder's process (a) or build the S3 wire first (b)?**
* (a) adds one nested message (`window_x_op`) and keeps `window`. X's real decisions run in Y's process with X's
  provider, settings and real hand. It is the smallest step to `split == inproc` (about 1 week).
* (b) is `duel-stack-priority.md` S3: each process holds a model of the other side, and no hand ever crosses. It is
  cleaner, but it is 2+ weeks and blocks R5.
* **Default: (a) now (R4), (b) later as S3.**

**U2. The tax-counter prune (ledger Q1, OpponentResponses.cpp section 5 "THE PRUNES") once counter wars exist.**
* Today a tax counter is offered only when the payer cannot pay. At one level that is close to a dominance: the
  payment drains mana nobody can use.
* In a counter war it is LOSSY. Miscalculation first to force a {2} payment, then Counterspell on the answer the
  opponent can no longer afford, is a real line, and the prune removes it at every budget.
* **Recommendation:** delete the prune in R5 (the payment becomes the searched choice node of 3.5).
* **Default until you answer:** the prune stays as it is (it is yours), and R5's A/B reports the games it costs.

**U3. Migrating the existing OwnerChoose choices (Brainstorm put-back, Long-Term Plans, Curator scry, Cyclone's free
cast) into the exchange as searched choice nodes (R9b).**
* Today they are searched at the real resolution, but inside the window scorer's probes they take the provider
  default even at unlimited budget. So a window decision that depends on the put-back is not complete.
* R9b moves Cyclone, Snow and Mill duel play.
* **Default: build it after R5 as a completeness fix with its own A/B.**

**U4. The Fact or Fiction split model inside OTHER searches** (ledger Q4, restated for this architecture).
* In this design the REAL split is searched by the separating side. Inside any search (the caster's, a window
  scorer's), the split is a choice node of the separator, admitted by wave. When it is not admitted, the default is
  the provider rule: public card values, minimise the better pile.
* **Default: that rule as the ORDER and the default, the searched split as the admitted node.** Alternatives: the
  best card alone; the exact worst case (about 16x cost).

Carried from the ledger, unchanged and still open (defaults in the ledger):
* Q2: Cryptic's "counter our own spell" mode is omitted.
* Q3: Charm's opponent-draw (decking only; humans see both).
* Q5: Sublime's CounterAbility outside exchanges is a partial until G1. Inside exchanges, this design gives it fully
  (section 9).
* Q6: the Counterspells cast order.
* Q7 (info): Gearhulk's decline is offered.
* `duel-stack-priority.md` Q1 (response-aware planning, which WP-C6 needs) and Q2 (viewer stops) also stay open.

Not questions (decided by standing rules):
* Pass at every node.
* Completeness at unlimited budget, with depth waves at a finite one.
* Stacking and re-priority are modelled (rules).
* Composite casts are decomposed into objects (rules).
* No default mode on any cast (the no-greedy rule).
* The sound folds are ON; the lossy ones are OFF until data and the USER agree.

---

## Remaining (for the implementer)

* Size `kExchLeafFloorMs` from the R3 census, read at cap 2 with the uncapped tree only enumerated, before R5.
* Confirm `duel-stack-priority.md` S1's InlineTrigger sites expose a usable descriptor for each trigger kind Sublime
  may counter (R8).
* Before R7 lands, grep for every `from_graveyard && ...flashback_cost` site (the Snapcaster draft lists about 11) and
  every `params.draw` reader that would misread FoF's draw 0 (the FoF draft lists 34).
