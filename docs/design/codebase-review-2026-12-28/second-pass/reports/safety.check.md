# Check of safety.md

Method: reading and grepping the snapshot only; nothing built or run. No item repeats the first review.
`TS` = `src/ai/TurnSolver.cpp`, `MP` = `src/ai/ManaPayment.cpp`, `DP` = `src/ai/DecisionProviders.cpp`, `SE` / `SE.h` = `src/core/SpellEffects.cpp` / `.h`.

| Id | Verdict | In short |
|---|---|---|
| safety-1 | corrected | Real; one builder listed is not one, and a stronger one was missed (`TS:85880`) |
| safety-2 | corrected | Real; medium, not high |
| safety-3 | corrected | Real; count is 71 not 81, and recovery is opt-in |
| safety-4 | corrected | Real for the base profile and value sidecar; two of the other sites change nothing |
| safety-5 | confirmed | Latent only |
| safety-6 | corrected | Unknown symbols cost nothing; surplus pips do not |
| safety-7 | corrected | Real and already documented; the proposed fix has a cost the report omits |
| safety-8 | confirmed | An empty menu falls back to the heuristic's choice |
| safety-9 | corrected | `main.cpp:8952` feeds a viewer default, not training data |
| safety-10 | corrected | Cannot occur with today's cards |
| safety-11 | confirmed | |
| safety-12 | refuted | Its two main items are already bounded |

## safety-1: corrected (keep, high priority)
- All nine unguarded readers are as described (`SE:4863, 4878, 5219, 5265, 5348, 5618, 5669, 7272`, `SE.h:70890`), and `SE:7682` ORs `t_pay_hold` into every attempt.
- **Not a wide-board builder:** `MP:4514`. The loop fills `untouched`, but its only use is behind `if (nb <= 64 && ...)`. Drop it.
- **Has a fallback:** `MP:16345` and `MP:16852` feed a held attempt that falls through to `reserved_mask=0` (end of the function, about `MP:16862`). They can change which sources pay, not whether the cost is payable. The `PayHoldScope` route has no such fallback.
- **Missed, and the clearest case:** `TS:85880-85889` builds a mask with `i < 64` on a board of any size and passes it to `UntappedManaUpperBound`. Its comment says an index of 64 or more "stays in the bound: a looser over-count, still a bound". The reader (`SE.h:70890`) shifts unguarded, so a held slot 6 also removes slot 70. The bound can be too low, and the gate then skips the joint solve as "cannot pay the line jointly".
- The change (one guarded helper) stands. Fix `SE.h:70890` first.

## safety-2: corrected (medium)
- Confirmed: `coinroute::t_memo` (`DP:36406`) is absent from `ClearPerGameCaches`, `RouteMemosObserverSwap` and the observer stash; it stores with no `Abandoned()` test; the key has no flag set. The route defaults on.
- **Impact is smaller than "high".** The report names the priced decision ceiling as the reader of the work count. That trips at 100 times the decision's budget (`MTG_DECISION_PRICED_X`), so a missing count matters only in decisions near it. The other reader, `MTG_PRICED_BUDGET`, is off by default.
- A wrong verdict needs the same complete board, including the seed, under different flags or after an abandoned game.
- The clear and stash are still right and cheap. I did not check whether `v.cut` covers the priced ceiling.

## safety-3: corrected (keep, high)
- Confirmed: no handler in `src/runner`, no `set_terminate`, `std::signal` or `sigaction` in `src`; worker bodies are unprotected.
- Count: `throw std::` is on **71** lines in `src/ai`, not 81 (core 29 and cards 39 are right).
- The open question on recovery: `PartialStore` (`BatchRunner.cpp:1202-1235`) saves finished games only for callers passing `--resume`. Its comment says the regression harness, `deck_compare` and `mullgen` do not. For those the run is lost, which strengthens the finding.
- Option: a `set_terminate` handler that prints the thread's current job and game index is smaller, and avoids continuing on a thread whose state was unwound mid-game.

