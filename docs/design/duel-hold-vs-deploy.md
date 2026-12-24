# Duel hold-vs-deploy: valuing our open mana and instants on the opponent's turn (WP-C6 design)

Status: DESIGN (2026-12-24), not built. Scope: `analysis-Counterspells.md` WP-C6. Code read at the integrated duel tip
`.claude/worktrees/duel-stage3-final` (`2fb1076b4`); every `file:line` below refers to that tree. Related designs:
`duel-stack-priority.md` (G9, the exchange, S1-S7), `duel-s1-plan.md` 7.2 (race lookahead), `duel-s1-results.md` 9
(development forecast), `duel-nc.md` 7 (K joint samples), `duel-horizon-and-win-probability.md` (objective and horizon),
`duel-open-questions-2026-12-22.md` (Q15 and the hold rulings).

## 0. USER rulings that bind this design (verbatim)

* Q15 follow-up: *"holding up remand and brainsurge is a real play for cyclone. Having a backup plan to your
  counterspell is a good thing and if we can't do anything with the Brainsurge cards (say we have 3 mana) then it makes
  a lot of sense."* and *"So holding up mana for Remand does not preclude us from casting something else when it is not
  useful."* and *"So essentially we would hold up Remand when it is high value to do so (we are likely to hit something
  good from the opponent) and then fall back on these options if they don't do anything further solidifying the hold
  mana for Remand line. So we can stop their development if it is significant and develop ourselves if it isn't."*
* Counterspell decks: *"Normally they should be countering stuff, but when there aren't relevant spells to counter or
  other ways to develop things to your benefit you might have to sit back and do nothing. This is not an infrequent
  thing in games that counterspell decks win."* So holding everything is never pruned or penalised for an instant-heavy
  deck. Definition of that shape (Q15): *"Essentially the entire deck plays on the opponent's turn."*
* Hold/deploy prunes, Q15: *"We might find that pruning rules are correct in some circumstances, but the reason why
  this is complex is that it depends on the opponent and what they might be doing."* They start as ORDERS and become
  prunes only per opponent, where the data shows it.
* Merfolk (Hexcatcher refinement): *"generally it would rather develop the Hexcatcher and just threaten the counterspell
  than hold it back ... It might like the idea of having it up on the turn that the opponent might do something big,
  though."* This is an ORDER (deploy first). The search must be able to see the reasons to hold.
* Removal timing: *"the best timing for a removal spell is as late as possible, but before the target does something
  negative to us ... or becomes untargetable."*
* Standing CLAUDE.md rules: no greedy pick inside the search window (only the playout beyond the horizon, the d0 runner
  and the attack / mana-payment exemptions); "do nothing more" always offered; a budget re-prices work, it never makes a
  line unfindable; no unbudgeted-only change; "delete, don't lever" for a missing searched capability; a lossy prune
  needs data, a large-budget check and the USER's agreement.

## 1. What the code does today

### 1.1 The notional opponent turn inside our own-turn lookahead

Our own-turn search (TurnSolver, and GameEngine rollouts beyond the horizon) crosses each opponent turn through
`SimulateEndAndStartNextTurn`'s `opponent_turn` lambda (`TurnSolver.cpp:88323-88360`). Its rollout twin is
`GameEngine.cpp:395-420`. In a duel, the only duel-specific step is `duelhook::t_opp_combat` (`DuelHooks.h:16-19`), and
that is `duel::LookaheadOpponentCombat` (`DuelChannel.cpp:2658-2887`). Per notional opponent turn it does, in order:

1. **Untap**: every opponent projection untaps. Our permanents stay as our line left them. They untap only at our own
   untap step, after the hook.
2. **Development forecast** (`develop`, `cfg.forecast`): the forecast for turn k = `turn_number - base_turn + 1`.
   * Its non-combat damage `ft->burn` is subtracted from our life in ONE LUMP before anything else.
   * Then `DevelopTo(s, ft->combat, ...)` adds the permanents it attacked with and applies its pumps.
   * After combat, `DevelopTo(s, ft->end, ...)` adds the rest of what it cast.
   * If our line removed a noncreature permanent of its starting board, the lazy counterfactual `ForecastAlt` is read
     instead (`DuelChannel.h:694-721`).
   * A forecast turn is only `{had_combat, combat view, attackers, end view, burn}` (`DuelChannel.h:683-690`). It has no
     cast events, no stack and no ordering of its spells. Nothing it did to OUR side is applied: removal, discard,
     counters and steal are absent.
3. **Always-sweep** (EE: `DuelAlwaysSweepsCreatures`): the Wave + Opalescence loop before its attack.
4. **Its attack** (every untapped creature with power > 0), on a mirrored scratch state. Our blocks come from the side's
   own policy (`SearchBlocks`, searched). **Our only instant-speed action anywhere in the notional turn is Parallax
   Wave's fade counters** (`cfg.respond`, `SearchWaveBlocks`, `DuelChannel.cpp:2770-2833`).
