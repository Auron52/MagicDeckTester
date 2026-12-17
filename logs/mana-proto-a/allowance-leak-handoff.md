# Allowance base-budget leak: handoff (2026-12-17)

Worktree `/workspaces/MagicDeckTester/.claude/worktrees/mana-proto-a-allowance-leak`, branch
`wip/mana-proto-a-allowance-leak-20261217`, based on 8b5be3187.

## Done (commits)

- eba607ad6: leak 1 fixed. A-added plans no longer take an old plan's wave-0 MAXBASE fan slot in
  AppendBreakpointVariants. Also adds the `MTG_AUG_LEAK_TRACE` print-only trace, a thread-level
  allowance tally (fixes the Gate-3 logging shape), `logs/mana-proto-a/leak/run_arms.py` and `lt_diff.py`.
- 3ba6348d8: leaks 2-4 fixed.
  - `augview` base view: every continuation list puts A entries behind all old entries. Under
    `OldOnly()`, `BpEnumEntry::View()` caps at the old length. The walker hands A entries out as a tail
    billed to the allowance, at the FSLineWin main wave and the m2 wave only.
  - Allowance-scoped work never stores into shared memos (FSLine win/nowin/hint, inwin, gamelc, TT,
    IdHint). The evidence was a gamelc nowin hit at T5 dp1 served to base.
  - The compound sidecar probe is tallied as allowance. It caused the no-A-scope +180 in 1DropBurn.
  - The executor raises `AugFullViewScope` at its 4 breakpoint sites.
- 4fe8cad46 (HEAD, HEAD:src 04cc116d57395b9caf14976d2bde84c679f38e12): leak 5 fixed. Widened
  enumeration-walk visits above `base_mana_bound` are priced to the allowance, net of the no-plan credit.
  Evidence: kEnumCharge n=21 vs the original's n=15 at the end of AA.
- Everything is inert unless `augview::Split()` = allowance switch on, AugmentOn, and
  `g_unbudgeted_play==0`. Unlimited budget is untouched.
- Binary of HEAD: `build/scratch/mana-proto-a/leak/mtg.fix8`. NOTE: `build/Release/mtg` in this
  worktree holds the reverted fix9; rebuild before using it.

## Witnesses at p50 on mtg.fix8 (base vs original units)

| Game | base | original | result |
|---|---|---|---|
| AA 1543088 | 17748 | 17748 | OK, T4, digest b4eb06098691c162 (allow 9024) |
| Bruna 1543641 | 39229 | 39229 | OK, T5 |
| AA 1543259 (below-original witness) | 37566 | 37566 | OK |
| AA 1543267 | 38383 | 38383 | OK |
| 1DropBurn 1543353 / 1543709 / 1543738 | 56845 / 27932 / 38407 | same | OK on fix5; not rerun on fix8 |
| EDF 1543574 | 91151 | 91410 | **OPEN** (-259); T7 at the original digest |

## Open leak: EDF 1543574 A-twin dedup

First divergence at base event 1856, T4 dp1. The original's first plan, "Trace of Abundance;Eldrazi
Displacer;Trace of Abundance; +Yavimaya Coast" (aug=0), appears under A as aug=1. An A-admitted twin
of an old plan becomes the dedup representative, so that plan is scored inside an allowance scope and
base loses its work.

Tried fix9: prefer the old member in the dedup (`ds_better` plus a keep-loop skip via
`aug_old_sigs`). It broke AA 1543088 (T5, base 6548), Bruna (base 38659) and AA 1543259/67, and was
reverted completely. The dedup's `pick` host-fold and the streaming dedup (`ds_better`, around
TurnSolver.cpp:99756) interact. A fix must keep the representative's tag consistent across both.

## A-later games and 1DropBurn at p50 on mtg.fix8 (`build/scratch/mana-proto-a/leak/alater-{fresh,pub}`)

| Game | original T / units | p50 T / base (allow) | verdict |
|---|---|---|---|
| AA 1543227 | T4 ee051e03 / 10365 | T4 ee051e03 / 10365 (104) | base exact, same digest |
| AA 1543088 | T4 b4eb0609 / 17748 | T4 b4eb0609 / 17748 (9024) | base exact, same digest |
| AA 1541749 | T4 9780a67e / 2422 | T4 9780a67e / 2422 (205) | base exact, same digest |
| 1DropBurn 1543353 | T4 6cabdedc / 56845 | T4 6cabdedc / 56845 (180, 0 scopes = sidecar) | base exact |
| EDF 1541798 | T5 b8977e4e / 13381 | **T6 8c5402bb / 76025 (145)** | **OPEN leak 6** |

