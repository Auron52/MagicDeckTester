# Breakpoints should key on CARDS ENTERING HAND, not on what was cast

**Status: ADOPTED 2026-09-27 — `MTG_BP_HAND_ENTRY` + `MTG_BP_NODE_S10` DEFAULT ON (`=0` reverts
either).** Step 1 was adopted byte-identical on 2026-09-22; step 2 sat DEFAULT OFF while its searched
losses were root-caused (two defects, both fixed on 2026-09-27 — see the two 2026-09-27 sections at
the end) and was then adopted on the user's "turn it on and evaluate", with the three-tier audit
recorded in the final section. Step 3's hazard is closed by construction. The text below is the
original audit, kept because it is the argument; read the dated sections for current state, and note
that **the audit's "30 sites" undercounted** — see the 2026-09-22 section for why.

USER design direction: *"it makes sense to audit when the draws are happening or perhaps even to go
so far as designing breakpoints around when we put cards in hand."* This doc is the audit that
motivates it and is self-contained.

## The defect class

A breakpoint exists so the turn can be re-decided once new castable material appears. Today the
engine decides whether to arm one by asking **"what card was CAST?"** -- every clause in the
executor's arming list (`AIEngine.cpp`, `note_draw_engine`) and in the rollout's predicate
(`PlanOpensBreakpoint`, `TurnSolver.cpp`) tests `d->params.X` or `d->tmpl` on the CAST card:

    DrawUntilNonland | cascade_max_mv | stages_cards | impulse_exile
    solo_target_trick + (cast_draw | creates_treasures)     [site 5]
    tutor_to_hand | damage_equals_top_mv                    [MTG_ACQ_RESOLVE]
    tutor_to_top                                            [MTG_TOP_RESOLVE, default OFF]
    etb_dig_count                                           [MTG_ACQ_DIG, "Cast path only"]
    is_equipment + a live draw_on_equipment_etb watcher      [site 6]

That is a taxonomy of **causes**, maintained by hand, one bit per card class. The thing it is
trying to approximate -- "a card became available mid-phase" -- is an **effect**. Every time the two
drift apart, a line becomes unreachable at ANY depth or budget, and the failure is SILENT: the game
still plays a sensible turn, and no win-turn average says "we drew a card with mana open and did not
cast it."

Two instances found by accident rather than by looking, which is the argument for fixing the shape
rather than the instances:

* **Stoneforge put** (fixed 2026-08-25, `MTG_SF_PUT_BP`): site 6 tested
  `a.kind == Action::Kind::CastFromHand`, so putting an Equipment onto the battlefield under a
  Puresteel Paladin drew a card the turn could never act on.
* **`etb_dig_count` is documented as "Cast path only (see flag note)"** -- an admission of the same
  bug, left in place.

## The audit (2026-08-25)

All 30 sites that append to a hand were enumerated (`grep 'hand\.push_back\|hand\.insert'` over
`src/core` and `src/ai`). Classified against the arming list:

| hand-entry route | function | armed today? |
|---|---|---|
| the turn's draw step | `GameEngine::DrawStep` | n/a -- precedes the main phase, every plan sees it |
| cantrip / EI / impulse / Treasure Hunt | `ResolveExpressiveIteration`, `StageTopLibraryCard`, `ResolveDrawUntilNonland` | YES (sites 0/1/2/3) |
| tutor to hand, cast route | `PerformTutor` | YES (`MTG_ACQ_RESOLVE`) |
| ETB dig, cast route | `PerformEtbDig` | YES (`MTG_ACQ_DIG`) -- **cast route only** |
| **ETB of a creature PUT into play** | `PerformTutor` / `PerformEtbDig` reached from a put | **NO** |
| **activated ability -> hand** | `ApplyGarthActivate` | **NO** |
| **planeswalker ability -> hand** | `ApplyLoyaltyAbility` | **NO** |
| **death trigger -> hand** | `OnCreatureDies` | **NO** |
| **land bounced to hand** | `BounceKarooLand` | **NO** |
| **dig to hand** | `SoulfireDig` | **NO** |

### The live instance: Goblins

**Goblin Matron carries `tutor_to_hand`,** and Goblins puts it onto the battlefield WITHOUT casting
it by two routes in the deck: **Goblin Lackey** (`combat_damage_puts_subtype_from_hand`) and
**Muxus, Goblin Grandee** (`etb_reveal_put_subtypes`). Either way Matron's ETB tutors a Goblin into
hand and nothing arms, because no card was cast -- so the tutored Goblin cannot be cast that turn,
at any depth or budget. Goblins has been in the suite far longer than KittyEquipment.

Knights' **Acclaimed Contender** (`etb_dig_count`) is the same story via the documented cast-only gate.

## Why this is worth a refactor rather than more per-site patches

The USER's bar (`no-lossy-truncation`, extended 2026-08-25): *"I'm looking for the highest degree of
correctness we can manage and especially don't want this truncated if I decide to run a high-depth
high-budget set of games (which could be relevant when choosing between two cards that are very
close in terms of effectiveness and rarely diverge)."* A rare truncation is not a rare problem for
deck screening -- it hides exactly the games where two close arms diverge, which is where the
comparison is decided.

**There is no choke point today.** `ap.hand.push_back(...)` is open-coded at all 30 sites; no
`EnterHand()` helper exists. That absence is the mechanical reason the taxonomy drifts, and closing
it is most of the fix.

## THE RULE, 2026-09-19 (USER) -- this SUPERSEDES the "Proposed shape" below

> **USER:** *"So that way there is no question about when the breakpoints should open.
> It is exactly when there are NEW OPTIONS TO CONSIDER."*

