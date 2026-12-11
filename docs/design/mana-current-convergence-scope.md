# Current mana convergence measurement (2026-12-10)

The coordinator stopped the old-binary `c8` tail after a further 12 hours was projected; see the updated original
handoff. That run must not be resumed. Current source has since fixed Treasure supply, haste admission, and
several certificate execution gaps. Its completeness evidence needs a fresh measurement.

## Latest status (2026-12-11)

The sections below preserve the scope and results of earlier checkpoints. They
are not a current completeness verdict. Current source0bb84fed8 / frozeni39 has
since recovered the recorded Goblins fodder line, finite repeated untaps, independent
pinned-tap colours, the AA admission bridge and Cyclone's oracle land-provenance
case. It also ports stronger-Aura outside funding and preserved untaps into the
single approved ideal order; these are original-engine capabilities to preserve.
The reviewed Cloud-before-Trace example remains an intentional strategic exclusion,
with a retained-line proof, rather than another fallback branch.

Report30 records four certificate execution mismatches and their repairs: recording
sinks, live tap-ahead events, an already-played land in the remaining query, and
complete plans in a node-capable caller. Focused AA/EDF/Sea/Mirror games recover;
full units pass4800cases/3853021assertions. The latest13,500-game control meets off on every per-deck mean; independent
Mirror remains off4.097 versus ideal4.098. A small audit or a focused recovered
line does not establish full-game convergence.

The fresh-Treasure policy repair changes interpretation of the earlier draw result:
current seed30024008 T2 reports36 APPLY-DROP with certificate pass/rescue0. Diagnostic
release of the existing fresh-hold policy makes the ordinary chain itself pay.
Do not carry the historical c12 count28->0 forward as current policy-compatible
certificate yield or waive all draw/Gold Rush reports. Separate held-source eligibility
from missing resource events and preserve useful colour-fixing cases for review.

A current full-game sample now covers100seeds on ten inexpensive historical issue
decks, off/ideal:2,000games,80jobs, both exits0. Inputs/results are in
`logs/mana-proto-a/conv27/` and report31. Its residuals are unchanged in both arms:
CreatureGiving admission1;MidrangeBurn admission2/order26;StompySurprise drop3;
Morph oracle-gap1. No cap report occurs; six sampled decks have no issue. This
is not a69-deck clean verdict. Next trace the preserved CropRotation and
ChainLightning/Skewer/Incinerator witnesses. Keep heavy AA/EDF oracle games separate. Remaining model
families include source-birth/outlet identities, guarded internal bills, compound
loops, shared resources and nonpinned retap choices. Remaining execution boundaries
include genuine captured/resumed prefixes, post-combat tails and unmarked old-admitted
payer drops. No ledger, ground truth or reference changes have been made. Leave the
obsolete c8 tail stopped.

## First stage: opening mana decisions

- Snapshot: `s8/mtg-i3`, source commit `d0d5166fa`, src tree `52c5e002d8d2fb10e621f2e6c12f07b29fa021d5`.
- SHA256: `5ab04bb3e3839bd2c278f09994bd600d34baa155b1d6e408c2d95c230d317723`.
- Existing driver: `build/scratch/mana-proto-a/s8/conv.py`; no new game harness.
- Run directory: `build/scratch/mana-proto-a/s8/c11-t2/`, with manifest, per-deck metadata and `scope.json`.
- All 69 ledger decks, their existing profiles and ledger seed/game-index pairings; off versus augd.
- Audit **turn 2 only** via the existing `MTG_MANA_ORACLE_ONLY_TURN=2` diagnostic. Ordinary play still completes
  each game. This targets the measured Treasure and haste admission families while avoiding the old late-game
  oracle tail in this first stage.
- Cap AA, EDF, Niv, Snow, Storage Lands and Landfall Elementals at two games each; cap other decks at ten. The
  existing driver's 600-core-second sizing estimate can lower a count further. Final manifest: 621 games per
  arm, 194 jobs. The old full-game cost estimate is not a calibrated runtime estimate for this scope.
- One pooled process, 32 workers (`nproc`), 40 GB RSS cap, under `build/.heavy.lock`.

Command from this worktree:

```sh
flock /workspaces/MagicDeckTester/build/.heavy.lock env MTG_RSS_CAP_GB=40 MTG_MANA_ORACLE_ONLY_TURN=2 \
  python3 -u /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/conv.py run c11-t2 \
  --bin /workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8/mtg-i3 --threads 32
```

Keep the tool session live. Check the driver's own exit status **and** `c11-t2/DONE`'s engine return code: the
legacy driver does not propagate a nonzero engine status. Its stdout/stderr are `run.out` / `run.err`; it retains
whole issue lines up to the existing per-class cap and compact counter lines thereafter. After successful
completion, use `conv.py tally c11-t2` and `conv.py sigs c11-t2`, then group surviving admission/payment/order/
oracle limitations. No ledger or ground truth edit.

## Remaining coverage

### Completed first-stage results

Both the original 1,242-game off/augd pool (194 jobs) and a certificate-enabled followup on the same 621 seeds
(97 jobs) completed with engine rc=0 and driver rc=0. Every per-deck game count matches the manifest. The
certificate arm's manifest/scope are in `s8/c11-t2-pc/`. Inputs, scope, class totals and signatures are preserved
under `logs/mana-proto-a/conv11/`; report §13 summarises them.