5. The end view is added. Beyond the forecast's `develop_turns` (3 today) its board neither grows nor burns.

So, the three questions:
* **Does the opponent cast spells in the notional turn?** Not as spells. A forecast (Y's own engine playing Y's next 3
  turns once per K sample, before our turn, against our board as it stood, `PlayForecast` `DuelRunner.cpp:3197-3315`)
  is pasted in as board deltas plus a burn lump. There is nothing to respond to.
* **Do our response windows run there?** No. `duelhook::t_window` / `t_priority` are installed only for a side's REAL
  turn and decline every copy (`DuelHooks.h:120-123`, `duel-stack-priority.md` 1.3). The menu machinery
  (`opresp::Menu`) is never consulted inside a search, a rollout or a forecast.
* **Is our held mana ever used?** No. Untapped lands and instants in hand do nothing between our end step and our next
  untap. A main-phase cast of an instant (Archmage's Charm for two cards, Brainsurge, a flash Snapcaster) therefore
  weakly DOMINATES holding it in our lookahead: the same state plus the effect a turn earlier. The search taps out
  unless the cast has a cost the objective sees. Holding wins only a tie, which is the duel-stack-priority G9 gap
  ("response-blind"), seen from the holder's side.

### 1.2 The REAL opponent turn (what happens after we hold)

`GenericWindow` (`DuelRunner.cpp`, `duel-stack-priority.md` 1.3) opens our windows on the opponent's real turn.
`opresp::Menu` (`OpponentResponses.h:1-70`) offers:
* counters (WP10d: Counterspell, Remand, Drown, Sink, Hexcatcher / Wanderer taxes; `CtrKind`,
  `OpponentResponses.cpp:1196-1203`);
* instant burn;
* section 6 own actions: cycling, and instant draws / tutors with no target or choice at the END STEP (Brainstorm,
  Brainsurge, Long-Term Plans: draw-go, `OpponentResponses.cpp:1720-1730`); a flash creature after attackers and at the
  end step; Sink's permanent mode.

Each option is searched by `SearchResponse` (max-min, pass first, pass wins ties). The leaf is `FovForecast`, the rest of
the active turn and then `fov_turns` turns, played with every hook null. Two consequences:
* the per-card drafts' "nothing offers an end-step draw" (Archmage's Charm draft) is stale for this tip. Simple
  instant draws are offered. What is missing is the modal / pile / flash / graveyard-cast families (FoF, Charm, Cryptic,
  Sublime, Snapcaster, Gearhulk): WP-C4 and WP-C7.
* at an AfterCast window, "pass" is scored WITHOUT our later end-step use of the same mana (the continuation is
  hook-null). Pass is undervalued against "counter" exactly when the mana has a fallback, the inverse of the own-turn
  bias. Section 4.8 fixes this.

### 1.3 Unpredictable Cyclone's held-instant handling

* **On the opponent's real turn:** Remand at AfterCast (`CtrKind::Remand`). Brainstorm, Brainsurge and Long-Term Plans
  at the end step. Cycling at the end step and in response to a cast that threatens the Cyclone. All are searched as
  above.
* **On its own turn:** nothing. `CycloneDuel.cpp` has no hold logic (grep: no Remand / hold / untapped reads). Its
  cantrips go first on its own turn (USER Q15 / C3). Because of 1.1, the search never values leaving {1}{U} or {2}{U}
  open: Remand and Brainsurge do nothing in its lookahead.
* `duel-small-set-stages.md:56` records "Remand hold-up NOT built (large item)". `duel-stage3-claude-checkpoint.md:56`
  leaves open "whether Cyclone's own-turn search VALUES the hold". From the code, it does not. Cyclone holds only by
  accident: nothing castable, or a tie.

### 1.4 Precedents this design reuses

* **`GameState::duel_hex_search`** (`GameState.h:602-613`): the opponent's PUBLIC Hexcatcher is priced inside OUR
  search as a predicted outcome of our cast. It removes no option. The opposite direction of this problem, the same
  shape.
* **`BoundaryFan`** (`TurnSolver.cpp:123453+`, used in `FSLineTail` at `:126147` and `:126264`): the searched fan at
  the turn crossing inside the search window. A provider menu is ranked with the provider's own answer first (ties keep
  it). The chosen rank is stamped as a `scripted_*` pin that the crossing consumes. The census "searched-frame unpinned
  pick" (must be 0) proves no in-window greedy. It already carries decisions made at the opponent's end step: morph
  face-up, Orchard gifts, crossing lands.
