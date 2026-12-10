# duel-cand11-fix handoff (agent for parent session 9343bb0f; stopped at ~270K on the parent's request, 2026-12-10 12:25 UTC)

Branch wip/duel-cand11-fix (worktree .claude/worktrees/duel-cand11-fix), cut from feature/control-mode 1342ce270.
Scratch: /workspaces/MagicDeckTester/build/scratch/duel/c11fix/ (scripts: flips.py, mk_bisect.py, diverge.py,
attrib.py, summarize.py, meas_setup.py, meas.sh, build1.sh).

## Fix commit
* f6023416a: three levers, all play-neutral when unset (needs the identity check below):
  * MTG_DUEL_TAX_PREPAY (default OFF): GameState::duel_tax_prepay, stamped in PrepareDuelState. While the other side
    shows a Vodalian Hexcatcher (controller-1 projection), a noncreature spell costs {1} more at every pricing site
    (ManaPayment.cpp CtrlInjectSpellTax, so the search and the executor agree). OpponentResponses CounterOptions then offers
    no Hexcatcher counter (battlefield or flash) against that spell: "prepaid". It is a projection of the opponent's
    play, so it stays a lever, measured below, and the default is the USER's call. Limits: visible board only, no
    hidden flash Hexcatcher; conservative by one mana per extra noncreature spell in a turn; FoV pitch is not taxed.
  * MTG_DUEL_LOOP_ALWAYS_SWEEP (default OFF): the USER's always-sweep arm. GenericWindow takes the wins_ties loop-sweep
    option over a searched pass, and SweepWindow sweeps instead of holding at both end steps. Log tag: "always-sweep
    forced". It removes the hold option, so it goes to the USER.
  * MTG_DUEL_LOOP_MACRO=0: a DIAGNOSTIC kill switch for WP10e's own-turn macro (SpellEffects.h WaveLoopSweepOffered).
    Never a play setting; delete it after the MO arm.
* Commit not yet compiled (build queued, below). The branch is pushed with this file.

## Bisect (bisect/, all 37 cand10-win -> cand11-loss flips; every one reproduces on both binaries)
Arms: c10, c11, R0 (=cand11 + MTG_DUEL_WAVE_LOOP_REFUND=0), T0 (=cand11 + MTG_DUEL_OWN_END_SWEEP_TIES=0), and the
component binaries w9, w9b (WP9+refund), w10b, w10c, w10d (10a+b+c+d), w10e (10a+b+e). Table:
`python3 build/scratch/duel/c11fix/attrib.py`. **T0 recovers NONE: own-end sweep-on-ties is not a cause.**
Small arms (w9..w10e) were still finishing at handoff; bisect/ALL.DONE marks the end. The Mill w10d column was
still pending.

### Merfolk (17 flips)
* 12 = WP10d opponent counters (w10d loses, or the c11 log shows the counter): Hexcatcher tax counter on a TAPPED-OUT
  EE (11: e043 e056 e070[pitched FoV] e080 e091 e106 e108 e158 e165 e167 e172), Sink into Stupor spell mode on
  Opalescence (1: e168).
  -> More accurate opponent modelling (a real card). EE-side gap: its own-turn search does not see the counter, so it
  taps out for Wave or Opalescence. A human holds {1}. The counter keys flip the duel (B's pass key "1/0/1/..", counter
  "2/2/2/0/1000"). In the full cand11 A/B, EE paid the {1} answer only 4 times. Not draw-dependent.
  -> The fix candidate is MTG_DUEL_TAX_PREPAY.
* 1 = WP10b after-attackers window "Parallax Wave exiles <lord> (it pumps the attack)" (e126; w10b and w10e lose).
* 2 = WP10e (e145, e152): EE's own early plan changes (T3 cast order / fetch timing). A butterfly from a changed
  search value; the line looks draw-dependent (it uses the known Presence draw).
* 2 = WP9b refund (e017, e029; R0 recovers): EE's T2/T4 plan changes on near-ties. WP9b already found these and
  kept the refund ON.

### Merfolk Turns (9 flips)
* 7 = WP10e (e014 e017 e116 e122 e127 e135 e156; w10e alone loses, w10b wins). The first divergence is always EE's
  OWN main phase at T2-T4, with no window event. Recurring shape: Idyllic Tutor fetches Opalescence instead of Utopia
  Sprawl (e116, e014), or EE casts Sterling Grove / Opalescence before ramp (e017, e122, e135), or plays a different T2
  land (e127). Read: the own-turn loop MACRO (and the refund) make the loop worth more in EE's lookahead, which pulls
  T2-T4 off ramp against the fastest creature deck. The WP10e agent's own macro-off diag already blamed the macro for
  MT e014. This is a search-valuation shift, not a rules bug; the clairvoyant search makes it look draw-dependent.
  The MO arm below tests macro-off on these 9 plus 21 controls.
* 1 = WP10b (e076, the same after-attackers lord exile).
* 1 = interaction (e160): the WP10b after-attackers exile, then the opponent's WP10c Aether Vial -> Seahunter at
  after-attackers. EE's one-level window search does not see the later Vial put. This is modelling plus a
  one-level-search limit.

