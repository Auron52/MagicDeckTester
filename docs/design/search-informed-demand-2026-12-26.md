# Search-informed demands for the line payer (step 3 of the mana redesign, 2026-12-26)

**STATUS (2026-12-26): NOT LANDED, kept on `wip/search-informed-demand-20261226` as a measured result** (coordinator
call). In autonomous NC play it binds items in under 1% of decisions and changed no game in 1,000; in the viewer it
fixed 0 of 5 strands (the search's line is not the human's). Revisit for 1v1, where an interrupted line is common.
Retiring the rungs under the NC guard does not need it (arm r alone was as clean); that is pursued separately on
`wip/nc-retire-rungs-20261226`. Report: `logs/partial-line/search-demand-report.md`.


Status: **prototype, measuring** (branch `wip/search-informed-demand-20261226`). Nothing landed. Report with the
measurements: `logs/partial-line/search-demand-report.md`.

Follows `line-payer-plan-2026-12-24.md` (the line payer is the one payer outside NC),
`viewer-partial-line-payment-2026-12-25.md` (cases 1, 2, 3a, 3b and the USER rulings) and
`logs/partial-line/stated-rest-report.md` (step 2: the human's stated rest, landed in batch 6).

## USER rulings this design follows (verbatim)

- "The mana system NEVER adds branches." "Yes, and even in the case where the search does inform the mana system the
  mana system itself is not adding the branches. The search is seeing what it might need and letting the mana system
  know."
- "Yeah, that case is messy. I don't want searches to generally be a part of the mana engine but, in regular 1v1 or
  non-clairvoyant play, we could search ahead in multiple possible futures and decide some of the mana decisions based
  on what they find. So essentially it would not be that the mana system searches, but that the search informs the mana
  system. In the viewer, its possible we could live with paying the search cost since we don't need it otherwise."
- "True, that's a good point. We could try just doing it without the hold idea first and see if it is sufficient."
- "I don't think this is the same as what I imagined with the "search informs the mana system". In this case there
  should be a clear winner and a clear loser within the turn. So we don't really need multi-turn search to show us which
  is better. If the lines change as a result then search would already tell us that and choose the line best suited.
  The problem you are outlining here is just optimization within the mana system for the current turn and shouldn't
  really be causing additional branching as a result. Essentially what I'm getting at is that best way to pay turn with
  plan X is not something that should add branches."
- Non-clairvoyance: "I guess if we roll back and then take the future possibilities into account and choose based on
  the combination that could work. Otherwise, I'm not so sure." / "Though we do have a set of problems that don't
  require knowing extra information. In that case the rollback would be safe." / "But realistically we cannot really
  look forward and then decide after if we can roll back. We need to make the tricky payment decision before we reveal
  the new cards." / "Even if we are looking at possible futures ahead to do so." / "Importantly we cannot look at our
  actual future first."
- "Essentially partial line payments are all about the viewer or non-clairvoyant turn segments where the system doesn't
  know what will be played next."
- "I think for 3a we could just use the manual tap ... 1. We should also allow drawing a card when you know what it is
  ... Essentially anything that gets a known card should be something we can handle in this way. Naturally if you
  played in 1v1 and the line was interrupted you would get to adjust it."
- "My more than native just means that I was recognizing the lack of convergence under native previously. ... So
  essentially I want any compromises on performance to be well-used to significantly speed up convergence."
- "Remember that we still need to be careful about the non-clairvoyant case, but otherwise I tend to agree with this
  route. We can try to see if there is additional headroom to optimize, but I do expect to pay some cost for this no
  matter what we do and 15% is not totally out of the realm of expectation."
- Adoption bar (USER 11-24): adopt if many decks gain at play settings; slower games are mitigation items; clairvoyant
  losses (ones that recover under `MTG_NC_SEARCH=1`) are ignored; d0 barely counts.

## The problem

The line payer pays a plan's whole KNOWN line so that its later steps stay payable (restart backtracker, one-cast
demand, the known rest across a breakpoint opener, the stated rest). When the rest of the turn is not known when a
payment is made, it can protect only what it knows:

- **NC search** (`MTG_NC_SEARCH=1`): the real apply of the chosen plan meets a hidden event (a cantrip's draw, a
  look) mid-apply. A payment made before the event can never be re-chosen after it (the NC guard's fixed prefix,
  USER: "we cannot really look forward and then decide after if we can roll back"). What the post-draw continuation
  will cast is not in the plan.
- **The viewer**: a commit pays one segment; the human's next segment is unknown unless the human states it (step 2).
- **1v1** (later): an opponent's response is a hidden event of the same kind.