* **`ForecastAlt`** (`DuelChannel.h:694-721`): a lazily computed forecast of Y without one permanent. It is a pure
  function of the forecast's inputs, computed on first read.
* **`DecisionProvider::PaymentHoldUp`** (`DecisionProvider.h:3818-3823`): the shared payer PREFERS a payment that keeps
  named costs payable. It is an ordering, never a refusal.
* **`duelresp::Option` / `MenuCtx`** (`DuelResponse.h:37`, `:140`): a response is a set of closures on the active
  state (`pay_active`, `resolve`) and on the responder's own state (`pay`). Our lookahead state holds BOTH sides
  (opponent = projections), so a mirrored scratch of the opponent side (as the combat hook already builds) lets the
  lookahead run the SAME options the real window runs.

### 1.5 The objective the hold must register in

Per K sample, a line scores its win turn. No win = `max_turns + 1`, and all no-wins are equal. Beyond the horizon the
leaf is the horizon rollout, which faces the opponent's board attacking each turn. (`duel-horizon-and-win-probability.md`
1.) A counter therefore earns value only by:
* preventing a death inside the horizon or rollout,
* letting us win sooner (cards drawn at end step, a flash body that attacks a turn earlier), or
* through a leaf term (LifeDanger, behind `MTG_DUEL_LIFE_LEAF`, default off; any later win-probability leaf).

For a slow control deck, stopping development that does not kill us within the horizon is invisible to the objective.
This design gives the search the capability; that horizon work decides how much a stopped threat is worth.

## 2. Requirements

1. On our own turn, the hold (the idle pass, or a partial deploy) must be scored by what the held mana and cards do on
   the opponent's following turn: the counter branch AND the end-step fallback (draw-go, flash creature, cycling).
2. Every response decision at a notional opponent turn with search depth remaining is a SEARCH node: `{pass} U menu`,
   pass first. Beyond the horizon a playout policy may choose.
3. What the opponent does there comes from its existing model: the development forecast, public information plus the
   K hidden-hand samples. It may not read its real hand.
4. Completeness at large budget: at `--budget-ms 0` every legal reaction is enumerated. A finite budget only prices
   them.
5. Decks with no instant-speed action are byte-identical, and so is every goldfish / control / mulligan thread (all
   hooks null there).
6. The lookahead offers the same actions, with the same legality and costs, as the real window. One menu, two callers.

## 3. Three designs compared

**A. Reaction fan (searched reactions to forecast events at each in-window crossing).** The forecast records Y's turn
as an ordered EVENT list (each cast and what it became). At each in-window crossing, a `BoundaryFan` axis enumerates our
reaction plans for that opponent turn:
* for each event in order: pass, or each legal counter we can still pay;
* after attackers: pass, or a flash blocker;
* at the end step: pass, or each instant-speed own action payable from what is left.

The plan is stamped as a pin. The lookahead hook applies it: struck events do not develop, their burn is not taken,
our card and mana are spent and our own-state effects resolve. Beyond the horizon a playout rule chooses.

**B. Priced "held answer" credit at the leaf.** No branching. At each notional opponent turn (or at the leaf), a value
is credited for held answers. Either:
* B1: strike the first or best forecast event a held counter could pay for, or credit a draw if none (a fixed rule), or
* B2: an abstract term, roughly value(untapped mana x instants in hand), weighted per opponent.

**C. Live simulated opponent turn with the real exchange.** At each notional turn, Y's engine plays the turn LIVE on the
line's state (not a pre-made forecast), and our real `GenericWindow` / `SearchResponse` runs at every cast and step, with
the `FovForecast` leaf.

| | A. reaction fan | B. leaf credit | C. live turn + real exchange |
|---|---|---|---|
| No greedy in the window | yes: searched axis, pass first; policy only beyond the horizon | **B1 violates it** inside the window (a fixed pick of which event to counter, and counter-vs-draw). Legal only as a beyond-horizon term. B2 is a valuation, not a decision | yes |
| Completeness at large budget | yes (every reaction plan is enumerated at b0) | n/a (finds no reaction line, only scores the hold) | yes |
| Opponent fidelity | forecast as today (one Y line per sample, response-blind Y). Stage 5 replays Y after a counter | same forecast, no reaction | best: Y reacts to the line |
| Information | per-sample plan sees the whole forecast turn (within-turn fusion, 4.6) | same | same, plus nested K |
| Cost | (1 + menu) per crossing, mostly folded to 1 (4.7). Waves and prices at finite budget | ~0 | a Y turn search per crossing per line, plus a `SearchResponse` per event. Forecasts already take 78-98% of opponent CPU, so this multiplies that by the tree size. Not affordable |
| Complexity | M-L: event capture, a fan axis, hook application, shared menu | S | XL (overlaps S2 + S7 of `duel-stack-priority.md`) |
| Fits existing pieces | `BoundaryFan`, `ForecastAlt`, `opresp` options, `PaymentHoldUp` | LifeDanger-style term | the exchange (S2), response-aware planning (S7) |
| Weights to tune | none in the window | B2 has USER-owned weights; lossy | none |