### Open leak 6: EDF 1541798, enumeration visits inside the MV bound

Trace: `build/scratch/mana-proto-a/leak/edf1798-tr/{old,p50}/batch.err`, using `lt_diff.py`. The
first base divergence is base event 2853, T5 dp1 wave "Clue Token; +Mariposa Military Base". The
original charges kEnumCharge (site 16) n=74; p50 charges n=151 on base. After that, base
re-enumerates repeatedly (87/151/80/87/151) where the original charged once. So:

- (a) The fix-8 classification (an A visit = selection ManaValue sum > `base_mana_bound`) misses
  visits that A's widened walk makes inside the MV bound. The old walk presumably refused them on
  something other than total MV, such as colours or the source count. The correct classification is
  "a visit the old walk would not have made": evaluate the old walk's own refusal predicate per visit.
- (b) The repeated enumerations on base suggest an enumeration-level cache that A's lists no longer
  hit. Check whether a plan-list or enum cache keys on the bound or the generation mode.

## Remaining, in order

1. Gate 1/2 run on mtg.fix8 (results below if filled in): `focused-leakfix8p50`. Compare with
   `python3 logs/mana-proto-a/allowance/compare-allowance-focused.py leakfix8p50`. Also compare the
   off and sidecar arms directly against `build/scratch/mana-proto-a/allowance/focused-m2p50/result.json`.
2. DONE (table above). A-later games at play settings:
   - AA 1543227 and AA 1543088: `run_arms.py`.
   - AA 1541749 and EDF 1541798: `RA_ALLOW=build/scratch/mana-proto-a/allowance-p50-published`.
3. Gate 3: check Elves 1542447 allow <= units.
4. EDF A-twin dedup leak (above), and open leak 6 (EDF 1541798 enumeration visits).
5. Known budget-only gaps:
   - No A tails from the group/rev/SolveWithLookahead walkers.
   - No nested-slot discovery for A handouts.
   - Demoted-list A entries are unreachable at budget.
   - decisionwork still counts A units.
6. A population re-screen is warranted: base accounting moved population-wide. Do NOT launch it;
   the coordinator decides.

## Gate results

Focused run on mtg.fix8 (HEAD 4fe8cad46): `build/scratch/mana-proto-a/allowance/focused-leakfix8p50/result.json`.

- **Gate 1 PASS.** The off, sidecar and original arms are 46/46 identical to `focused-m2p50` on
  every row field (wt, digest, units, allow, base, scopes, refused).
- **Gate 2 FAIL, on 1 game.**
  - Bruna 1543641: T5, at the original digest f703b82e, base 39229 = original.
  - Gains kept 33/34. **LOST: gain__NivMizzetCombo_1542367**: allow T4 vs sidecar T3 (allow arm
    base 36477, allowance 4877; sidecar total 19995). Not yet investigated. Most likely the
    sidecar's winning A line is now billed or ordered as allowance work (A tail behind old entries,
    or widened-walk visits priced to the allowance) and is refused or not reached within the 50% cap.
    Next: run `run_arms.py mtg.fix8 <out> slim,p50,p100 NivMizzetCombo:1542367`. If p100 recovers,
    it is the cap; otherwise trace `[lt] refuse` / `open`.
  - All 11 controls hold.
  - AA 1543088: T4 (see the table above).
- **Gate 3**: Elves 1542447 now has allow 4310, base 1593, units 5903. allow <= units, so the tally
  is consistent. Base sits below the original (3418) because the game gains a turn on A's lines.
- Drift vs original across the 46: sum|base-original| is 417038 under allowance vs 459014 for
  the sidecar arm (exact in 6 of 46, closer in 9, farther in 30, same in 7). The farther ones are
  mostly gain games, where A changes the game, so base is not expected to match there.

## Constraints (verbatim from the brief)

- "Experimental work only: never touch the shared branch `phase-1-2-deck-analyzer`, shared defaults,
  profiles, ground truth or `references/`. Do not push any branch except your own `wip/*` branch."
- "Build only with `./build.sh` (Release), run from the worktree. Wait about 200 s after editing source
  before building (9p clock lag)."
- "Never use timeouts. Never `pkill -f`."
- "Run every engine job through `bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2
  --cap-gb 12 -- <cmd>`, at most 2 slots. Do NOT take the big slot."
- "No greedy pick inside the search window." "Completeness at unlimited budget is the invariant."
- Coordinator: "Target after your fix: base equals the original's units in every game where no A-added
  plan wins, including the no-A-scope games. Add 1DropBurn 1543353 and one base-below-original witness
  to your gate set. Everything else in your brief stands."