and, spelling out what "new options" means: *"that means either hand status or ability status has
changed"*, where *"ability status meaning we have a new ability we can activate **that we could not
before**."*

That last clause is the whole specification in four words -- **that we could not before**. It makes
the test a DELTA, never a property of a card or an event, which is why it cannot drift.

Everything below is its mechanics. Note what it buys beyond
correctness: the arming question stops being a judgment call per card class, so there is nothing
left to get wrong as cards are added -- which is precisely the failure mode the audit above
documents ten times over.

**USER, verbatim:** *"I would actually like to change our approach for breakpoints to be 100%
general:*

1. *Hand or staged cards changed.*
2. *New ability can be activated.*

*So 2 would not trigger for Thallid because it has no counters or a tap ability on a creature
without haste because those cannot be activated. On the other hand if you say cast a spell that
added the spore counters or gave the creature with the tap ability haste the breakpoint would
open."*

**Read condition 2 carefully, because it is not what the engine implements today and the difference
is the whole point. It is keyed on the ABILITY BECOMING ACTIVATABLE, not on a permanent entering.**
The two come apart in both directions, and today's site 9 is wrong in both:

| situation | today (site 9: entered_this_turn + has-an-activation) | the rule |
|---|---|---|
| cast Utopia Mycon, no Saproling on board | **ARMS** (no victim test -- see the over-arm section) | no arm: not activatable |
| cast a plain Thallid (0 spore counters) | no arm (spore counters correctly checked) | no arm -- agrees |
| a Sporesower trigger takes a Thallid to 3 counters | **NO ARM** -- nothing entered | **ARM**: the spore ability just became activatable |
| a haste grant lands on a creature with a {T} ability | **NO ARM** -- nothing entered | **ARM**: the {T} ability just became activatable |
| Psychotrope saccing a Saproling to draw, later turn | **NO ARM** (see the Fungus section) | **ARM** by condition 1: a card entered hand |

So the rule is a **state-delta over the LEGAL ACTION SET**, and both of its conditions are the same
shape: *a new option appeared that the plan was not chosen against*. Condition 1 is new options in
hand; condition 2 is new options on the battlefield. `entered_this_turn` is merely one CAUSE of
condition 2, and keying on the cause is exactly the taxonomy-drift defect this whole document is
about -- the engine has simply been making the same mistake one zone over.

**The natural implementation, and it is condemnation's mirror image.** A plan is chosen against the
set of actions available at that moment. Condemnation asks *"what was in that set and was declined?"*
Condition 2 asks *"what is in the set now that was never in it?"* -- so the same snapshot serves
both, and `PostEntryActivationPending` generalises by DROPPING its `entered_this_turn` filter and
comparing against that snapshot instead of against entry. That also deletes the missing-victim bug
rather than patching it: an ability with no legal victim was never in the new set to begin with.

**Cost is the open question, and the USER has already supplied the answer's shape** (*"Activated
ability breakpoints could potentially be pruned by a provider heuristic"*): the engine computes the
delta generically and a provider may decline a class it has measured as worthless. Size the delta
computation before assuming it is affordable -- recomputing the activatable set after every state
change is the naive reading and is certainly too expensive; the snapshot-diff above is the cheap one
because it only has to run where a breakpoint would be considered anyway.

## Proposed shape (2026-08-25 -- superseded in part by the rule above; steps 1 and 3 still stand)

1. Introduce one `EnterHand(state, controller, card, Reason)` choke point and route all 30 sites
   through it. Mechanical, individually reviewable, byte-identical on its own.
2. Arm the deferred re-solve THERE, keyed on the effect. This subsumes site 6, `MTG_SF_PUT_BP`, the
   ACQ family and every "NO" row above, and cannot drift as cards are added.
3. Keep `BpSiteMask` numbering intact, or renumber it deliberately -- the rollout and the executor
   MUST agree on which breakpoints are counted, or a committed continuation replays at the wrong
   one. That is the single largest hazard in this change.

### Things to measure, not assume

* **Cost.** Arming on every hand-entry is strictly more armings than today. The draw step must stay
  excluded, and rollout-interior entries need the same sink-depth gate the cast route uses. Measure
  in deterministic GameWorkMeter units (`test/tools/kitty_ab/cost.py`) -- NOT wall clock, which this
  box cannot measure under contention.
* **Size the hole first.** Before the refactor, a counter at the unarmed routes above, run over all
  suite decks, says which of them actually fire and how often. That decides whether this is a
  Goblins fix or an everything fix.
* **The log reporter has the same blind spot.** `GameEngine::ResolveStack`'s draw reporter is
  param-keyed too, so `drawn_card_used.py` reads 0 mid-main draws on Goblins even though the deck
  tutors. Fixing the arming without fixing the reporter leaves the census unable to confirm it.

## 2026-09-19 -- THE RULING RESTATED, PLUS THE COST ANSWER THIS DOC WAS MISSING

**USER, 2026-09-19:** *"I do want all draw or put-in-hand effects to create a breakpoint."* Same
direction as the 2026-08-25 steer above, now stated without the hedge. And the refinement that
answers this doc's own main objection:

**USER:** *"Activated ability breakpoints could potentially be pruned by a provider heuristic to say
'you don't need a breakpoint here'."*

That is the split the repo already runs everywhere else, applied to arming: **the ENGINE arms on the
EFFECT (a card entered hand -- generic, complete, cannot drift as cards are added), and the PROVIDER
prunes the ones this deck does not need (per-deck, reviewable, and the only place a
cost/quality judgment is allowed to live).** It dissolves the "Cost" bullet above: arming
generically is no longer a bet that every new arming pays for itself, because a deck that measures a
class as worthless can decline it by NAME of the class rather than by the engine forgetting to arm.
Note the asymmetry that makes this safe in the direction the no-lossy bar cares about -- a missing
ARM is unreachable at any budget and silent, while an unhelpful arm is only cost.