### Mill (6 flips)
* 5 = WP10d hard counters on Opalescence or Wave (c11 log): Drown in the Loch (e038, e079), Counterspell (e136, e148,
  e197 twice). These are modelling of real cards; only baiting can play around a hard counter, and EE's search
  cannot see the counter (cast-order baiting is a USER A6 topic). The w10d column was not yet in. e148 also loses on
  w10e (WP10e plan shift as well).
* 1 = WP10e (e106, no counter event; w10e loses): own-plan shift as in MT.
* Unchecked: whether Mill's lands tapped on its own turn are still tapped when it counters on EE's turn
  (CanPayLive reads the responder's `own` state). Verify on the e148/e197 traces (bisect/c11/trace/*_B.txt).

### Stompy (5, informational): e001 and e037 are refund (R0 recovers); e081 is WP10e; e111 and e181 are not yet
attributed (the small arms were pending).

## Two held-loop losses (REPORT: 188 holds in 149 duels, 147 W / 2 L)
* giants e033_g12 (EE lost r7): held at r5 begin-combat; B dealt 0 combat damage that turn (EE life 13 -> 13). EE was
  killed at r7 by dmg8 (non-combat, Surtland Flinger) + dmg5c. Whether an r5 sweep would have removed the Flinger
  needs the AS replay.
* hydras e168_g19 (EE lost r7): held at r5 begin-combat, then swept at after-attackers (exiled only Vernal Bloom) and
  took 9 combat damage (15 -> 6). Next turn B destroyed Parallax Wave. The hold looks costly, and the after-attackers
  sweep removing only Vernal Bloom while EE took 9 is suspicious: are the attackers untargetable (hexproof) or not
  swept? Check the duel log or trace.
* The verdict waits on the AS arm (always-sweep on all 149 held duels, paired vs cand11). The giants/hydras rows
  there answer "did holding cost the game". The 147/2 split already says holding is almost never costly.

## Queued chain (my runs; no user run involved)
* build1.sh PID 3017001: `flock BOX.lock env -C <wt> ./build.sh` (full core; waits for the bisect's lock).
  Log c11fix/build1.log, marker c11fix/build1.DONE (rc=N). Waiter task b72jsl4r1 (this agent; it dies with it).
* meas.sh PID 3017420: waits for build1.DONE rc=0, freezes c11fix/bin/mtg (sha256.txt, commit.txt), then ONE BOX.lock
  hold with four concurrent arms (threads 2 + 10/24 + 8/24 + rest of nproc):
  * ID: fix binary, no env, 6 flipped duels. Must equal cand11/ab digests (a_digest/b_digest), proving the levers are
    off by default.
  * TP: MTG_DUEL_TAX_PREPAY=1 on all 150 Merfolk duels (pair with cand11/ab/batch.err and cand10).
  * AS: MTG_DUEL_LOOP_ALWAYS_SWEEP=1 on the 149 held-loop duels (pair with cand11).
  * MO: MTG_DUEL_LOOP_MACRO=0 on the 9 MT flips + 21 seeded-random MT controls (meas_setup.py seed 20261210).
  * Markers: meas/<arm>/DONE, meas/ALL.DONE, meas/STOPPED; status meas/status.txt; results meas/<arm>/batch.err
    ([duel] lines) and .wins. Expected about 1-1.5 h after the lock (Merfolk 192 s, MT 267 s CPU per duel).

## Remaining, in order
1. Confirm build1.DONE rc=0. On a compile error, fix it, commit, delete build1.DONE, rerun build1.sh; meas.sh keeps
   waiting.
2. When bisect/ALL.DONE exists: rerun attrib.py and fill the pending Mill w10d and Stompy cells.
3. When meas/ALL.DONE exists: (a) ID identical, or else find out why; (b) TP paired per-deck delta and flips vs
   cand11 and cand10 (wp1/pair_se.py as in cand11/report.py), plus how many Hexcatcher counters vanished and whether
   EE slowed down; (c) AS paired delta on the 149, and the giants/hydras rows -> the answer to the USER's always-sweep
   question; (d) MO: how many of the 9 recover, and the control delta.
4. If TP is net positive, it is a USER decision to default it ON (it is a projection). If it is negative, root-cause
   the slower games: the one-mana-per-extra-spell conservatism is the first suspect, and a "reserve {1}" variant
   (legality only, no spend) is the alternative.
5. Mill: no fix proposed (hard counters, modelling). Bait / cast order goes to the USER (A6 ruling).
6. WP10e MT shift: if MO recovers most of the flips, report to the USER that the macro's lookahead value pulls EE off
   ramp vs Merfolk Turns. The macro is a searched capability, so removing it is NOT an option (completeness). A fix would
   be in valuation, not a gate. Then delete MTG_DUEL_LOOP_MACRO.
7. Push wip/duel-cand11-fix only. NEVER feature/control-mode or phase-1-2-deck-analyzer.

## Open questions (defaults taken)
* MTG_DUEL_TAX_PREPAY default: OFF until measured; the USER decides (it is an opponent projection).
* Always-sweep default: OFF (it removes pass); the USER decides from the AS numbers.
* The Hexcatcher prepay is conservative (one {1} per noncreature spell, not one reserved {1}). Default taken: ship the
  simple version first, and build "reserve" only if TP shows over-conservatism.
