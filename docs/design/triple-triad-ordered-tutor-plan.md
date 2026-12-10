# Congregation corrective design — read-only review at 6566bae03

Root remains sole source integrator. This artifact changes no repository source and runs no engine/build.

## Concrete gaps

1. `OrderedTutorTopPackages` (`core/SpellEffects.cpp:8044`) enumerates an alphabetical DFS beginning with the explicit empty package; `CollectActions` (`ai/TurnSolver.cpp:49233`) assigns identical EvalCard to every package. Depth zero therefore keeps fail-to-find on an equal-value tie. The complete legal menu is correct; its default order is not a deck policy.
2. Hand-copy multiset fold (`AppendFungibleHandCopyClasses`, TurnSolver.cpp:30630+) admits Congregation's multi-option groups. A->B versus B->A changes the final library top and is not a commutative multiset. Refuse `params.tutor_top_count > 1` there unless a replacement explicitly enumerates both resolution sequences.
3. Both #OT signature tokens are sorted with other cast tokens (fast sort:93457, legacy sort:100751). Consequently A->B and B->A still collapse after disabling the copy fold. Append a shared order-sensitive sequence key to BOTH builders. Include each ordered-tutor package and its action position, length-prefixed; positions preserve its relation to draws/other actions. Do not reuse the named to-hand tutor axis's nondecreasing-rank fold.
4. `apply_one` free-cast recursions supply an empty tutor_target for Creative Technique (~83692), cascade (~83791), Breaching Dragonstorm (~83865), and Cyclone (~86647). `EffectHandler::PushFreeCast` (~1605) similarly receives no package in those walks. Empty string currently decodes to the same result as an explicitly searched empty package, silently converting uncovered paths to fail-to-find.
5. Ripple's free-tutor axis uses RankedTutorCandidates, capped to 15 ranks (~45474), and small packed per-ordinal ranks, then passes a single name (~86503). It cannot represent Congregation's ordered packages, whose count already exceeds 15 in modest libraries. Increasing the old nibble width alone does not fix per-resolution state rebasing or nested multiplicity.

## Provider-owned depth-zero ordering without dropping legal alternatives

Add an ORDER-ONLY hook next to RevelationPriorityPackages:

    virtual std::vector<std::vector<std::string>>
    OrderedTutorTopPriorityPackages(const GameState&, int controller,
                                   const CardParams&) const { return {}; }

The engine first creates the complete canonical legal package vector. Encode each provider preference; move it to a prefix ONLY if present in the legal vector and not already emitted. Append every remaining canonical package exactly once. The provider cannot introduce illegal packages or delete legal ones. This is the existing RankedTutorCandidates / RevelationPriorityPackages pattern, with an explicit complete-menu guarantee.

Call this same ranked helper from hand/upkeep emitters and live resolution menu construction. The front supplies depth-zero/default suggestion; depth>0 still visits all packages. Keep equal action eval initially so package ordering alone determines its depth-zero tie. Avoid a global package-count bonus: whether to fetch zero, one, two, or three is deck policy, especially when top cards are being assigned to consecutive Triad upkeeps versus an ordinary draw.

TripleTriadProvider (direct DeckProvider derivation) supplies its preferred exact sequences from the live state, accounting for which engine will consume the next top card, existing locked top cards, and actual copies. It should rank useful nonempty packages before fail-to-find in its applicable states; it may deliberately prefer fail-to-find when shuffling away a known top is desired. Do not inherit Stompy/AntiLifegain preferences. This hook changes order only and requires no in-window greedy choice.

## Shared resolution choice / repeated casts / alternate casts

Keep two distinct states: a missing/unbound choice, and `orderedtutor::Encode({})`, which is an explicit fail-to-find. Never silently reinterpret missing choice as a searched empty answer.

A resolution can see a different library from cast time: earlier draws, ripple free spells, graveyard shuffles, and earlier tutors have resolved. Enumerate the package menu at EACH resolution against that live library. A same-spell copy and a nested free spell each own a separate resolution ordinal; preserve their actual stack order.

Use a scoped resolution-choice tape, patterned on the existing scoped land-search/suspend pin streams, storing full encoded strings (no 4-bit rank or fixed package cap). In-window application must expose each unbound resolution as a search frontier: branch over the complete live menu, append the chosen literal package to the plan/continuation record, and continue. Record/replay must consume the same source-card/stack-instance ordinal. This is necessary for free hits discovered only while applying a cascade/enter/ripple walk; enumerating packages just in CollectActions cannot cover them.

Beyond the horizon / explicit d0, choose the front of the provider-ranked live menu. Human mode instead runs the existing set chooser plus private ReorderNoShuffle. A searched/recorded pin resolves verbatim, with existing legality filtering for changes after pinning; that filter is not a substitute for rebasing the SEARCH menu.

Wire the single shared choice helper into PerformOrderedTutorToTop so EffectHandler and apply_one consume identical resolution pins. Direct hand, paid upkeep, OWM hand/top, staged/exile, cascade, Breaching, Creative Technique, Cyclone, ripple, suspend, and copied spells then share the same decision surface. A second Congregation must not reuse the first resolution's pin/cursor or default preferred package. Suspend/copy are architectural coverage, not claims that the current Triple deck enables them.

## Focused verification

- Provider priority is a permutation of the full package set, including explicit empty, shorter sets, repeated creature copies, and every top-first order. D0 takes a nonempty provider preference; full search can still choose a lower-ranked/empty package.
- Two Congregations with packages A,B: both A->B and B->A survive copy folds and BOTH signature builders; final tops differ as expected. Include a draw between them to force live-library rebasing, and a creature shuffled into the library after the initial cast menu.
- Cascade and Breaching hit Congregation: nonempty package is searched/recorded/replayed; the real and simulated library order/search_count agree.
- Ripple with two Congregation free copies resolves separate full package pins in stack order. Include a menu with >15 packages and >2 tutor resolutions; no rank truncation or shared-pin reuse.
- OWM top/hand and staged/exile variants preserve package and cast origin/additional costs; each cast appears once and consumes its own free allowance as applicable.
- Existing public reveal remains a canonical SET; private order is not leaked by trace/reveal payload. Exactly one shuffle per resolution, including explicit fail-to-find. Human suggestions never restrict the legal selection/order menu.
