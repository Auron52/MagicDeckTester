# Check of exec_vs_rollout.md

Read-only check against the snapshot; nothing built or run. All 12 findings were checked. None is refuted. Six stand as written,
six need a correction (2, 5, 6, 8, 9, 10). Paths as in the report (GE, EH, AI, TS, SE).

| Id | Verdict | One line |
|---|---|---|
| 1 | confirmed | no "entered this turn" test on the backstop; it can also wipe next upkeep's echo pin |
| 2 | corrected | table holds; the `else if` hazard is latent, no card trips it in my scan |
| 3 | confirmed | latent; no deck has both halves |
| 4 | confirmed | orders and `def`/`edef` readings differ as stated |
| 5 | corrected | differences real; saving is about 100 code lines, not 200 |
| 6 | corrected | one-line fix right; the full step also needs about 28 test files moved |
| 7 | confirmed | both differences present |
| 8 | corrected | right, but mostly already in `rules.md` item 3 and TurnSolver_cpp_7-9 |
| 9 | corrected | dead field confirmed; the shared routine lacks a fast path |
| 10 | corrected | good idea; `BoardsEqual` is the wrong comparison |
| 11 | confirmed | the two Remand sites fit the helper too |
| 12 | confirmed | same body, stale comment confirmed |

## Details

**1. Confirmed.** `echo_resolved` is set true only at AI:2235 and TS:100714, and nothing sets it when a permanent enters. The second pass
is GE:1701, requested at AI:6668-6675. The function's own comment (AI:2283-2290) says `TakeTurn` runs twice in main 1 and trusts
`echo_resolved` as a "once-per-turn latch"; that fails for a creature cast in the first pass.
- Extra effects: AI:2294 empties the mana pool in mid-main, and AI:2295 clears `scripted_echo`, which by then may hold the plan's
  choice for the **next** upkeep. The comment at AI:2223-2225 assumes no obligation comes due in this pass.
- The fix belongs on the backstop call only, as the report says. Still not shown to occur in a suite game.
- Decks confirmed by text search: Goblins, Creature Burn, CMC Burn, Donate.

**2. Corrected (weight of one row).** The burn, Price of Progress, wheel and dig rows were read and are right.
- The report leaves the `else if` row as "needs a check per card". I ran one over `cards.json`: of the instants and sorceries, none sets two of
  about 45 effect parameters tested by those branches (list typed by hand from both chains, so near complete, not proven). The hazard is for
  future cards, not a present bug.
- Counts: burn 223 / 334 code lines, 30 shared (report: 31).
- Not checked: the "about 25 branches", the planeswalker row, and the 700-line total.

**3. Confirmed.** EH:1547 and EH:878 write `staged_cards`; TS:93178 and TS:93899 write the hand. Copies go through `EffectHandler::Resolve` inside
the applier. Copiers are in Coin Flip and Creatureless Burn; stagers in Burn, Dragonstorm and Midrange Burn. No overlap.

**4. Confirmed.** Entry bodies are 117 and 123 code lines, 29 shared. EH reads `edef` for loyalty, fading, X counters and devour; TS reads `def`
and has no loyalty or fading step for a creature. The two decks with a copy creature (Merfolk, Breaching Dragonstorm) hold no planeswalker,
fading, devour or X-counter permanent, so the change to `edef` is inert today. Champion and soulbond pins also differ (`edef` against `def`).

**5. Corrected (size).**
- (1) Confirmed: GE:2074 then 2078, against TS:99669 then 99687. The only exalted card in `cards.json` is Ignoble Hierarch; the decks
  holding it and the decks holding a `firebreathing_cost` card do not overlap.
- (2), (3) Confirmed. The comment above TS:99767 says this twin never ran the executor's state-based check.
- **Size.** After the declaration the code is 125 lines (GE:1938-2205) and 96 (TS:99554-99768). Sharing it removes about 100 code lines at most,
  less the hooks. "200" is near the raw count with comments.
