# Acidic Slime / Shriekmaw: the mandatory ETB destroy target is a pick, not a search (DEFERRED)

Status: deferred, found 2026-12-20 by the Green Stompy Stage 2 research (Indrik Stomphowler).
Owner: unassigned. A no-greedy-in-search-window defect (CLAUDE.md hard rule), so it is a
completeness fix, not a quality lever: no flag, validate it as a play change and accept the GT.

## The defect

`ResolveEtbDestroyMandatory` (`src/core/SpellEffects.h`, the definition after
`ResolveEtbTapMandatory`) resolves Shriekmaw's "destroy target nonartifact, nonblack creature" and
Acidic Slime's "destroy target artifact, enchantment, or land". When the legal set holds more than
one permanent it takes `ResolveProvider(state).EtbDestroyTargetPick(...)` -- the provider's top
candidate -- at every depth, including inside the search window. No plan variant carries the
target, so the alternatives are never branched on. Its own comment concedes it. That is the shape
CLAUDE.md forbids: "A host that takes a provider's top candidate out of several because it did
not branch is a greedy pick."

The target is frequently one of OUR permanents (the goldfish opponent rarely has a legal one), so
the pick chooses which of our own permanents dies -- a real decision.

Second, smaller defect: the resolver destroys without running the shared leave hook
(`DestroyRemoveTogether` / `DestroyFireTogether`), so a destroyed Exploration would keep its
unused extra land drop and a destroyed land Aura's bonus could linger. Inert in the decks that
run Slime today (Prevent Damage holds no Exploration), but wrong.

## The fix (the Indrik Stomphowler shape, already built on wip/greenstompy-analysis)

Green Stompy's Indrik (`etb_destroy_artifact_enchantment`) is implemented the right way:
- one cast variant per legal target, pinned `DA<n>` and tagged `#DA` in both plan signatures
  (an Oblivion-Ring-style post-pass), including a target cast earlier in the same plan;
- the provider only ORDERS the targets (`CastTriggerTargetOrder`), never prunes;
- the unpinned leaf / depth-0 runner uses the provider's first target (the permitted greedy);
- the destroy goes through `DestroyRemoveTogether` / `DestroyFireTogether`.

Port Slime and Shriekmaw onto that route once the Green Stompy integration lands, then validate:
unit tests for the variant fan-out and the leave hook; held-out A/B on Prevent Damage (and any
other deck running either card); every slower game recovers at d8 b0; accept smoke/regression GT.