### The live instance that prompted it: Fungus / Psychotrope Thallid

Psychotrope Thallid is `{1}, Sacrifice a Saproling: Draw a card` (`sac_creature_outlet` +
`sac_outlet_draw`). It is the deck's ONLY draw. **It opens no breakpoint on any turn but the one it
enters**, measured 2026-09-19:

* `MTG_BP_PROBE=1`, 12 games, seed 70900: **104,036 breakpoint continuation enumerations**, and
  `MTG_BP_SITES=0` leaves that count **byte-identical** -- so every one comes from an UNCONDITIONAL
  site (8 or 9). The deck holds no snow card, so all of it is **site 9, post-entry activation**.
* Site 9 requires `entered_this_turn`, so it fires on the turn Utopia Mycon / Psychotrope is CAST
  and never again. The sac-for-draw itself is not a breakpoint class at all: `sac_outlet_draw`
  appears exactly ONCE in `TurnSolver.cpp` (line ~16689, a damage-bound term) and nowhere in the
  breakpoint code. Psychotrope is modelled via `sac_creature_outlet`, so it does not even reach
  `PermAbilityMode::SacDraw` (which is keyed on `sac_draw_cost`).
* The only ACTIVATED-draw class is site 8, narrowly keyed on the snow `tap_draw_cost` (Scrying
  Sheets / Frost Augur). It is the exact template for the generalisation -- including the part only
  that route knows, `site_activated=true` (`TurnSolver.cpp` ~26500), and the lockstep warning beside
  it: the EXECUTOR twin must bind the same `CantripOrderScope` or played != scored.

**Why it matters here specifically (USER):** *"That is the primary thing that condemnation helps
with, since it avoids reconsidering cards. That won't help for a lot of normal games, but it could
be quite useful on the ones where we have a lot of mana, Psychotrope and Saprolings."* That board is
the expensive-node shape in the Fungus phase-A tail (see `fungus-token-search-cost.md`), so the
missing class and the label cost tail are the same problem seen from two ends.

### The OPPOSITE defect, found in the same pass: site 9 arms when the ability cannot be activated

Worth fixing alongside, because it is the same "judge the effect, not the card" error pointing the
other way -- an OVER-arm rather than a missing one.

`TurnSolver::PostEntryActivationPending` (~10265) accepts a sac outlet on the mana cost alone:

```cpp
if (pp.sac_creature_outlet && (!pp.sac_creature_cost.has_value()
                               || affordable(pp.sac_creature_cost, p.card)))
{ if (!pp.sac_outlet_self_only) { return true; } ... }
```

It never consults `sac_creature_requires_subtype` and never checks that a legal victim EXISTS.
**Utopia Mycon has no mana cost**, so `!has_value()` makes this unconditionally true the turn it
enters -- and Mycon is a 4-of at mv 1, normally cast well before any Saproling exists (spore
counters need three upkeeps). So the deck arms a breakpoint for an ability that provably cannot be
activated, repeatedly, on the cheapest and most-cast card in the list.

The fix is already written: `CanonicalSacVictim` (`SpellEffects.h` ~7393) resolves a legal victim
honouring `need_sub`, and is called from `TurnSolver.cpp` ~16625 and `DecisionProviders.cpp` ~20218
-- just not from this gate. Same class as the recorded lesson that a gate must judge the object the
decision CONSUMES, not the outlet that offers it.

**NOT YET MEASURED**: the above is read from the code plus the deck's card data. Before fixing,
count how many site-9 arms have no legal victim (a counter at the gate, over the suite), so the size
of the over-arm is a number rather than an argument -- the same discipline the "Size the hole first"
bullet asks for in the other direction.

### ...and the CORRECT pattern is already in this function, four lines earlier

**USER, 2026-09-19**, giving the prune's motivating case: *"breakpoints after playing a Thallid
wouldn't be necessary, since activating it is not possible."* Exactly right -- a freshly-cast
Thallid has ZERO spore counters and cannot pay the 3-counter cost, so arming there is pure cost.

**The engine already does this correctly for the spore ability, and the two clauses are adjacent:**

```cpp
// Spore outlet (the Thallid family): the cost is COUNTERS, not mana ...      <- CORRECT: checks supply
if (pp.spore_saproling_cost > 0 && p.spore_counters >= pp.spore_saproling_cost) { return true; }
...
if (pp.sac_creature_outlet && (!pp.sac_creature_cost.has_value()             <- BROKEN: no victim test
                               || affordable(pp.sac_creature_cost, p.card))) { ... return true; }
```

`CardHasPostEntryActivation` likewise omits `spore_saproling_cost` from the wave-0 fan-out, so a
plain Thallid never fans out either. Both halves of the spore path are right.

**So for THIS deck the prune the user describes needs no provider hook at all -- it is the engine's
own affordability gate, applied to the sac outlet with the same rigour it already applies to the
spore counters.** That is the cheaper and more general fix, and it should be tried FIRST: a provider
hook that declined the Mycon arm would be a per-deck patch over a generic gate that is simply
incomplete. Reserve `ProviderPrunesBreakpointAt(...)` for the case that survives a correct
affordability test -- an arming that IS legal but that a deck knows is not worth re-solving for.

## 2026-09-19 -- HALF 2 IS IMPLEMENTED AND DEFAULT ON (`MTG_BP_ABILITY_DELTA`)

