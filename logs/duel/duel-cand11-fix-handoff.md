# duel-cand11-fix handoff (agent #2 for parent session 9343bb0f; 2026-12-10 ~15:30 UTC)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix). Scratch build/scratch/duel/c11fix/.
Scripts: attrib.py (bisect table), pair_arms.py (`python3 pair_arms.py ID TP AS MO hex:HEX hex:TPF hex:ID2 meas:AS2`).

## Commits
* f6023416a levers (TAX_PREPAY, ALWAYS_SWEEP, LOOP_MACRO=0 diag). 47da3b77c first handoff.
* 74cabbdb2: (a) FIX: DuelOtherSideShowsHexcatcher compared the bare name, but a projection is "<name> (opp)"
  (DuelChannel.cpp Snapshot) -> MTG_DUEL_TAX_PREPAY was a silent no-op (TP arm 150/150 byte-identical to cand11).
  (b) THE REAL FIX candidate MTG_DUEL_HEX_SEARCH (default OFF pending A/B; GameState::duel_hex_search, stamped in
  PrepareDuelState): TurnSolver apply_one, a noncreature spell (not Remand/ripple) facing the other side's PUBLIC
  Hexcatcher is countered iff AvailableManaPool cannot pay {1} after the spell is paid: card -> graveyard (flashback ->
  exile), other side sacrifices a Merfolk (DuelHexcatcherFodderIndex: non-Hexcatcher first, tapped first, lowest power).
  No extra cost; if {1} is up the spell resolves and the {1} stays spendable. Search/rollout only (executor meets the
  real window). Rides the remand_countered skip (remand_countered = remand_countered0 || hex_countered).

## Results so far
* Bisect (attrib.py, all arms done): 37 flips = WP10d 17 (Merfolk 12 Hexcatcher/Sink, Mill 4 hard counters, MT e160),
  WP10e 13 (Merfolk e145 e152; MT e014 e017 e116 e122 e127 e135 e156; Mill e106; Stompy e081 e111 e181),
  refund 4 (Merfolk e017 e029, Stompy e001 e037; R0 recovers), WP10b 2 (Merfolk e126, MT e076), WP9 1 (Mill e148: w9
  already loses). T0 recovers none. Merfolk e106/e168 lose only on c11 (w10d wins) but the c11 log shows the counter.
* TP (old binary): no-op, see 74cabbdb2(a). Re-run as TPF below.
* AS vs cand11 on the 149 held-loop duels: +1 ->EE (giants e033 B7 -> A8), 0 ->opp; hydras e168 still lost (sweeps
  only Vernal Bloom; loses either way). Both-won 146: 144 same round, 2 one turn faster (critter e193, spirits e034),
  1 one turn slower (MT e185). AS2 = the 23 duels whose only holds were at an end step (19 W / 4 L in cand11), queued.
* MO (macro off, 30 MT): +6/30 vs cand11 (e014 e017 e122 e127 e135 e156 recover; e076 e116 e160 do not), 0 ->opp on
  21 controls. The own-turn loop macro's lookahead value pulls EE off ramp vs Merfolk Turns. Diagnostic only.
* ID (old binary, no env): 3/6 identical before the cap kill; resume (meas_id2.sh, lane, 8 GB) queued in the lane.
* Mill tapped-lands check: OK. e148 (B on play) after B's T6 had Darkslick x2 untapped (Swamp, Island, Darkslick
  tapped) -> Counterspell UU on EE's r6 legit; e197 after B's T6 Island tapped, Darkslick + Catacomb up -> UU legit.

## Running (all mine, nothing user-requested)
* meas_id2.sh PID 3055190 (lane) -> meas/ID/DONE.
* meas_as2b.sh PID 3056856 (BOX.lock, 12 thr) -> meas/AS2/DONE.
* hex/chain.sh PID 3058782: BOX.lock build -> hex/build.DONE; bin frozen to hex/bin; units (lane) -> hex/units.DONE;
  one BOX.lock hold: ID2 (6 keys, no env) / HEX (150 Merfolk, MTG_DUEL_HEX_SEARCH=1) / TPF (150 Merfolk, fixed TP)
  -> hex/<arm>/DONE, hex/ALL.DONE, hex/STOPPED. BOX.lock was held by the NC ab3 run (1200 duels) at 15:00.

## Remaining, in order
1. ID: must equal cand11 on 6 (pair_arms.py ID). ID2 the same on the new binary.
2. HEX/TPF vs cand11 and cand10 (pair_arms.py hex:HEX hex:TPF): flips, and Hexcatcher counters taken
   (grep "by=B window after-cast: Vodalian Hexcatcher" in batch.err) vs cand11. Root-cause any ->opp.
3. AS2 + AS -> the always-sweep answer (USER decision).
4. Delete MTG_DUEL_TAX_PREPAY and MTG_DUEL_LOOP_MACRO after the measurements (diagnostic only; TP never ships).
5. Push wip/duel-cand11-fix only.

## USER rulings carried (verbatim from the brief)
* TP "is NOT rules-correct (it charges {1} extra; MTG has no prepaying of 'counter unless you pay' taxes) and must
  never ship." The real fix: "the own-turn search must see the opponent's public/likely counter (Hexcatcher /
  Sink-style 'unless you pay') and keep {1} up."
* Always-sweep "is a USER decision (do not settle it)".

## Open questions (defaults taken)
* MTG_DUEL_HEX_SEARCH default: OFF until the A/B; recommend ON if net >= 0 on Merfolk (USER/parent decides).
* Always-sweep default: OFF (removes pass); USER decides.