**Recommendation: A**, with B's idea used only where it is allowed: as the beyond-horizon playout rule (4.5), never as
a scorer inside the window. C is the long-term direction once S2/S7 exist. It is not affordable as the per-crossing
model, and nothing in A blocks it later: the event list and reaction menu become C's inputs.

## 4. The recommended design (A) in detail

### 4.1 Forecast events (`ForecastTurn::events`)

`PlayForecast` records each spell Y casts on its forecast turn. It installs a RECORDING priority hook on the forecast
thread for the forecast's top-level state only: pointer match, the same "declines every copy" contract as the real hook,
so Y's own searches and rollouts inside the forecast never see it. At `AfterCast`, it records
`ForecastEvent { seq, step (pre-combat / post-combat / combat / end), card (public face), mana value, types,
counterable (not uncounterable, not a land), produced (projection numbers the spell put onto the battlefield, filled
when the next event or the step closes), burn (our life lost between this event's resolution and the next record,
combat damage excluded), x_value }`. The `burn` lump stays as the sum. An event with neither `produced` nor `burn` is
**model-inert**: the lookahead does not represent its effect (removal of our permanents, discard, card draw for Y).
Later work that projects such effects (forecast removal of our board is a named gap today) turns them live.

Activated abilities (Cyclone cycling, equip) are recorded as events with `spell == false`. They are counterable only by
Sublime's ability mode (WP-C9). Same pattern.

This stage changes nothing that is read: byte-identical (gate D).

### 4.2 The reaction menu: one menu for the lookahead and the real window

`DuelBase` gains `ReactionMenu(const GameState& own, const ForecastTurn& ft, const ReactionCursor& cur, Point point,
std::vector<duelresp::Option>&)`. It is built from the SAME card-driven code as `opresp::Menu`:
* `CounterLegal` / `HandCounterKind` for counters;
* the section 6 own-action builders for the end step and after attackers.