Admission gaps: 11 off -> 1 augd -> 1 augpc. Payer-drop reports: 0 off -> 41 augd -> 28 augpc. Elves' two
ordering reports remain; the oracle also reports two Anti-Lifegain coverage gaps and 20 EDF unmodeled tap-ahead
choices in every arm. All 28 remaining Mirrorwing drops are Ancestral Anger + Gold Rush signatures, which need
the breakpoint-segment investigation excluded from the current certificate path. No turn-2 issue was reported
on 64 decks in each arm. That is an opening-sample observation, not a full-game clean-deck result.

A zero count here means no observed issue in the sampled turn-2 decisions. It is not full-game completeness,
a clean mana-ledger verdict, or evidence that later costs are solved. The original full-gamut objective remains.
Follow with selected later-turn cases using the cost evidence from the old attempts and the new signature
groups. Known obligations include Goblins' sacrifice-fodder line (30145054 T2), AA growth (30005001 T4), Jumbo
Finale and draw/dig visibility, EDF's investigate plus Clue composite payment, repeated untaps, and unmarked
old-payer drops. Budget/CPU and the AA quality regression also remain unresolved.

Before widening the census, classify its residual examples and estimate the next stage from observed cost.
Retain heavy EDF/AA oracle games as their own cost investigation instead of silently including an hours-long
tail in a small measurement. The held-out play A/B and certificate audits remain distinct evidence.

### Completed draw-certificate followup

Source `0a039ac95` / frozen `s8/mtg-i4` permits draw plans only when both complete certificate replays pass.
`c12-t2-pc` repeats the previous augpc manifest exactly: 97 jobs / 621 games, both exit codes zero, every per-deck
count verified. APPLY-DROP 28 -> 0; 24 become DROP-COVERED by equivalent fully paying siblings, so this is not
28 individual certificate rescues. All other issue counts are unchanged. No issue is observed on 65/69 decks
in the opening sample. Inputs/summaries are in `logs/mana-proto-a/conv12/`; report §14 records the evidence.

The nine-thousand-game six-deck comparison has no new win-turn change, but the additional 500-game Mirrorwing
probe finds gi950363 T6 -> T7 (+0.002 average) with augpc. It recovers at 40 ms and d8/b0. AA's prior +0.002 also
remains. Quality and full-game completeness remain unresolved; this followup does not make the prototype ready
for adoption. Next model work can target composite/repeated payment events and the remaining admission groups,
with a separate investigation of baseline search quality under the enlarged budgeted menu.


## Current checkpoint after the admission bridge

Source `9938e166b` / frozen i25 includes finite pure self-untap events, independent pinned-tap colours,
initial yield-window colour priority and resource-summary walk widening. The recorded AA T4
Staff/Nourish/two-Arbor subset now reaches the menu and actually casts all four cards. AA's held-out
mean is level with off (ordinary augpc slightly better); Mirrorwing's +0.002 deficit remains. The bridge
also loses EDF950110's T8 win at shipped settings, although EDF's average stays better than off. A bounded
budget40 diagnostic wins T7; no budget change or fixed-game claim follows. Whole ideal CPU remains
9.6%–46.3% above off in the latest pool. Report25 and `mana-resource-coverage.md` retain scope and evidence.

The next concrete admission case is the existing Cyclone seed30010004 T2 Ponder + dig:Curator trace:
DigDraw is unsupported, and the gate's initial board differs from the oracle's credited undecided land
drop. Isolate canonical action cost/events and the board contract first; do not add a Cyclone-specific
land projection or assume Ponder revealed the land. Jumbo Finale/draw visibility and the other recorded
residual signatures are separate later cases. Before a broader later-turn census, classify these cases
and estimate cost; keep heavy AA/EDF audits separate and leave the stopped c8 tail stopped.


## Current strategic boundary and cycling checkpoint

Source039585b0c models one declared hand cycle, canonical cycling bills and prefix
Fluctuator reduction, and applies the user's compound C/E ruling. Strict+SAFE
fixtures pass, including zero/nonzero prefix-reduced payment labels. Refused cycle
seeds now report existing action drops truthfully; the life2 Street Wraith proof
can no longer silently pass. Full units4792/3852816 pass;45focused/1016 pass;
144 checked games preserve all win turns/final states/work versus i25;96off games
are identical. The13500-game pool preserves all win turns/final states and27jobdigests versus i25,
with three small work-total differences. Mirror/EDF quality problems remain.

Cyclone30010004 T2 remains ENUM-GAP1: the cycle mechanic is modeled, but the gate
uses the one-source current board while execution can play an undecided land.
Do not count the new ability support as a full-game recovery.

USER explicitly permits resolving an unhelpful legal alternative as an intentional
strategic exclusion, with evidence. The Cloud-before-Trace sample is such a case:
Trace alone preserves Cloud for next-turn ramp; engine proofs show that held Cloud
then enables Drake while the already-deployed Cloud's board cannot pay Drake.
No B fallback is enabled. `mana-strategic-exclusions.md` records the scope.

Keep zero-initial-gain casts when they start a working combo. This applies to Drake
and to Cloud with Training Grounds or sufficient enchanted yield. Use the actual
blink cost/refund, not card names or a blanket initial-net-positive gate. Mana-only
casts outside a combo turn remain provisionally eligible for measurement.

The useful stronger-Aura example remains OPEN: Ring funds Overgrowth entirely
outside its bare host, whose new GGG then pays Growth and Sliver. The current
Growth-first ideal fails. Its new characterization preserves the engine witness.
Integrate this dependency using the existing resource model; do not restore the old
order permutations. Existing provider host ranking may retain a tapped enchanted
land: EDF scores4*yield+2whenuntapped, minus100 for a bounce land, and keeps two.
That explains candidate availability, not a selected AI mistake. A diagnostic's
pinned target is never silently reassigned by A.
