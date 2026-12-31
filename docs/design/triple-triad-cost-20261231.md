# Triple Triad: cost work, 2026-12-31 (handoff)

Goal: wall per real game at d5 b20 at most 0.65x Hinata's (~13,900 ms/game in a 12-thread pooled batch, so ~9,000).
Branch `wip/triple-perf-20261231-claude`, base `35098e3675`. Nothing here is on the shared branch. Scratch and binaries:
`/workspaces/MagicDeckTester/build/scratch/claude-tripleperf/` (`bin/base`, `bin/v2` = first commit, `bin/v3` = second
commit, `one.sh` runs a game set, `r/` holds every output).

All counts below are user instructions (`perf stat -e instructions:u`), one thread. User time is NOT usable: the same
binary played the same game in 138 s and in 49 s an hour apart as box load changed.

## Commits

- `a31caa2fbd` untap-host scan, summed-bill pretest, realised-line memo, `MTG_PAYDUP_DIAG`, unit test source (message says
  WIP; its measurements are the `v2` rows below).
- `6181849400` memo bucket hash, opponent-land type in the pretest's audit (`v3`).

## Results

| Games | base | v2 | v3 | Units and win turns |
|---|---|---|---|---|
| seed 2215002 gi 1 | 580.0 G | 314.1 G | not run alone | same |
| seed 2215001, 8 games (includes the game above) | 768.0 G | 481.4 G | 462.1 G (-40%) | same in all 8, v2 and v3 |
| seed 2002, 25 games | 2,818.8 G | 2,065.2 G (-27%) | not run | win turns same in all 25; units differ in gi 13 and 23 |

Verify flags, all three on. v3, the 8 games: pretest 283,637 filter and 62,281 sequential refusals re-walked, 0 violations;
memo 16,578 hits recomputed, 0 mismatches; no scan abort. v2, seed 2002 gi 13 and 23: 53,572 + 27,150 and 305,971 + 9,142
refusals, 0 violations; 5,927 and 54,577 memo hits, 0 mismatches.

**Spread of the 25 games** (seed 2002; ms at 1 thread on a loaded box, so read the shape and not the level):

| gi | win turn | units base | units v2 | s base | s v2 |
|---|---|---|---|---|---|
| 0 | 5 | 8,753 | 8,753 | 0.4 | 0.4 |
| 1 | 4 | 22,316 | 22,316 | 1.9 | 1.8 |
| 2 | 5 | 37,240 | 37,240 | 7.9 | 5.4 |
| 3 | 4 | 34,128 | 34,128 | 5.8 | 3.7 |
| 4 | 7 | 14,276 | 14,276 | 0.4 | 0.4 |
| 5 | 6 | 48,429 | 48,429 | 4.2 | 3.9 |
| 6 | 5 | 23,074 | 23,074 | 2.7 | 2.6 |
| 7 | 6 | 54,830 | 54,830 | 7.3 | 5.6 |
| 8 | -1 | 334,786 | 334,786 | 10.1 | 7.8 |
| 9 | 4 | 712,572 | 712,572 | 34.2 | 31.4 |
| 10 | 8 | 153,758 | 153,758 | 24.2 | 14.1 |
| 11 | 6 | 70,897 | 70,897 | 27.4 | 9.3 |
| 12 | 5 | 44,032 | 44,032 | 12.8 | 12.2 |
| 13 | 6 | 96,972 | 101,047 | 117.5 | 127.5 |
| 14 | 7 | 1,482,980 | 1,482,980 | 15.1 | 14.2 |
| 15 | 4 | 38,984 | 38,984 | 2.1 | 2.0 |
| 16 | 4 | 26,595 | 26,595 | 1.8 | 1.7 |
| 17 | 5 | 17,453 | 17,453 | 1.3 | 1.6 |
| 18 | 5 | 49,166 | 49,166 | 17.3 | 14.4 |
| 19 | 7 | 144,085 | 144,085 | 5.2 | 6.0 |
| 20 | 6 | 20,523 | 20,523 | 3.3 | 2.7 |
| 21 | 4 | 31,922 | 31,922 | 4.3 | 4.3 |
| 22 | 7 | 149,123 | 149,123 | 6.9 | 6.6 |
| 23 | 6 | 170,139 | 171,610 | 44.2 | 29.3 |
| 24 | 5 | 52,220 | 52,220 | 2.1 | 2.2 |