## safety-4: corrected (medium)
- Confirmed for the base profile (795), keep constraints (343) and value sidecar (1446, path missing from the message). No file in `test/` or `scripts/` looks for `SWALLOWED`, so a tier would not notice.
- **Not configuration changes:** the eval sidecar (1279) is inert unless `MTG_EVAL_MODEL` is set, by its own comment. The empty catch at 938 drops only the exception text; the code then prints "NOT built" and uses the in-memory policy.
- Line 256 and 663 drop unknown colours silently, as stated.

## safety-5: confirmed (latent)
- My stricter grep finds 54 single-line cases; 59 is plausible with multi-line ones. All three names in the defaults file are read through function-local statics or have no namespace-scope reader.
- The per-job remark is a separate matter: a function-local static cannot be a per-job arm either, unless it goes through `heurarm::Flag`.

## safety-6: corrected (low to medium)
- Confirmed: an unrecognised symbol reaches `stoi` with an empty catch and adds 0.
- **The title is wrong about surplus pips.** Surplus Phyrexian pips keep their colour, surplus twobrid pips keep their generic 2, surplus hybrid pips keep their first colour. They lose the alternative payment, so the card is too strict, not free.
- I scanned every brace string outside `oracle_text` in `cards.json`: no unknown symbol and none over the limits.

## safety-7: corrected (medium, needs measurement)
- The mechanism is confirmed: with no memo, every node has `top_level` true and rebuilds the buffers.
- No dangling read: `cand` is read only at `SE:5667` and `5670`, before recursion.
- On boards where no capped or tapped-filtered source is involved, the rebuilt list has the same members, so the effect is mostly repeated work. Members change through the Badger grant and Coin Flip Treasure caps, and through granted bodies, which drop out once tapped (`GrantedBodyCanTap`).
- `docs/design/analysis-Coin Flip.md:403` already records this and names the same fix, with a warning the report leaves out: it "would also drop the per-node flow prune that keeps those boards tractable, so it needs its own measurement". Keep the flow prune separate from buffer ownership.

## safety-8: confirmed
- The arithmetic is right for n = 31, 32 and 33 on x86.
- The untraced caller at `main.cpp:11510` returns the heuristic subset on an empty menu, and appends the heuristic's set when the 256 cap cut it. So the player loses the choice; nothing crashes. At 9887 I saw only that an empty list is treated as nothing to ask.

## safety-9: corrected (low to medium)
- **`main.cpp:8952` does not feed training data.** It is the viewer's `--search-defaults` valuation (comment at 8283-8293): samples that pick a recommended default for a human. A swallowed error can skew that recommendation, nothing else.
- The skipped pin tokens are confirmed at the sites I opened (7505, 7523, 7600, 11676), as are `AIEngine.cpp:5861` and the `LinePayProbe` sites.
- `TS:84464` rethrows `linepay::Restart` first, so control flow is handled; only real errors are hidden there.

## safety-10: corrected (low, latent)
- The reference overlap at `DP:11768 / 11823 / 11842` exists.
- **It cannot change a value today.** Each card-dependent helper serves one mana source: Gond Gate (`mana_colors_of_controlled_subtype`, one entry), The Grey Havens (`mana_colors_of_graveyard_legends`), Aether Hub (`energy_per_colored_tap`). Two sources sharing a buffer therefore share a definition and get the same contents. (The last two grep to two lines each; one is the parameter's mention in oracle text.)
- The one-line copy is a fair guard for a future card, and is byte-identical today, not "may move play".

## safety-11: confirmed
- 272 `EnvInt("` occurrences, and `EnvInt` is `atoi`.

## safety-12: refuted
- **Face-down menu:** `EotFaceUpCandidates` stops at `kEotFaceUpMaxCands = 7` (`SE.h:37553, 37564`), so the loop is at most 128. What remains is the opposite concern: the cap of 7 hides candidates past the seventh.
- **Doubler shift:** `DoublerShift` returns at most 16 (`SE.h:13080-13082`), with a comment giving this exact reason.
- **`cast_untap_refunds`:** needs 256 refunds before it wraps. Theoretical.
- **`gy_cast_source_id`:** ordinary tokens start at 1000 (`Card.h:611`), not 100000, which is the opponent deck's base (`OpponentDeck.h:97`). A 16-bit field holds those. Widening is harmless, not needed.