It runs against a mirrored scratch of the opponent side (the combat hook's construction) carrying the event as a
`PrioritySite::spell`, so every legality, cost, cost-reducer (WP-C1) and tax rule is shared. Points per notional turn:
* each event in order (counters, and instant burn or bounce at a permanent the event produced);
* AfterAttackers (flash blockers: Hexcatcher, Snapcaster, Gearhulk; Sink at an attacker);
* EndStep (instant draws, cycling, flash creatures, FoF / Charm / Cryptic / Sublime once WP-C4 lands, end-step burn to
  face).

Pass is always entry 0. Deck providers may ORDER the menu (Merfolk: deploy-first; the USER's hold orders) and may not
pick.

### 4.3 The fan

A new `BoundaryFan` axis `react_`, active only when `t_lookahead.forecast` is set, the crossing is in a searched frame,
and the reaction menu is non-empty at some point (else no axis: byte-identical).
* Its digits are an ODOMETER over the points in time order: event 1, event 2, ..., AfterAttackers, EndStep. Each
  digit's radix is learned as the fan crosses, as the Defense-of-the-Heart ranks are, because what is payable at a
  later point depends on what the earlier digits spent.
* Rank 0 everywhere = all pass = today's line, first, so ties keep today's play.
* `Stamp` writes `GameState::scripted_opp_reaction`, a small vector of ranks keyed by the crossing's turn number.
* `Cross` runs `SimulateEndAndStartNextTurn`, whose hook reads the pin.
* There is no executor `Record`. The real opponent turn is real, and our real reaction is decided afresh by
  `GenericWindow`. The pin is a prediction that lives only in the lookahead line.

Hosts: the existing fan sites in `FSLineTail` (`TurnSolver.cpp:126147`, `:126264`) and the `SolveWithLookahead`
crossings, so executor and rollout lockstep twins stay in step. The existing `champion-axis` style census gains a
counter, "reaction decided by policy in a searched frame", which must read 0.

### 4.4 Applying a reaction inside the hook

`LookaheadOpponentCombatImpl` is restructured from "burn lump, combat view, end view" into an event walk. The forecast's
own views stay the source of truth for what Y's board looks like, minus whatever we struck.
1. Untap, as today.
2. For each event in order: apply our pinned reaction.
   * **Counter**: pay with our untapped sources in OUR state (they untap at our untap step, so tapping only does the
     accounting) and move the counter card. Run its own-state rider: Dismiss draws, Miscalculation's tax, Force of Will's
     pitch and life. Add the event to the line-local `GameState::duel_fc_struck`: its `produced` numbers are never
     developed and its `burn` is not taken.
   * **Pass**: take its burn now, in order, so a counter on a later burn spell saves exactly that spell's damage.
3. Always-sweep, then combat on the developed board minus struck permanents. The AfterAttackers digit can add our flash
   blocker to the mirrored defenders before `SearchBlocks`.
4. The EndStep digit: resolve our instant-speed own action in our state. This reuses the `Option::pay` closures (draws
   from our blind/NC library sample; a flash creature enters under our control and can attack next turn).
5. The end view minus struck. `duel_fc_struck` persists along the line, so a struck permanent stays absent from turns
   k+1... (`DevelopTo` skips numbers in the set).

Remand and Memory Lapse are struck for THAT turn in stage 2. Y recasting them (Remand: from hand; Lapse: redrawn) is
stage 5's counterfactual replay. Until then it is a stated approximation in Y's favour: it slightly over-values
Remand / Lapse, by about one turn of tempo.

### 4.5 Beyond the horizon: the playout policy (permitted greedy)

In rollouts and past the horizon, the same hook applies a RULE (`DuelBase::ReactionPolicy`, ordered by the deck
provider):
* counter the first live event that is counterable and payable, using the cheapest legal counter (Spell Snare /
  Remand / Lapse before Counterspell before Cryptic before Force of Will pitch);
* then, at the end step, cast the instant-speed own action that uses the most of the remaining mana (draws before flash
  creatures, ties by provider order);
* never cast a counter in our own main phase (it has no target there).

This is a heuristic, so it is measured (section 6). It is still a policy beyond the horizon only. The rollout's own
main-phase cast policy must stop tapping out for instants it would rather hold. For an instant-heavy deck the playout
casts instant-speed cards at the opponent's end step, not in main. That is a provider ORDER in the deck class.

### 4.6 Information and strategy fusion

The reaction plan for sample k is optimised knowing sample k's whole forecast turn. At an event the real decision sees
only the event and the public board, so most of the plan is non-clairvoyant: countering an event is decided with the
event on the stack, and the end-step choice is made after everything Y did. The clairvoyant part is **within-turn
anticipation**: "pass the 2-drop because the 5-drop comes next" is chosen with certainty about the 5-drop.

The K-sample root aggregate (`duel-nc.md` 7.2) still prices the root decision (hold vs deploy) as an expectation over Y
hands. That is exactly the USER's "likely to hit something good": samples where Y casts nothing worth countering score
the hold through its fallback only. The remaining optimism is shared by every hold candidate and bounded by one turn.
It is stated, and measured as the rate at which the chosen plan passes a counterable event and then counters a later
one (USER question 1).

### 4.7 Cost control

**Sound folds (default ON, no lever; each with a unit):**
* empty menu (no instant-speed card in hand, or nothing payable): no axis. This covers most crossings of every deck,
  and every crossing of a deck without instants.
* identical cards fold (four Counterspells are one option).
* an unpayable option is not listed.
* uncounterable events and lands are skipped.
* **a counter on a model-inert event with no own-state rider is folded into pass.** Under the model it leaves the
  state identical except for a lost card and lost mana, and "do nothing more" is weakly better. A counter WITH a rider
  (Dismiss's draw) stays. This fold disappears event by event as the model learns to represent more effects (4.1).
* a reaction plan whose post-crossing state equals another's folds through the per-turn signature dedup the fan
  already uses.

**Budget (re-prices, never refuses):**
* Waves per crossing. W0 = all pass (today). W1 = at most one non-pass digit per opponent turn, plus "counter then the
  end-step action with what is left". W2 = the full odometer.
* A per-link unit price, the `MTG_EQUIP_ROUTE_NODE_UNITS` shape: it returns at once when `budget == nullptr`, so it is
  inert at `--budget-ms 0`, where every wave runs.
* Turn-complete preference (USER 10-06): the crossing right after the CURRENT turn (the hold-now decision) is admitted
  through W2 before any deeper turn's depth. Deeper crossings get W0 then W1 then W2 as the budget allows.

**Size.** Per crossing, the width is `prod_i (1 + c_i) x (1 + a_att) x (1 + a_end)` before mana bounds.
* Cyclone: c <= 1 (Remand), a_end <= 3. Mana bounds make it typically <= 4, often 1.
* Merfolk: Hexcatcher / Sink, typically <= 3.
* Midrange Burn: Bolt / Jet / Blaze at produced creatures plus end-step face burn: the largest of the small set,
  about 4-8.
* EE: Force of Vigor at a produced enchantment or artifact; the pitch costs no mana, so it is mostly a card decision,
  about 2.
* Counterspells: 4-5 distinct counters x 1-2 events x 3-4 end-step actions, mana-bounded to about 10-30 at W2.

The multiplication across the 4-5 in-window crossings is what the waves and prices exist for. Stage H0 measures the
real widths before any budget numbers are set.

### 4.8 How it composes

* **Race hook** (`t_opp_combat`): the fan is consumed inside it, so all three sites (TurnSolver's crossing, GameEngine's
  rollout twin, the forecast's own Y-side lookahead) run one routine. In the forecast's Y-side lookahead there is no
  forecast of X (`PlayForecast` comment: "a forecast inside a forecast is not modelled"), so the axis is absent there:
  no events, no menu.
* **Development forecast:** supplies the events. Stage H5 gives counters their own lazy counterfactual: the forecast
  replayed from turn k with the spell countered (card to graveyard, hand or library top by `CtrKind`, mana spent). It is
  keyed `(turn, event, kind)` and is a pure function of the inputs, like `ForecastAlt`. Struck permanents and
  `ForecastAlt` removals combine as today ("the first in board order", a known approximation).
* **Forecast length:** beyond `develop_turns` there are no events, so holding is worth only the end-step fallback in
  our lookahead's later turns. The agreed direction "5-6 turns everywhere" (`duel-horizon-and-win-probability.md` 0) is
  a dependency for good deep holds, not a blocker for the first crossing.
* **LifeDanger:** a countered burn spell saves exact life at the event, so with `MTG_DUEL_LIFE_LEAF` on, the saved life
  is priced by the curve with no new term. Nothing here reads the curve directly.
* **NC-K:** one forecast per sample gives one event list per sample. The root candidates are unchanged: the idle pass
  and partial deploys already exist. Only their values change.
* **Hexcatcher model / always-sweep / Wave respond:** unchanged and ordered: the Wave exile stays in the combat digit's
  block search, and the sweep stays before the attack.
* **The real window's scorer** (coherence fix, H4): `FovForecast`'s continuation of the active turn runs the responder's
  END-STEP playout rule (4.5) instead of a null end step. "Pass" at an AfterCast window then carries its draw-go
  fallback, matching what our own-turn lookahead assumed when it held. This is permitted: the continuation is past the
  window's search.
* **Payment:** `DuelBase::PaymentHoldUp` returns the costs of the reaction-menu options in hand, cheapest first.
  Cyclone then pays a main-phase spell with the Mountain and keeps the Island for Remand. It is an ordering of payments
  within the standing payment exemption, never a refusal.
* **Opponent play-around:** Y still casts into our open mana, because Y's own search is response-blind (G9) and its
  forecast copy plays the same way. That is the faithful model of today's Y. Y playing around our counters is
  `duel-stack-priority.md` S7 (its Q1, still open), outside this design.

### 4.9 End-step draw-go value

Draw-go is the EndStep digit. Its value reaches the objective through the next turns of the line: the cards drawn at
the opponent's end step are in our hand for our next main phase, just as a main-phase draw on our own turn would have
left them, but the mana that drew them was ALSO available to counter during the opponent's turn. So "hold Counterspell + FoF mana, counter if worth it, else FoF at their end step" is
scored as the better of its two branches in each sample. This is the USER's "backup plan", and it makes a hold weakly
better than a main-phase cast of the same instant draw whenever the draw has no own-turn use. The one known asymmetry
is cleanup: cards drawn at the opponent's end step skip one hand-size check (FoF draft). That is modelled for free,
because the draws land after their cleanup in the hook order.

### 4.10 What stays approximate (stated)

* One Y line per sample (forecast), response-blind. Countered spells are struck until H5 replays Y.
* Within-turn anticipation (4.6).
* Forecast effects on OUR board (removal, discard, steal) are not projected, so counters on those events fold as
  model-inert. A sweeper is countered only for the burn or board it is recorded to cause.
* Counter wars: one level (the answer is not answered), as in the real windows (WP-C5 extends both together).
* Beyond the forecast and beyond the horizon: the playout rule.

## 5. Staged plan

Gates: **U** units; **I** goldfish / control identity vs the parent binary (all hooks null); **D** duel default identity
(byte-identical duels where a stage is meant to be play-neutral); **AB** held-out paired duel A/B, per deck, flips traced
to a taken reaction; **R** every worse game recovers at `--depth 8 --budget-ms 0`. One worktree / branch per stage
(`wip/duel-hold-h<N>`), with the box rules (one big process, `box_lane.sh` for small jobs).

| Stage | Content | Files | Tests (fail without / pass with) | Gates | Moves play | Class |
|---|---|---|---|---|---|---|
| **H0** census + failing scenario | Count per own-turn decision: untapped mana at our end step, reaction-menu widths per point (dry run, no use), forecast events per turn, and how often the idle pass ties a cast plan. Add a scenario unit that **fails today**: Cyclone T3, 3 lands, hand Remand + Brainsurge + a low-value 3-drop; sample's forecast casts a 3-MV threat that kills within the horizon. Assert the chosen root keeps {1}{U} up | `DuelChannel.cpp` (census only), `test/unit/test_duel_hold.cpp` (new) | the scenario fails (documents the gap) | U, I, D | none | instrumentation |
| **H1** forecast events | `ForecastEvent`, the recording hook in `PlayForecast`, per-event burn attribution, `produced` capture | `DuelChannel.h` (struct), `DuelRunner.cpp` `PlayForecast`, `core/DuelResponseHooks.h` (recorder site reuse) | a scripted Y turn (land, 2-drop, Bolt to face, haste creature, attack) yields 3 events in order with correct `produced` / `burn`; sum of burns == old lump; Y's searches inside the forecast never call the recorder | U, I, D | none | correctness (model data) |
| **H2** event-walk hook + struck set | Restructure `LookaheadOpponentCombatImpl` to walk events; `GameState::duel_fc_struck`; `DevelopTo` skips struck; per-event burn timing | `DuelChannel.cpp`, `GameState.h` | with an all-pass pin the hook is byte-identical to today on 300 duels; a struck haste creature does not attack and stays absent next turn; a struck Bolt saves exactly 3 | U, I, D | none yet (nothing strikes) | correctness |
| **H3** reaction menu + fan | `DuelBase::ReactionMenu` sharing `opresp`'s legality builders; `BoundaryFan::react_` axis, pin, hook application; sound folds; W0-W2 + per-link price; searched-frame census | `ai/duel/DuelBase.h`, `ai/duel/OpponentResponses.cpp/.h` (factor builders), `TurnSolver.cpp` (fan axis), `GameEngine.cpp` (rollout twin), `DuelChannel.cpp` | H0 scenario now PASSES; "hold Remand + Brainsurge with nothing useful to cast" chosen when Y casts nothing (fallback) and "deploy" chosen when a useful 3-drop exists and Y's forecast casts nothing worth Remanding (USER: *"develop ourselves if it isn't"*); at b0 the fan enumerates exactly the odometer size; rank 0 = all pass; identical counters fold; model-inert counter without rider folds, Dismiss kept; searched-frame policy count == 0; menu parity: for a window state, `ReactionMenu` labels == `opresp::Menu` labels | U, I, D on decks with no instant-speed action, AB, R | Cyclone, Merfolk, Midrange Burn, EE (FoV hard-cast), Stompy (Worldly Tutor at end step); every opponent indirectly | **capability (no lever)**: a play change, validated, no default-off flag left behind |
| **H4** playout rule + payment + window coherence | `DuelBase::ReactionPolicy` beyond the horizon; deck provider ORDERS (Merfolk deploy-first; instant-heavy decks hold-first); `PaymentHoldUp` for the menu's costs; `FovForecast` continuation runs the responder's end-step rule | `ai/duel/*Duel.cpp` (orders), `DuelBase.h`, `DuelRunner.cpp` (`FovForecast`) | rollout never main-casts a counter; Cyclone pays a 2-drop leaving U+1 (Island kept); an AfterCast window's "pass" leaf includes the end-step Brainsurge draw (fails today: hand unchanged after the continuation) | U, I, AB per deck that moves | same decks | **model / heuristic**: the playout rule and the window-continuation change are measured (A/B); the orders are USER-owned per deck |
| **H5** counter counterfactuals | Lazy `(turn, event, kind)` replay of Y's forecast with the spell countered (graveyard / hand / top) | `DuelChannel.h` (`ForecastCounterAlt`), `DuelRunner.cpp` (`MakeForecast`) | Remand's struck creature reappears as a recast next turn; Lapse's card is Y's next draw; never-read alternatives are never computed (counter of games played) | U, D (alt never read => identical), AB (struck vs replay), CPU report | Cyclone (Remand), Counterspells (Remand-likes, Lapse) | **model approximation**: adopt on the A/B + CPU, reported to the USER |
| **H6** Counterspells | After WP-C1..C9 land: FoF piles / Charm / Cryptic / Sublime / Snapcaster / Gearhulk options flow into `ReactionMenu` through the shared builders; the deck's provider orders | per-card sites (ledger) | per-card units from the drafts; H0-style scenario: T4 with Counterspell + FoF and nothing to cast: hold chosen; Y forecast casts a 4-drop: countered in the plan, FoF otherwise | U, I, AB vs the small set | Counterspells (and every opponent vs it) | capability |

H1-H2 can land before H3 (play-neutral). H3 is the change that moves play. H4 should follow H3 directly, because
without the playout rule the rollout still taps out beyond the horizon and dilutes H3's signal. H5 is an independent
fidelity step.

## 6. Validation

* **Gates per stage:** as in the table. I and D are mandatory for H1-H2. Decks with no instant-speed card stay
  byte-identical through H3.
* **Held-out A/B** (H3, then H4, then H5, each against its parent binary), per the duel conventions:
  * one pooled `mtg --batch`;
  * all ordered pairings of the small set (EE, Stompy Surprise, Merfolk, Unpredictable Cyclone, Midrange Burn), both
    seats;
  * held-out seeds (not the census / sweep seeds), paired by seed and game index, `MTG_PGO=0` on both arms for
    wall-clock;
  * report per deck: win share and se, flips each way, CPU per side, and the census numbers (widths, waves admitted,
    how often each reaction point is used, and the agreement between the plan's predicted reaction at crossing 1 and the
    real window's choice: "held then used", "held then fallback", "held then wasted").
* **Every slower or flipped-to-loss game** is traced to the taken reaction and checked at `--depth 8 --budget-ms 0`. A
  non-recovering one is root-caused (USER 12-22: the defect may be the OPPONENT's response, and variance is checked on a
  second seed set).
* **Counterspells:** added to the A/B once its cards are in (H6). Its readiness bar is the small-set protocol (all
  pairings, both seats).
* **Expected direction:** Cyclone holds Remand on turns with no useful development and the forecast showing a real cast
  (the USER's line). Merfolk deploys Hexcatcher first (order) but holds when the forecast shows the big turn. Midrange
  Burn holds Bolt for a produced creature instead of a main-phase face Bolt when the creature matters. EE barely moves.

## 7. Correctness vs lossy, per part

| Part | Kind | Rule |
|---|---|---|
| Event capture, event-walk hook, struck set, shared menu, fan axis with pass first, hook application | capability / correctness | play change, validated, no lever ("delete, don't lever") |
| Sound folds (empty menu, identical cards, unpayable, uncounterable, model-inert without rider, post-state dedup) | sound collapse | default ON, a unit each |
| Waves W0-W2 and the per-link price, turn-complete admission | budget re-pricing (inert at b0) | allowed. It moves budgeted play, so A/B as a play change |
| Beyond-horizon reaction rule, window-continuation end-step rule | heuristic policy beyond a horizon | permitted greedy; measured by A/B; deck-specific ordering is the USER's |
| Struck vs counterfactual replay (H5) | opponent-model approximation | A/B + CPU, result reported to the USER |
| Any PRUNE of the reaction menu (e.g. counter only events above a threat tier, cap events per turn, "never hold for more than N turns" for developing decks) | lossy | lever default OFF, held-out A/B + b0 check, USER agreement (none proposed now) |
| Any leaf CREDIT for held cards / mana (design B2) | valuation | USER-owned. Not proposed. |
| Per-deck hold / deploy orders (Merfolk deploy-first; instant-heavy hold-first; Cyclone cantrips-first) | ordering | USER-owned per deck (already ruled for Merfolk, Cyclone; Counterspells' cast order is open in its ledger) |

## 8. USER questions (defaults taken; nothing waits on them)

1. **Within-turn anticipation in the reaction plan (4.6).** In each hidden-hand sample, our predicted reaction knows the
   opponent's whole next turn. For example, it can pass a 2-drop because a 5-drop follows. The real decision cannot
   know that.
   * The root hold-vs-deploy choice is still an average over the K samples (the "likely to hit something good" part
     you asked for).
   * Only the within-turn sequencing is optimistic, and it is optimistic for every hold candidate alike.
   * Options:
     * (a) accept it as a stated approximation and report how often the chosen plan passes an event and then counters
       a later one;
     * (b) forbid "pass now, counter later in the same turn" in the prediction (the counter may only take the first
       event worth countering). That is a restriction of the PREDICTION, not of real play, but it is lossy at large
       budget.
   * **Default: (a).**

2. **Order of the big items.** This design needs neither the full priority stack (S1/S2) nor play-around (S7) from
   `duel-stack-priority.md`. It plugs into the existing forecast and windows.
   * **Default:** build H0-H4 before S1/S2, because it is the change that makes Cyclone's Remand hold (and Counterspells
     at all) playable.
   * S7 (its Q1) stays where it is.
   * Raise it if you want the stack work first.

Not questions (settled by rules or rulings; recorded so nobody re-asks):
* pass is first at every point;
* holding everything is never pruned or penalised for an instant-heavy deck;
* hold/deploy pruning starts as orders;
* completeness at b0 with waves and prices below it;
* the capability ships without a lever;
* the playout rule beyond the horizon is permitted and measured;
* `develop_turns` = own depth is the agreed direction, and here only a dependency for deep holds.