v2: mean 12.4 s, median 5.4 s; 8 of 25 games are over 9 s. Game 13 alone is 41% of the total and the top three are 60%;
without game 13 the mean is 7.6 s. The mean is a tail problem, and a 25-game mean is dominated by one game.

## Units are not identical in every game

Games 13 and 23 of seed 2002 finish on the same turn but use different units: 96,972 -> 101,047 and 170,139 -> 171,610 (v2
and v3 alike). Cause: the priced per-decision ceiling (`MTG_DECISION_PRICED_X`, default 100) counts payment work
(`workctr::kPay`). Skipped payments leave more room under it, so where it binds the search goes further. Shown by turning the
ceiling off in both binaries:

| Game, `MTG_DECISION_PRICED_X=0` | units base | units v3 | win turn | instructions base | v3 |
|---|---|---|---|---|---|
| gi 23 | 201,168 | 201,168 | 6 / 6 | 1,665.7 G | 536.1 G (-68%) |
| gi 13 | 1,439,880 | 1,439,880 | 8 / 8 | 10,678 G | 4,596.6 G (-57%) |

So the payability answers did not change in these games, but **the changes are not play-neutral at the shipped settings**:
a game where the ceiling binds can search further and could choose a different line. Treat a landing as a play change
(ground truth may move, on any deck). Changes 2 and 3 both contribute; with both off v2 gives the base units.

The ceiling also explains why gi 13 gained little at shipped settings (629.6 G with changes 2 and 3 off, 607.0 G on v3):
the freed work is spent on more search. Side observation, one game, not investigated: gi 13 wins on turn 6 with the ceiling
and on turn 8 without it.

## The changes

1. **Untap-host scan** (`MTG_OWNED_UNTAP_SCAN`, default ON; `src/core/SpellEffects.cpp`, `.h`). The hosts of Arbor Elf /
   Voyaging Satyr were found by rescanning the battlefield once per land; one walk now collects what every land needs.
   Same answer by construction. `MTG_OWNED_UNTAP_SCAN_VERIFY=1` runs both and aborts on a difference: no abort in the
   verify runs listed above.
2. **Summed-bill pretest** (`MTG_PAY_SUM_PRETEST`, default ON; `src/ai/TurnSolver.cpp` `PaySumProvablyShort`,
   `src/cards/CardDatabase.cpp` `pay_sum_audited`). Proof and guards below.
3. **Realised-line memo** (`MTG_LINE_PAYER_MEMO_REALISED`, default ON; `src/ai/LinePayProbe.cpp`). The hook-A memo kept
   only negative verdicts; it now also keeps a realised line's payments (each cast's board before and after) and pins them
   again when the same input returns. Same argument as the negative memo: the backtracker is a function of its keyed input
   (boards compared field for field, bills, spells, flags; the thread context by 64-bit digest, so that part rests on no
   hash collision). `MTG_LINE_PAYER_MEMO_VERIFY=1` recomputes every hit and compares the verdict and the stored boards.
4. **Second commit.** (a) The pretest's board audit read an opponent land's type off the card, which is a name-only
   placeholder, so it stood down on every board with one; it reads the definition now. (b) The memo's bucket hash left out
   Aura hosts, colours, names and the hand, so many unequal boards shared a bucket. Equality still decides, so (b) cannot
   change an answer.

`MTG_PAYDUP_DIAG` (`src/ai/ManaPayment.cpp`, default OFF) is a diagnostic that counts repeated payments. Delete it if the
payment memo in "Next steps" is not pursued.

## MTG_PAY_SUM_PRETEST: why an unpayable sum means no order pays

**Claim.** Let S be the subset, B the board the walks start from. Build B+ = B plus every land Aura of S on its declared
host. If the payer cannot pay the sum of S's bills from B+, neither walk (`SubsetPayableWithFilters`,
`SubsetPayableSequential`) can pay S in any order.

