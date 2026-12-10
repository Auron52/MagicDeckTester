# duel-cand11-fix handoff (agent #2 for parent session 9343bb0f; 2026-12-10 ~20:55 UTC; stopped at ~210K)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix). Scratch build/scratch/duel/c11fix/.
Tables: `python3 build/scratch/duel/c11fix/attrib.py` (bisect); `python3 build/scratch/duel/c11fix/pair_arms.py ID TP AS
MO meas:AS2 hex:HEX hex:TPF hex:ID2` (each arm paired vs cand11, TP/MO/HEX/TPF also vs cand10, flips listed).

## Commits
* f6023416a levers (TAX_PREPAY, ALWAYS_SWEEP, LOOP_MACRO=0). 47da3b77c, eb07ff145 handoffs.
* 74cabbdb2: (a) FIX DuelOtherSideShowsHexcatcher: projections are named "<name> (opp)" (DuelChannel.cpp Snapshot);
  the bare-name compare never matched, so the first TP arm was a no-op (150/150 byte-identical). (b) MTG_DUEL_HEX_SEARCH
  (default OFF): TurnSolver apply_one counters our noncreature spell (graveyard; other side sacrifices a Merfolk,
  DuelHexcatcherFodderIndex) iff AvailableManaPool cannot pay {1} after the spell is paid. No extra cost. Search and
  rollout only. Built, units 4639/4639 pass (hex/units.log), binary hex/bin/mtg.

## Results (all done)
* IDENTITY: ID (fix binary f6023416a, levers off) 6/6 a+b digests = cand11; ID2 (74cabbdb2, levers off) 6/6 = cand11.
* Bisect, 37 cand10-win -> cand11-loss flips: WP10d 17 (Merfolk 12 Hexcatcher/Sink, Mill 4 hard counters e038 e079
  e136 e197, MT e160 [w10c wins, w10d loses]); WP10e 13 (Merfolk e145 e152; MT e014 e017 e116 e122 e127 e135 e156;
  Mill e106; Stompy e081 e111 e181); WP9b refund 4 (Merfolk e017 e029, Stompy e001 e037; R0 recovers); WP10b 2
  (Merfolk e126, MT e076); WP9 1 (Mill e148: w9 already loses). T0 (own-end sweep ties off) recovers none.
* AS (always-sweep) on every duel it can change in the 3100-duel cand11 gauntlet (149 with a loop-live window hold +
  23 whose only holds were at an end step = 172): +3 ->EE (giants e033 B7->A8, creature_giving e095 B5->A6, merfolk
  e115 B7->A6), 0 ->opp. Both-won: 2 one turn faster, 1 one turn slower. Hydras e168 loses either way. 2 Dragons
  AS2 losses unchanged.
* MO (own-turn loop macro off, 30 MT): +6/30 (e014 e017 e122 e127 e135 e156), 0 ->opp on 21 controls; diagnostic only.
* TPF (fixed prepay; NOT rules-correct, never ships): Hexcatcher counters 27 -> 1, but -0.060 +-0.030 vs cand11
  (6 ->EE, 15 ->opp; vs cand10 -0.133). Paying {1} on every noncreature spell costs more tempo than the counters cost.
* HEX: +0.007 +-0.031 vs cand11 (11 ->EE, 10 ->opp), Hexcatcher counters 27 -> 23; recovers 5 of the 12 Hexcatcher
  flips (e043 e056 e080 e091 e172). 8 of its 10 new losses are TPF losses too (e036 e073 e106_g11 e143_g02 e143_g18 e161
  e168_g11n e173), mostly EE dead at B4. Root cause (trace e143_g02, hex/tr/LB vs LH): play diverges on EE's T2 land,
  before Merfolk has any Hexcatcher on board, so the model is acting on Hexcatchers in the LOOKAHEAD (the opponent
  forecast); EE then tutors instead of Sterling Grove, casts Opalescence instead of Sprawl + Wave on T4, dies at B4.
  The model is also too pessimistic: in cand11 Merfolk, B passed 147 of the 175 after-cast windows where it had a
  response option, and countered in 28.
* Mill tapped-lands check: OK (e148, e197: the Counterspells used only lands left untapped after Mill's own turn).

## Running: nothing of mine except possibly hex/tr/lane.sh (2 trace duels in the lane; harmless, -> hex/tr/LANE.DONE).

## Remaining, in order
1. HEX refinement (if pursued): apply the counter only for a Hexcatcher on the REAL board at the search root (not
   forecast-added projections). Then re-A/B 150 Merfolk. A model of B's real choice (B usually passes) is the open
   design problem. Keep default OFF until it measures >= 0 on a held-out set.
2. Delete MTG_DUEL_TAX_PREPAY (never ships) and MTG_DUEL_LOOP_MACRO (diagnostic), rebuild, ID check.
3. Push wip/duel-cand11-fix only.

## USER rulings carried (verbatim from the brief)
* TP "is NOT rules-correct (it charges {1} extra; MTG has no prepaying of 'counter unless you pay' taxes) and must
  never ship." Real fix: "the own-turn search must see the opponent's public/likely counter (Hexcatcher / Sink-style
  'unless you pay') and keep {1} up."
* Always-sweep "is a USER decision (do not settle it)".

## Open questions (defaults taken)
* Always-sweep: default OFF (it removes the searched hold). Data: +3/0 on 172 duels. USER decides.
* MTG_DUEL_HEX_SEARCH: OFF (flat 11/10). Refine per Remaining 1, or drop it.
* WP10e macro pulls EE off ramp vs Merfolk Turns (MO +6/30): a valuation fix is owed; removing the macro is not an option.
