# Checkpoint — Flicker analyze-deck run (updated 2026-12-19 ~19:30 UTC, perf pass 4 done, perf pass 5 running)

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

## Done 2026-12-19 (perf3 slice, handoff `logs/flicker/perf3-handoff.md`)
- gi 47 root cause `a6ae46d5e`: budget re-pricing, NOT a lost line (rule and both-mains both T7 at d3 b20, both T6 at
  d3 b0 / d8 b0). No amendment; USER told.
- item 29 Channeler bounce `8338caebb` (+ spot `9b1b4bf36`: 7 decks x 100 games identical; 40-game d3/d5 play identical).
- perf change 1 `10db944fe` (exact: skip Venser +2 exile probe when keep-home costs no damage; ~6% CPU, play identical).
- gate baseline `825e61777`: Flicker d5 b20 = 9.75x Hinata d5 b30 (d3 b10 4.50x); gate 3x. ("~4x" earlier = ~4x OVER the
  gate.) Need ~3x cut. Bird prune: not built (no Channeler cost in profile, per USER ruling).

## Done 2026-12-19 (perf pass 3, handoff `logs/flicker/perf4-handoff.md`)
- `764a5d8b7` flicker target dedup (`blinkfungible`, `blinkorder`, Channeler draw twin at the last end-step blink) +
  USER tier prune (`flickertier`, ON) + free-turn lock carve-out (`MTG_FLICKER_LOCK_CARVE`, ON). Default-OFF selectors:
  `MTG_FLICKER_SLIME_LOWTIER`, `MTG_FLICKER_FRESH_WATCHER_LOW`.
- `1aa3cc271` spot: 7 other decks identical; Flicker 6.44 -> 6.42. `1204d78fa` gate: d5 b20 9.75x -> 9.11x, d3 b10 4.50x -> 4.13x.
- 40 games: base 6.2500 / 6.1750 (d3 b20 / d5 b40); shipped 6.2250 / 6.2000 (units -18.1% / -13.8%); folds alone lossless
  at d8 b0; prune loses gi 4, 8 at d8 b0 (gi 22 / spot gi 98 too, recovered by fresh-watcher amendment).
- USER decisions surfaced (see Open questions 5-8).

## Done 2026-12-19 (perf pass 4, handoff `logs/flicker/perf5-handoff.md`)
- `ef208c5f3` `MTG_FLICKER_WATCHER_FIRST` (default OFF): arm G = fresh-watcher + watcher-first: d3 b20 6.1750, d5 b40
  6.1500 (best arm; base 6.2500/6.1750, shipped C 6.2250/6.2000); recovers gi 4 at d8 b0. gi 8 still T7 (Mage question).
- `39d8a1a1f` exact cut: blink option-list keys built lazily (8 decks identical; ~1-2% wall).
- `818699a7f` gate 8.14x / 3.90x (play/units identical to perf 3; the drop is box load). Real-game search ~ Hinata;
  bottom trials ~74% of units. Free-turn certificate + Venser wall fold not built (no sound cheap bound / 0 of 273 turns).
- Finding: ladder start gate fooled by cache-answered warm-up passes (`docs/design/ladder-gate-cache-pricing.md`),
  ~26% of Flicker units, ~2% Hinata.
- Stage 3 coverage re-check (me, 19:00 UTC): 23/23 full, 0 missing. `audit_card_fields.py` offline: 1068 checked,
  0 mismatches, 0 unfetched (snapshot `9a30e5814` covers the deck; `--update` not needed).

## Running (2026-12-19 ~19:30 UTC)
- Agent perf pass 5: ladder gate cache pricing as a default-OFF selector, measured (Flicker d3/d5, gate both arms,
  7-deck spot + Hinata held-out), data for the USER. Then sound bottom-trial search cuts if room. Handoff:
  `logs/flicker/perf6-handoff.md`.

## Earlier running note (perf pass 4, now done)
- Agent perf pass 4 (fresh, from perf4-handoff): (1) gi 4 amendment "Soulherder blinks the other Soulherder first" as
  default-OFF selector + measure; (2) sound cuts: free-turn certificate, Venser +2 wall fold, re-profile heavy d5 b20
  games; (3) gate re-measure + 7-deck spot. Handoff if it stops: `logs/flicker/perf5-handoff.md`.

## Earlier running note (perf pass 3, now done)
- Agent (fresh, from perf3-handoff) on perf pass 3: cuts toward the 3x gate (T2-T4 main-1 decisions 9K-24K candidates;
  memoise keep-home probe across targets) + the USER flicker rulings below. Handoff if it stops: `logs/flicker/perf4-handoff.md`.
- USER rulings sent to it 2026-12-19 (VERBATIM; it copies them into the ledger):
  1. "We should also deduplicate flicker targets as much as possible. For example Wall of Blossoms and Wall of Omens are the
     same. In theory if done after the attack phase flickering Aether Channeler to draw is the same kind of thing. Also, we
     don't care about the flicker order unless the timing within the turn is different."
  2. "Of course if you have multiple flickers that is where multiple even of the same type are relevant, since you can pick
     one and then the other. Otherwise they don't need to be considered. But as mentioned the order doesn't matter."
     -> canonical form = multiset count per equivalence class within a timing window; identity folds, default ON, unprune key.
  3. "Also, we should prune less desirable options like Reflector Mage or Birds as flicker targets except when there is no
     other target and we want to enable something like Soulherder. Even worse of a target would be Soulherder itself."
     -> provider tiers (normal / low-value only if no normal target and a payoff like Soulherder / Soulherder last resort);
     lossy, so measured as a play change with slower games checked at d8 b0; numbers to the USER.
  4. "Acidic Slime is more arguable. In a real game it is great, but it might be too weak here." -> NOT pruned; measure
     frequency + A/B, USER decides the tier.
  5. "Yes exactly. If the slime can get the extra turn that might be an actual use case for flickering Reflector Mage to
     remove any tokens from the opponent."
  6. "And similarily that would be an exception to the bounce from Aether Channeler. However, I don't think we should
     enable this often."
     -> 5+6: removal ETB / Channeler bounce of an opposing creature (or Slime on a land) admitted ONLY when it completes the
     free-turn lock condition at the next check (other half already met or met by the same plan; no token arriving first).
     Measure how often it fires and whether the lockout speeds the win (0/260 games reached a free turn earlier).

## Housekeeping 2026-12-19
- Disk: Windows drive was full (645 MB). Pruned 86 STALE worktrees (worktree_audit + safe_worktree_remove batch; refs check
  OK), orphan build/wt trees, old build/scratch+runs (>=14 d, kept scratch/ref_promote: 18 roundtrip refs not in git),
  /tmp perf data, keeptables unused >7 d. Now C: 65 GB free, docker 502 GB used. Saved WIP of /tmp merfolk-c2 /
  merfolk-integration (KEEP, superseded) in build/scratch/cleanup-20261219/. USER told: docker VHDX needs compacting from
  Windows to return space.

## Next, in order
1. (done) Items 25/28.
2. (done: 18, 17, gi 47, 29, perf change 1) perf pass 3 toward the 3x gate + flicker-target rulings; was: perf pass 2 on the full deck (profile first): crossing cost, option-list string keys (~8%), blink choice ordering,
   Venser cast cost; include item 18 fix (cast a creature then Venser +2 it in the same main: re-plan breakpoint),
   default = fix per completeness rule. Bird clock prune only as a measured A/B for the USER.
