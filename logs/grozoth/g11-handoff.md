# Grozoth G11 handoff (2026-12-27)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/grozoth`, branch `grozoth-analysis` (LOCAL: never push, never
merge; the parent lands). Ledger: `docs/design/analysis-Grozoth.md`, section **G11** (breakdown, gate, routes).
Scratch: `/workspaces/MagicDeckTester2/build/scratch/claude/grozoth/g11/` (binary `mtg.base` = `mtg.hoist`, src 0c5cbbf1e).

## Done
- Ledger G11 (commit below): no code changed. The per-decision instrument already existed: `[dprog]` (units = the
  hybrid's budget, work - units = the fallback) and `MTG_TURN_CENSUS` (root 2 hybrid / root 1 fallback); G10's
  "gap" was a misread (g10/prof/g20.err has all eight lines).
- Census of all 24 Grozoth d5 b20 cost-probe games (`g11/cen24/`, `g11/cenagg.py`): hybrid OVERRUN decisions 44.2% of
  units (17 decisions), pinned 28.6%, finished under budget 19.6%, fallback 7.6% (nearly all g20). By kind: the
  heuristic 1-ply horizon leaf ~62%; fs_bp_node 12.5%, fs_bp_wave 10.4%, fs_pre 5.6%.
- P16 traces (`g11/p16/`): the overruns are pass 1 (H1) of the heuristic leaf on Karoo / tutor boards (g04 T2 H1
  122,150 units, 120,691 in leaf rollouts) or a pass 2 admitted off a cheap pass 1 (s2009 T4 H2 60.5K after H1 813).
- g04 T2 FSW trace (`g11/dd/g04fsw.err`): 549 scored breakpoint children vs 7 base plans; the T4 line is child #713,
  behind the higher-value Trinket Mage bases' children (scanned under cutoff 4 instead of 3).
- Gate on a paired 48+48 sample (`g11/cost48/`, `g11/gate.py`): **0.852x units (+-0.166 1SE), FAIL vs 0.65x**;
  wall 1.51x (interleaved, contended); Hinata byte-identical to G10 (48/48).
- Checked and inert: `MTG_CAND_DEDUP=1` (leaf duplicates' rollouts are already free memo hits; 0 units moved on g04).

## Remaining, in order
1. Decide the unit route (see the ledger "What G11 concluded about routes"). Sound in-window folds cannot reach the
   ~24% needed. Candidates, none built:
   a. ORDER heuristic for pass 1 (low-value bases' EMPTY arms before high-value bases' ranked children, so the cutoff
      tightens early). Crosses the node-hosted child loop in FSLineWin; order-only but moves equal-win tie choices ->
      held-out A/B + USER, default OFF. First measure its ceiling: re-run g04 T2 with a trace of units per child.
   b. Breakpoint roadmap for KNOWN cards to hand (Karoo bounce, Trinket Mage tutor) + the bounced-land exemption: where
      the units are, but USER-ordered LAST / "a follow-up step" (question below).
   c. Hybrid ranks its own no-win lines so the fallback goes (7.6% here; a play change for every falling-through deck).
2. Wall-only items (handoff G10 item 3): the T&N F4 / PowerOnlyBodyFold Lookup-by-string and library re-scan want a
   per-ConstStateScope cache (needs a field in DecisionProvider.h's ConstStateScope, i.e. a wide rebuild); hand-card
   names can use LookupCached (identical to Lookup by name, CardDatabase.h). Uncharged bp derivations
   (BpDeriveContinuationList 9%, BpUnbranchedCanon 7% of g17 wall).
3. v2 item 3 (in-line drops from Exploration / Fastbond, why=8).
4. Bounced-land exemption: recorded only. Breakpoint roadmap: LAST.

## Open question for the USER (surfaced; not blocking)
- The units are in the heuristic leaf under known-card breakpoint children (in the worst decision, 549 of 556 scored
  leaves). The routes that remove units at the needed scale are the breakpoint roadmap for known cards to hand and the
  bounced-land exemption, both ordered last / follow-up by the USER. Move them ahead? Default taken: keep the USER's
  order.
- Billing evidence (unit calibration is the USER's): leaf duplicates (30% of leaf candidates) are each billed one
  la_cand unit though their rollouts are free (~8% of g04's units). Reported, not changed.

## Running jobs at handoff
- None.

## USER rulings (verbatim, carried from g10-handoff.md; nothing new from the USER in G11)
- "Are single plans not able to play multiple land drops? That seems kind of suboptimal if they cannot for any decks
  that have cards that allow more than one. If we don't allow this then what is the reasoning and how to we avoid
  issues?"
- "Yeah, I can't see a great reason for the additional breakpoints on additional lands. We could potentially even
  allow additional lands when an exploration or fastbond is played in the line. But yes, the question is whether doing
  it this way is an actual positive. I would initially expect that to be the case since it avoids reconsidering
  cards. It would be great if it actually helped decks like Blood Sun and Maze's End which are difficult cases."
- "But this is a follow-up step." (the broad bounced-land exemption)
- "The 0.65 is preferably wall time, but on this box we should use work units because of contention." (2026-12-26,
  via the G10 brief) -- gate on units, report ms beside them.
- Cost bar shape: "I guess comparing play settings of the deck to play settings on Hinata is the primary thing. They
  don't need to be the same settings, but what we ship for the deck." PRIMARY = Grozoth d5 b20 (no profile) vs Hinata
  shipped (value_play d5 b30), interleaved, real-game cost only; d3 vs d3 secondary.
- THE GOAL: "real-game cost at most 0.65x Hinata. Real game means excluding the new deck's bottoming (mulligan trial)
  cost. Only the USER grants exceptions, and agents never propose one."
- Breakpoint minimisation (LAST): "I would also be curious as to whether we need the ability breakpoints after landing
  or if we should add all of that to the plan at the start. This item can wait until last, but really the only 100%
  required breakpoints are for cards going into hand, particularly those that are unknown. For now we can keep it
  limited to cards going into hand and abilities and then consider whether we want to integrate the ability option.
  If removing the breakpoints is a big help we could even consider then allowing access to tutored cards or the like.
  I'm not sure this is a good idea or needs to be done, but it is an option if there is headroom to be gained.
  Essentially the only breakpoints we can't really avoid are those requiring clairvoyance (potentially ignorable in
  clairvoyant goldfishing) or started by opponent action in 1v1. That said, it might not be worth doing this level of
  breakpoint pruning, because the complexity of putting together plans can be higher."
- Karoo cycle: "I see. I wonder if it makes sense not to count the bounceland cycle as a breakpoint. I think it does
  because the Bounceland is not a new card. It was in the hand originally and ends in the hand. Essentially we should
  be able to use the land drops there just as generators of mana." / "Though I guess we need to be a bit careful to
  ensure we can multi-play those lands. If they were in hand originally and returned we should be able to play them
  again as part of the same plan or this won't work." / "So that would be as true for the regular land you bounced as
  the bounce land you returned as-is." / "Yes, that simplifies things for now. We might want to try allowing replay of
  any bounced land without a breakpoint if skipping that more common breakpoint would be a notable saving. That could
  be particularly helpful for decks that don't have multiple land drops as they wouldn't even need to consider
  replaying."
- Coordinator 2026-12-26 (mid G10): "On v2's default: if v2 is a SOUND cover, meaning nothing is unfindable at
  unlimited budget and the deferred wave still fans any plan that fails the check, then by repo rule it is a sound fold
  and defaults ON. It is not a USER-owned decision. ... It only becomes a USER decision if the A/B shows slower games
  that do not recover at d8 b0 ..., or if v2 turns out to be lossy." Also: "Hand off only once you pass ~250K."
- Coordinator (G10 brief): v2 is PLANNED work ("building and measuring v2 the way to answer 'is it a positive' for
  those decks"), not an open question. Coordinator on Q27: re-pricing that only re-prices a finite budget is allowed;
  lossy routes need an A/B and a USER decision, default OFF. Caches must never change units or a decision.

## Standing brief rules (G10 brief)
- CPU: at most 2 threads for engine runs and builds (`MTG_BUILD_JOBS=2`, `--threads 2`). Every engine run sets
  `MTG_RSS_CAP_GB` (12 batch / 4 single). Probe single games before batches. No timeouts. Long runs detached
  (`setsid nohup`, PID, DONE marker, `run_in_background` waiter on `kill -0`, 2 h cap). Never pgrep/pkill by name; never
  kill a process you did not start. Build only with `./build.sh`. Scratch under `build/scratch/claude/grozoth/g11/`.
- No greedy pick in the search window; "do nothing" stays at every root; a budget may re-price, never make a line
  unfindable at unlimited budget; sound folds default ON; lossy narrowing needs an A/B + USER decision; USER rules
  default ON. Every slower game in an A/B must recover at higher budget. USER-owned decisions surfaced, never decided.
- 250K context handoff (stop 250-350K, never above 400K). Commit locally with ledger updates; never push.
  Commit trailer: `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
