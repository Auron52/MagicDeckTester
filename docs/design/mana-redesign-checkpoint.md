# Mana redesign checkpoint — 2026-12-12 16:28 UTC

Worktree `.claude/worktrees/mana-proto-a`, branch `wip/mana-proto-a-20261210`.
Goal ACTIVE. Validated861 child-certificate fix ready for private checkpoint commit. No adoption/default/GT/tier/mana-clean ledger changes.
Scratch `/workspaces/MagicDeckTester/build/scratch/mana-proto-a/s8` (S8).
User: “I mean, I expect it to be excluded, but our process should evaluate that rather than assume.”
Strategic exclusions require a retained exact-state comparison; no blanket Cloud prune.

## Source and builds

Published **52fc030e64ac01b5eb788b9dc06ab396f2b7815e**; source tree
**26ee774869e6f953917c26a01d5ae6d09673dac0**. Production C++/tests exact HEAD.
Grove i107 gain × opposing heads fixes authored original8 useful2HG miss.
Focused20assertions and fresh full813:4857cases/3858315assertions/0skips/own0.
Affected811/827/828:160games per source; all win turns fixed, heads1 exact.
Four2HG AntiLife seeds change only opponentlife under PlagueDrone/Grove;
09 work -184/payer. All changed traces replay source play/work exactly.
Archive grove807-828 verified87members, pushed52fc.

Rejected832 key-placement trial: red831 is new-contract red, not proof old
keys unsafe. Trial832 focused19pass; probe83376games all win/digest/work/
finalFP exact. No selected benefit. Reversed only own patches. Canonical
restore835 build/test own0; i109-restored engine/test byte-identical i107:
engine c711e5279fa32408e65be2b1c20476a7ec4410d96110b6ca8510d2a885c31f0f;
test aaded6a8ac99f8174e9c0510c5ba7051eb85f3d1aa7d98a7ad3d1480acb98e46.
Default build/Release is restored. No active build/C++ trial.

## Complete population798 — frozen i106, not the Grove binary

Source1b05d4c21197a2c9a34c21f90ae82eeddd74dab6/tree20e72;
PGO SHA0cedd23746154d83c40034ccb708c0ebb4837ef4f1d6a5d4b53e78df788d5bf3.
177000games/17700ten-gamejobs/87groups, exact651manifest. All cohorts reused;
fresh_* labels are historical1199000 seeds, not newheldout. Fresh nproc32;
16workers is measured memory exception after32worker RSSguard137; RSS28GB.
Engine/analyzer own0; collected6091/6180. Canonical wall fixed-policy main69:
CPU1.101, wall1.101, units1.001;6900pairedjobs,3451base-first/3449trial-first.
Fixed cycling policy: **7better/59tie/3worse decks;42earlier/7later/0lost/0recovered**.
Raw69 combined policy:8better/58tie/3worse; do not conflate attribution.
Worse: EDF4.019→4.020 (1060207 4→6,1060317 4→5);
Gods5.541→5.542 (1060172 6→7);Cyclone4.737→4.738 (1060419 4→5).
Per-deck criterion still fails. Other contexts' later cases remain in result.json.

All-regret825 COMPLETE, engine/driver0; functions6249 collected.38games,
19comparison contexts, actual8/b0 bothpayers: every A target recovers normalold
and is no worse than original8; zeroFD/board/enabler mismatch. This does not
waive failed finite means.
Historical original control553 comparison:71000games,18digest-only changes,
227additional work-only changes, **no win-turn changes**. No source cause assigned.

30FD observations/17contexts:26paired old/A,4A-only (EDF207,317std/held;
Niv0001). Burn/AntiLife leaf_est4 entries are estimates, not simulated proofs.
Fidelity838 COMPLETE own0:34paired exact-source replays, allwins/digests/work
exact, all30FDs reproduced, zero board/enabler mismatch. Fullnative traces retained.
Archive841 whole798-complete COMPLETE;35819members verified.844 keytrial247/utility153members verified.

## Fidelity investigation — next concrete work