3. (done 12-19) card-field audit clean; Stage 3 coverage re-check clean.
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
5. Tier prune (USER ruling, ON) is lossy at d8 b0: gi 4, 8. Adopt `MTG_FLICKER_FRESH_WATCHER_LOW` (Soulherder with no
   counters = low-value tier, not last resort)? Recovers gi 22 / 98 at no cost. Default: off (USER's words stand).
6. gi 8: Reflector Mage (no Soulherder) bouncing opponent tokens via Teleportation Circle sets up the lock; narrow
   carve-out can't see it. Accept the loss or widen? Default: narrow ("I don't think we should enable this often").
7. Acidic Slime: data says keep it normal tier (low tier costs 2-3 turns / 40 games, 5-7 lock turns). Default: normal.
8. Keep the lock carve-out (without it -2 turns per depth; the paying part is Channeler bouncing the last creature).
   Default: ON.
9. Adopt arm G (`MTG_FLICKER_FRESH_WATCHER_LOW` + `MTG_FLICKER_WATCHER_FIRST`) as the Soulherder rule? Best arm both
   depths. Default: off (USER's "Soulherder itself is worst" stands).
10. (WITHDRAWN 12-19) "search cuts can't close the gate because bottom trials dominate". USER: "Search cuts cut the
    cost of mulligan trials so I reject that premise." Trials are full games under the same search; the gate target is
    a ~2.7x per-playthrough search cut (8.14x -> 3x) measured over trials + real game. Perf pass 5 redirected to it.
11. Ladder gate cache pricing (fleet-wide budgeted play change): being measured by perf pass 5; decision after data.

## USER rulings 2026-12-19 evening (VERBATIM; relayed to perf pass 5 agent)
- "It seems like we need to start with Venser first. I don't quite get why he is so insanely expensive as a 1-of."
  -> perf pass 5 pivots to a Venser cost decomposition (after its cache-pricing batch).
- "1. What is wrong with flickering Birds as long as we generate the mana when doing so. (like bouncelands) But yes, a
  Soulherder with no counters is less crucial. Still better to flicker other things if you can, though. (because the
  Soulherder doesn't get new counters if you flicker it) 2. Sure, we can test (b). Also, we shouldn't hold back on
  flickering Reflector Mage if there are no other good targets. It is small value, but better than something with no
  value. 3. Okay, let's keep it normal for the time being."
  -> verify Venser +2 on Birds/land taps for mana first; tiers: normal > Reflector Mage (opposing creature present,
  no payoff needed) > Birds/Thassa (Soulherder payoff) > fresh Soulherder > Soulherder with counters; watcher-first
  ordering for multiple flickers; arm H measured; widened Mage lock carve-out (b) measured, default OFF; Slime stays
  normal (Q7 answered). Q5/Q6/Q9 superseded by these; Q8 (carve-out) unanswered, default ON.

## Perf pass 5 done / perf pass 6 running (2026-12-19 ~21:00 UTC)
- `3373bc299`, `ce020474f`: ladder gate cache pricing `MTG_LADDER_GATE_HIT_PRICE` (default OFF). Flicker 40 games:
  d3 b20 6.2250 -> 6.2500, units -27.9%; d5 b40 6.2000 -> 6.2250, units -46.0% (cpu -23%); slower gi 9, 19 recover at
  d8 b0; inert at d3 b0. Blocker: end-step blink ordinal limit overflow (seed 9007, 12 triggers). Fleet A/B + gate
  re-measure parked. Handoff `logs/flicker/perf6-handoff.md`.
- Running: Venser attribution batch `build/scratch/flicker/p5/vrun.sh` -> `p5/v1/DONE` (5 arms x d3/d5; working tree
  holds TEMPORARY `MTG_XV_*` levers, must not ship). Agent perf pass 6 owns it: Venser breakdown + cuts, then tier work
  (arm H, Mage tier, carve-out (b), Birds-mana check), then cache-pricing fixes + fleet A/B. Handoff: `perf7-handoff.md`.
- 22:30 UTC: Venser attribution batch `p5/v1` DONE. Perf pass 6 agent running an A/B batch `build/scratch/flicker/p6/ab1/`
  (binary `p6/mtg.p6b`, 560 games, DONE marker `p6/ab1/DONE`); no commits yet. 2-hourly session-only status cron armed.
  Open for USER: lock carve-out keep (default ON); deferrals 3-6, 8-13, 15, 16, 19, 21-23; cache pricing after fleet A/B.
- 00:40 UTC 12-20: perf 6 committed b11aec7c1 (Venser self fold exact ON; +2 target-tier completeness fix: creature tiers among creatures only; Reflector Mage admission ON; arm H ON; wide carve-out (b) OFF, changed no game; land no-value fold `MTG_VENSER_NOVALUE` OFF; end-step blink pin re-layout; MTG_XV_* removed; scenarios 833/833) + ledger 2dc90626b. Venser cost = the +2 (N+1 plans per +2-ending plan), 87% of units in trials at d5; removing Venser ~1.7x, so gate needs overrun control too (11% of decisions hold 54% of units at ~4.5x budget). Running: gate re-measure + fleet A/B cache pricing, `build/scratch/flicker/p6/fleet/` (DONE + rc), started 00:05 UTC. Open for USER: novalue fold, carve-out (b), arm H confirm, lock carve-out keep, deferrals, cache pricing after fleet.
- USER rulings 2026-12-20 (verbatim): "1. Yes, we should drop anything pointless to flicker. Lands, birds without Soulherder. We should also remove dominated cases. 2. If it changes nothing then we might want to leave it off. Essentially take the cheaper option in that case. 3. Sure, that's fine as long as it helps quality and isn't too costly." -> novalue fold ON and generalised to all flicker sources + dominated folds; wide carve-out (b) OFF/deleted; arm H ON pending cost report. Relayed to perf 6 agent (edits now, build after fleet DONE).
- USER ruling 2026-12-20 (verbatim): "Essentially my take for flickering is that we should usually have 1 option and sometimes have 2 options. We should almost never have more than that." -> per-flicker target menu cap (idle excluded), provider ranking, 2nd only for a different value kind; histogram first, then A/B (ships ON, root-cause any slower game). Relayed to perf 6 agent. USER clarification (verbatim): "Because we can remove duplicate or dominated options." -> 1-2 is the expected RESULT of dedup + dominance folds, not a hard cap; >2 residuals listed with reasons.
- USER ruling 2026-12-20 (verbatim): "Note that Aether Channeler flicker choosing draw should also be prioritized under the walls. This is because walls have no ability to attack, so they are easier to flicker at any time." -> Channeler-draw ranks below an available wall (single flicker: wall only; multiple: walls first). Relayed to perf 6 agent. USER follow-up (verbatim): "So that would be a dominated option as well." -> treat as a sound dominance fold, default ON.
- Perf 6 handed off at ~222K: WIP 48444e5f8 (UNBUILT: novalue fold ON + inert noncreatures, token fold ON, carve-out (b) deleted, target-count stats). Azorius Chancery kept (real ETB). Panharmonicon: Channeler draw+draw dominated, draw+bird / bird+bird not. Arm H cost small (units +2.7% d3 / +0.2% d5). Venser +2 offered 6.9 targets/enumeration (54% lands). Fleet partial: Boars, Melira Pod, Hinata identical; Keep Mana, Prevent Damage +0.02 with pricing ON. Perf 7 agent launched from logs/flicker/perf7-handoff.md; builds held until fleet DONE.
- USER (verbatim, 2026-12-20): "So essentially our goal here is to make these decisions close to as easy for the search as they are for the human. I can tell you I do not have to spend a lot of time to figure out what I should flicker and these dominance arguments are a big part of that."
- USER (verbatim, 2026-12-20): "Why do we want Azorius Chancery to bounce a land? That is a drawback in this deck." -> Chancery dropped as a no-value/dominated flicker target (perf 6 had kept it). Relayed to perf 7 agent.
- 01:00 UTC 12-20: fleet A/B DONE (e7b722347): cache pricing stays OFF pending root cause of slower games (Flicker gi 58 both depths, Keep Mana gi 33/61, Prevent Damage gi 38/94) and cost rises (Eldrazi Displacer +47% units, Blood Sun +7%); overflow 0 incl. seed 9007 gi 6; fd-diverge 0. Gate in that run: Flicker d5 b20 14.5x Hinata (off) / 10.1x (on) vs 8.14x in perf 4 -- to investigate. Perf 7 agent: build + scenarios + histograms of 91349cb58 (Chancery drop, Channeler-draw fold, low-value fold), then perf8 handoff for the A/B.
- Perf 7 (12-20) handed off at ~275K: commits 91349cb58 (folds), 87f1339f0 (fixtures, scenarios 836/836), 2a4dc1e76
  (land no-value fold was mostly dead: def-less tokens / sideboard read as landfall watchers -- fixed). New sound folds,
  DEFAULT ON: Chancery no-value (USER), MTG_FLICKER_CHANNELER_DRAW_FOLD (every ordinal + Venser + Panharmonicon all-draw +
  instance order), MTG_FLICKER_LOWVALUE_FOLD (value-empty class, Mage-with-target dominance, paying-token dominance).
  Targets per decision (d3 b20, 40 games): end step mean 2.37 -> 1.72 (<=2: 52% -> 80%); Venser +2 6.89 -> 2.80.
  NEXT: the 40-game A/B (`p7/mk7.py` + `brun.sh`, DONE `p7/ab/DONE`), d8 b0 on slower games. Handoff
  `logs/flicker/perf8-handoff.md` (on disk, logs/ is gitignored).
- 02:40 UTC 12-20: perf 7 handed off (folds 91349cb58, fixtures 87f1339f0, land-fold fix 2a4dc1e76: def-less tokens/sideboard had read as landfall watchers). Histogram d3 b20: end-step 2.37 -> 1.72 targets (<=2: 52% -> 80%), Venser +2 6.89 -> 2.80 (0% -> 35%), units -6.7%, avg unchanged 6.15. Perf 8 agent launched from logs/flicker/perf8-handoff.md: Venser wall-twin + Spara's HQ folds, Channeler Bird breakpoint prune (USER "only bother if there is a cost to cut" -> residual {Slime, Channeler-Bird, wall} ~1.6M decisions is that cost), 40-game A/B, then cache-pricing slower games + gate 14.5x question.
- 03:00 UTC 12-20: perf 8 agent. Built + committed `20340143f` (Venser wall-twin fold, Spara's HQ cycling land, Channeler
  Bird clock restriction; scenarios 837/837) and ledger `8ecd7614b`. After-histogram d3 b20 (`build/scratch/flicker/p8/
  hafter`): end step mean 1.43 (<=2: 90.3%), Venser +2 1.98 (<=2: 82.3%), avg 6.20 (perf 7 C 6.15), units 16.51M.
  RUNNING: pooled A/B `build/scratch/flicker/p8/ab` (10 arms x d3 b20 / d5 b40, 40 games), DONE marker `p8/ab/DONE`.
  Next: table (`python3 ../p6/vtab.py`), d8 b0 on slower games, then cache-pricing slower games (Eldrazi gi 50 +401K
  units and Blood Sun gi 57 +2.59M units carry almost all of those decks' rises) and the gate ratio (load: Hinata same
  digest + units, ms/game 7.59 s -> 4.33 s; Flicker units -2.3%).
- ~07:30 UTC 12-20: perf 8 done. Commits 20340143f (Venser wall twin, Spara's HQ, Bird clock), 65b9fa5ee (Bird fix:
  count the blink's own Soulherder counter; Venser +2 Channeler drop; Flicker heurarm flags honour MTG_X=0 outside
  --batch), ledger sections "Perf pass 7" / "Perf pass 8" + A/B tables. Final C2 vs perf 7 C: no game moved, units -1.7%
  d3 / -7.1% d5 (vs all perf 7+8 folds OFF: -8.3% / -24.0%). Targets per decision d3 b20: end step 1.47 (<=2 90.0%),
  Venser 1.93 (86.5%). Cache pricing: the 6 slower games all recover at d8 b0 (priced gate refuses the 2-5x overrun
  pass that found the faster line -- a USER trade); Eldrazi +47% = one decision where the FIT walk is fooled by
  cache-answered probe records (defect, fix to propose); Blood Sun open; gate 14.5x vs 8.14x is load (Hinata same
  units, ms/game 7.59 -> 4.33 s). Handoff `logs/flicker/perf9-handoff.md`.
- 06:50 UTC 12-20: perf 8 DONE (HEAD d1bd3be90, 839/839 scenarios): Venser wall-twin + Spara's HQ + Bird clock (fixed: count this blink's Soulherder counter; gi 14/34/37 recover) all ON; d3 b20 6.15 / d5 b40 6.125, units -8.3% / -24.0% vs all perf 7+8 folds off; menus end-step 1.47 (90% <=2), Venser 1.93 (86.5% <=2). Cache-pricing slower games all recover at d8 b0 (priced gate refuses the overrun pass that found the line); Eldrazi +47% = FIT-walk defect; gate 14.5x ms = load (7.7x units). Perf 9 agent launched from logs/flicker/perf9-handoff.md: Slime sound fold, FIT fix + Blood Sun cause + fleet re-run (pricing stays OFF), gate census + sound cuts (~2.6x still needed).
- 07:10 UTC 12-20: perf 9 agent RUNNING (from logs/flicker/perf9-handoff.md; next handoff perf10-handoff.md): Slime no-target fold, cache-pricing FIT fix + Blood Sun cause + fleet re-run (pricing stays OFF), gate census + sound cuts (units ratio ~7.7x, need ~2.6x). Gave USER full details of: cache pricing (rec: keep OFF until re-run; fails net<=0 bar: Flicker/KM/PD lose games, all recover at d8 b0; Eldrazi FIT bug), lock carve-out Q8 (rec keep: off = gi 6/36 +1 turn, locks 26->24, ~2% units), deferrals 3-6, 8-13, 15, 16, 19, 21-23 (rec accept all; 13 = viewer per-trigger target timing, fix if USER wants strict; 23a = measure frequency in Flicker first). Awaiting USER answers.
- 07:45 UTC 12-20: USER answered (verbatim): "1. For the cache fix I agree that we should leave it off for now. My take is that, if it is a good idea in general, we should probably look at keeping it quality neutral by increasing the budget multiplier or whatever we need to do. Giving up a significant percentage of turns to make things faster is not worth it in isolation. 2. I suppose this is okay. The only weird part is the knowledge of the opponents hand, but I guess we are clairvoyant anyway... 3B. These are potentially deferrable, but I'm not totally sold on it unless we are very careful to make sure that we know immediately when these situations are encountered. (there is no way we can just keep running without addressing the problem) If not, I would rather implement them."
  -> cache pricing stays OFF; any future version must be quality-neutral (bigger priced-gate multiplier etc.), relayed
  to perf 9. Lock carve-out kept. Group B (4, 5, 6): implement, or hard-stop detection (never warn-and-continue);
  dedicated Panharmonicon agent launched in its own worktree (2 threads; perf 9 capped to 6 while it runs). Groups C-E
  (3, 8-13, 15, 16, 19, 21-23) still awaiting USER.

- ~08:20 UTC 12-20: perf 9 agent. Committed `6fedd1eb5`: MTG_FLICKER_SLIME_FOLD (sound, ON: a no-target Acidic Slime
  takes Birds' low tier, is dropped with no exile payoff, and at the last ordinal beside a never-worse counter target;
  fixture flicker_p9_slime_notarget_birds_dominate; scenarios 840/840) and the FIT-walk fix behind
  MTG_LADDER_GATE_HIT_PRICE (probe records priced at stored cost + stored leaves; Eldrazi gi 50 T2 now refuses F2 and
  runs F1: 450,093 -> 28,671 units). NOTE a stale-object trap hit here: TurnSolver.cpp edited while it compiled -> ninja
  kept the old object (mtime); `touch` + rebuild fixed it (binary p9b). Blood Sun gi 57 ROOT CAUSE found: the priced
  gate refuses a pass (often one the game line cache would answer for ~10 units), the hybrid then has NO line, and
  AIEngine's no-line FALLBACK (SolveWithLookahead on a fresh budget) costs 269-450K units. RUNNING: pooled batch
  `build/scratch/flicker/p9/b1` (Slime A/B d3 b20 / d5 b40 + cache-pricing fleet off/on + inert d3 b0 + census), DONE
  marker `build/scratch/flicker/p9/b1/DONE`. Next: tables (`build/scratch/flicker/p9/gate_census.py` for the gate
  breakdown), d8 b0 on slower games, gate cuts.
- 08:30 UTC 12-20: USER (verbatim): "3C: 8. It should be searched and then pruned as we have been working on. Otherwise these look good. 3D. I feel like we might be better off just fixing up some of these. I don't want too many deferrals that are like: "this was done wrong, but don't need to worry about it until later:." -> C accepted except 8 (perf 9: tier order replaces MV order, window + playout);
  D to be FIXED: 21+22 -> Panharmonicon agent (worktree flicker-panh), 12/13/19 -> follow-up rules agent after it. E open.
- 08:40 UTC 12-20: USER (verbatim): "Same for group E. The more we can fix up now, the less trouble this will cause us later." -> 23a + 23b to be FIXED. QUEUE once the Panharmonicon agent (flicker-panh)
  finishes: (1) rules agent for 12, 13, 19 on top of flicker-panh; (2) search agent for 23a, 23b (TurnSolver
  AppendSubdecisionAxes; coordinate with perf 9 edits -- base it on flicker-analysis after perf 9's latest commit).
  Total threads stay at 8. All deferrals now ruled; none awaiting the USER.
- 08:50 UTC 12-20: USER (verbatim): "Deferrals of clearly goldfish-inert effects are one thing, but ignoring how the rules are meant to function is pretty much guaranteed to bite us sooner or later." -> rule added to .claude/skills/analyze-deck.md (daaffba8b). Re-read of the accepted group C under it: items 10 and 15 fix the END-step trigger order (CR 603.3b lets the controller order them) and the viewer does not offer a human that order (15 says so explicitly). The search side is fine (per-ordinal ranks / weak dominance). Added to the rules agent's queue: let a human order the end-step triggers (10, 15) along with 12, 13 and 19.

- 09:35 UTC 12-20: Panharmonicon agent handed off at ~338K (flicker-panh f9cbe490c items 4-6, 3559bdc6b items 21/22; item 4 = hard stop on unreviewed enter-trigger cards beside a doubler, at setup + runtime + coverage; item 5 implemented for Channeler/Brinelin, hard stop for other own-ETB copies; item 6 hard stop; 21/22 implemented incl. Brinelin). Flicker 40 games: same win turns, avg 6.15; gi 16 +21 units unexplained. Validation agent launched from flicker-panh/logs/flicker/panh-handoff.md (base before/after, scenarios, unit tests, review of the item-22 state-id design and the item-5 residual stop). Next handoff panh2-handoff.md.

- ~12:20 UTC 12-20: perf 9 agent. Batch 2 DONE (`build/scratch/flicker/p9/b2`, p9c, 6 threads, 3 h): Slime fold A/B
  0 slower / 0 faster, units -1.0% (d5 b40) / -2.2% (d3 b20); cache-pricing arms on / nw / nwm2 / nwm4 -- NONE quality
  neutral (Flicker gi 33 + 58 slower in all, even at M 4; the mult arm is more PERMISSIVE than off where the priced
  ratio is smaller, so it costs more than off on 6 of 11 rows); nw alone fixes the Blood Sun fallback cost (+6.7% ->
  -1.7%). Gate census: Flicker real game 74,587 units/game = 1.11x Hinata; 85% of units are mulligan BOTTOM TRIALS (no
  keep table; 27/60 games mulligan, ~12.8 trial games each). Units ratio d5 b20 7.31x, d3 b10 3.35x. WARNING: b2's
  `[endstep-blink] searched-frame=216` (must be 0; prior runs 0), source unknown (only Flicker has blinkers) -- batch 3
  runs with MTG_ENDSTEP_BLINK_STATS=2 to print seeds. Committed `7af0627ae` (nowin / mult arms), `e052a8722` (USER item 8
  TIER ORDER default ON + refuse-only arm). RUNNING: batch 3 `build/scratch/flicker/p9/b3` (binary p9d; tier-order A/B
  C vs notier at d5 b40 / d3 b20 / held-out d5 b20 seeds 2002; refuse-only M 2/4/8 on Flicker gates + 5 fleet decks;
  Flicker gi 33 d8 b0), DONE marker `build/scratch/flicker/p9/b3/DONE`. Ledger "Perf pass 9" written (tier A/B pending).
- 12:55 UTC 12-20: Panharmonicon validation DONE (flicker-panh f9cbe490c, 3559bdc6b, ed46fc509, f8c55ee36): Flicker 40 games byte-identical game logs vs base (gi 16 +21 units = item 21 stack-time choice); Sea Creatures smoke rows identical; scenarios 840/840; unit 12/12 + Sea 19/19. Item 22 review found the pending-ETB queue was a shared thread-local (phantom triggers from discarded branches) -> moved into GameState::pending_etb_bounces. Item 5 residual = hard stop + re-entry watch. Cherry-picked onto flicker-analysis as 539f10dae, e4df2c2ba, 5723ebecd, 96014387a (ledger conflict resolved). Rules agent launched in the flicker-panh worktree on new branch flicker-rules (items 12a/b/c, 13, 10/15 human trigger order, 19); handoff logs/flicker/rules-handoff.md. Then: search agent 23a/23b.
- ~13:30 UTC 12-20: perf 9 agent HANDED OFF at ~250K -> `logs/flicker/perf10-handoff.md`. Batch 3 still RUNNING
  (PID 2466818, DONE marker `build/scratch/flicker/p9/b3/DONE`). Early b3 results: **tier order (USER item 8) is WORSE
  at d5 b40** (6.2750 vs 6.1250, 7 slower / 1 faster, units +19.5%): root cause + amended order owed (hypothesis: Slime's
  opponent-land destroy = lock progress lost from the playout front); Flicker gi 33 d8 b0 = 7 (recovers); refuse-only
  pricing arms in progress. b2's searched-frame=216 still unexplained (b3 has STATS=2: 0 so far).
- 13:20 UTC 12-20: perf 9 handed off at ~283K (logs/flicker/perf10-handoff.md). Slime fold ON (units -1%/-2%, no game moved); FIT-walk fix (Eldrazi gi 50 450K -> 29K units); Blood Sun cause = priced gate refuses a cache-cheap pass -> no-line fallback; pricing fleet b2: no arm quality-neutral (refuse-only arm pending in b3). Tier order (item 8) WORSE at d5 b40: 6.2750 vs 6.1250, units +19.5%, 7 slower / 1 faster -> root cause + amended order owed (USER rule stays ON). b2 printed searched-frame=216 (must be 0) -> no-greedy violation candidate, hunt first. Gate: 7.31x units (85% mulligan bottom trials; real games 1.11x Hinata); perf 9 called it un-cuttable, but USER already rejected that premise -> perf 10 told to cut TRIAL cost soundly (dedup bottoms, bound trials by incumbent, cross-trial sharing), never policy. Perf 10 agent launched (waits for b3 DONE; handoff perf11-handoff.md).
- 12-20 (perf 10, handed off at ~245K -> logs/flicker/perf11-handoff.md): tier order ROOT CAUSE = the within-tier sub-order
  demoted a lock-progress Acidic Slime (seed 9024 gi23) and Aether Channeler's Bird (seed 9035 gi34) below the draw walls in
  the playout front; amended arm `MTG_FLICKER_TIER_MV` (tiers + mana value) recovers every shape (1 game slower in 200 vs the
  MV order; USER decision pending, committed order stays ON). searched-frame source = Flicker seed 9007 gi6 with the priced
  gate ON, bottom trial T8 (fix pending: STATS=3 backtrace built next). Refuse-only pricing: r8 fleet-neutral, loses Flicker
  gate gi 23. Gate: trial-level sound cuts exhausted (level-sync 0.2%); per-decision cost is the remaining lever. Commits
  fbd72b5e2, 0fa251ff1, c3b48cbe2. Batch 4 (b4/DONE) was finishing its d3 b0 jobs at the handoff.
- 17:30 UTC 12-20: perf 10 handed off at ~309K (perf11-handoff.md). Tier order root cause: beyond the horizon the playout takes opts[0]; perf 9's within-tier sub-order put draw walls ahead of lock-progress Slime (gi 23) and Channeler Bird (gi 34). Amendment `mv` (tiers, then MV within tier; MTG_FLICKER_TIER_MV, OFF) = old MV order on 3 of 4 shapes, 1 game slower at d3 b20 (seed 9005 gi 4, d8 b0 owed); `lock` loses held-out gi 13. ASKED USER: adopt mv? Pricing refuse-only: r8 keeps every fleet turn but loses Flicker gate gi 23 (seed 2025) by a turn -> not neutral, stays OFF. searched-frame: all 150 hits = seed 9007 gi 6 d5 b40 with pricing ON inside a bottom trial; fix owed. Gate: trial-level cuts exhausted (dedupe on, incumbent stop at floor, no cross-trial identity); per-decision cuts remain. Perf 11 launched (handoff perf12-handoff.md).
- 18:20 UTC 12-20: rules agent DONE on flicker-rules (84d7d548a, b194bdf93, 39dd17c2e): 12a blink/bounce = new object (Aura -> gy, Equipment unattached, soulbond/coin mark cleared; blinking an Aura CARD = hard stop at setup/runtime/coverage), 12b Lens imprint via general exile helper, 12c END step in game log (digest-neutral), 13 + 10/15 human end-step targets up front + trigger order, 19 Athreos on every exile path. Flicker + Gods + AA + Extra Turns + Eldrazi Displacer identical units/turns; mtg-test 4952/4952; scenarios 841/841. NOT YET cherry-picked onto flicker-analysis (perf 11 has uncommitted src edits): do it when its tree is clean. Search agent launched in flicker-panh on branch flicker-search (on top of flicker-rules): 23a, 23b, stale Athreos mark on battlefield->library, general human end-step trigger order, audit 'dig' attribution; handoff logs/flicker/search-handoff.md. OPEN USER question: adopt tier order `mv`.
- 19:30 UTC 12-20: perf 11 handed off at ~353K (perf12-handoff.md): searched-frame FIXED (fc5e208ea + f4818f53b: in-window end-step crossing fanned when an exhausted nested rollout solve returns no blink digit; fixture; repro 150 -> 0; default d5 b40 byte-identical). mv's slower game (seed 9005 gi 4) recovers at d8 b0 -> mv data complete, USER asked. Gate: no sound cut found (units = rollout work; overrun decisions hold 66% of trial units; branching clean: plans = subsets of castables, groups size 1; CPU flat, top fn 4.5%). Pricing NOT inert at b0 (seed 9006 gi 5 d3 b0 >3 h vs 328 s) -> defect. Rules commits cherry-picked (f5eacf085, 7ba09eb01, 03ab77c42; stale sequencer -> one at a time). Perf 12 launched: combined build + scenarios + identity, b6, pricing-at-b0 fix, current gate table (ms + units, real vs trial) for the USER's gate decision; handoff perf13-handoff.md. ASKED USER: mv adoption; how Flicker enters the suite given the trial-dominated gate.
- ~21:15 UTC 12-20: perf 12 DONE. Combined tree (perf 11 + rules f5eacf085/7ba09eb01/03ab77c42) built: scenarios 842/842; Flicker d5 b40 seed 9001 byte-identical (119f7189 / 32,979,557), d5 b20 + d3 b10 seed 2002 identical to b4/b6. b6 DONE: every arm shared with b4 byte-identical, searched-frame 0, 0 fd-diverge. Pricing at b0: the ">3 h" was a misread (b4 killed at 3 h batch wall; no game older than 17 min); off/on/nwm4/ro identical at d3 b0 (12 games); now inert BY CONSTRUCTION (gatehit::On() false when g_unbudgeted_play); budgeted priced arm unchanged; pricing stays OFF. GATE at HEAD (Hinata WITH profile, seeds 2002+3003 pooled): Flicker d5 b20 33,842 ms/g = 4.03x Hinata d5 b30 (8,396), units 5.97x; real-game units 1.22x, bottom trials 79.5% of Flicker units; d3 b10 1.85x ms. OPEN USER: mv adoption; how Flicker enters the suite (gate 4.03x, all excess = no-keep-table bottom trials).
- 21:15 UTC 12-20: perf 12 DONE (b472bdc28): combined build 842/842, d5 b40 byte-identical (119f71893cc3d39d / 32,979,557 units); pricing at b0 was a misread (b4 killed at 3 h batch time) -- inert, now also skipped when unbudgeted; GATE at HEAD (Hinata WITH profile as the suite runs it): Flicker d5 b20 33,842 vs Hinata 8,396 ms/game = 4.03x (units 5.97x; 79.5% bottom trials; real games 1.22x Hinata units), d3 b10 1.85x. Need ~25% ms. Perf 13 launched: per-node pure speedups (byte-identical digests + units), profile-driven; handoff perf14-handoff.md. Gate question to USER held until perf 13 + 23a are in.
- ~22:20 UTC 12-20: perf 13 RUNNING (uncommitted src: ExaltedAwareShouldAttack hoists its no-Exalted exit above the board scan; CollectActivationKeys + CollectActions mode tables static member pointers). Profile (perf, seed 2010 gi 8 d5 b20; callgrind seed 2052 gi 50) is FLAT: top self CollectActions 4.1%, BuildSimKeyBase 2.6% (6.5% Ir), alloc ~5%, GameState copy ~2%; nothing big. Chain build/scratch/flicker/p13/chain1.sh: scenarios (scen_r1.log) -> gate+identity batch g_r1 (binary p13/mtg.r1, base p13/mtg.base = p12b) -> callgrind cg_r1; CHAIN1_DONE marker.
- 23:45 UTC 12-20 (coordinator): search agent DONE on flicker-search; cherry-picked onto flicker-analysis as aa51a0d76, 3c76dc4ba, ab44718f4, ead57be0c, 309d13720, d0c90999d. 23a: tuple crosses every subdecision axis (Flicker 115,832 front-only plans -> 0; Cyclone/ExtraTurns/BloodSun/Boars also crossed); 23b: non-hand entries count + a real bug (Vial-put Channeler chose at next untap -> fixture T7 -> T6); Athreos mark cleared via library + on every entry; audit dig attribution fixed. No game moved on Flicker (d3 b20 +0.13% units, d5 b40 -0.1%) or 6 other decks (Cyclone +6.0% units). mtg-test 4954/4954, scenarios 842/842. Item 4 (generalise human end-step trigger order to ~15 trigger kinds; 4 decks have >=2 kinds; order never changes a result today) assessed LARGE -> per the USER's rules-not-deferred principle default = FIX; queued as a rules agent after perf 13 (surfaced to USER). Perf 13 told to re-baseline identity on the new HEAD.

- ~23:45 UTC 12-20: perf 13 speedups COMMITTED ecfaba1b1 (identity vs b472bdc28 on all 8 gate rows + scen 842/842; callgrind RunGame -1.27% Ir; wall A/B unresolvable, Hinata alone swung 2x). Coordinator cherry-picked 23a/23b on top; chain3 (p13/chain3.sh): Release at new HEAD -> scenarios scen_r2 -> gate batch g_r2; CHAIN3_DONE.
- ~00:20 UTC 12-21: perf 13 DONE. Profile flat (no symbol >4.1% self; Flicker-specific per-node work ~12% of a game, so per-node cannot reach 3x). Shipped ecfaba1b1 (exalted-hold early exit + static mode tables): identity on all 8 gate rows vs b472bdc28, scen 842/842, callgrind RunGame -1.27% Ir; wall unresolvable (Hinata swung 2x). Gate at d0c90999d (incl. 23a), scen 843/843: Flicker d5 b20 49,153 vs Hinata 9,300 ms = 5.29x (units 5.98x), d3 b10 2.04x; ms ratio 4.03/4.41/5.29x across three batches of the same games = contention, units stable. Flicker rides AntiLifegainProvider (fetch 'anti' signature, Morph/Boars precedent) -- surfaced.
- 01:00 UTC 12-21 (coordinator): perf 13 DONE (ecfaba1b1 speedups -1.3% instr, identity proven; 547ae3a66 ledger). Profile flat (top fn 4.1%); Flicker already more units/ms than Hinata; Flicker-only per-node work ~12% -> per-node can't reach 3x. GATE at HEAD d0c90999d (incl. 23a): units 5.98x (stable), ms 5.29x this batch (4.03 / 4.41 / 5.29 across batches for identical games: contention, ms unusable on this box). FOUND: Flicker routes to AntiLifegainProvider via fetchland 'anti' signature (misroute; analyze-deck 4a says it must own FlickerProvider). Stage 4a provider agent launched (step 1 play-neutral FlickerProvider : AntiLifegain; step 2 A/B vs DeckProvider base = USER decision; gate units both bases); handoff provider-handoff.md. Trigger-order agent (flicker-panh, flicker-trigorder) running. USER questions: mv adoption; gate route (held until provider A/B).
- 01:40 UTC 12-21 (coordinator): trigger-order agent DONE on flicker-trigorder (d4a880b4e engine + tests + viewer/claude-play docs, f6696cd85 ledger): human end-step prompt covers all 16 beginning-of-end-step trigger kinds (src/core/EndStepHuman.h), targets at stack time, one order prompt, intervening-if + returned-object re-checks; autonomous byte-identical on Flicker/CreatureBurn/RedElementals/Morph/Shadowborn (332 logs); mtg-test 4958/4958, scenarios 843/843, audits PASS, 168 refs 0 drift. CHERRY-PICK PENDING (provider agent has an uncommitted ledger edit; do it when it finishes, one commit at a time). Residual to FIX later (USER principle): autonomous Pyrohemia checks its intervening-if at its own sequence position, not at the start of the end step (CR 603.4); only Prevent Damage has Pyrohemia and no other end-step trigger -> no game affected.
- ~04:30 UTC 12-21: Stage 4a provider DONE (ledger "Stage 4a provider"). dd5447b8b FlickerProvider : AntiLifegainProvider (empty derivation, routed above `anti` on Soulherder / Channeler / Venser +2 / Teleportation Circle params; Certificate NotAssessed) -- byte-identical to perf 13's g_r2 on every gate row + d5 b40 (digest AND units), provider_audit identical for all 80 profiled decks, scenarios 843/843, census searched-frame 0, 0 fd-diverge. c4172b78e per-job arm MTG_FLICKER_AL_BASE (=0 -> FlickerDeckBaseProvider : DeckProvider). Flicker heuristics (perf 1-13) are DecisionProvider ROOT hooks keyed on card params: nothing moved. Step-2 A/B (380 games, 7 shapes): DeckProvider base -3 turns (noise: seed 2002 -8, 9001 +1, 3003 +4), 19 faster / 16 slower, units +0.6%; slower games at d8 b0: 8/10 recover, seed 9001 gi 1 (fetch: AL's untapped Temple Garden vs Generic's tapped Spara's HQ) and gi 25 (mulligan bottom Soulherder) do NOT. Gate units both bases 5.97-5.98x (d5 b20), 2.97/3.02x (d3 b10); ms unusable (load ~36). USER decision: which base ships (recommended: keep AL base now; build a Flicker-owned fetch rule as its own A/B). Shipped base stays step 1.
- 04:30 UTC 12-21 (coordinator): Stage 4a DONE (dd5447b8b FlickerProvider : AntiLifegain, play-neutral, routed above anti; c4172b78e MTG_FLICKER_AL_BASE arm; 84ee59b2f, dc691d084 ledger). Flicker heuristics all live on root DecisionProvider (param-keyed): nothing moved. AL hooks on Flicker: fetch single-target colour ranking, cleanup discard to 3 sources, 0-power never attacks, main split + condemnation + d0 land bonus. A/B AL vs DeckProvider base (380 games): -3 turns total (noise), units +0.6%, gate 5.98x vs 5.97x; gi 1 (fetch) + gi 25 (bottom) do not recover at d8 b0. ASKED USER: provider base (rec: keep AL for now). Trigger-order commits cherry-picked (99c46ad55, df99f879f). Provider follow-up agent launched: combined build, root-cause gi 1/gi 25, per-hook A/B, Flicker rule set proposal; handoff provider2-handoff.md. Pyrohemia agent (flicker-pyro) running.
- ~05:00 UTC 12-21 (provider agent 2): combined tree (HEAD df99f879f) built: scenarios 843/843, d5 b40 s9001 119f71893cc3d39d / 32,943,330 (identical). gi 1 ROOT CAUSE: Misty's land-drop fetch is NOT searched in either arm (legacy immediate route, OnPlayFetchWidth=1); Generic's order = library order (MTG_FETCH_RANK_PIPS off) -> tapped Spara's HQ; d8 b0: B+UNPRUNE=fetch 6, B+PIPS 6 (recover). Committed 05150a1a0: per-hook levers MTG_FLICKER_AL_FETCH/DISCARD/ATTACK/SPLIT (default ON) + candidate MTG_FLICKER_FETCH_UNTAPPED (OFF); scen 843/843. Per-hook batch RUNNING: build/scratch/flicker/prov2/hooks (PID 2905700, DONE marker hooks/DONE; arms A F D K S P G T x 4 shapes, 1640 games, 6 threads); analysis prov2/ana.py hooks ../prov/ab.
- 06:00 UTC 12-21 (coordinator): Pyrohemia agent DONE on flicker-pyro c4af9c3f6: SnapshotEndStepIfTriggers records at end-step start which intervening-if triggers trigger (Pyrohemia, Ocelot Pride family incl. Resplendent Angel), re-checked on resolution; engine + search copy + human path; Prevent Damage 40 + Flicker 12 identical; mtg-test 4962/4962, scenarios 843/843. CHERRY-PICK PENDING (touches analysis-Flicker.md; provider follow-up agent has uncommitted ledger edits) -- do it when that agent finishes.
- 08:45 UTC 12-21 (coordinator, before compaction): provider follow-up agent RUNNING (hooks batch build/scratch/flicker/prov2/hooks, 6 thr, ~3.5 h in, heartbeat 6/6; handoff would be logs/flicker/provider2-handoff.md). PENDING: cherry-pick flicker-pyro c4af9c3f6 (one commit) once that agent commits its ledger edits. OPEN USER questions: (1) tier order mv adoption (rec yes); (2) provider base AL vs DeckProvider (rec keep AL until per-hook data); (3) suite entry: one-off 3x exception for the small entry set until a keep table (rec yes; units 5.98x stable, ms unusable on this box, real games ~1.2x Hinata, all sound cuts exhausted). Cron ac800971 (2-hourly status, session-only).
- ~09:50 UTC 12-21 (provider agent 2, STOPPED at USER usage limit): per-hook batch DONE (prov2/hooks, 266 min). vs AL base over 220 games: fetch off -5 (12/7), discard off +2 (0/2), attack off 0 and split off 0 (byte-identical: inert -- single-main deck), generic fetch + pip rank (P) -20 (25/5, units 0.975), + untapped rule (T) == P, DeckProvider base + pip rank (G) -22 (25/3, units 1.000). gi 25 = the fetch hook inside bottom trial id 67. PROPOSED (USER decision): FlickerProvider : DeckProvider + pip-ranked fetch. Owed: d8 b0 of G's slower games (s9001 gi6, s3003 gi24/55) + gi 25 d8 b0 under pip rank; then a rule-set commit. Handoff logs/flicker/provider2-handoff.md.
- 2026-12-21: PAUSED for USER usage reset. Provider part 2 done (45fe2dbf4, handoff logs/flicker/provider2-handoff.md). Next: d8 b0 on the colour-need arm's 3 slower games + gi 25; cherry-pick flicker-pyro c4af9c3f6 + build + scenarios. Open USER: tier order mv, provider base (now recommend generic + colour-need fetch ranking), suite-entry 3x exception.
- 2026-12-21: USER REJECTED the suite-entry 3x exception (verbatim in ledger 'Suite entry: NO 3x exception'). Cost reduction (bottom trials 79.5% of units; per-node) is the first goal again, after the provider d8 b0 checks + pyro cherry-pick.
- 2026-12-21 (perf 14 agent): branching census of the depth-1 lists inside rollouts (base plans = 88.6% of rnest-1 units; flicker targets no longer the cost). BUILT 17836d82a: held-drop cast fold `MTG_FLICKER_HOLD_LAND_FOLD` (SOUND, default ON; drops "no land + casts that cannot draw" when every hand land is plain/untapped and the land-first twin exists for each). Scenarios 843/843; OFF arm = perf 13 rows exactly; Hinata identical. Gate units d5 b20 5.98x -> 5.79x Hinata, d3 b10 2.97x -> 2.86x; gate seeds +2 turns (2 slower = mulligan bottom-pick shifts, both recover d8 b0), held-out 7007/8008 d5 b20 + d3 b10: 0 turns, all 240 games identical. Candidate `MTG_FLICKER_HOLD_FETCH_FOLD` (OFF, USER decision): 5.58x / 2.72x, 0 turns gate, 0 / +1 held-out, all 3 slower games recover at d8 b0. Ledger "Perf pass 14". Scratch build/scratch/flicker/perf14/ (ab1..ab4, d8/r1..r4).
- 2026-12-21 (perf 15, successor agent): DONE. 5f9746b83 after-turn land-count free-turn certificate `MTG_FREE_TURN_ENDSTEP_CERT` (SOUND, default ON) re-arms the rollout kill-only turn that the free-turn conjunct disarmed on every Flicker slack-0 turn. A/B perf15/ab1 (OFF arm = perf 14 rows exactly, Hinata identical): Flicker -4 turns / 480 games (5 faster, 1 slower), units 0.765; held-out -2 (d5 b20 -3, d3 b10 +1); PD 0 turns / 240, units 0.979, digest moves on 2 of 4 rows (PD GT moves: parent to accept). Slower game s7007 gi 30 (mulligan bottom shift) recovers at d8 b0 (T6, 71 s). Census cen4: searched-frame 0, overflow 0, 0 fd-diverge, after-turn UNSOUND 0. GATE units d5 b20 5.79x -> 4.41x Hinata, d3 b10 2.86x -> 2.18x. Ledger "Perf pass 15". Scratch build/scratch/flicker/perf15/ (ab1, cen4, d8/r1, g30).
- 2026-12-22 (perf 16 agent): STOPPED by USER, handed to Codex. WIP 456894a95 (post-combat no-kill audit + KO winless certificate, built, UNVALIDATED). Census: bottom trials 77.9%, la_cand 43.6%, armed kill-only turns 15.4%, dead_cross 5.5% (fsl_edge_no_reach 0). Handoff: docs/design/handoff-flicker-perf16.md.

## 2026-12-25: nested crossing-rollout blow-up (branch flicker-hitdel)

Games: real play seed 93052 gi 51 and bottom trial seed 91122 gi 121, Flicker d5 b20, per-job flags
`MTG_FLICKER_TIER_MV=1 MTG_FLICKER_SITUATIONAL_BLINK=1 MTG_FLICKER_HOLD_FETCH_FOLD=0`. Previous analysis:
`logs/flicker-hitdel-handoff.md` (g51 = 98.9M units / 21,196 s). Scratch: `build/scratch/claude/flicker-recur/`.

**Root cause.** A free turn (opponent lockdown, `MTG_FREE_TURNS`) does not advance `turn_number`, and the
rollout gives the ply back to a turn entered at the start of a same-round turn (`roll_entry_extra`, the
2026-11-21 free-turn depth rule). So a depth-0 rollout entered at a free turn plans at depth 1:
`SimulateToEnd(0)` -> `SolveWithLookahead(1)` -> `BoundaryChooseByRollout` -> crossing -> `SimulateToEnd(0)`
-> next free turn -> `SolveWithLookahead(1)` ... The nesting has no depth floor (only wins and the turn-cap
end it); the g51 stacks show 5-6 STE/SWL/BCBR levels under `DecideCrossingFetch` ->
`ChooseRealCrossingReanimate`, which cannot happen from `sub <= 4` without the give-back. Pass 0 of
`ChooseRealCrossingReanimate` "always stands" and has no ceiling, and the nested solves bail on Overrun only,
so nothing checks the budget there: a traced g51 entered the crossing fetch ~5 min in and had not finished the
first crossing of pass 0 after 39 min. The Extra Turns precedent is `MTG_ET_ROLLOUT_TRUE_D0`
(TurnSolver.cpp, `turn_depth`): a d0 rollout entered at an extra turn keeps depth 0.

**Crossing memo (handoff design 4; 02a87c5c4, REMOVED e50ae82da).** Served repeated end-step-blink crossings from a
per-game memo keyed on the muted dedup key + zone orders + seed/salt, storing only crossings that charged no
budget, replaying their work counters. Byte-identical (identity batch: Flicker 20 games seed 93001 + EDF +
Hinata + g121, every digest / units / average equal to base; verify mode 0 bad), but 4.5-8.1% hit rate and
g121 wall 287 s -> 289 s with RSS 187 -> 620 MB. It buys nothing, so it was deleted.

**Fan budget (handoff designs 1 + 2; 48e5d0c5f, `MTG_FAN_BUDGET`, default ON, per-job heurarm slot FAN_BUDGET).**
`LiveCrossMeter` in the four end-step-blink fan loops (`BoundaryChooseByRollout`,
`BoundaryChooseCrossingLandsByRollout`, `InWindowEndStepBlinkFanPin`, `ChooseRealCrossingReanimate`): each
live crossing charges `unitsite::kLiveCross` units, and the loop stops once at least 2 codes are crossed and
the budget is Exhausted/Overrun (pass 0 of the real reanimate fan is never stopped; a stopped later pass keeps
the previous pass's answer). Inert at unlimited budget by construction (the meter arms only when the budget is
finite); d3 b0 2 games on vs off: digest 48e10555d8b4b072, 215,545 units, win turns 6/5 on both.
A/B, ONE pooled batch (`abrun3`, 2 threads, gi 51 skipped in both arms and run as its own job):
- 199 paired games seed 93001 d5 b20 + flags: avg 6.2161 on and off, diff +0.0000 (se 0), 0 worse / 0
  better, digest ef934290aba22b1e on BOTH arms. Units 42,651,412 on vs 41,189,225 off (+3.5%; 41 games
  move units: 39 up (the new kLiveCross charge), 2 down, largest drop gi 196 -379,603).
- ms 5,166,278 on vs 3,432,661 off (without the worst game: 4,672,148 vs 3,130,986). CONTENTION, not the
  change: the 158 games with identical units ran 1.49x slower in the on arm (1.07x in the first third, 1.75x
  later, as the box load moved). On this box units are the measurement.
- g121: on 306,789 ms / 1,941,980 units / T7 (first batch, heavy load); off 130,414 ms / 1,937,856 units / T7
  (= base, digest 8db5b699a2d93b04). With the flags g121 is NOT a blow-up.
- An earlier batch's on arm (`abrun1`) matches `abrun3` game for game (196 win turns, 43 unit counts).
- g51 (seed 93052 gi 51): RUNNING at report time as the last two jobs of the same batch (`g51_on`, `g51_off`,
  started ~03:25 UTC 12-25; batch PID 427372, DONE marker `build/scratch/claude/flicker-recur/abrun3/done`,
  results = the `g51_on:` / `g51_off:` lines of `abrun3/out.log` plus their SLOW-GAME lines in `abrun3/err.log`).
  Before: off = 98.9M units / 21,196 s (handoff). In the first batch (`abrun1`) g51_on ran 1 h 19 min, still
  inside `ChooseRealCrossingReanimate` with 5 nested `BoundaryChooseByRollout` levels, before I killed that
  batch to re-pool it.

- **g51 RESULT (batch finished ~09:30 UTC 12-25):** on 67,741,573 units / 6,194 s; off 98,920,564 units / 22,303 s.
  Same digest 58130c1301b29d1a, T6 on both. The fan budget cuts g51's work by 31.5% with identical play (wall 3.6x,
  contended). It reduces g51 but does not bound it: 6,194 s is still ~180x the 34.8 s real-game bar.

**Verdict on the fan budget (updated with g51).** KEEP (default ON): a sound re-pricing that moves no decision in
200 games, costs +3.5% units on typical games, and removes 31% of the worst game's work. It does not move a single decision in 199 games and it does not bound g51: the
fan stop only cuts each nested fan to 2 crossings, while the multiplication comes from the uncut pass 0 and
the nested `SolveWithLookahead` candidate loops at every free-turn level. Adoption is the USER's decision.
**Handoff design 3 (depth-consistent nesting at a free turn, the analogue of `MTG_ET_ROLLOUT_TRUE_D0`) is
still needed** to remove the unbounded recursion; it changes the USER-accepted free-turn give-back (2026-11-21), so
it is a USER decision and was not implemented. Design 5 (turn-complete waves) not implemented; with design 3 it
should be unnecessary, without it it would only reorder work inside an unbounded tree.

- **20:25 UTC 12-25: Stage 4 DONE.** `analyze_deck.py` (PID 56256, ~31 h, most of it the card-score slow games: gi 982
  3,483 s) wrote `decks/Flicker/Flicker.profile.json`; discard analysis STATUS_QUO_OK. Committed 2cbd3b684 on
  flicker-integrated and cherry-picked into the primary checkout (5d42ca755, local, not pushed). The viewer
  (`/api/decks`) lists Flicker with `hasProfile: true` (tier alpha: 0/10 references, no value leaf, no keep table), so the
  USER can create references. The primary's `build/Release/mtg` (12-24 05:01) is newer than its last src commit.
  The flicker-hitdel commits (HIT_PRICE deletion, crossing memo add+remove, MTG_FAN_BUDGET) were cherry-picked onto
  flicker-integrated (7af929e5a..a94152401); the profile was generated before them. Regenerate on HEAD later.
  OPEN USER: design 3 (depth-consistent nesting at a free turn) is what bounds g51; it changes the accepted give-back.

## 2026-12-26: USER idea -- stop early when a lock certifies lethal (not built; queued for the next Flicker perf pass)

USER, verbatim: *"If we knew we could reach lethal with free turns we could test that and stop early and maybe that is
worth doing if we don't already. The problem cases are the ones where we can't reach lethal because we would need to
find a relatively optimized line. In this case that would mostly be a line where we have landed a good amount of power
on board, but we also need to consider that there might be a win available which makes it more difficult to stop the
search early."*

**What exists today:** only REACHABILITY certificates. `freeturn::FreeTurnMayFollow` (`MTG_FREE_TURN_REACH`) and the
after-turn land-count certificate (`MTG_FREE_TURN_ENDSTEP_CERT`) prove that a free turn CANNOT follow, so the turn-edge
prunes may act. Nothing proves that a lock WILL deliver lethal. The search keeps nesting a depth-1 solve at every free
turn (the g51 blow-up above).

**The idea, and why it is sound when it fires:** free turns do not advance the round, and win turns are counted in
rounds. So a line certified to win before the round advances is optimal from that node: nothing can win in an earlier
round. When it fires, two things follow:
1. **Leaf stop.** When a rollout (or a searched node) reaches a free turn and a certificate shows the current board
   kills before the round advances, return "win this round" without nesting.
2. **Sibling cut.** Inside a free-turn solve, the first candidate that certifies a same-round win ends the candidate
   loop. Check first whether the existing earliest-win cutoffs already do this. They may compare TURNS rather than
   ROUNDS and miss it.

**What the certificate needs, conservatively:**
- the lock holds now (no opposing creature; each head has no land, or no nonland in hand);
- it provably persists for k opponent turns (opponent draws can break it: a land plus a nonland; a spawn that passes
  the land requirement);
- our attackers that can attack in those turns (no summoning sickness, no tapping cost) deal at least the opponent's
  life within k turns, taking no further action.

Start with k = 1 (the lock already certified for the next turn, and our power on board at least the opponent's life),
which needs no persistence argument. Extend only if the census shows headroom.

**What it does not solve (the USER's problem case):** a lock where the board is NOT yet lethal. There the search still
has to find the line that builds power, and a win may be available this turn, so an early stop is not available.
Design 3 (a depth-0 rollout entered at a free turn stays at depth 0, like `MTG_ET_ROLLOUT_TRUE_D0`) is still the only
bound found for that case. It is still a USER decision.

**First step when picked up:** a print-only census on g51 (seed 93052 gi 51, d5 b20) and on a normal sample. At each
nested free-turn entry, would the k = 1 certificate fire? How much of g51's nested work sits under certified entries?
That tells whether the certificate bounds g51 on its own or only trims it.

USER, same day, verbatim: *"As-in, Extra Turns and Blood Sun have a lot of help because they can heuristically go off
and reach a win condition in most cases. Here things are much less consistent."* What this implies for design 3: the
Extra Turns precedent (rollouts stay at depth 0 in an extra turn) is cheap in quality there, because the simple playout
usually goes off. In Flicker, the simple playout of a free turn often will not build the right board, so design 3 risks
more quality here. Any trial of it needs the held-out A/B, plus d8 b0 recovery on every slower game.

A third route that keeps the USER's free-turn rule: **make the nested free-turn work budget-aware.** Today pass 0 of
`ChooseRealCrossingReanimate` has no ceiling, and the nested solves bail only on Overrun. Priced units plus
Exhausted/priced-ceiling checks there would bound g51's wall at a finite budget. They are inert at unlimited budget,
so nothing becomes unfindable: this is the "re-price, don't remove" shape. Measure it beside the k = 1 certificate.

USER, same day, on the budget route, verbatim: *"I'm not sure about the budget option. It seems like we could lock
ourselves out pretty easily and I still don't quite understand why the cost is so high. From what you said the deck
usually has damage on board, so we should end the game with a few extra turns."* The budget route is ON HOLD, not dismissed. USER: *"To be clear, I'm not 100% dismissing the budget case, but I have real misgivings about it because you can imagine extra turns happening where we literally have no budget remaining."* Owed
first, before any fix: a print-only census of g51's nested free-turn entries (nesting level, opponent life, our
attacking power, the lock state, candidates and rollouts per level). It answers why the nested lines do not end within
a few free turns. Hypothesis to test: each free turn inside a rollout becomes a depth-1 search, so cost grows like
(candidates x rollouts)^(free turns in a row). Low-power locked boards (Walls, Panharmonicon, Slime) take 5+ free
turns to kill from 20, which matches the 5-6 levels seen in the stacks.

USER, same day, verbatim: *"But I think the heuristic rollout to bound and-or find a win before the turn advances is
probablly a good idea."* **This is the planned route.** At each free-turn entry (in a rollout, and at a searched node),
first run the simple playout through the remaining free turns of the round.
- If it wins before the round advances, that line is an actual legal win this round, which nothing can beat. Return
  it and do no nested search; inside a free-turn solve this also ends the candidate loop.
- If it does not win, it is at least a bound, and the normal nested search runs exactly as today.

This never loses a line: the cut fires only on a proven-optimal result. That also keeps it within the no-greedy rule,
because it is a dominance cut, not a choice among unequal options. Order: (1) the g51 census above, with this check's
hit rate as one column; (2) build it behind an EnvOn flag + heurarm slot (sound, so default ON); (3) byte identity on
non-lock decks, a held-out A/B on Flicker, and g51's wall.

## 2026-12-26: free-turn census + same-round win cut

Agent: Flicker free-turn perf (worktree flicker-integrated, 1 thread). Scratch `build/scratch/claude/flicker-ft/`.
Code: aca5566ee (`MTG_FT_ROUND_WIN_CUT`, heurarm slot FT_ROUND_WIN_CUT, DEFAULT ON; census `MTG_FT_CENSUS=1`,
print-only; TurnSolver.cpp namespaces `ftcut` / `ftcensus`, `FreeTurnRoundPlayout`).

**What was built.** At a free-turn entry that a rollout would SEARCH (turn depth > 0: the 2026-11-21 give-back), the
rollout first plays the depth-0 playout through the rest of the ROUND (every turn at depth 0, cutoff = the round). If
it wins before the round advances, the rollout returns that state and win turn and the nested search is skipped (no
line from round R wins before R). Otherwise the turn is searched exactly as before (the playout's work is charged to
the budget). Second half: a nested free-turn candidate list gets the existing nested round-win stop
(`round_stop_here`, Blood Sun's proof, previously provider opt-in only). Gated on `state.in_free_turn` (lock-trait
decks only). No candidate list is touched, so "do nothing" stays available.

**Existing earliest-win cutoffs compare ROUNDS, not turns.** Win turns are `turn_number` (rounds; a free turn keeps
it). The rollout loop head (`turn_number > cutoff_turn`), the boundary fans (`cut = best_wt - 1`, which includes the
end-step blink digit via `Copies()`), the real crossing passes, the tie prune (`pass_best_win <= copy.turn_number`) and
the round-win stop all read rounds. What was missing: (1) nothing evaluated the cheap playout before the nested search
at a free turn, and (2) the round-win stop was armed only for Blood Sun, so a nested Flicker free-turn list still
fully searched every later candidate whose `plan.value` exceeded the same-round best (the tie prune spares those).

**Census, normal sample** (seed 93001 gi 0-39, d5 b20 + the deck's flags, cut OFF, census muted: byte-identical to
census off on 3 games, digest c1485e90 / 453,495 units both): 40 games, 6,877,908 units, 875 s. Free-turn entries a
rollout searched: 287 at level 0 (avg 74.5 candidates, 17.3 rollouts each, 0.07 child entries), 19 at level 1, 5 at
level 2. They cost 9,435 units and ~2.2 s in total, **0.14% of the units**: in an ordinary game the free-turn nesting is
not a cost. Playout hit rate (wins this round): 42.5% at level 0, 84% at level 1, 100% at level 2.

**Census, g51** (seed 93052 gi 51, d5 b20 + flags, Flicker profile attached, cut OFF, census muted): 67,741,581
units (= the 12-25 fan-budget run's 67.7M), T6, 9,095 s single-threaded on a shared box. Free-turn entries a rollout
searched, by nesting level (level k = k enclosing such entries):

| lvl | entries | children/entry | avg cands | rollouts/entry | avg opp life | avg attack-ready power | power >= life | playout wins this round | under an ancestor's win | inclusive units |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 302 | 3.66 | 180 | 3.4 | 9.0 | 4.0 | 97 | 214 (70.9%) | 0 | 67,171,715 |
| 1 | 1,106 | 25.6 | 188 | 34.1 | 7.5 | 4.7 | 305 | 879 (79.5%) | 672 | 67,159,112 |
| 2 | 28,360 | 9.97 | 155 | 18.3 | 4.4 | 6.2 | 19,483 | 23,903 (84.3%) | 26,647 | 67,011,291 |
| 3 | 282,814 | 2.10 | 138 | 16.6 | 3.2 | 5.6 | 197,801 | 206,452 (73.0%) | 282,730 | 65,025,648 |
| 4 | 595,072 | 0.00 | 96 | 14.3 | 3.2 | 5.0 | 367,863 | 367,891 (61.8%) | 595,032 | 43,126,994 |
| 5-7 | 62 | -- | 270-345 | -- | 5-7 | 2.6-3.0 | 8 | 12 | 46 | 165,841 |

(avg cands over entries that solved, the rest were m1-memo hits; units are inclusive of nested levels.) Nested free-turn
candidate lists inside rollouts: 326,060 lists / 35.3M candidates at rollout nest >= 3.

**Why the cost is so high when the deck has damage on board (the USER's question).** Not because the board cannot
kill: at levels 2-4 the attack-ready power already meets the opponent's life in 70% of entries (avg life 3-4, power 5-6),
and the playout wins this round there. The cost is the shape of the search, exactly the hypothesis: every free turn
reached inside a rollout is searched at depth 1 (the give-back), each of its ~100-190 candidates crosses into the next
free turn, and that rollout is again entered at a free turn and searched at depth 1. Entries multiply by the children
factor per level (3.7, 25.6, 10.0, 2.1): 302 -> 1,106 -> 28,360 -> 282,814 -> 595,072, i.e. cost ~ product over the
consecutive free turns of (candidates x rollouts reaching the next free turn), ending only where the board kills or
the lock breaks. The search never stops just because one line already wins this round: 99.97% of level-3/4 entries sit
under an ancestor whose playout had already won this round.

**Hit rate of the planned check, and what it bounds.** At level 0 the playout wins this round in 214 of 302 entries
(70.9%), and those 214 entries carry **66,416,846 units = 98.0% of the game**. So the cut, applied at the outermost
free-turn entry, removes ~98% of g51's work by itself; the misses (88 level-0 entries, ~0.75M units) are boards where
the lock breaks before the kill (the opponent's next land draw is known to the clairvoyant playout). In the normal
sample the nesting is 0.14% of units, so the cut matters for the tail game, not the average.

**USER ruling on design 3 (relayed by the coordinator, 2026-12-26).** Question put to the USER: "should a nested
rollout that starts in a free turn stay at depth 0 (design 3)?" (described as the only bound found for the case where
the board is not lethal yet, with the note that Flicker's simple playout often will not build the right board). USER,
verbatim: *"2. Yes, this would be a depth 0 or some similar heuristic rollout. The idea is similar to Combo Off turns,
but we perhaps do not need to build a dedicated heuristic because the main goal is to dump creatures and go for the kill
as quickly as possible."* So design 3 is a USER rule: build it behind EnvOn + heurarm, default ON, using the existing
playout (no dedicated heuristic without asking; if the default playout acts against "dump creatures and go for the
kill", report the game as the first suspect). The same-round win cut stays (it composes). The real turn's own search at
a free turn is not a rollout and stays searched (no-greedy rule). The budget route stays ON HOLD. Measure: g51 before /
after, paired held-out A/B at d3 b10 and d5 b20, byte identity on no-free-turn decks, every slower game at d8 b0 (or
the largest budget fitting MTG_RSS_CAP_GB=4); if worse, root-cause and propose an amendment, never switch it off.

**First cut-only measurements (binary aca5566ee, `mtg.b1`; superseded batch `ab1_superseded`, stopped to add design 3):**
g51 with the cut: **674,881 units / 92 s** (T6, 8 free turns) vs 67,741,581 units / 9,095 s off: -99.0% units, ~1/99 the
wall. Of the 674,881, ~547K are the game's mulligan bottom trials, so the real game is ~128K units. Hinata d5 b30
(profile + value sidecar), seed 96001 gi 0-29: 1,592,062 units / 246,518 ms = 53,069 units / 8,217 ms per game, 0
bottom trials.

**Design 3 built** (aac251087, `MTG_FT_ROLLOUT_TRUE_D0`, heurarm FT_ROLLOUT_TRUE_D0, DEFAULT ON). Exactly one call site
changes: `SimulateToEndImplBody`'s `turn_depth` -- a rollout with `depth == 0` ENTERED at a free turn
(`in_free_turn && !in_extra_turn` at entry, not a chain trial) plays the turns of its entry round at depth 0 instead
of depth 1 (the twin of `MTG_ET_ROLLOUT_TRUE_D0`'s branch, without its provider gate). Unchanged: a rollout with
depth > 0 still gets its give-back ply (and the same-round cut runs at its free turns); the searched tree's
`FSLineWin` keeps `DepthAcrossTurn` (a free turn inside the search window is searched); the real turn's own decision
at a free turn is untouched. Binary `mtg.b2`. Sanity: 3 games seed 93001 digest c1485e90 (same as before), 453,549 units.

**Running: pooled A/B `ab2`** (`build/scratch/claude/flicker-ft/ab2/`, binary mtg.b2, 1 thread, PID 1026970 (run.sh),
DONE marker `ab2/done`, results `ab2/out.log` + `[win]` / `[btrial]` lines in `ab2/err.log`): g51_new (cut + d3),
g51_d0only (design 3 alone); Flicker seed 96001 gi 0-99 at d5 b20 arms base (both off) / new (both on) / cut (cut
only), and at d3 b10 arms base / new. All with the deck's flags and the Flicker profile (auto-attached).

**A/B `ab2` RESULTS** (binary mtg.b2 = aac251087, 1 thread, one pooled batch; Flicker seed 96001 gi 0-99, held out;
Flicker profile attached; real-game units = job units minus the `[btrial]` bottom-trial units):

| arm | avg win turn | paired vs base | digest | units/game | bottom-trial units/game | real-game units/game | ms/game |
|---|---|---|---|---|---|---|---|
| d5 b20 base (cut off, d3 off) | 6.2300 | -- | 68f175ed | 187,676 | 153,634 | 34,042 | 25,863 |
| d5 b20 cut only | 6.2300 | 0 worse / 0 better | -- | 186,285 | 153,146 | 33,138 | 16,774 |
| d5 b20 new (cut + design 3) | 6.2300 | 0 worse / 0 better | 6e107bd0 | 181,369 | 148,695 | 32,674 | 17,985 |
| d3 b10 base | 6.2900 | -- | 28812d47 | 100,064 | 82,774 | 17,290 | 12,672 |
| d3 b10 new | 6.2900 | 0 worse / 0 better, byte-identical | 28812d47 | 95,707 | 78,316 | 17,391 | 9,593 |

No slower game in any arm (so no d8 b0 recovery check was owed). d5 b20 moves lines in some games (digest) but no win
turn; d3 b10 is byte-identical. ms on this shared box is contended and the arms ran one after another; units are the
measurement.

**g51** (seed 93052 gi 51, d5 b20; same batch except base = the census run):

| arm | units | of which bottom trials | wall | win turn | digest |
|---|---|---|---|---|---|
| base (census run, muted) | 67,741,581 | ~580K | 9,095 s | T6 | ee13792b |
| cut only (mtg.b1) | 674,881 | 620,177 | 92 s | T6 | 0d258348 |
| design 3 only | 615,154 | 579,867 | 90 s | T6 | ee13792b (= base play) |
| cut + design 3 (new default) | 602,333 | 567,377 | 80 s | T6 | 0d258348 |

Design 3 alone bounds g51 (-99.1% units) and plays it exactly as the base did. g51's real game is now ~35K units, the
same as an ordinary game.

**Cost bar (USER: real-game cost <= 0.65x Hinata; primary shape Flicker shipped play d5 b20 vs Hinata shipped row d5
b30 with profile + value sidecar).** Hinata seed 96001 gi 0-29 (mtg.b1; Hinata never takes a free turn): 53,069
units / 8,217 ms per game, 0 bottom trials. Flicker d5 b20 new: **32,674 real-game units/game = 0.616x Hinata**
(base 34,042 = 0.641x on this sample, which held no tail game; with a g51-type tail -- 1 in ~200 games in the 93001
sample, 67M units -- the base average would be ~10x Hinata, the new one is not moved by it). Units only; a real-game ms
split is not measurable from the batch (bottom trials run inside the game), and box contention makes ms unusable.
Same-shape d3 b10 (secondary): 17,391 real-game units/game.

**Validation chain `chain2` RESULTS** (`build/scratch/claude/flicker-ft/chain2.sh`, 1 thread; src of mtg.b2 = aac251087 =
the current src): full scenario suite on mtg.b2 **843/843 pass** (`scen.log`); identity batch `ident/m.json` (Hinata 20,
Burn 30, Boars 20, Goblins 20 games, seed 97001, budget 20) on the pre-change build (`.claude/worktrees/ft-base`,
8fa9c106c) vs mtg.b2: **every job's digest and units identical** (goblins b8692b8f / 143,649; boars 780e7611 / 168,846;
burn 9be2c878 / 63,405; hinata 9f077b18 / 1,166,295); `mtg-test -tc="free turns*"`: 27/30, the three new cases failed.

**The three unit failures were the TEST HARNESS, not the code** (follow-up agent, 2026-12-26; evidence in
`build/scratch/claude/flicker-ft2/`). Two independent test defects:
1. *Counters never moved (:1041/:1042, :1096).* `SimulateToEndForTest` does not clear the game-persistent rollout cache
   (E3, `rgc::t_map`, cleared only by `TurnSolver::ClearPerGameCaches` at a game's start). Each case ran the same board
   twice (cut off then on; design 3 on then off), so the second call was answered from the first call's outermost entry
   and never reached the turn loop. Proof: the unchanged binary with `MTG_ROLLOUT_GAME_CACHE=0` passed both cases. In a
   real game every rollout from a given start state sees one setting, so nothing like this happens there.
2. *No win with the lock broken (:1060, w == 9).* `FtCutBoard` built the Thragtusks from a bare `FtCard` (name + number:
   no types, no P/T), so they were not creatures. The "round-3 wins" of the other cases were the LOCKED opponent decking
   its 11-card library inside round 3 (endless free turns); with the Mountain drawn the round advanced and nothing could
   ever win (w = max_turns + 1; with opp at 5 life too, and a Mountain at the library's bottom gave 4 = decking one round
   later). Fixed by building them from the database card (`Lookup("Thragtusk")->card`), as `FtOppPerm` does.
Tests now (`FtRoll` = clear the per-game caches, then one rollout): the cut case asserts w = 3 on and off and exactly one
probe and one hit with the cut on; the lock-break case asserts exactly one probe, no hit, w = 4, the same answer with the
cut off, and a REGULAR turn searched at depth 1 (turn depth > 0, so only the `in_free_turn` guard keeps the probe out)
runs none and still wins in round 4 (the old regular-turn check used depth 0, where turn depth is 0 anyway, so it could not
fail); design 3 asserts no probe at depth 0 with it on, one probe + hit at depth 1 (give-back kept), and one probe + hit at
depth 0 with it off. **30/30 free-turn cases pass** (the counter totals: 4 probes, 3 hits, exactly as the four
assertions require). No src change, so identity, the scenario suite and g51 above stand for the current source.

## 2026-12-26: S5 (suite/verification) -- rebase onto origin f6dc498ef DONE

flicker-integrated rebased (207 commits; bfd96e94d jemalloc skipped, upstream has the equivalent). Pre-rebase
backup branch `backup/flicker-integrated-pre-rebase-20261226` (735b8ea63). Executor-only Flicker twins dropped
(upstream deleted the executor apply; TurnSolver ApplyPlanDirect serves both). Size asserts (GameState 2064,
kPlanDomAssertedSize 896) are guesses pending the compiler. Next: Release build (1 job), free-turn units, cost
probe (manifests in build/scratch/claude/flicker-s5/probe/), suite entry, Stage 5. Handoff:
`logs/flicker/s5-handoff.md`. Open USER question: Flicker deck flags (TIER_MV, SITUATIONAL_BLINK,
HOLD_FETCH_FOLD=0) are default OFF in code, so shipped play != the play the 0.616x cost was measured on.
Release build GREEN after fixups at 21cebf3a8 (Player 240, GameState 2088). mtg-test not yet built.

## 2026-12-27: S6 (suite/verification, successor agent)

- PARENT RULING (standing rules, not a USER question): `MTG_FLICKER_SITUATIONAL_BLINK` implements the USER's item-8
  ruling, so it defaults ON (DecisionProviders.cpp `EnvOn(..., true)`; uncommitted at first, HeuristicArm.h's slot
  comment still says OFF -- a header edit would rebuild every TU at 1 job; fix it at landing). TIER_MV stays OFF (USER
  rejected the stopgap), HOLD_FETCH_FOLD stays OFF (parent surfaces it). Shipped config = code defaults with
  SITUATIONAL_BLINK ON.
- sizeof(GameState) 2088 "+8 unexplained" EXPLAINED (gdb ptype /o of a -g probe TU on HEAD, f6dc498ef and the
  pre-rebase tree, `build/scratch/claude/flicker-s5/layout/`): member bytes upstream 1952 -> HEAD 2033 = +81 = Flicker's
  GameState fields 65 (exiled_until_end_step 24, pending_etb_bounces 24, scripted_endstep_blink 8, deck_strip_mv 4,
  five bools: deck_has_endstep_blink, deck_has_exile_watcher, deck_free_turn_etb_strip_only,
  deck_postcombat_cannot_kill, deck_has_enter_trigger_doubler) + 2 x Player +8. Holes 56 -> 55. On the Flicker side the
  9 bytes of bools/array sat in padding (+0); upstream's merged fields took those holes, so they now need fresh space.
  Player +8: `emblem_spell_cast_exile : 6` (uint8_t) after three 1-bit bools needs 9 bits, so it spills into a new byte
  (a `: 5` field, cap 31, would restore 232; not done: Player.h rebuilds every TU). Classification: every Flicker field
  is folded or classified on its own side; deck_free_turn_etb_strip_only and deck_has_enter_trigger_doubler are DECK
  CONSTANTS (their GameState.h comments) but are missing from Dominance.h's size log -- add the log lines at the next
  header rebuild.
- Probe + A/B batch `build/scratch/claude/flicker-s5/probe2/` (m.json; m_gate.json = shipped subset): binary
  `mtg.old` = 21cebf3a8 src (default OFF), ON arm = per-job flag true (identical play to the new default), OFF arm =
  flag false; Flicker d5 b20 and d3 b10 seeds 98001 / 98101 gi 0-99, 25-game chunks interleaved; Hinata play b30
  seeds 98001 gi 0-59, d3 b10 98201 gi 0-29; budget-0 backstop screen blocks 30001..30071 x 3 games at d3/d5.
- PROBE RESULTS (probe2, DONE rc 0). Cost gate on the shipped subset (`suite_gate.py --cost decks/Flicker --probe
  out.log m_gate.json --probe-err err.log`): **PASS, Flicker d5 b20 45,191 real units/game vs Hinata d5 b30 79,597 =
  0.568x** (ms 6,870.5 / 16,747.6 = 0.410x); d3 b10 secondary 0.749x units / 0.615x ms. OFF arm (m_off.json): 0.596x
  units / 0.481x ms. Largest Flicker game 2.6M total units (no g51-type tail). Bottom trials = 79% of Flicker units.
- A/B SITUATIONAL_BLINK ON vs OFF (paired, 100 games/cell): d5 b20 ON 6.398 vs OFF 6.357 avg (98 won both), sum
  **+4 turns, 7 slower / 3 faster** (slower gi 16,18,22,27,40,64,72 = seeds 98017,98019,98023,98028,98041,98065,98073;
  faster gi 34,76,80); d3 b10 6.350 vs 6.340, **+1, 7 slower / 6 faster** (slower seeds 98123,98155,98164,98165,
  98170,98194,98195). Units: ON 4.8% fewer (d5). MEASURES WORSE -> root-cause (diag batch `flicker-s5/diag/`, game logs
  per arm for the d5 slower/faster games; binary mtg.new = 14f2922b3).
- Unit tests on mtg-test @14f2922b3: free turns* 30/30; flicker/endstep/fetch/panharmonicon/pirates files 152/152;
  *routing*/*provider* 164/164.
- Budget-0 backstop screen (3-game blocks 30001..30071, abandon 2e6): Flicker's b0 tail is heavy (d5: 30011, 30021,
  30051 abandoned; 30031 a 668 s game). Candidates (re-screened in diag): regression d3 30001 x3 (22.9 s, all < 30 s) +
  d5 30001 x1; overnight d3 30041 x3 (38.9 s) + d5 30041 x1.
- ROOT CAUSE of the first build's loss (game logs, `flicker-s5/diag/`): seeds 98017 gi 16 and 98041 gi 40 diverge at
  T2's end step: Soulherder + Birds of Paradise, ON declines (the situational ranking put decline at rank 3, AHEAD of
  every unnamed clean target at rank 4), OFF blinks Birds (+1/+1 counter on Soulherder): T6 vs T5. The search ties the
  two lines and takes the first option. Other slower games diverge earlier through valuation (98019: a mulligan
  bottom; 98073 / 98023: main-phase choices). Second gap found in the code: the base filter drops a paying low-tier
  target (Birds) whenever a tier-1 target is offered, so when the situational layer then drops every tier-1 target
  (walls not needed, Slime far from the lock) nothing paying Soulherder's counter is left.
- AMENDMENT cafdf2bc5 (default ON with the flag): (a) unnamed options share decline's rank, so the base order
  (clean targets, decline, dirty) holds behind the USER's named classes; (b) with an exile watcher paying and no
  surviving target paying, the best-ranked dropped target is kept. Unit test added (153/153 flicker files, 194/194
  routing/provider/free turns).
- AMENDED A/B (`flicker-s5/amd/`, mtg.amd = cafdf2bc5, same seeds; OFF arm = probe2, OFF path re-verified identical on
  25 d3 games): **d5 b20 -3 turns / 100 (0 slower, 3 faster: 98035, 98077, 98081); d3 b10 -7 / 100 (1 slower: 98155
  gi 54, 7 vs 6; 8 faster)**. Real units d5 45,499 vs OFF 47,468 (-4.1%). Gate on the amended shipped config: **PASS
  0.572x Hinata units (45,499 / 79,597), 0.315x ms**; d3 b10 0.797x units / 0.636x ms.
- d8 b0 recovery of 98155 gi 54 RUNNING: `flicker-s5/recov/g54.sh`, DONE marker recov/g54.DONE, output g54.out.
- 98155 gi 54 did NOT recover under (a)+(b) (amended d3 b0 T7, d8 b0 T7 in 12 min; OFF d8 b0 T6). Mechanism: OFF blinks
  Acidic Slime at T5's end step (strips a land), casts the second Slime T6, Soulherder blinks the BATTLEFIELD Channeler
  at T6's end step to bounce the last creature -> lock -> free turn -> T6. The amended near-lock test counted only a
  bounce creature in HAND, so the Slime was dropped as far from the lock. `bfc027c20` amendment (c): a battlefield
  Reflector Mage / Aether Channeler counts; the game wins T6 at d3 b10. Unit test; 154/154 + 194/194.
- `a5bd27ec1` WIP: Flicker rows in all three tiers (GT not accepted yet).
- RUNNING: v2 A/B + gate `flicker-s5/amd2/` (mtg.amd2 = bfc027c20), PID 1364894, DONE marker amd2/DONE; read with
  `flicker-s5/amd/ab2.py amd2` and suite_gate on amd2/m_gate.json. Handoff: `logs/flicker/s6-handoff.md`.

## 2026-12-27: S7 (suite/verification, successor of S6)

- amd2 (mtg.amd2 = bfc027c20, amendments (a)+(b)+(c)) DONE rc 0. A/B vs OFF (probe2, paired, 100 games/cell):
  **d5 b20 -2 turns (1 slower 98018 gi 17 T8 vs T7, 3 faster 98035/98077/98081); d3 b10 -8 (0 slower, 8 faster)**.
  98155 gi 54 (the (c) case) no longer slower. gi 17 is NEW with (c) (amd (a)+(b) had it T7 like OFF) and doubled its
  units (490,539 vs 234,772).
- Gate on the shipped config: **PASS 0.604x Hinata units (48,040 / 79,597 real u/g), 0.439x ms (8,084.5 / 18,400.7)**;
  d3 b10 secondary 0.751x units / 0.753x ms. (OFF 47,468 real u/g -> v2 +1.2%; gi 17 alone is ~+2.6k u/g.)
- Ledger section "Item 8 situational order: as built, three amendments, measured" written (USER-facing definitions).
- RUNNING: `flicker-s5/recov2/run.sh` (chain PID in recov2/chain.pid): gi 17 d5 b20 logs v2/OFF (LOGS.DONE), then d8 b0 v2
  (g17_d8.DONE), then `post/` batch (backstop recheck d3/d5 30001 + 30041 on the final binary, abandon 2e6,
  MTG_SLOW_GAME_MS=5000; sweep benchmark seeds 99101..99118 d5 b20) -> post/DONE.
- gi 17 d8 b0 (v2): **T7 = recovered** (13.6 min, 163 MB). Committed e3f2de4e0 (ledger write-up for the USER).
- post/ DONE: backstop blocks on the final binary all finish, none abandoned (max game 147k units vs the 2e6 cap; d3
  30001 x3 189,804 u, d5 30001 x1 72,204 u, d3 30041 x3 237,768 u, d5 30041 x1 36,240 u). Sweep benchmark ai_win
  (d5 b20, seeds 99101..99118): 7,7,7,7,5,8,5,7,6,7,7,6,7,6,7,7,6,7. Briefs `flicker-s5/sweep/brief_<seed>.md`.
- Smoke+regression tier run started then KILLED by me after ~12 min of batch (superseded): COORDINATOR, verbatim:
  "Correction about MTG_FLICKER_HOLD_FETCH_FOLD; this is not a USER question any more. The USER ruled on it on 2026-12-21
  (analysis-Flicker.md "Hold-fetch fold: USER ruling"), verbatim: "That seems to make sense to adopt then. It's
  unfortunate it had one slower game, though, but its only at depth 3 which is less crucial and there are likely some
  clairvoyance lines causing issues. Possibly we should do a larger test at play settings first." The larger test
  (build/scratch/flicker/integrated/ab, m.json) was Terminated on 12-22 after 228 min with no DONE, so it was never
  finished. Today the USER added, verbatim: "We don't need to hold fetches on the deck do we?" Owed, after your current
  item (amd2 v2 A/B readout) and BEFORE the suite GT accept, so GT is accepted once: - Run a held-out A/B at the shipped
  play setting (d5 b20) on the current tree: fold ON vs OFF, fresh seeds, about 400 games per arm in ONE pooled batch,
  within your thread allowance. - If the result is net <= 0 and every slower game recovers at --depth 8 --budget-ms 0,
  flip the default to ON (EnvOn(..., true)), fold it into the shipped config and accept GT with it. - If not,
  root-cause the slower games and report back; do not leave it OFF silently."
- RUNNING: hold-fetch A/B `flicker-s5/hff/` (mtg.sweep = bfc027c20; per-job flag ON/OFF; seeds 61001+gi gi 0-399,
  25-game chunks interleaved, d5 b20, profile), chain PID 1443180, DONE marker hff/DONE, ~8 h at 1 thread.
  Next: read (pair by gi; unwon = 9), d8 b0 repro of each ON-slower game, then flip default if the bar holds, rebuild,
  THEN smoke+regression `--deck=flicker,flicker2hg` at THREADS=1 and accept; mismatch arms (`flicker-s5/mm/run.sh`), etc.
- hold-fetch A/B DONE (`flicker-s5/hff/`, 400 pairs d5 b20 seeds 61001+gi): **net 0 (1 slower 61086 gi 85 T6 vs T5,
  1 faster 61159 gi 158 T6 vs T7); ON -3.7% units (242,734 vs 252,015 u/g)**. d8 b0 recovery of gi 85 (fold ON)
  running: `hff/g85.sh`, PID 1636444, `hff/g85_d8.DONE`. If T<=5: flip the default ON, rebuild, then the tier GT.
  S7 handed off: `logs/flicker/s7-handoff.md`.
- **g85 d8 b0 (fold ON) = T6: NOT RECOVERED** (OFF T5 at d5 b20; 1 min, 106 MB). Do NOT flip the default. Root-cause lead
  (d5 b20 logs `flicker-s5/hff/g85_on` / `g85_off`, firstdiff): divergence at T1 main 1 -- fold ON plays Misty Rainforest
  and keeps Windswept Heath; OFF plays Windswept Heath and keeps Misty Rainforest (both fetch Temple Garden, Birds cast).
  The fetch LEFT IN HAND differs in which land types it can find later, so the fold treats two non-interchangeable
  fetches as one family and the Heath-first line becomes unfindable even at d8 b0. Next: confirm in
  FlickerHoldLandFoldArmed / the land-first twin (hand with >=2 distinct fetches), propose an amendment (e.g. decline
  the fold when the hand holds another fetch whose land types differ), re-measure gi 85 at d8 b0 + the 400-pair A/B,
  and report to the parent. Coordinator: "If not, root-cause the slower games and report back; do not leave it OFF
  silently."

## 2026-12-28: S8 (successor of S7)

- 88be04e5d: hold-fetch fold amended ((F1) plain land beside the fetch, (F2) need/pip-invariant top target) + unit tests
  + header nits. gi 85 root cause: the fold dropped T4 "hold Windswept Heath; cast Birds" (the only land in hand), and the
  twin's crack shuffles away the known end-step/T5 draws. Ledger: "Hold-fetch fold: gi 85 root cause, the amendment,
  re-measured (S8)".
- Re-measure (`build/scratch/claude/flicker-s8/ab/`, read with `ab/ab.py`): 400 pairs net 0 / 0 slower / 0 faster, all
  digests equal to OFF, -0.09% units; gi 85 d8 b0 = T5. Default flipped ON (commit after this section).
- a7c113233: mtg-test 5490/5490. Sweep benchmark unchanged (7,7,7,7,5,8,5,7,6,7,7,6,7,6,7,7,6,7). Stage 5d sweep RUN
  (18 Opus players; ledger `## Claude-play sweep`): 15 ties, 1 flag = Venser +2 could not target a token we own.
- 02754e7af: Venser token fix (VenserBlinkTargetLegal) + scenario builder stamps def_absent on staged tokens + unit
  test + scenario. Full scenario suite on it: 863/863 pass. RUNNING at handoff: Venser fix A/B (200 games, seeds
  61001+gi, d5 b20) -> `build/scratch/claude/flicker-s8/vt/` (DONE marker `vt/DONE`, read `vt/ab.py`); 54/200 done at
  handoff, identical win turns so far.
- Handoff: `logs/flicker/s8-handoff.md` (remaining: A/B verdict + recovery, mtg-test rebuild/run, re-benchmark,
  mismatch runner, play_invariants + verify_deck, 5c2 sized `--blocks 4 --games 57` (~6 h at 1 thread), suite GT).

## 2026-12-28: S9 (successor of S8)

- Venser token-fix A/B DONE (`build/scratch/claude/flicker-s8/vt/`): 200 pairs net 0 / 0 slower / 0 faster, 7 of 8
  digests equal (chunk gi 75-99 differs in play, not in win turns), units +0.17%. Ledger sweep section now reads
  `flags: 0 unresolved`.
- Next: mtg-test rebuild (MTG_BUILD_JOBS=1) + run, re-benchmark, mismatch runner, play_invariants + verify_deck, 5c2
  (`--blocks 4 --games 57`), suite GT.
- a0ae8b088: USER ruling 2026-12-28 on item 8 -- decline prune built ((a)(b) replaced, (c) kept), unit tests 5491/5491
  (before it, on the Venser tree, also 5491/5491). A/B (`build/scratch/claude/flicker-s9/i8new`, `i8shp`): d5 b20 -3 vs
  OFF / -1 vs shipped, d3 b10 -9 / -1; one slower game (98028 gi 27, a bottom-trial divergence) recovers T6 at d8 b0;
  real units/game 37,635 (OFF 47,437, shipped 48,083); gate 0.473x units / 0.235x wall. Ledger "Item 8: USER ruling on
  (a)(b)(c) -- the decline prune".
- Next (all on the NEW config): re-benchmark, mismatch runner, play_invariants + verify_deck, 5c2, suite GT.