**Status change: the ABILITY half of the user's rule is built, gated, and shipping ON.** The HAND
half is separately live as of the same day, from the other work stream: site 10 (`put_in_hand`,
`MTG_BP_PUT_IN_HAND`) went DEFAULT ON at USER direction 2026-09-18 -- *"We do need to open the
breakpoints regardless. Then the idea is to see whether condemnation can help at all."* So both
conditions of *"1. Hand or staged cards changed. 2. New ability can be activated"* now have an
engine implementation. What remains open is condemnation, not the rule.

### What changed

`TurnSolver::PostEntryActivationPending` no longer asks *"did a permanent enter this turn?"*. It
asks the user's question directly: **is an ability activatable NOW that was not activatable when the
plan started?**

* `OwnPermanentNumbers` (a list of card numbers) became
  `SnapshotActivatableAbilities` (a sorted list of one key per ACTIVATABLE ABILITY).
* Both the snapshot and the gate build their keys through **one shared enumerator**,
  `CollectActivationKeys`. This is the load-bearing detail: with two copies, an ability could look
  "new" because the two sides asked different questions rather than because anything changed. Same
  reasoning as `deferred_site_index` being a single lambda.
* `entered_this_turn` is simply dropped. The proxy is subsumed -- a permanent the plan cast has no
  keys in the snapshot, so all of its keys are new.
* `MTG_BP_ABILITY_DELTA=0` restores the old proxy exactly (and with it, the victim bug, deliberately
  -- the hatch has to be a byte-exact revert to be worth having). Routed through the `heurarm` slot
  `BP_ABILITY_DELTA` so both arms fit ONE pooled batch instead of a forbidden per-arm wave.

### Why a DECLINED activation still cannot be re-opened

This was the property the `entered_this_turn` filter existed to protect -- the first smoke of site 9
re-fired on a walker cast the turn before, and the greedy continuation overrode the plan's own
loyalty choice. The delta rule protects it **structurally rather than incidentally**: an activation
the plan declined was activatable at plan start, so its key is in the snapshot, so it is not new, so
it does not arm. The guarantee is strictly stronger than the proxy's.

### Measured (Fungus, 12 games, seed 70900, `MTG_BP_PROBE=1`)

| `MTG_BP_ABILITY_DELTA` | BP continuation enums | avg turns |
|---|---|---|
| `0` (entered-this-turn proxy) | 104,036 | 5.4167 |
| `1` (delta rule) | **47,132** | 5.4167 |

**A 55% cut in breakpoint work at identical play.** The removed 57k were overwhelmingly the
over-arm this doc documents above: Utopia Mycon cast with no Saproling to sacrifice. Fixing the gate
to ask whether a legal victim exists (`CanonicalSacVictim`, the function this doc already named)
removes them at the source. Gates: scenarios 103/0; **smoke ALL PASS 83/0/0-new with
`play-changed=0` and GT unchanged**, so the saving is pure cost reclamation, not a behaviour swap.