- `rules.md` item 3 already proposes the shared function (`RunAttackTriggers`). New here: the three differences.

**6. Corrected (cost of the full step).**
- Mana value: AI:8814 is raw. The two Remand sites (MP:10336, 10407) are raw too, harmless because neither card is kicked.
- Trigger order confirmed. EH resolves destroy, exile, draw, pump, extra turn; TS runs extra turn, draw, pump, exile, destroy. No card in
  `cards.json` carries two of these triggers, so only the per-card part is latent; I did not check boards.
- **Missing:** deleting `CastSpellFromHand` also means porting its tests. ai_rest-6 counts 28 test files (48 mentions) and proposes the same merge.
  Treat the two as one item.

**7. Confirmed.** GE:1389 returns after our own death; TS:100655 has no test. AI:2247-2248 requires `CanPay` before the payer; TS:100726-100730 does not.
Whether the estimate is ever stricter than the payer is unproven, so A is a possible drift, not a shown one. `rules.md` item 3 already names
`RunUpkeepTriggers`.

**8. Corrected (novelty and one detail).**
- Untap: 128 of 148 / 147 lines shared, so the count holds. The end-step and opponent-turn call lists match in order.
- Already known: `rules.md` item 3 proposes `ResetForNewTurn` and `RunEndStepTriggers`; TurnSolver_cpp_7-9 gives the untap ranges. New here: the
  opponent's turn and cleanup, and the deck-out difference.
- The opponent-turn lambdas differ in more than how they stop. The response window is a `while` loop that asks `DecideUpkeepResponses` in GE,
  and one call on a throwaway `AIEngine` in TS. GE passes a logger to `PerformUpkeepUntapAll`. The "one callable" must cover both.

**9. Corrected (performance, overlap).**
- `marked_for_destruction`: declared at `Permanent.h:577`, 15 reads, one name string (TS:25716), **no assignment** in `src`, `test`, `tools` or `scripts`. Dead.
- `CheckStateBasedActions` computes `LethalToughness` only when damage is marked or raw toughness is 0 or less. `CounterPingSbaDead`, used by
  `SbaKillDeadCreatures`, computes it for every creature (lords, Auras, Equipment). The search reaches this check only in decks with Triad rules (TS:100177), so the cost is small. Move the gate into
  `CounterPingSbaDead` in the same change. The gate assumes no negative static toughness; I found no such card.
- core_rest-7 lists six such routines, including these two. Do the merge there; the field deletion can go first on its own.

**10. Corrected (method).** The gap is real: only hand-written pairs exist (8 test files use `AdvanceToFirstMainForTest`). But `boardid::BoardsEqual` is full
memberwise equality of `GameState`, cached card pointers included (`BoardIdentity.h:5-15`), and returns only a bool. The two routes will differ in
step, stack, pins and `staged_cards` for reasons that do not matter, and it cannot print a field. The test needs a field-by-field differ with a
normalising step. `VerifyPaySnapRestore` (MP:518) is a model for permanents. Expect more than 250 lines. Comment counts (634, 189, 152, 96, 87) reproduce.

**11. Confirmed.** Ten increments; seven carry the full block; Garth lacks the limit and prowess. The Remand sites, which the report did not compare, do the same
steps without installing a limit, and Remand adds the target's mana value for an X counterspell. With `installs_limit = false` and an extra-value argument
all ten can use the helper.

**12. Confirmed.** Same steps. TS also bumps a statistics counter for an unread pin. The comment above `AIEngine::Firebreathe` is stale: `FbPayer` taps real sources.

## Order

The report's order holds, with two changes: land the `marked_for_destruction` deletion at once, and merge 9 with core_rest-7 and 6 with ai_rest-6.

## Not checked

Whether any suite game reaches finding 1; the Slivers replicate row; planeswalker damage; `CastSpellFromHand` against `apply_one` line by line.