So `RungsRetired() = LiveOn() && !NcGuardOn()` keeps the old forward-looking per-card rungs alive under the guard:
TWO payers still exist there. Step 3 fills the stated-rest channel from the SEARCH, so the line payer can protect the
continuation without the rungs.

## Design

### 1. Where the continuation comes from

| candidate | NC-safe? | cost | verdict |
|---|---|---|---|
| The clairvoyant search's principal variation after the segment | **no**: chosen with the real library | free | not usable under NC or in the viewer |
| A post-commit re-solve on the real post-commit board | **no** after a hidden event (it sees the real draw), and it runs AFTER the payment it should inform | one solve | too late by construction |
| **The NC search's own worlds** (`TurnSolver::ReshuffleAvgChoosePlan`): for the chosen plan, each of its K sampled worlds already applied the plan, ran the breakpoint re-solve(s) on that world's draw, and searched main 2 | yes (sampled futures, never the real draw; see 2) | **free**: the applies already ran | **chosen for NC** |
| A K-world evaluation of the committed segment plus a continuation solve (the same shape, run on request) | yes (canonical sampling, see 2) | K x (segment apply + solve of the rest of the main + combat + main-2 solve) | **chosen for the viewer** (USER: "we could live with paying the search cost") |

In NC search there is no single principal variation: the plan is ranked by its K-world average, and each world has its
own continuation. The continuation of world k is what the world's apply records into `out_breakpoint` (the casts and
land plays every breakpoint re-solve made, the same record the commit-the-line replay uses) -- `ReshuffleAvgChoosePlan`
already passes that vector. Main 2 is the world's `post` plan.

### 2. Restricted to KNOWN objects (NC-safe by construction)

An item is stated only when its object was known at the decision, before the segment was paid:

