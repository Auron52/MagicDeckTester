# Last Stand Stage 11 -- handoff (2026-12-28 ~15:15 UTC, S11 stopped at ~215K context with a long serial chain running)

Worktree `/workspaces/MagicDeckTester2/.claude/worktrees/laststand`, branch `laststand-analysis` (LOCAL; never push; the
parent lands). Ledger: `docs/design/analysis-Last Stand.md` (Stage 10 and Stage 11 sections WRITTEN). Scratch:
`/workspaces/MagicDeckTester2/build/scratch/claude/laststand_s11/`. Summaries: `logs/laststand/s11/`. Predecessor:
`logs/laststand/s10-handoff.md`.

## Done (commits, all local)
- **f54f5b6f1** design note `docs/design/first-pass-budget-staging.md` (two-fidelity, turn-complete first pass; NOT
  implemented; estimate -27% units on Last Stand, ~1.9x Hinata, floor ~1.4x; USER decision).
- **48c602cd0e** ledger Stage 10. **3a192bc68e** ledger Stage 11.
- **6118ae2944** `Main2MaxAffordableSpend` (pure refactor of the trigger's subset sum, non-static in
  DecisionProviders.cpp) + unit test in `test/unit/test_dork_atk_provider_hold.cpp`; mtg-test built, 4/4 cases pass.
- 5a88154a3 (S10's fold + trigger fix) is now VALIDATED:
  - fold verify: checked 139,803, MISMATCH=0 (default ON stands).
  - 52004 gi4 handoffs (d5 b20): k=8/12/15/17 now T7 (were T8); T5 holds the Arbor; k=4 (T2) still T8.
  - A/B vs HEAD~ (`laststand_s11/ab/`, `abcmp.py`): 4,990 games (Last Stand 100 + Hinata 100 + smoke d>0 of 22 dork
    decks), 3 moved digests, 0 slower, net 0 on every deck. Last Stand real units -3.9%; other decks +0.18% total at
    identical play (Anti-Lifegain +2.0%, FiveColour +2.5%: more hold branches opened).
  - Gate: base 2.568x, new **2.469x** (bar 0.65x).

## Running at stop (started by S11; yours to manage)
`chain1t.sh` (PID **1864849**, setsid; log `laststand_s11/chain1t.log`), strictly serial on core 23, 1 thread:
1. DONE: mtg-test build + unit run (`CHAIN_UNIT_DONE`).
2. RUNNING: 52004 gi4 k=4 handoff at **--depth 8 --budget-ms 0** on mtg_new (`cl/handoff23.sh 4 0 8`; output
   `cl/k4_b0_d8.out`, result line appended to `cl/results.txt`; marker `CHAIN_D8_DONE`). Question: does T2 (Claude's
   hold + Prismatic Omen) reach T7 at d8 b0? If the answer is T8, compare the T2 menu/values (MTG_DORK_ATK_WHY) --
   a gap that survives unlimited budget is a completeness defect, not valuation.
3. QUEUED: g4-fix sign check, 200 games d5 b20 seeds 31001+20b gi 20b (`g4s/m.json`): arm head = `laststand_s9/mtg_head`
   (399112cdb) -> `g4s/head/`, marker `CHAIN_G4HEAD_DONE`; then arm fix1 = `laststand_s6/mtg_fix1` (cf53344af) ->
   `g4s/fix1/`, marker `CHAIN_DONE`. Each arm ~6-8 h on one thread. Compare with
   `python3 laststand_s11/abcmp.py laststand_s11/g4s/fix1 laststand_s11/g4s/head` (A = old). Every slower game in the
   head arm needs a d8 b0 recovery check; net <= 0.
Waiter: `while kill -0 1864849 2>/dev/null; do sleep 60; done` (run_in_background; re-arm before 2 h) or the markers.

## Remaining, in order
1. Read the d8 b0 k=4 result; record in the ledger (Stage 11 bullet "T2 is still worse").
2. g4 sign check results -> ledger.
3. Report the USER items below via the parent.

## USER-owned items (data in; recommend, do not decide)
- `docs/design/first-pass-budget-staging.md`: build it or not (core ladder, every deck). Recommendation: build behind a
  per-job flag and A/B it, since it is the only shape left that moves Last Stand materially; it does NOT reach 0.65x alone.
- Gate: Last Stand still 2.469x vs 0.65x bar; no search/per-node lever in hand closes ~4x.

## CPU (coordinator, 2026-12-28 ~08:00 UTC, VERBATIM)
"a fleet-wide A/B the USER asked for needs 2 of the box's 8 threads from about 08:00-10:00 UTC for ~12 h. Last Stand's
share drops from 2 threads to 1 for NEW work: your two running 1-thread A/B arms (mtg_base / mtg_new) finish as they
are, but do not start anything new until one has exited, and from then on keep to 1 thread in total (builds included:
MTG_BUILD_JOBS=1). Put this in your handoff file for your successor."
Both A/B arms have exited; chain1t is the only Last Stand process (1 thread). Keep it that way.

## USER rulings (verbatim, carried forward from s9-handoff)
- Cost bar: "<= 0.65x Hinata per REAL game (the new deck's own mulligan bottoming excluded)." "comparing play settings
  of the deck to play settings on Hinata is the primary thing. They don't need to be the same settings, but what we
  ship for the deck."
- Currency (2026-12-26): "The 0.65 is preferably wall time, but on this box we should use work units because of
  contention."
- "I'm the only one who decides when an exception is required." "To be clear, I don't want to make an exception for the
  suite entry without a lot more effort. Exceptions should be very rare as my goal is to have almost all decks notably
  faster than Hinata after the keep table is active." Never get under the bar by changing mulligan/keep policy or play
  settings; only search and per-node performance.
- LOCK_ONLY / BTL_POLICY (2026-12-26): "If I'm not misreading anything these seem like improvements even if LOCK_ONLY is
  somewhat minor. In that case we'll keep them on."
- USER 12-26: "I consider it a bug if we have to open main 2 just to reconsider options."
- USER 2026-12-24 (in code): "do not use the first main" (Last Stand plays everything in main 2).
- All earlier Last Stand rulings are verbatim in the ledger's "USER rulings" and "USER answers" sections.
- Standing rules: no greedy pick in the search window; "do nothing" is always an option at every search root; a budget
  may re-price work but never make a line unfindable at unlimited budget; no unbudgeted-only changes; never change
  mulligan/keep policy or play settings to pass the gate; never propose a cost exception; a second search or extra main
  that helps only by reconsidering options is a defect in the first search; lossy narrowing = A/B + USER decision,
  reported, never blocking; sound folds default ON.
- From the parent (not to re-litigate): MTG_LAZY_LEAF_BUDGETED stays OFF (fleet screen net +6 worse, though Last Stand
  -17.9% units at the same turns).