FD839 COMPLETE engine/driver0; all3 A-only standard games wins/digests/work
exact versus838, despite FD_TRACE observer. EDF207/317 returned verifiedT4
lines replay without aT4win in the diagnostic itself. Do not assume Aura
host, memo, rad counters or strategic pruning as cause. Actual207 T4 ComboOff
is no-op;317 T4 Emiel loops do not win. Niv T4 prediction casts/draws more
than execution and missesT5. Need locate scoring/recording/context divergence.
840prefix-cacheOFF fails to fix all3.842BP_NODEOFF restoresEDF207/317T4,
Niv0001T5,noFD. Temporary diagnostic843/846 engine0: resumedEDF207T3casts
Cloud+bothWishes, wholeapplyretainsCloud+oneWish, with/withoutrecords.
Audit847 confirmsbasequerypayable butchildq.has_continuation becomesUnmodeled,
so finalchildlosesprefixcertificate. No Nivsame-cause claim. Reverteddebug843
sourceexactHEAD. Red848 build0/test1:basecertificatepasses,childrejected;14assertions/1expectedfailure.
Final861 adds the required nonempty-record guard unlessHasRecordedLandTail.
Fourfocusedcases67assertions pass. Fresh full8634859cases/3858344assertions/
0skips own0. Both binaries frozeni113 before separateNivredfixture:
mtg-i113-plan-child-guard andmtg-test-i113-plan-child-guard; hashesfix861.json.
Control862 COMPLETE683games/167jobs:680controlsallwin/digest/finalFPexact,
originalallworkexact;12A-EDFworkchanges. EDF207/317restoredT4/actual8digests,
0FD;Niv0001stillT6/pred5.0board/enablermismatch. Bothowners33238/17902collected.
Archive866 child861-863-validated verifies1030members;Nivdiagnosis archive16members verified;51356collected, othercounts inreport.

Niv857/859 diagnostic reveals secondBrainstorm samehandIDs42,43,58,19,4,
avail4/float1 but sourcealone retainszero-counterNeedle46. Ranking4,3,2,1,0
vsreal4,2,3,1,0 tucksLookoutonlyinreal. DebugsourceREVERTED. Red865 current
uncommittedtest_depletion_sba.cpp reproduces3expectedfailures/54assertions;
build0/test1. Failed864Library.clear API retained;865usesLibrary{}.
NoNivproductionchange yet. See report142 lexical-safe-continuation proposal:
markcastframe safe only duringcompleted-resolution inlinecantrip continuation,
sweep onlywhenall enclosingframes on SAMEstatearesafe. Preserveotherparent
referenceguard;doNOT globallyremoveit ortuneNivarounddeadland. Addfixture
chainpremises(IzzetSignet24/Brainstorm2)beforegreen. ExistingFungusAurahost
controlmustretainoldpost-resolutiontiming. No newstrategicbranch.

## Utility evaluation and user review

Cloud/Trace resource comparison in mana-strategic-exclusions.md establishes a
scoped next-turn retained-Cloud advantage. Profitable casts/combo starts stay
eligible, including neutralCloud with TrainingGrounds. Other body-only reports
remain candidates until independently evaluated; capped/unmodelled are open.
Original actual8 useful misses already repaired include Elves003,AA196,EDF774,
Merfolk546, Maze884 and authored Soulstoke/endstep timing cases. Historical
reports122–135 and their verified archives retain exact evidence/limits.

Magus836 commonT2 choice point: original8/b0 allT2choices wins6; legal existing
main-phase diagnostic continuation wins5 from identical snapshot. Initialroot
original8T5 via earlierLoot does not waive this later-state miss. Standalone
review and report137 retain full CSVs. Proposed extra hold-until-main timing
choice for exactly one readyMagus is under user review; **not implemented**.
Pending async question offers scoped timing prototype or measure existing
main-only policy first. Continue independent fidelity/quality work pendingreply.

## Live tools and ownership

| Stage | Owner | Receipt |
|---|---|---|
| Windows830 | unified44437, only functions6291 | run48990079401,52fc;ci830.json/log WATCHING |
| none local | all terminal/collected | only Windows830 remains live |

All prior builds/798/814/825/838–865 terminal and collected. Do not duplicate.
Windows red takes priority. Prior1b05 Windows48975290885green, own0.
Reference845 complete own0,145trees safe16:05; unified3395 collected. No viewer/reference edits;
run fresh scan before session close.

## Next steps

1. Checkpointvalidated861 source/test_manasolve change separately from redNivtest. Then implement lexicalsafe nesteddepletion checkpoint against red865, build/testcurrenttarget before source evidence; replayNiv0001. No C++buildcurrentlyactive.
2. Archives841(35819),844(247/153),849(20) verified. Archive848–856 andfinalvalidation. Reports138–141 keepallfailurestages.
3. Preserve no-adoption gate; fix useful replay defects before another expensive
   whole population. Do not add branches to mask faulty execution or proofs.
4. Push next integrated private batch after validated work/docs, watching Windows.