- a cast or land play of a card **in hand at the decision root** (matched by name to an unused hand card of the root,
  the plan's own casts removed; the record carries no hand number). A copy that only a world's draw supplied is not
  stated (the hand multiset bounds it);
- a cast from the graveyard of a card in the root graveyard;
- an attack by a creature on the battlefield at the root (viewer only, from the world's combat).

The library is never named. The world itself never reads the real draw:

- **NC (verified):** `ReshuffleAvgChoosePlan` builds world k as `ShuffleUnseenFuture(copy, rs_k)`, with
  `rs_k = game_seed + f(k, turn, phase)`. It re-randomises only the positions the player does not know (a put-back, a
  known top, a placed bottom stay). The continuation runs under `HonestTeacherGuard` (every rollout turn re-samples).
  **Finding:** `Library::ShuffleUnseen` permutes the copy's EXISTING order with a seeded Fisher-Yates, so world k is
  `sigma_k(real order)`: a seeded scramble of the real order, not a function of the library's contents alone. The NC
  plan choice already depends on the real order through this scramble (no systematic advantage, but not
  order-independent by construction). The demand derived from those worlds inherits exactly that dependence and adds
  none. A seeded uniform permutation of the unknown positions is independent of what the real order is, so it leaks no
  information (coordinator, 2026-12-26): order-dependence alone is not a defect, and a canonical sample is not pursued.
- **Viewer:** the search-stated rest builds its worlds CANONICALLY (unknown positions sorted by card number, then the
  seeded shuffle), so the demand is a function of the information set alone. (Owed: a unit test that two boards
  differing only in library order get the same stated rest; the prototype has none yet.)

### 3. Translated into stated-rest items

Item kinds the prototype extracts from a world's records: `cast` (a hand card by number, or a graveyard card),
`land` (a hand land by number), `cycle` (a `DigDraw` of a hand card, `!dig_sacrifice`; the cost is the card's
`cycling_cost`), `act` (a paid activation whose source, `sac_source_id`, is one of our permanents at the decision:
its mana cost plus `{T}` for the kinds that tap the source; other costs are not priced, a looser demand never a
stricter one), and in the viewer's segment search `atk` (known creatures the combat tapped). A card the world drew,
or a tutor found, is never stated (a tutor's find is known in principle: see section 8).

The items are `HumanStatedRestItem`s (`src/ai/HumanStatedRest.h`), the same list the viewer's `rest=` tokens parse into:
`cast` (by card number), `land` (by card number), `atk` (viewer). They are bound through the same two thread-locals
(`g_human_stated_rest`, `g_human_stated_rest_board`), so `LinePayStatedSteps` prices them, `LinePayWalkStated` walks them
under a `DemandScope`, and a strand runs the line backtracker (HookA) over the segment's casts plus the items. Nothing
new in the payer: the payer pays the segment so that the stated items stay payable where it can, and when it cannot, its
own payment stands (a demand never refuses a cast).

Aggregation over the K worlds (the search's order decides a conflict, never the payer): every known item that appears
in at least one world, ordered by the number of worlds that cast it (most first), ties by the mean position in the
worlds' sequences. The line payer realises a stated line in order as far as it goes (stated-rest report, unit test),
so a frequent item is protected before a rare one, and a rare one only breaks ties between payments that keep the
frequent ones payable.

### 4. When it is computed, and why it adds no search branch

- **NC:** inside `ReshuffleAvgChoosePlan`'s existing world loop, only for the REAL decision (`linepay::IsRealBoard`),
  only with the flag on: each (plan, world) evaluation keeps its flattened breakpoint records (a few Actions). After the
  pick, the chosen plan's records become the items. `AIEngine::TakeTurn` binds them around `apply_plan("nc")`, the real
  apply of that plan. No menu, ranking, rollout or search node changes: the K applies ran anyway, and the ranking reads
  nothing the collection writes.
- **The demand fires only before the hidden event.** The bind records the active library and the hidden-event epoch;
  once a draw, look, shuffle or reported hidden event has happened since the bind, the search-stated items are dropped
  (the real continuation is re-solved on the real draw, with its own known line). Before it, the stated walk runs at
  the opener's payment (`CastOpensUnseen`: the last payment before the reveal) and at the plan's last cast.
- **Viewer:** on request only. A commit whose "**" list carries `rest=search///engine` and no human `rest=` item gets
  the search-stated rest, computed once before the commit's preview and apply. The human-stated rest always wins.
  (Prototype: the token is honoured only with `MTG_SEARCH_DEMAND` on, so nothing changes until the flag is set.)
- **The idle pass and the menu are untouched**; the stated rest is a payment demand, never a step.

### 5. Cost

- NC: the collection is a copy of each world's breakpoint records (only for the real decision); the demand walk is the
  stated walk the viewer already runs. Expected well under 1%. Measured in the report (d).
- Viewer: K x (apply + two solves) per requested commit, paid only when asked.

### 6. Toward ONE payer under NC and in the viewer

The rungs stay under the guard because a payment before a hidden event cannot be re-chosen. With the search-stated
demand, the payment before the event is made KNOWING what the sampled futures cast from known objects, which is what
the rungs approximated per card. The measurement arm `MTG_SEARCH_DEMAND_RETIRE=1` makes `RungsRetired()` true under
the guard as well (the fixed prefix itself is unchanged). If NC play with the demand and the rungs retired meets the
adoption bar against rungs kept, the guard keeps only its fixed prefix and there is one payer everywhere.

### 7. The viewer

The human's stated rest (step 2) stays the primary channel. With nothing stated, the viewer can ask the engine to state
it (`rest=search` token, e.g. a "plan ahead: let the engine guess" toggle). Measured on the step-2 strands with NO human
rest (report, (c)).

### 8. Prerequisites the search-stated rest needs (census, not guesses)

The step-2 report listed three engine gaps for a search-produced rest: Treasures in the rest, "untapped by something
in the rest", activations paid inside the committing segment. The census (report section "Census") counts, over the
real NC decisions of the measured decks, what the worlds' continuations actually contain: known casts, unknown
(drawn) casts, land plays, activations by kind, Treasure makers/uses, untap effects, and the segment's own paid
activations before the opener.

Pilot census (30 decks x 3 NC games, seed 9700001, 425 real NC decisions; report "Census"): the chosen plan
contains a hidden event in only 19 decisions (4.5%), and the worlds' re-solved continuation names a known object in
only 3. Over all world records: 8 known casts, 8 known land plays, 31 drawn (unknown) casts, 20 drawn lands, 32 `DigDraw`
(cycles or sacrifice-draws), 8 Vial activations, 5 sacrifices for mana; Treasure makers 0, untap effects 0, rituals 0; the segment
itself pays an activation before its opener in 12 decisions. So in autonomous NC play the three step-2 gaps
(Treasures, untaps, in-segment activations) did not occur in the continuation at all; cycles and activations did,
and the prototype now states them. A tutor's find (Sylvan Scrying in the Maze's End strand) is a known card the
prototype does not yet state.

## Flags (temporary, measurement)

- `MTG_SEARCH_DEMAND` (heurarm slot, DEFAULT OFF): the NC search-stated rest. With it off, NC play is byte-identical.
  Non-NC autonomous play never reaches the code (it lives in the NC branch and the viewer's request token).
- `MTG_SEARCH_DEMAND_RETIRE` (heurarm slot, DEFAULT OFF, measurement arm only): the rungs stand down under the NC
  guard too.
- `MTG_SEARCH_DEMAND_TRACE` (diagnostic): one census line per real NC decision and per bound apply.