**Argument.** Take any order in which a walk pays every cast. It is a list of source taps, each used once per untap. If
no member adds mana, untaps anything or changes a price except by an Aura's bonus, those same taps are available on B+:
each source is there from the start, and each land yields at least as much, because every Aura of S is already on it.
Together they cover each bill, so they cover the sum. The contrapositive is the claim.

**What the argument rests on, and does not prove:**

- **The payer must be complete on the sum.** `TapForCostDirect` returning false is read as "no payment exists". I did not
  prove that. The line backtracker's root bound (`RestBound`) already relies on it, but only AFTER a native walk failed; the
  pretest relies on it BEFORE any walk, so a payer miss here would newly reject a payable subset.
- **Payer context differs.** The walks bind `LineUnpaidCostScope`, `LineReducerCreditScope` and `LineOpensUnseenScope`; the
  pretest pays under the enumeration's own context. A hold that refuses rather than reorders would break the argument.
- Evidence for both is empirical: the verify runs above, on Triple Triad only. **No other deck has been verified**, and the
  pretest is armed for any deck whose members and permanents all pass the audit.

**Case by case.** "Stands down" means the pretest returns false and the walks run as before. The audit is a whitelist of
raw `parameters` keys, templates and keywords (`kPaySumParams` / `kPaySumTemplates` / `kPaySumKeywords`), checked for every
member (`PaySumMemberAudited`) and every permanent of ours (`PaySumBoardAudited`): an unknown key stands down.

| Case | Why it is covered, and the guard |
|---|---|
| Ritual, cast mana rock, Treasure maker | Would add mana the sum lacks. Stands down: `ritual_float != 0`, `rock_mana.Total() > 0`; `mana_rock`, `ritual_floating_mana`, `etb_creates_treasures`, `impulse_float_amount` are not whitelisted. |
| ETB untap or untap spell (Peregrine Drake, Reality Spasm) | Would let a source tap again. Stands down: `etb_untap_lands`, `untap_x_mana_sources` not whitelisted. |
| Arbor Elf / Voyaging Satyr already on the board | Not a cast effect. The payer owns these untaps, and B+ holds the creature, so the sum is asked with it available. |
| Arbor Elf / Voyaging Satyr / any mana creature CAST in the line | Summoning sick, so it makes nothing this turn and the sum omits it. Sound only with no haste source: keyword `Haste`, `grants_haste`, `other_nontoken_enters_counter_haste`, `equip_grants_haste` and lord keys are not whitelisted, for a member or a permanent of ours; an equip is not a `CastFromHand` member. **Gap:** an opponent's LAND is accepted without a haste check. I know of no pool land that hastes our creatures; nothing in code enforces it. |
| A cast that lowers a later cost | Would make the sum too high. Stands down: reducers (`reduces_spell_subtype`, `reduces_spell_color`, `hinata_cost_reducer`, `anvil_spell_discount`, surge) are not whitelisted for a member or a permanent of ours. Each priced member must also satisfy `a.cost == EffectiveCost(board)`. |
| A cast that taxes later ones | Would only raise real bills, so the sum stays a lower bound. `noncreature_spell_tax` is not whitelisted anyway. |
| Land Aura cast in the line | The modelled mana effect: attached before anything is paid, so it can even help pay for itself (generous). Needs a declared host, and a declared colour for Utopia Sprawl (`enchant_target > 0`, `chosen_x` 1 to 5), else stands down. If the host is not on the board, nothing is attached, as in the walks. |
| Land dropped in the line | `PlayLand` is not `CastFromHand`: a selection holding one stands down. Otherwise the pretest and the walks read the same `state`, so a drop is either on both boards or neither. |
| Land fetched or put by a member | Stands down: `land_search_on_resolve` not whitelisted, and a credited put has `rock_mana > 0`. Whitelisted fetch keys belong to fetch LANDS; a land is refused as a member, and one on the board is the payer's to handle in both. |
| Free, alternative-cost and Triple Triad / One with the Multiverse casts | Bill 0 (`free_cast`, `alt_cost`, `free_mana_source_number`, `exile_cast_source_number`): never above what a walk charges. A free Aura is still attached. Evoke, emerge, awaken, bestow, adventure, kicker, face-down, splice, replicate, convoke, strive, delve, library-cast and Remand variants stand down. |
| X costs | Stand down (`has_x`). |
| Phyrexian, hybrid, two-brid | Stand down (`phyrexian_life`, `twobrid_colored`, or any such pip in the bill). |
| Life paid by a source | Untouched: shock and fetch lands are the payer's on both boards. No walk step changes our life total between payments for a whitelisted member (Platinum Emperion cast in the line does not join the walk's board). |
| Creature-only and subtype-only mana | The sum is paid as a creature spell if ANY member is a creature, with no paying-spell scope set: both permissive. |

