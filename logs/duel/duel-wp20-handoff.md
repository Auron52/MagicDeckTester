# wp20 handoff (WP20: Creature Giving gifts + Forbidden Orchard as printed), 2026-12-06

Branch `wip/duel-wp20` (worktree `.claude/worktrees/duel-wp20`, based on origin/wip/duel-wp18b 78d71772f).
Scratch: `build/scratch/duel/wp20/`. Briefs: `logs/duel/audit2/WP_BRIEF.md` + `PROVIDER_LANE.md` (primary checkout).

## Done
- Code: commit 55376e40c (pushed). Doc (R2-43 / R2-44 marked DONE WP20, new WP20 row in section 5) + this file: the
  commit after it.
- Build: `build/wt/duel-wp20/Release/{mtg,mtg-test}`; frozen binary `build/scratch/duel/wp20/bin/mtg`.
- Units: `-tc="WP20*"` 5/5 (51 assertions); `-tc="*uel*"` 61/61.
- Identity vs the WP18b binary (`wp18b/bin/mtg`): goldfish/control 28/28 jobs identical (played/avg/digest/units;
  wp18b's set + goldfish Hinata, Stuffy Doll, and profiled CG / Hinata / Stuffy Doll / Critter -- every deck holding
  Forbidden Orchard), and 12/12 non-CG base8 duels identical (burn, elementals, modernrwburn, pd, cyclone, giants: the
  fetch-crack refactor moved nothing). `python3 build/scratch/duel/wp20/ident_cmp.py`.
- Smoke: 2 CG duels with log: the boundary decision fires ("orchard=0/2 ... searched" -- both Orchards held; "pay
  (pruned: watcher)"), gifts cross, rc 0.

## Running
- A/B: `build/scratch/duel/wp20/ab_loop.sh` (nohup; queued on BOX.lock behind ~10 jobs at 13:50 UTC). 300 CG jobs
  (base8's 150 + 150 extra W20X seeds), arm old = WP18b binary, arm new = WP20 binary, same cards.json.
  Markers: `wp20/ab/DONE` (both arms rc 0) / `wp20/ab/STOPPED`; per-iteration stderr `wp20/ab/{old,new}/batch.err.iter*`.

## Remaining, in order
1. When `wp20/ab/DONE` exists: `python3 build/scratch/duel/wp20/ab_report.py` (WP20 vs WP18b paired over 300 and over
   the 150 base8 jobs; WP20 vs base8; gd= decision counts; gift messages; CG cpu per duel).
2. Check replays of moved games: pick a few jobs where the winner flipped, rerun them with `"log": true` in the duel
   block (lane, 2 slots) and read the `[duel-resp] ... end-of-turn gifts` lines + gifts.
3. Fill the WP20 row's last column in docs/design/duel-audit-round2.md ("see status") with DONE + commit + A/B numbers;
   commit; `git -C .claude/worktrees/duel-wp20 push origin wip/duel-wp20`.

## Design (what the code does)
- `duelhook::t_orchard_tap` (core/DuelHooks.h), set on a duel side whose deck holds Forbidden Orchard (manifest
  `"gifts": "searched"` default; `"model"` = goldfish behaviour): no on-play spawn (LandPlay, LandSearch, Blood Sun put);
  a tap for mana gifts after the outermost committed payment (TapForCostShared, Pilgrimage contract) and at the batch
  prepay commit (TurnSolver BatchPrepayMainCasts); the turn-start spawn becomes the end-of-opponent's-turn gift-only tap
  for Orchards that were UNTAPPED before our untap step (GameEngine::UntapStep + rollout twin, lockstep).
- `EndOfTurnGifts` (duel/DuelRunner.cpp), on X's thread after Project, before X's turn: candidates = Orchard gift
  count n..0 x War-Riders pay/sacrifice, searched with the fetch crack's 1-turn playout (SearchFetchCrack refactored
  into the template SearchBoundary, byte-identical for fetches); pruned to "gift all, pay" by the new provider hook
  `DuelGiftAlwaysTaken` (CreatureGivingDuel: a controlled permanent with any_creature_enters_lifegain or
  opp_creature_enters_life_loss -- Soul Warden, Essence Warden, Suture Priest). Result = `duelhook::t_gift_pin`
  {real state, orchard k, cu_pay}, consumed by the real turn's untap step / upkeep (PerformUpkeepCumulativeGifts).
- `[duel-cost]` gains `gd=searched/pruned/orchard-held/upkeep-sacrificed/cpu_ms`.
- Shared files touched: core/DuelHooks.h, core/SpellEffects.h, core/GameEngine.cpp, core/LandSearch.h, ai/LandPlay.cpp,
  ai/ManaPayment.cpp, ai/TurnSolver.cpp, ai/DecisionProvider.h, duel/DuelRunner.{h,cpp}, runner/BatchRunner.cpp.

## Known limits (report to parent)
- The in-turn search's lookahead into OUR next turn models the boundary decision as "gift every eligible Orchard, the
  provider's War-Riders answer (pay)" (the goldfish model); only the REAL boundary is searched. A searched pin across
  the boundary (the echo-axis shape, Plan pins) would be the complete version; not built.
- Own-turn gift-only taps are not offered: an Orchard taps once per untap cycle, and the end-of-their-turn tap is the
  same gift with the mana kept open and the Spirit unable to block our attack, so it weakly dominates; the exception
  (Massacre Wurm cast with spare mana, wanting one more body to kill) is left to the payment order.
- Gift-only taps happen at the turn boundary in OUR state (Spirit created there, crosses after our turn like every
  E1 gift), not as a real priority window on EE's turn (R2-14's response plumbing): EE's own enter watchers would see
  the Spirit one turn late (EE has none).
- An Orchard tapped for mana outside TapForCostShared / the batch prepay (if any such path exists) would not gift.

## USER rulings (verbatim)
Q4 (2026-12-06): "What widening is needed? Being careful about when to gift I suppose? If you are gaining life it is
probably safe to always gift. As a side note, we probably should fix the Forbidden Orchard timing to actually match the
card. One reason is that a typical play when you don't need the mana is to drop it on their turn."
