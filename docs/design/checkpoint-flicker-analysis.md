# Checkpoint — Flicker analyze-deck run (updated 2026-12-19, after items 25/28)

Ledger (full detail): `docs/design/analysis-Flicker.md`. Worktree `.claude/worktrees/flicker`, branch `flicker-analysis`
(LOCAL, not pushed), based on `28951079b`.

## Caps (USER 2026-12-18)
- 8 threads normal work, 12 only while landing (push-queue lease). The other container shares the 24-core / 47 GB host.
- EVERY engine run carries `MTG_RSS_CAP_GB` (12 for an 8-thread batch, 4 single game): an uncapped Channeler WIP batch
  OOM'd the box on 2026-12-18.

## Done (Stage 2 cards, all on the branch)
- int#1 Hinterland Harbor, Reflector Mage, Panharmonicon, Acidic Slime refresh (`2236d526b`..`5bee396ed`).
- int#2 shared end-step blink: Teleportation Circle, Soulherder, Thassa (`791a34186`).
- perf pass 1: blink axis searched once per crossing (`3c9f82902`), ~4x/5.8x cheaper.
- int#3 Venser (`23a5fa75e`, `d4a9e44cc`): +2 / -1 human-only no-op / -8 emblem.
- int#4 Aether Channeler (`99c305ea9`, `755dc816e`, `3f1f58938`, `f3eb6087d`). USER ruling 2026-12-18, verbatim: "we should
  only be testing the draw and bird options and, in addition, might even be able to prune those more as needed. For
  example, the Bird is only useful when it helps us hit certain damage breakpoints. In particular when it helps speed up
  the visible clock." -> search offers Draw+Bird only (`MTG_UNPRUNE=channelerbounce` restores bounce); Bird clock prune
  NOT built (off unless USER adopts).
- items 26/27 no-greedy fixes (`4edc82da6`, ledger `0dfe2d8f9`): census 0, 0 diverges d3/d5, play identical.
- item 25 continuation tuple pin now searched (`8712e0c5e`, ledger `8212174ec`).
- item 28 Venser -8 not offered to goldfish search (`4f5dfcc07`, ledger `0c80b619e`). USER 2026-12-19, verbatim: "I feel
  like the Venser Emblem is not even something we should create in goldfishing?" / "It isn't particularly helpful except
  perhaps to exile all opponent permanents and lock them out, (with our current lockout mechanism) but I figure we might
  win before that happens anyway ?" / "Naturally in 1v1 the emblem can be great if the game lasts that long, ... But
  goldfishing is quite different as the ability lands late and doesn't realistically speed up the win." Goldfish-only;
  `MTG_UNPRUNE=venseremblem`; a 1v1 mode must lift it. 0/260 played games ever had an emblem or free turn.

## Current numbers (40 games seed 9001, 8 threads)
- d3 b20 avg 6.25, 22.2M units; d5 b40 avg 6.175, 45.9M units (binary build/scratch/flicker/fix28/mtg.fix28).
  Earlier wall estimate ~61 s/game at d5. Suite gate (3x Hinata) ~14.5 s/game -> deck is
  ~4x over: PERFORMANCE IS THE FIRST GOAL before Stage 4 suite entry.

## Done 2026-12-19 (perf2 slice, handoff `logs/flicker/perf2-handoff.md`)
- item 18 Venser +2 same-main target (`ef39d11e7`), item 17 Venser +2 timing rule (`84d97b190`): play-neutral on the 40-game
  sets except gi 18 (same win turn); d3 b20 21.66M units, d5 b40 44.38M.

## Running (2026-12-19 ~07:45 UTC)
- Done since last update: item 18 `ef39d11e7`; item 17 timing rule `84d97b190` (USER rule, default ON; deferral route,
  not a restricted main 2); item 17 spot-check `12f153178`: controls 100/100 identical, Flicker spot gi 47 (seed 5148)
  wt 6 -> 7 -- OWED ROOT CAUSE (40-game A/B rule vs both-mains had no win-turn differences). Scryfall snapshot `9a30e5814`.
- Agent (fresh, from `logs/flicker/perf2-handoff.md`) doing, in order: (1) gi 47 root cause -- rule vs
  `MTG_UNPRUNE=vensertiming`, d3 b0 / d8 b0, log diff, amended rule + numbers for the USER (never turn the USER rule
  off); (2) item 29 Channeler bounce (USER ruling: only Thragtusk-like LTB payoff, only if recastable immediately,
  attack -> bounce -> replay; Flicker's provider is shared, gate to Channeler) + confirm item 17's combat comparison is
  provider-owned; (3) perf pass 2 (pooled ratio vs Hinata d5 b30, profile seed 5101 gi 80, item 17's unmetered combat
  sims). Handoff file if it stops: `logs/flicker/perf3-handoff.md`.
- Note: `12f153178` swept in that agent's staged fixture rename (content unchanged); harmless.

## Next, in order
1. (done) Items 25/28.
2. (done: 18, 17) gi 47 root cause, item 29, then perf pass 2 on the full deck (profile first): crossing cost, option-list string keys (~8%), blink choice ordering,
   Venser cast cost; include item 18 fix (cast a creature then Venser +2 it in the same main: re-plan breakpoint),
   default = fix per completeness rule. Bird clock prune only as a measured A/B for the USER.
3. `python3 scripts/audit_card_fields.py --update` clean run (was rate-limited).
4. Stage 3 coverage re-check; Stage 4 (analyze_deck.py, Flicker-owned provider, provider_audit, suite_gate --cost, all
   three tiers + GT accept if under the gate); Stage 5 (verify_deck, nonconv/fd, d0/3/5 sweep, leaf_tiebreak, claude-play
   sweep fan-out, viewer audit, discard buckets, fetch-hold review); Stage 6 report with 6a disclosure.
5. Other decks' play moved by Flicker fixes (ApplyBlink land/token fixes moved Melira Pod logs; item 25 will move Boars /
   Sea Creatures): GT accept at landing through the push queue (12 threads under the lease).
6. Session close: `python3 scripts/check_references_safe.py`.

## Open USER questions (surfaced, defaults taken)
1. (not a question; mine to do) Abiding Grace double search: sound fold, fix after Flicker, validate as a play change
   (Grace census 0, d3 b0 per-game equality, GT accept for Martyr Lifegain / Lifegain Heliod Combo).
2. (answered 2026-12-19) Bird clock prune: only if the perf profile shows a Channeler cost to cut. Ledger "Approved deferrals".
3. Deferrals: group A (1, 2, 7, 14, 20) APPROVED 2026-12-19. Awaiting: 3-6, 8-13, 15, 16, 19, 21-23. Item 23 is the one
   the search could reach; offer to measure its frequency.
4. Channeler bounce (item 29) and Venser timing (item 17): USER rulings, built / being built; no question.