**This is the strongest available evidence for the USER's 2026-09-19 remark** that *"realistically we
may not need condemnation if we do the change for the ability breakpoints"*. Condemnation prunes
breakpoints AFTER opening them; the delta rule declines to open the junk ones at all, and on this
deck that is worth more than condemnation has ever been measured to be worth anywhere (see
`breakpoint-condemnation-status.md`, whose reach/yield/reinvestment ceiling section bounds the
filter's best case well under this).

### HONEST GAP: the ADDITIVE half is implemented but NOT yet demonstrated

Every deck probed so far shows the delta rule **only ever removing arms**, never adding one:

| deck | delta=1 | delta=0 |
|---|---|---|
| Fungus | 47,132 | 104,036 |
| Melira Pod | 11,289 | 12,332 |
| KittyEquipment | 22,341 | 22,341 |
| Dragons | 4 | 4 |

The additive cases -- a Sporesower trigger taking a resident Thallid to its third counter, a haste
grant landing on a {T} ability -- are what motivated the rule, and **none of them fired in these
samples.** There is a structural reason to expect them to be rare rather than absent: mana
availability generally *decreases* across a plan (the snapshot is taken with lands untapped), and
spore counters move at UPKEEP, outside any plan apply. So the common "an ability became affordable"
direction mostly cannot happen mid-plan.

**Do not record the additive half as working on the strength of the cost win, which is entirely the
subtractive half.** It needs a scenario that constructs the case directly -- a resident creature
with a {T} ability plus a haste grant cast in the same plan is the cheapest one, and
`tap_ability_self_funding_payable` is the nearest existing scenario to model it on. Until that
exists this is *reasoned, not measured*.

### Still open after this

* **Condemnation on Fungus is still 0.0%** -- `MTG_BP_CLASSIFY` is default OFF, which is the whole
  reason, and flipping it globally is the live USER call in `breakpoint-condemnation-status.md`.
* **Fungus is not in the regression suite**, so neither smoke nor regression covers its play. Its
  only signals are the probe above and the 7 references (2 of which carry PRE-EXISTING play-drift).
* The site-10 hand half and this ability half are now two separate arming sites answering one rule.
  Worth asking later whether they should be one site; they are numbered separately today because
  `BpSiteMask` is simultaneously searchability AND `bp_at` numbering, and renumbering breaks the
  apply/executor lockstep.

## 2026-09-22 — STEPS 1 AND 2 BUILT. What the census actually says, and what is owed.

USER 2026-09-22: *"Let's compact and then implement it."* Two commits: the choke point
(`dbc101b2`, byte-identical, adopted) and the arming (`8ebbee6f`, `MTG_BP_HAND_ENTRY`, default OFF).

### Step 1 — `EnterHand`, and the correction the audit needs

`src/core/HandEntry.h` holds one `EnterHand(state, player_index, card, HandEntryReason)` with two
overloads (rvalue / const-ref), so a site that moved still moves and one that copied still copies.
Every engine hand-entry site routes through it. Verified byte-identical: smoke run key-for-key
against the same binary at HEAD, **all 87 digests equal**.

**THE AUDIT'S "30 SITES" UNDERCOUNTED, and the miss is the same defect one level up.** The
enumeration came from `grep 'hand\.push_back\|hand\.insert'`. `Library::DrawN(n, p.hand)` appends
straight into the destination vector and never writes that token — and it is how nearly every
`cast_draw` / ETB-draw / trigger-draw in the engine draws. **Sixteen further routes** came from
there, including the whole `etb_self_draw` family this document elsewhere names as the motivating
gap. An inventory maintained by pattern-matching drifts from the thing it inventories; that is
precisely the argument for a choke point, now demonstrated on the audit itself. `DrawIntoHand` is
the second entry point, and the two are the complete set.

Three reasons are routed but **excluded** from the arming sequence, because none is a new option:
`Opening` (setup), `DrawStep` (precedes the main phase — the audit's own "n/a" row), and
`StagedMerge` (`staged_cards -> hand` is bookkeeping between two representations of one
availability).

### The census — `MTG_HAND_ENTRY_CENSUS=1`, and it settles the doc's own question

The doc asks: *"a counter at the unarmed routes, run over all suite decks ... decides whether this
is a Goblins fix or an everything fix."* Here it is. 40 games/deck, d3 b10, seed 1001; counts are
rollout-inclusive, so read the SHARES. "OUTSIDE" = entries of new material that happen outside any
cast apply, which is the only window today's arming can see. The Karoo land-bounce route is excluded
throughout: a land returning to hand after the land drop is spent is not a new castable option.

| deck | route | OUTSIDE / total | share |
|---|---|---|---|
| **fungus** | draw | 43,055 / 43,055 | **100%** |
| **goblins** | stage | 7,401 / 7,401 | **100%** |
| **goblins** | tutor | 2,384 / 3,257 | **73%** |
| **melira** | tutor | 68,478 / 86,272 | **79%** |
| melira | draw | 13,442 / 19,793 | 68% |
| knights | dig | 4,096 / 21,566 | 19% |
| kitty | draw | 4,316 / 154,030 | 2.8% |
| th | reveal | 1,726 / 670,263 | 0.26% |
| hinata | all routes | ~312 / ~889,000 | 0.03% |
| mirrorwing | draw | 150 / 311,861 | 0.05% |

**It is a Goblins-class fix, not an everything fix** — the cantrip decks are already covered by site
10, exactly as designed. Three findings are worth stating on their own:

* **Fungus is at 100%.** The deck's only draw is Psychotrope Thallid (`{1}, Sacrifice a Saproling:
  Draw a card`), an ACTIVATED ability. It has never once opened a breakpoint. This is the same
  conclusion the 2026-09-19 `MTG_BP_PROBE` section reached from the other end (every Fungus
  breakpoint came from site 9, none from a draw) — now measured directly at the effect.
* **Goblins' Matron case is confirmed live**, 73% of its tutors, exactly as this document predicted
  from the code in August.
* **Goblins' `stage` route at 100% is a row this audit did not have**: a death trigger's impulse
  exile. The table above lists `OnCreatureDies` as "NO" but never named what it puts there.

**Instrument limit, stated rather than buried:** the in-cast marker is installed in the ROLLOUT's
`apply_one` only, so executor-side entries count as OUTSIDE even when they are inside a cast. The
executor is ~one real turn per game against ~200k rollout applies, so the distortion is small — but
the absolute "OUTSIDE" counts are an upper bound, not an exact figure.

### Step 2 — one placement, and step 3's hazard closed by construction

The rollout takes a section-level hand snapshot at the top of `ApplyPlanDirect` and reads it once,
immediately before the deferred re-solve loop — **after** the site-9 pass, which is exactly where
the executor's site-9 twin sits, so the two worlds agree on the ORDER of occurrences and not merely
on their existence. It fires only when NO class armed for the whole section, so it catches precisely
the hole and nothing else.

**Step 3 ("keep `BpSiteMask` numbering intact ... the single largest hazard") is satisfied by
construction, not by care:** the new arming sets `deferred_put_armed`, i.e. it arms the EXISTING
site 10. No bit is added, no site renumbered, and a class that already worked cannot be renumbered
because the arm stands down whenever anything else armed. At full depth the continuation is recorded
into `plan.breakpoint_actions` and replayed by the executor's site-agnostic post-loop catch-all, so
no bp index is consumed on the executor side; its twin only sets `cast_draw_engine`, the depth-0
second pass. This also **subsumes `MTG_SF_PUT_BP`** — the hand-patched Equipment-PUT route whose own
comment admits "the executor's PutFromHandAbility branch does not arm a deferred re-solve at all".

The monotone `g_hand_entry_seq` is a **pre-filter, never the answer**. The rollout speculates on
COPIES of `GameState` on the same thread and those bump the same thread-local, so `seq` unchanged
proves nothing entered (skip the diff), while `seq` changed only means "ask the exact question" —
`HandGainedACard`, a content diff on the live state, immune by construction. Do not optimise the
diff away.

### Measured, and what is NOT yet established

Paired, one pooled batch, d3 b10, avg win turn (lower is better):

| deck | games | base | `MTG_BP_HAND_ENTRY=1` | delta | wall |
|---|---|---|---|---|---|
| fungus | 200 | 5.6850 | **5.6700** | **-0.0150** | +2.4% |
| melira | 300 | 4.6667 | **4.6633** | **-0.0034** | -2.0% |
| knights | 300 | 4.3033 | 4.3067 | +0.0034 | +0.0% |
| goblins | 300 | 3.7800 | 3.7800 | 0.0000 | -3.9% |
| kitty | 300 | 4.3467 | 4.3467 | 0.0000 | +0.4% |

Every digest moved, so the lever binds on all five. Direction is positive on the two decks with the
largest measured hole; cost is ~flat, which is the notable part given the doc's own warning that
*"arming on every hand-entry is strictly more armings than today"* — it is not, because the arm is
gated on nothing else having armed.

### THE HELD-OUT CONFIRM DID NOT CONFIRM — and that is the finding

Fresh seeds (480001+), larger n, same settings. Read this against the table above:

| deck | games | base | `=1` | held-out delta | train delta |
|---|---|---|---|---|---|
| fungus | 600 | 5.6500 | 5.6483 | **-0.0017** | -0.0150 |
| melira | 800 | 4.7337 | 4.7400 | **+0.0063** | -0.0034 |
| goblins | 800 | 3.8475 | 3.8487 | +0.0012 | 0.0000 |
| knights | 800 | 4.3875 | 4.3887 | +0.0012 | +0.0034 |

Fungus shrinks by an order of magnitude to effectively zero; **melira flips sign**. This is the
repo's own "one run's t-stat is not evidence" rule landing on exactly the numbers that looked
promising. Do not quote the train table without this one beside it.

**And it is not the budget.** Re-run at d3 **b40**, 4x the budget, on the same held-out seeds:

| deck | games | base | `=1` | delta | wall |
|---|---|---|---|---|---|
| fungus | 400 | 5.6300 | 5.6300 | **0.0000** | +6.3% |
| melira | 500 | 4.7040 | 4.7080 | +0.0040 | +1.3% |

### WHY it is flat — measure the behaviour, not just the outcome

`MTG_BP_PROBE=1`, Fungus, 12 games, seed 70900 — the mechanism fires, and hard:

| site | `=0` | `=1` |
|---|---|---|
| 10 `put_in_hand` | **0** | **37,682**, of which **only 1,848 (4.9%) resolved by SEARCH** |
| 9 `post_entry_act` | 19,270 (78.3% searched) | 19,726 (75.7% searched), `untarget` 0 -> 670 |
| 3 `deferred_cantrip` | 0 | 440 |

So the hole closes exactly as designed — the Psychotrope draw goes from opening **zero** breakpoints
to opening 37,682 — and then **95% of those new continuations are decided GREEDILY**
(`empty-default` 35,834: `overrun` 9,944, `untarget` 25,890). A greedy continuation re-solves over
the plan's own tail, so opening a class the search cannot reach is not free: it is the same
reachability ceiling this repo has measured everywhere else (*"45-90% of all continuations are
unreachable"* at shipped widths). Site 10 on Fungus is at 95%.

**That is the blocker, and it is named rather than guessed: nothing hosts or waves site 10.**
`BpNodeSites()` is site 3 alone, and `MTG_BP_NODE_D56` adds sites 5 and 6 — not 10. Until site 10
has the hosting sites 3/5/6 have, arming it more widely buys reachability the search then throws
away greedily.

### Verdict and what is owed

**NOT ADOPTED. `MTG_BP_HAND_ENTRY` stays DEFAULT OFF.** What it has going for it is the
correctness/reachability argument, not a measured win — which is the USER's own no-lossy bar and the
asymmetry this document already states (*a missing ARM is unreachable at any budget and silent, an
unhelpful arm is only cost*). It now costs ~2-6% wall to close the hole, and that price is payable
whenever the user wants the correctness rather than the average.

Owed before any adoption call:

1. **Give site 10 a host or a wave** (the `BpNodeSites` / `BpSiteMask` wave machinery) and re-measure.
   This is the one change with a reason to expect a different answer; everything else is re-rolling
   the same dice.
2. **Per-game paired deltas**, not arm averages, so the comparison is game-for-game.
3. Fungus is **not in the regression suite**, so neither smoke nor regression covers its play. Its
   only signals are these A/Bs and the 7 references (2 of which carry pre-existing play-drift).

### Still open after this

* The **additive half of the ability rule** remains *reasoned, not measured* — see the 2026-09-19
  HONEST GAP section, unchanged by this work.
* Condemnation (`MTG_BP_CLASSIFY`, default OFF) is untouched, and the USER has judged it *"a smaller
  win here"*.
* Whether sites 9 and 10 should be ONE site is still the open question the 2026-09-19 section
  raises. This change makes the case stronger — they now answer one rule at one point in the turn —
  but renumbering still breaks the apply/executor lockstep, so it stays a separate, deliberate move.

## 2026-09-27 — THE WINDOW MUST RESET AT EVERY BREAKPOINT (the th gi80 loss)

The section-level check ("did the hand gain a card no arming class accounted for?") implemented
"no class accounted for it" as `!deferred_cantrip_resolve`. That flag is set only by the DEFERRED
classes (3 / 5 / 6 / site 10's cast window). The inline classes -- Treasure Hunt's DrawUntilNonland,
resolved inside `apply_one` -- never set it, so their reveal read as unaccounted and the check opened
a **second** site-10 breakpoint, at index 1, on an event index 0 had already re-decided.

What that costs is not "one more breakpoint". Every wave variant targeting index 0 now carries a
choice at an index it is not targeting, so `MTG_BP_NESTED_CANON` hands it `ncands.front()` at index
1 -- for TH that is "play a land". The continuation that wins th s1081 at T3 is the EMPTY overrun
(rank 10 = `cands.size()`): hold every revealed land so Land's Edge fires all of them. With a land
played by the canon at index 1 it is the same post-apply state as a land-playing rank and the dedup
drops it. `[fsw-wave]` at the T3 node `[Sandstone Needle, Island] hand=6`:

```
off: bp=2@0 after=14 | 5@0 after=20 | 7@0 after=14 | 8@0 after=14 | 9@0 after=14 | 10@0 after=0 kill=1
on:  bp=2@0 after=14 | 5@0 after=20 | 7@0 after=14 | 9@0 after=14              (no rank 10 scored)
```

The T3 kill is unreachable at any budget; the T1 search commits `win=4`, the game wins T4 instead of
T3. Under the flag Treasure Hunt d3 opened 2,867 site-10 breakpoints at T3 in this one game (1,464
T3 nodes against 69), all on already-decided reveals.

**The rule, corrected:** "accounted for" means "a breakpoint re-decided the hand after it entered".
`bp_searched_plan` -- the one authority every class passes through -- re-takes `hand_at_section` and
`seq_at_section` on entry, whatever the class and whether or not it is masked (a masked class is a
deliberate prune; re-opening it as site 10 is the renumbering this rule forbids). The check before
the deferred loop therefore sees only what entered after the last decision point. Executor twin:
`exec_section_reset()` at the entry of `replay_recorded` and `resolve_draw_breakpoint`.

Result: th gi80 T3 in both arms at the shipped budget and b0. Shipped defaults byte-identical (smoke
97/0/0; the reset is inside `BpHandEntryEnabled()`). With this and the Vial record
(`rollout-executor-lockstep.md` #9), NO searched smoke loss under `MTG_BP_HAND_ENTRY=1` survives
`--budget-ms 0`: the three that remain (hinata2hg gi19, melira2hg gi11, melira d3 gi11, all 5 -> 6)
are identical to shipped at b0 -- budget churn. Searched moves on the tier after both fixes:
faster 5 (knights gi88, melira d5 gi23, whiteknights d3 gi116, d5 gi116, d5 gi66), slower 3 (the
churn above); aggregate `slower=3 faster=11 equal=83` over the 97 cases.

## 2026-09-27 — ADOPTED: `MTG_BP_HAND_ENTRY` + `MTG_BP_NODE_S10` default ON (USER: "turn it on and evaluate")

Adopted as the measured pair. Cost re-measured on the adoption binary (60 games d3 b10, seed 1001),
because the +42% quoted earlier was stale -- it predates origin's `MTG_BP_ETB_DIG` (Knights opened
ZERO searched breakpoints at shipped defaults then; now the cast-Contender dig opens site 10 at
shipped, 10,867 opens) and predates the window-reset fix above (Treasure Hunt no longer opens
2,867 spurious site-10 breakpoints at T3):

| arm | Knights interior nodes | avg | Treasure Hunt nodes | avg |
|---|---|---|---|---|
| shipped | 65,257 | 4.5333 | 232,465 | 4.0333 |
| `HAND_ENTRY` | 74,212 (+13.7%) | 4.5333 | 232,465 (+0%) | 4.0333 |
| `+NODE_S10` | 77,327 (+18.5%) | 4.5333 | 232,493 | 4.0333 |
| `+ARM_NEW` (not adopted) | 76,439 | 4.5333 | 229,040 | 4.0333 |

Where the remaining Knights cost comes from (`MTG_HAND_ENTRY_CENSUS`): the deck has ONE
new-material route, Contender's dig. Shipped: 40,974 digs inside a cast apply (armed by ETB_DIG),
7,603 outside one -- a **Vial-put Contender**, which has no cast window and is exactly the hole
ETB_DIG's commit names. Under hand-entry the non-empty site-10 lists double (2,937 -> 5,931) and
outside-cast digs go 7,603 -> 18,821, i.e. the search now values and explores the
Vial -> Contender -> dig -> deploy line. 62% of the opens are still empty new-only lists (stillborn
W variants); that is the cheap part `MTG_BP_ARM_NEW` declines (-1.1% nodes, wall clock flat), and
it stays OFF.

Beyond Knights the flag buys the class the census found in the first place -- activated abilities
(Pod, Thallid), death triggers, ETBs off puts -- 68-100% of new material in Melira, Fungus and
Goblins, none of which arms under the cast window alone.

Guard: `test/scenarios/whiteknights_contender_same_turn_deploy_d5.json`, the searched-depth twin
of the d0 fixture (`expect_opponent_life: -3` at depth 5).

### The adoption audit (each tier run ONCE against the 2026-09-27 rebased GT `a21b790f`, then accepted)

| tier | configs changed | searched slower | searched faster | searched play-changed | d0 slower / faster |
|---|---|---|---|---|---|
| smoke (101) | 36 | 3 | 1 | 59 | 36 / 130 |
| regression (140) | 48 | 1 | 4 | 117 | 61 / 115 |
| overnight (349) | 149 | 16 | 53 | 915 | 374 / 698 |

Overnight searched moves by deck (191,800 searched games): knights 0 slower / 12 faster, pirates 1 / 13,
goblins 1 / 5, goblins2hg 0 / 5, knights2hg 0 / 5, pirates2hg 0 / 4, whiteknights 0 / 2,
whiteknights2hg 0 / 1, melira 6 / 3, hinata 4 / 1, snow 2 / 2, dragons 2 / 0; every other deck 0 / 0.
The decks the flag was built for (Knights, WhiteKnights, Pirates, Goblins — Vial puts, ETB digs,
activated abilities) are net faster; the slower side is concentrated in the budget-churn decks
(Melira, Hinata) at the 10 ms tier budget.

Overnight classifier (each of the 16 at 4x and 16x budget): **9 churn** (dragons gi142/gi284,
melira ×6, pirates gi169 — all recover to the old turn) and **7 PERSIST**: goblins d5 s7007 gi525
3→4 (draws diverge from T3), hinata d3 s5005 gi307 5→6 (diverge T5), hinata d5 s5005 gi52 4→5
(diverge T1), **hinata d3+d5 s6006 gi286 5→6 with IDENTICAL draws** (the one clean like-for-like
line regression), and **snow d3+d5 s6006 gi52 T8 → unwon** (draws diverge from T6 after a T5 line
change: Kaldring instead of Boreal Druid). USER ruling 2026-09-27: *"We should be considering this
deck-by-deck ... We don't want to lose quality on a deck. That said, I don't want to stop for now
either. The change seems positive, but if there are decks that are overall worse we should pick them
back up again on Monday."* → adopted; the net-worse decks (hinata +3, melira +3, dragons +2, snow
2 unwon) are filed in `hand-entry-adoption-deck-followups.md` for 2026-09-28.

Every searched SLOWER game was classified with `test/classify_turn_later.sh <tier>` (re-run at 4x and
16x budget) and every one is **budget churn**: smoke hinata2hg gi19, melira2hg gi11, melira gi11 (all
5→6, all recover to 5 at 4x and 16x — the same three games the pre-adoption smoke had already shown
b0-identical); regression hinata d3 s3003 gi171 (5→7 at 10 ms, **T4** at both 4x and 16x, i.e. the
new arm finds a line the baseline never reached once it has the budget to finish it). The searched
FASTER games: smoke melira d5 gi23 6→5; regression knights d3 s2002 gi257 6→5, hinata d3 s2002
gi122 6→5, hinata2hg d3 s2002 gi25 7→6, pirates d3 s2002 gi104 5→4. The d0 (greedy) rows move both
ways because the site-10 continuation list changes which greedy first move is taken; d0 is the lighter
bar and is not a searched result. Overnight: see the row appended below once it landed.

## 2026-12-26 amendment: the bounce-land cycle is not a hand entry (USER rule)

USER, verbatim (2026-12-26, during the Grozoth analysis): *"I see. I wonder if it makes sense not to count the
bounceland cycle as a breakpoint. I think it does because the Bounceland is not a new card. It was in the hand
originally and ends in the hand. Essentially we should be able to use the land drops there just as generators of
mana."*

And the conditions the USER attached: *"Though I guess we need to be a bit careful to ensure we can multi-play those
lands. If they were in hand originally and returned we should be able to play them again as part of the same plan or
this won't work."* and *"So that would be as true for the regular land you bounced as the bounce land you returned
as-is."*

**The rule.** A card returning to hand that was already in hand at the root of the current plan is not a hand change,
so it opens no site-10 breakpoint. Scope (narrow default, USER 2026-12-26: *"Yes, that simplifies things for now."*):
LANDS that left the hand by entering the battlefield under the active player during the section (played as the land
drop, or put from hand), i.e. a Karoo returning itself or a land played earlier in the same plan. A land that started
the section on the battlefield (an old Forest a Karoo returns) still opens the breakpoint. Cast cards are untouched: a
cast card returned to hand (Den Protector regrowing a pump, a paid buyback) is still new material, because recasting
it is an option no plan expresses (the Morph INT-2c and Buyback holes above).

**Where.** `TurnSolver::SectionForgetHandExits(snapshot, state, keep_played_lands)` (TurnSolver.h): with the rule on,
a snapshot number whose card is now a land permanent of the active player is kept, so its return reads as "already
there". ApplyPlanDirect is the single caller and both worlds execute through it. Flag `MTG_BP_KAROO_CYCLE`
(EngineFlags.h `BpKarooCycleOn`, heurarm slot `BP_KAROO_CYCLE`): a USER rule, DEFAULT ON; `=0` is the A/B kill switch.

**Completeness.** The extra-drop half of the section arming (`LandDropNewlyOpen`: a land played, another drop open, a
land in hand) is a separate rule and is unchanged, so with a drop open a returned land is still replayable through
that continuation; the hand-entry exemption only removes the arming where no other half fires. Inside one plan the
Karoo returned as-is is replayed by the self-loop pin (`KarooLoopPin`, Grozoth G1b F4). In-plan replay of a regular
land the Karoo bounced is the remaining owed piece (see the Grozoth ledger, G6), with unit tests at d3 b0 and d8 b0.

**Follow-up, not part of the current work** (USER 2026-12-26: *"We might want to try allowing replay of any bounced
land without a breakpoint if skipping that more common breakpoint would be a notable saving. That could be
particularly helpful for decks that don't have multiple land drops as they wouldn't even need to consider
replaying."* and *"But this is a follow-up step."*): the broad exemption for a bounced land that started the turn on
the battlefield. First measure how many remaining breakpoints it would remove, per Karoo deck, split by whether an
extra land drop is available (with none, the returned land cannot be replayed this turn; check for a discard outlet,
hand-size payoff or other reader that would make it a real option).

**The extra-drop half is NOT part of the rule (measured 2026-12-26, Grozoth G7).** The coordinator asked whether the
extra-drop breakpoint (`LandDropNewlyOpen`) could also stay closed when every land in hand that makes the drop
playable was in hand at the plan's root. It cannot, in general. A Plan carries one land drop, so a second, different
land from hand ("Exploration: Forest, then Breeding Pool") is reachable only through that breakpoint, and closing it
makes the line unfindable at any budget. The guard is `Grozoth G7 guard` in `test/unit/test_grozoth_amulet_karoo.cpp`.
The sound sub-case (every land in hand is one the cycle returned this section) never fired on the measured Grozoth
games (census bit 8: 0 of 50,301 extra-drop armings on gi 20, 0 of 13,677 on gi 7), so it was not built. Removing the
extra-drop breakpoint soundly would need multi-drop plans. A turn-scoped version of the rule ("in hand at the start of
the turn", so a Forest played earlier in the turn and bounced counts) needs per-turn state in `GameState`. It belongs
with the follow-up above.
