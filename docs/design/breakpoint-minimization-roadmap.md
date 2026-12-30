# Breakpoint minimisation: put into the plan everything the plan could already know

**Status: DEFERRED (USER 2026-12-26), to be done LAST, after the multi-land plan work.** This doc is
self-contained. It extends `breakpoints-should-key-on-hand-entry.md`, the adopted rule that a breakpoint opens
exactly when options change: a card entering hand, or a newly activatable ability.

## The USER's direction (verbatim, 2026-12-26)

> "I would also be curious as to whether we need the ability breakpoints after landing or if we should add all of
> that to the plan at the start. This item can wait until last, but really the only 100% required breakpoints are
> for cards going into hand, particularly those that are unknown. For now we can keep it limited to cards going into
> hand and abilities and then consider whether we want to integrate the ability option. If removing the breakpoints
> is a big help we could even consider then allowing access to tutored cards or the like. I'm not sure this is a
> good idea or needs to be done, but it is an option if there is headroom to be gained. Essentially the only
> breakpoints we can't really avoid are those requiring clairvoyance (potentially ignorable in clairvoyant
> goldfishing) or started by opponent action in 1v1. That said, it might not be worth doing this level of
> breakpoint pruning, because the complexity of putting together plans can be higher."

The same day, on extra land drops: *"Yeah, I can't see a great reason for the additional breakpoints on additional
lands. We could potentially even allow additional lands when an exploration or fastbond is played in the line. But
yes, the question is whether doing it this way is an actual positive. I would initially expect that to be the case
since it avoids reconsidering cards."*

## Why a breakpoint costs anything

A breakpoint stops a plan mid-phase and re-solves the rest of the phase from the new state. Each one rebuilds a full
continuation list. On Grozoth (2026-12-26 profile, game 20 at d5 b20), continuation derivation and its canon front
are the largest items in the profile, and game 20 opens about 50,000 extra-drop breakpoints. A breakpoint over
information the plan already had ("reconsidering cards") is pure re-work. Breakpoints over genuinely new
information are what the search needs.

## Classes of breakpoint, from avoidable to unavoidable

| class | example | new information? | direction |
|---|---|---|---|
| A. extra land drop | Exploration / Azusa / Fastbond: a drop still open with a land in hand | no: the lands were in hand | **in progress**: multi-land plans (lands interleaved with casts; drops opened inside the line count) |
| B. newly activatable ability on a permanent the plan itself landed | a creature or artifact with an activated ability, cast earlier in the line | no: the plan put it there | **this doc, step 1**: fold the ability's activations into the plan enumeration at the start |
| C. KNOWN card entering hand | a tutor to hand (the named card is chosen by us), a bounce of our own permanent, a Karoo return | no, or chosen by us | **this doc, step 2 (optional)**: let the plan continue with the tutored / returned card, only if steps A-B show headroom |
| D. UNKNOWN card entering hand | a draw, an impulse look, a reveal-until | yes | **keep.** Removing it needs clairvoyance. In clairvoyant goldfishing it is "potentially ignorable"; any such mode must respect the known-library rule (blind only the unknown part). |
| E. opponent action (1v1) | a response, a block, a removal spell | yes | **keep.** |

## Order and conditions

1. **Finish class A** (multi-land plans) and measure whether it is a positive: quality, units and wall on Grozoth,
   Blood Sun, Maze's End and every deck with static extra land drops.
2. **Class B, only after A.** Count class-B breakpoints per deck with the section census (`MTG_BP_SECTION_CENSUS`,
   by arming site), then prototype folding those activations into the plan. Measure the same way.
3. **Class C, only if A and B show real headroom.** The USER is unsure it is a good idea. Present the counts and the
   expected saving before building anything.
4. **D and E stay.**

## Constraints any step must meet

- **Completeness at unlimited budget.** Every line findable through the breakpoint route must stay findable through
  the plan. That includes interleavings (land, cast, land; cast, activate, cast) and every per-object choice (fetch
  target, as-enters choice, ability target, X). Test: same win turn as the breakpoint route at `--depth 3` and
  `--depth 8` with `--budget-ms 0` on unit boards, plus a held-out paired A/B.
- **No greedy pick inside the search window.** The plan must branch over what it admits. Folds must be sound
  (identical objects, provably order-free steps).
- **"Do nothing more" stays an option** at every point the plan could stop.
- **Plan complexity is the real risk** (the USER's own caveat). A wider plan list can cost more than the breakpoints
  it removes. Each step is judged on measured units and wall, not on breakpoint counts alone. A step that does not
  pay is reverted and recorded here.
- Lever per step (EnvOn flag + heurarm slot). These are USER-directed, so default ON once validated, and the result is
  reported to the USER either way.

## Results so far (Grozoth G17, 2026-12-27; details in `analysis-Grozoth.md` G17)

- **Bounced-land exemption (`MTG_BP_BOUNCED_LAND`, class A/C border): did not pay, DEFAULT OFF pending the USER.**
  Sound at unlimited budget (the three games it slowed reach identical digests at d8 b0), but at d5 b20 Grozoth's
  100-game gate went 3 slower / 0 faster with units +0.9% (kc1 census +1.9%), and Blood Sun / Maze's End did not move
  (no play change; units -0.01% / -0.1%). It stands down only 1-4% of site-10 section notes on those three decks. The
  slowed game traced (g25): a Karoo bouncing a just-played Breeding Pool as the third drop; with the breakpoint the
  post-bounce re-solve judged the line correctly, without it the root's plan tail over-valued it.
- **Class B counts (step 2's precondition; `MTG_BP_PROBE`, 6 games/deck):** post_entry_act is ~0.05% of breakpoint
  firings on Grozoth, 0 on Blood Sun, ~10% (7.4K of 76K) on Maze's End. Firings are dominated by put_in_hand (class
  C/D) and deferred_cantrip (class D). So class B is worth prototyping, if at all, only for Maze's End.
