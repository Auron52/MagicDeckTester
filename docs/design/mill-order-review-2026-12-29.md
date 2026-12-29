# Mill: complete current-list cast-order proposal

**Status:** unreviewed draft; unimplemented and unvalidated. The current
60-card goldfish list has eleven distinct nonland names. This proposal
supersedes the provisional 2026-10-14 draft, which predated card coverage,
the dedicated `MillProvider`, the fifty-deck passive opponent pool, and
opponent-turn free Archive Trap casts. Those features are documented in
`docs/design/analysis-mill.md`.

| Position | Action | Reason and condition |
|---:|---|---|
| Early draw | Cast Visions of Beyond if a graveyard already has at least 20 cards | It draws three now. When it draws only one, use position 6 instead. This early position can find a land or another mill spell before committing the land drop. |
| 1 | Cast Ruin Crab | Its landfall trigger mills each opponent, including both 2HG heads. Put it on the battlefield before a land entry whenever it can be paid without this turn's drop. |
| 2 | Cast Hedron Crab | Its landfall mills the chosen player. This distinct tie-break follows Ruin Crab; target selection remains searched. |
| Land | Play this turn's land | Prefer after the Crabs that can be paid already, so the entry triggers them. Also offer land first when it funds a Crab or another cast. Preserve the existing fetch hold and fetched-target search; a fetch entry is a separate landfall event. |
| 3 | Cast Glimpse the Unthinkable | Two-mana fixed mill, before threshold-sensitive Visions and Surgical. |
| 4 | Cast Fractured Sanity | Three-mana fixed mill. Its cycling mode is a dig/mill activation at the end of a cast window, not a cast at this rank. The search chooses cast versus cycle. |
| 5 | Cast Archive Trap at its main-phase cost | Its fixed mill can enable Visions and Surgical. When the opponent searches, its free cast is offered in that opponent-turn window and is not delayed to this main-phase rank. |
| 6 | Cast Visions of Beyond if the graveyard threshold was not met initially | Earlier mill can make this a three-card draw. If the threshold still is not met, the searched line may prefer a one-card draw earlier; the rank is a default ordering, not a ban on that line. |
| 7 | Cast Surgical Extraction | Earlier mill supplies legal graveyard targets. Keep the provider's deferred target choice and life-payment rule; with Tasha in hand that choice accounts for printed mana values. Surgical removes its graveyard target, so Visions precedes it at a threshold of exactly 20. |
| 8 | Cast Tasha's Hideous Laughter | Exiles rather than mills, so it does not feed Visions or Surgical. Surgical before Tasha can remove names from the library first; the search still chooses the best payable set. |
| 9 | Cast Fatal Push | Goldfish inert; `MillProvider::NeverCast` excludes it from autonomous plans. This distinct trailing slot is for a complete list. |
| 10 | Cast Drown in the Loch | Goldfish inert under the passive opponent. |
| 11 | Cast Counterspell | Goldfish inert under the passive opponent. |

Oboro's paid self-bounce is a searched landfall action, not a cast.
Preserve its full menu, including before a Crab arrives: an earlier
bounce can reserve a later land entry. Do not turn the table into a
single greedy land sequence. The land-before/after-Crab choice and the
Visions threshold position need state-dependent ranks or plan ordering.
All casts are in the deck's single main phase. Distinct trailing ranks
keep the never-cast cards in the full review surface while the existing
`NeverCast` policy stays in force.

Before asking the USER to adopt it, implement the **complete** proposal
behind a default-OFF Mill flag. Pin both land positions, the threshold
switch at exactly 20, free opponent-turn Archive Trap, Surgical's deferred
target, Fractured Sanity cycling and Oboro bounce. Measure paired
standard and 2HG play with only the order flag varied, replay slower
games at depth 8/unlimited budget, and run the scoped oracle and viewer
checks. Keep the arm off if the complete order loses at the shipped
setting.