Also stands down: human play, no matching `paymemo` scope, an unaudited or definition-less land of ours, an opponent's
unaudited nonland permanent, an opponent's land with `land_tap_bonus`, a land Aura or `hinata_cost_reducer`.

**Before landing I would want:** the verify flag at 0 violations over a smoke-sized pool of every deck, not just this one.

## Remaining cost

Profile of seed 2215002 gi 1 on v2 (inclusive shares; they overlap; v3 was not profiled):

| Part | Share |
|---|---|
| Plan enumeration's subset evaluation (`EnumeratePlansCoreOnBoard` lambda) | 25% |
| Payer (`TapForCostSharedOuter`) | 24% |
| Line backtracker (`HookA`), of which its search `Dfs` 15% | 23% |
| Whole-board compares (`GameState::operator==`), mostly the memo's interning (11%), which v3 targets | 12.5% |
| Payment refinement (`PayRefineAfter`) | 11% |
| Sequential walk of subsets | 11% |
| Untap-host lookups (`OwnedUntapUnion`) | 9% |
| Pretest itself (`PaySumProvablyShort`) | 2.6% |

**Unexplained:** the pretest stands down on the board audit about 150,000 times in gi 1. I blamed opponent lands with no type
on the card and fixed that, but v3 still counts 151,430 over the 8 games. So another permanent fails the audit there. Every
card of the decklist passes it. Printing the failing name at `g_board` answers this.

**Distance to the bar: not measured.** v2's 12.4 s mean and Hinata's 13.9 s come from different thread counts, seeds and
load. Set side by side they would read about 0.9x, i.e. roughly 28% more to remove, but that is a guess, not a reading.

## Not done

- **Unit tests are written but have never been compiled or run**: `test/unit/test_pay_sum_pretest.cpp`, target
  `mtg-test-payer` (`./build.sh release -- --target mtg-test-payer`). There is no unit test for changes 1 and 3.
- No smoke or regression run, and no other deck played. Changes 1 and 3 affect every deck.
- No Hinata comparison was run in the same batch, so there is no measured ratio.

## Next steps, in order

1. Build and run `mtg-test-payer`.
2. Verify flags over all decks (`MTG_PAY_SUM_PRETEST_VERIFY`, `MTG_LINE_PAYER_MEMO_VERIFY`, `MTG_OWNED_UNTAP_SCAN_VERIFY`).
3. Close the opponent-land haste gap in `PaySumBoardAudited`, and find which permanent makes it stand down.
4. Profile seed 2015 gi 13, the longest game here and the one these changes helped least.
5. Then consider: an exact payment memo (on seed 2215002 gi 1, 1.27 M of 1.82 M payments outside the backtracker repeat
   one already made that game, about half of their cycles); the same name-only-placeholder land test in
   `SeqWalkProvablyShort` (`p.card.IsLand()` for an opponent's land), which likely disables that pretest too.
6. Triple Triad and Hinata at play settings in one pooled batch, for the ratio.

## USER questions

No new ones. Two earlier ones are still open and were not touched, both default OFF: `MTG_ENUM_CHARGE` (measured earlier:
2.6x less wall, 0.13 turns of quality) and `MTG_PAY_REFINE_NOTRADE_BOUND`.
