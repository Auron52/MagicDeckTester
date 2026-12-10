# Plan-level mana certificate: implementation scope (2026-12-10)

## Observed need

Prototype A as an augment admits a mana-rejected subset without changing its payment. The engine can then drop a later cast because an earlier cast chose a different tap. The single-cast fallback cannot repair the earlier choice: in the eight-game audit it recovered 0 A-admitted drops, while replay from the plan's starting board with A's whole-line certificate passed 26/55 AA, 416/448 EDF, 65/69 Niv and 55/55 Sea drops. The plan is the unit of payment.

The Mirrorwing `Gold Rush, Elvish Mystic` example makes the boundary concrete. One Forest and Ignoble Hierarch pay Gold Rush; the Treasure it creates pays Mystic. After adding Gold Rush's guaranteed Treasure to A, the oracle's sampled T2 ENUM-GAP becomes an APPLY-DROP under the old payer. With `MTG_MANA_SOLVER_PLAY_AUDIT=1`, A's certificate passes the engine replay: `Ignoble Hierarch#39:B`, then `Treasure Token#0:G`. A per-cast retry has no way to recover the Hierarch's earlier tap choice.

An Elves T2 example exposed a different admission boundary: Crossroads gives a newly cast Llanowar Elves haste, which funds Priest of Titania. A's full plan query pays it after a fixed haste-grant ordering, but the gate's subset query omits the Forest drop that today's flat-pool check credits. The augment gate must price that subset on its existing undecided land-drop projection; otherwise the land-aware consider site is never reached. The scalar odometer also skipped the subset before that gate. A conditional bail of that scalar bound, only when an active augment sees a haste grant and a mana creature it can affect, let A judge the emitted subset. The sampled Elves game moved from two `ENUM-GAP` to two `APPLY-DROP-ORDER` cases.

## Existing hooks and their limits

| Place | Current role | Certificate integration |
|---|---|---|
| `EnumeratePlansCore` gate and `Solve::consider` | Augment calls A only after today's mana checks refuse. | Mark the emitted plan when A admits it. Carry the mark through land, X, kicker, target and other plan variants. The gate's subset verdict is not a certificate for a final variant. |
| `ApplyPlanDirect` in `TurnSolver.cpp` | Search and rollout apply the scored plan; many callers invoke the static function directly. | Re-ask A on the final plan at the entry to this function. The public `TurnSolver::ApplyPlan` wrapper alone misses most scored applies. Install one payment script around the entire apply. |
| `AIEngine::TakeTurn` | Executes the committed plan using separate cast and activation paths. | Re-ask A on the chosen final plan before the first land or cast; install the same script route. The existing `RealPayScope` at the start of the committed plan is a suitable payment hook, but its D-derived `PlanPaymentScript` is executor-only today. |
| `Certificate.cpp` | Converts A's per-step certificate into the oracle's `PayOption` script, and `CheckCertificate` replays it on a copy. | Extract a script only after a full, successful replay. A's `Payable` alone does not prove the engine can execute it (`CERT-SHAPE` and target/order differences exist). |

The search and executor must use the same final-plan query and the same certificate-to-script conversion. The hook must be scoped to the plan, not a cast, because it keeps the earlier tap choices and the later Treasure/ritual/untap receipts together. `RealPayScope` is safe on a bill mismatch, but switching to the old payer after some scripted taps can still change the outcome; a copy preflight must pass before either world uses the script. An oracle or certificate replay (`manaoracle::t_hook` already set) must never recursively request another certificate.

## Bounded prototype

### Untap targets belong to the witness (next prototype slice)

R11 remains because an A certificate specifies second taps but leaves the intervening ETB land-untap targets to
the engine's yield ordering. Carry an `untap-lands` entry immediately after the untapper's payment. Its named
physical lands are the solver's already selected untap groups; this adds no target enumeration or order search.
The common `EtbUntapLands` resolution serves that entry in both search and executor. It validates the whole set
against the controlled, tapped land candidates and the effect's count before changing their order. Remaining
slots retain the engine's order. The strict checker reports invalid targets; the safe hook abandons an invalid
entry before any target changes. A script preflight must still pass on the original board. Unscripted oracle
probes keep today's deterministic untap and its UNMODELED accounting. Exact physical ids are retained for the
later second taps, so the solver cannot silently substitute a differently enchanted copy.

Measure this slice first with a board where Cloud's two untaps need to return an Island rather than an earlier
equal-yield Forest, then the existing EDF gi950006 replay and the eight-game six-deck certificate audit. This is
payment execution under the existing default-off certificate lever, not a new search site.

Implementation checkpoint: pushed source `d102defde` adds this entry for cast ETB land untaps and retains physical ids
on their second taps. Repeated activation untaps remain on the previous path. EDF gi950006 improved from 160/184
to 184/184 payable certificates replaying, with the same final state and win turn. The eight-game six-deck audit
improves EDF 162/192 to 186/192 and leaves the other decks' certificate counts unchanged; all 48 paired games
remain identical. Old-payer rescues stay 42/49, so this has not yet demonstrated another rescued dropped plan.
EDF's other six failures are gi950003's Conservatory investigate plus existing Clue: the investigator's implicit
fused Clue crack makes an extra {2} payment not represented in the two-action query. This is an execution-expansion
boundary, not an untap mismatch. Preserve the user's fused-Clue policy while designing its certificate support.

Both targets built successfully (`s8/build_untap26.log`), and 24 mana-solver cases / 609 assertions passed
(`s8/test_untap26.log`). The initial two-slot build was interrupted after core compilation to prioritize the
remaining units. The final build used the heavy lock and 12 workers:
machine has 32 CPUs but only ~16 GB available while the paused old sweep retains ~21 GB; observed unit compiler
RSS was ~1.1 GB. The old-binary sweep driver 197042 / child 197043 is SIGSTOP-paused; resume it after validation.
Windows CI for `d102defde` is run 48568827261, queued behind 134363e35's run 48558800241; the workflow never cancels
an in-flight run. Watch sessions are 17679 and 43926 respectively, with logs `s8/windows_d102defde.watch.log` and
`s8/windows_134363e35.watch.log`; capture each watcher's own exit code when complete. The pooled 6,000-game held-out run
finished successfully: `s8/ip500untap.log`, `inplay/ip500untap/batch.{out,err}` (500 games x six decks x off/augpc,
32 workers, 18 GB RSS cap). All 6,000 win turns and final-state fingerprints match the corresponding pre-change
results. The full suite passed 4,766 cases / 3,852,174 assertions (`s8/test_all26.log`). The 96-game default-off
identity matches the earlier source (`s8/ident_untap26.out`). The old oracle child 197043 is resumed. The reference
safety scan passed all 145 checkouts/worktrees (`s8/references_safe26.log`). Next: inspect Windows
CI; then source-identity binding / haste bill labels (report §11), fused-Clue composite execution, repeated untaps,
and the existing AA search-budget regression. No ground truth or ledger edits.

1. Carry an `A admitted` bit from both mana sites into plans. Re-ask A on each final plan **only when that bit is set**. This caps the new work to candidate lines A added. Do not solve every scored plan.
2. Require `CheckCertificate` to pass on a copy. The query's step array is not always the engine's cast order: Mirrorwing's query lists Mystic before Gold Rush, while the engine's mint hoist casts Gold Rush first. A different `cert.order` is therefore usable when the full replay passes; count it separately. Model refusals remain excluded. Session 12 extends the initial breakpoint exclusion only where the complete apply is verified.
3. Install the script in both apply worlds behind one default-off payment lever. Keep the gate's augment flag separate for the A/B. A final plan's `Payable` certificate is recalculated at apply, so variants added after enumeration are priced correctly. An undecided pre-combat land drop is simulated for the certificate query exactly as for the gate and consider sites. Without that projection, EDF's 950006 final-plan asks all looked unpayable despite the old engine paying many of them; after it, 164 of 214 asks have replay-verified certificates.
4. A newly selected continuation needs a new certificate on the new board. Never serve a prefix script as if it covered unlisted continuation bills. A draw alone does not require rejecting the whole plan: Session 12 permits the existing script when the complete strict replay consumes exactly its entries and the original-order SAFE replay also passes. Explicit continuations and extra payments still fail that proof; general segment support remains open.
5. Validate with A-admitted APPLY-DROP recovery, search/executor final-state identity, certificate failures, and paired held-out quality. A line counted as recovered only when every planned action resolves in both worlds. CPU is measured on the same pooled batch as quality; the extra solve and replay per marked final plan are counted separately.

The second recovery path is a plan today's checks admitted but whose old payer drops an action. Detecting that only after an apply is too late to change the earlier taps. A rollback would trial the plan on a copy, identify a drop, then re-ask A and replay from the original board. Do this only after the marked-plan path is measured; it adds an apply copy to far more plans and needs a separate cost measurement.

## Session 21 checkpoint -- admission bridge measured; adoption still blocked

- Remote checkpoint5607fb296 includes c660/cd9/a7b and report22–24. LOCAL source commits13cb80019
  (resource-summary walk ceiling) and9938e166b (finite summaries for explicitly ignored extras) are measured
  and ready to push with report25 and metadata. A and ideal remain defaultoff. Do not adopt or change GT/ledger.
- Exact oldc8 seed30005001T4 board: Forest20, Arbor4, Forest21, Harbinger11, Alchemist1; Staff/Nourish/Feed/
  twoArbors/Stroke hand. A strict+SAFE proof already pays Staff/Nourish/twoArbors; test84 proves old menu omits
  it (16/17pass), trace scalarceiling5 vs cost7. New test89 applies the ACTUAL generated menuplan: all four
  cast, remaininghand Feed+Stroke, life26 (19/19pass). This is a targeted recovery, not fullgameclean.
- 13cb reuses AugBuild/AugBuildCand plus one AugYieldBound before EnumerateMainPlans' odometer. Optimistic
  candidate gains/cost relief add to the old ceiling; unsupported summaries returnINTMAX; old exact mana
  gate stands aside only when widened. No new flow, payer, permutation, choice site or envflag. Solve rollout
  ceiling and other early candidate filters remain UNCHANGED. New coverage map: mana-resource-coverage.md.
- i24 SHA0fff58452ffbd4e4a161befe4a96e8a57bf33de9d3880ddbede64f1c1c9dccf4, src5525b70a797a486e4e6c84be5d099c6f3cd97de6.
  Build85/86 own25420/90519rc0. Focus38/898; full87 own68601rc0 4785/3852698;96off own73392rc0 exact.
  pc8walk87 own36044rc0:144games allwt unchanged, two Elves950001fp changes, checks0. walk87.json.
- ip500walk88 own71545rc0:27jobs13500games. Three augpc Elves T4->T3 (950321/477/494); ideal alreadyT3.
  Both arms EDF950110 T8->noWin, mean4.000->4.002 stillbetteroff4.006. AAaugpc213slower435/455faster, mean4.906;
  ideal also251slower, mean4.908 leveloff. Mirror remains4.176 vs4.174. All otherdeckwt unchanged. Wholeideal
  CPU roughly -8%..51.4% vs off (timing noise included); small Mirror audit3.6–3.8x previous. Not adoption.
- GoldRush's guaranteedTreasure is modeled but possible copies are ignored soft supply. New characterization90
  proves walk extra wronglyINTMAX:8/9pass, expectedfiniteassertion fails. 9938 marks these explicitly omitted
  extras in the model, allowing finite WALK summaries while keeping old subset prefilter state2 conservative.
  Unresolved contextual dependencies still∞. No copiedTreasure/amplifier/untap output becomes spendable.
- i25 SHA7531aeeae5bbc7c6acb8d3f5c8c433df9594c206c10cf626a2ec99c4f99a9c58, srcf853c4b0d5a214c59d77ced023276a540055da84.
  Build91 own13381rc0. Focus39/909pass; full92 own30269rc0 4786/3852709pass. pc2walk91 own80299rc0 36games,
  pc8walk92 own14583rc0 144games: allwt/fp matchi24, checks0. Mirror gateasks53004->40987 eacharm; CPU about17%
  belowwidevariant in144audit. finite92.json retains data. No new96off run needed:4500 heldoutoff records exactbelow.
- ip500finite93 own80888rc0:27jobs13500games. EVERYwt/finalfp AND jobdigest/work matchesi24. All4500 off
  outcomes/fps and9off digest/work matchremotei23. Wholeideal CPU+9.6%..46.3% vs off; stillsubstantial, not
  isolatedmarginal attribution. finite93-quality.json. Previous quality gains preserved, but EDF lostwin,
  Mirror+.002 andCPU remain explicitissues. Never describe A as ready to adopt.
- EDF110 bounded replay94 own25572rc0,2jobs2games2threads smalllane: i25 shippedstillnoWin/samefp aspool;
  budget40 winsT7. Supports budgetpressure, does NOT fixshippedsettings or justifyraisingbudget.
  edf110-budget94.json. Source model proofs do not establish everysearch quality decision.
- Reference83 passed145trees own10160rc0. New reference94 tool90432 is RUNNING (s8/references_safe94.log),
  follow ownexit beforeending. Windows5607fb296 run48649616064 IN_PROGRESS watch12155; old124779331 PASSED.
  After newpush inspect/watchCI. No other big engine jobs running; heavy lock free.
- Next: existing Cyclone seed30010004T2 Ponder+dig:Curator remains a concrete unsupported-action / undecided-
  land board-contract case (see c30 trace), plus JumboFinale/draw visibility and remaining sourcebirth,
  conditionalClue, compoundloop, nonpinned/yield-window andunmarked-oldpayer boundaries. Before any broader
  later-turn census classify/sizethecases; isolate heavyAA/EDF, do notresume oldc8 orlaunchanotherhourslongtail.
  Coverage map distinguishes code audit leads (e.g.sharedlife/fixedfees) from demonstrated failures.
- B early-cheapest-untapper and C/E cycle rulings still pending USER. No B encoded. Goal ACTIVE. Source/helper
  work remains on this WIPbranch; no primarypush, default-on switch, GT/ledger/reference edit or adoption.

### Session 21 pushed checkpoint

Source and measurements are PUSHED throughb40210510; working tree is clean after this status note.
Reference94 passed all145 worktrees, own90432rc0. New source CI run48655841521 is PENDING behind
5607fb296/run48649616064 IN_PROGRESS. Watchers11266 and12155 write s8/windows_b40210510.watch.log and
s8/windows_5607fb296.watch.log; capture their own terminal exits later. No local engine/build/test jobs
remain running. Goal stays ACTIVE; next work follows the coverage map and concrete Cyclone/other
residual cases above. Do not adopt, change shipped budgets, resume oldc8, or rebaseline GT/ledger.

## Sessions 18–20 (Codex, 2026-12-10) -- resource events and whole-colour taps

- Local source commits c66076b30 (finite self-untap events), cd9458339 (independent pinned-retap colours),
  a7b008ac5 (initial yield-window colour priority + creature-only bundle identity). All default off for play.
  Validated remote checkpoint is124779331; push this batch after current checks finish.
- c660: explicit pure self-untap K compiles to private one-invocation steps; public plan/actions stay unchanged.
  Initially tapped plain sources are inactive until a declared return. Native target pre-tap receipts run before
  the shared automatic tap. K1/2/3 and strict+SAFE prove the previous K2 false negative. >250events Unmodeled;
  repeated compound Staff/pump and loop sentinel remain open. Build69 failed layering, fixed by core callback;
  no stale tests used. Focus34/822, full4781/3852622 pass,144audit all outcome/cert totals unchanged,96off exact.
  i20 SHA1ec8bb73867f8b27498e0adbe563e6f6f4c497959ffb3a638c3bdf1479fd53ae; events71.json.
- cd9: separate whole-colour choices for each pinned tap, using existing choice kind/domain. Engine witness
  needs Alchemist6U then6G; old A refuses, new direct augment passes strict+SAFE. One tap cannot split G+W.
  Focus35/852, full4782/3852652 pass;144audit unchanged,96off exact. i22 SHA
  a6af2e7005d108feb6254bf0cbba44ef2f7d5eeed4b2292dbac1f1118b27e5e2; colours75.json.
- Separate held-out pools ip500events72 and ip500colours76 each complete27jobs/13500games, engine/wrapper0.
  Every win turn unchanged vs previous. Events changes AAaugpc finalfps950162/950447 only; colours changes
  no finalfps, but AAaugpc digest/work differ (do not claim all intervening gameplay identical). Neither slice
  demonstrates a selected-game speed gain. Whole ideal CPU roughly -0.3%..+29.2% vs off. JSONs retain deck rows;
  report22–23. Earlier eight Elves T4->T3 gains remain; a7b closes AA +.002 below, Mirror +.002 remains.
- a7b: new exact blue WG->Nourish->Galvanic witness passes engine but old direct A refuses: early G pips
  outrank blue despite default late yield window. Priority now uses future pips in that window, keeps all
  candidate colours. Sage restricted-source branch now sets canonical one_colour; mixed WU rejects, mono2U
  pays. Characterization78 is intentionally red: blue false-negative + Sage false-payable/H4 failure.
- i23 SHAa303062dacea857e5250f2dbecc5b620ccd1ae4d028c145a4116edf39a9f2718. Build79/80 pass. Added SAFE test
  initially failed because it used empty native script, then diagnostic step labels; corrected to production
  per-step conversion/bill labels. These are test-construction failures, not established production failures.
  Build83 own73157rc0, focused37/881 own05ce37rc0. Full83 tool14712 ownrc0:4784/3852681 pass (full80 failed the known test setup).
  pc8semantics80 own81938rc0:144games18jobs all wt/fp/non-timepc match i22; kcx/pfu/unscoped0. 96off own78212rc0
  exact. ip500semantics81 tool4299 ownrc0:27jobs/13500games, AA950077 T6->T5 in both augmented arms; every other
  wt/finalfp matches i22. AA mean4.908 equals off, Mirror still4.176 vs4.174. Whole ideal CPU -0.5%..27.2%.
  semantics80.json / semantics81-quality.json and report24 retain evidence. Heavy lock now free.
- New reference83 tool10160 RUNNING; safe73 passed145trees. Windows124779331/48626532054 PASSED, watcher16138
  ownrc0; fodder48601671879 PASSED44044rc0; bb queued cancellation51510rc1. After push inspect/watch new CI.
- Next measured analyzer work: stopped oldc8/run.1.err gives exact AAseed30005001T4 board and missing
  Staff/Nourish/twoArbors, Stroke/Nourish/Feed/twoArbors lines. Use direct fixtures plus menu admission,
  not another broad oracle-budget escalation. New LOCAL UNCOMMITTED test_aa84 proves PlanCertificateScript
  passes, then desired menu assertion fails (17assertions,16pass); Build84 own32673rc0, test rc1. Production
  source unchanged from a7b. Investigate odometer/admission before changing A or old payer. aa_late35 capped.
- B's one early-cheapest-untapper fallback and C/E cycle ruling remain pending USER answers. No B encoded.
  Fresh source birth/outlets, nonpinned colours, yield growth on pinned retaps, compound loops, banked Clue,
  explicit continuations, unmarked-payer rollback, quality and CPU remain open. Goal ACTIVE; no adoption,
  GT/ledger/reference edits, primary push or oldc8 resume.

## Session 17 checkpoint: validated fixed ideal, full measurements complete

### Source and result

Latest source commits: 015491163 (immediate diagnostic proof), 2f86cb349 (A-only execution),
d3d286d37 (one general resource priority), a0818c655 (diagnostic step identities). Through bb18bb7ee
was already pushed; push the new batch normally after the reference scan. No adoption or default change.

Global ideal i15 is rejected: five slower games, four persist at depth8 / unlimited budget.
See report §19 and ideal54-quality.json. The A-only correction restores four; the general default priority
restores the fifth. Both old-admitted execution and fixed/human orders remain preserved.

Final production source i18 / d3d286d37 SHA256:
b7037c77d236f1844e99741930adeb9404d049d6db4126a5d7a9ac4999cca401.
Focused32/736 and full4779/3852536 pass (48905 rc0); pc8priority62 completes144 games /18jobs,
zero key/prefilter mismatches (89405 rc0); 96 all-off identity exact (48707 rc0).
The complete ip500priority63 pool is27jobs /13500games, wrapper61008 rc0. Every off/augpc wt AND fp
matches i15. Ideal has no slower game vs augpc and eight Elves T4->T3 wins. Existing AA/Mirror +0.002
regressions vs off remain. Whole-prototype ideal CPU overhead ranges1.2%-31.6%; report §20 has deck rows.
Both existing AA077 and Mirror363 regressions recover at depth8/unlimited; tool33719 rc0, four games.

Elves seed30000005 /gi5 T2 oracle replay: two ORDER drops normal -> zero ideal, no cap/unmodeled,
both T3. Final marked certificates0/2 ->2/2. See priority62.json. Do not claim full-game cleanliness.

### Ordering census and decisions

All census48/56 jobs finished with plain identity true and own wrapper0. Cross-version full-shadow
records remain UNALIGNED; their gained/broken counts are invalid. Immediate strict proof on each same-query
fallback now supplies valid within-query witnesses without a new paired serialization harness.

Fresh priority64-proof completes270site+270plain games, identity true, wrapper7675 rc0.
Proofs:7810pass,62short,129long,109pay-failed,270tap-refused; failed proofs excluded. In2+enabler
signatures:n1473960,ideal359215,other8329,none1106416,verified7807. Uncached query witnesses, not games.
B-eligible signatures:n62137;1372 verified witnesses;1075 printed orders move only one untapper earlier;
782 match cheapest untapper before first Aura. No B fallback encoded. User async review is pending for that
single extra attempt, after ideal failure only. The separate compound C/E cycle ruling is also pending.
Do not infer approval from elapsed time. Continue independent resource-event work.

1055 older records have unchanged printed names. Diagnostic-only i19 /a0818c655 keeps step identities:
SHA af2b630cfda4ee94081e03d477b38399e77f51ffafe417d8def81f7fe1bbeca3.
Build67 and focused32/736 pass. orderids67 (19215 rc0) two site+two plain games, identity true,
951 passes all change actual order,21 retain identical names. No same-order retry in that sample.
Legacy parser still counts7810. Do not generalize the21 checks to all1055 older ambiguous records.

### Next work and session checks

Implement the first finite internal-event slice in mana-resource-events.md: separate repeated payments and
untaps on the time axis, retain one declared action, and serve the witness before a resolver's automatic
pre-tap. Prove exact strict+SAFE replay before widening verdicts. Fresh tokens/outlets, revealed-card
segments, direct colour choice, Cyclone admission and unmarked payer rollback remain separate gaps.
Keep budgeted quality and CPU visible. No cast permutations in play, no GT/ledger edits or old c8 resume.
The goal stays ACTIVE; this is a validated milestone, not full-gamut completion.

Reference scan67 passed all145 checkouts/worktrees; tool27157 own exit0.
Windows ea493ee74 run48601671879 is IN_PROGRESS (watch44044), bb18bb7ee run48611060282 is PENDING
(watch51510). Inspect after the new push and start its watcher; preserve each watcher's terminal exit.
Composite9c run48590533129 passed with81787 rc0.

## Historical Session 15/16 checkpoint: ideal order and Aura-grown untaps

PUSHED: fodder source ea493ee74 / report d2dffe14a. LOCAL commits41976da64 (ideal-order prototype) and
c9e3cbb78 (paired-arm report correction) await push. Current uncommitted Aura/trace work is later than those
commits. Source i12 =41976da64, treeeb3d91cd33784a13872742e9a7a0804aeee79c3c, SHA256
6e1240719a6d9e63a455d14a8162f500901cc82637243a6553bde7e320d1c58e. Default-off MTG_MANA_IDEAL_ORDER has one
EngineFlags reader and a pooled-arm slot. Shared stable topological constraints serve A and both apply worlds;
old generic A hoist/cheap reorders are disabled under this lever. Fixed queries stay fixed. Non-cast actions
and alternative casts are barriers. Conflicting sections stay unchanged and give A Unmodeled.

The compound C/E cycle (WG on tapped host, Overgrowth on untapped host, Sol Ring) is pending a USER answer
via async question. Do not choose a priority without it. Basic independent A-E work continues. No B fallback
encoded. Verified fixture: tapped Forest, untapped Mountain +Coast, Trace@Coast and Cloud. Cloud first uses
Coast U +Mountain, then returns Forest +Mountain for Trace. Trace first strands Cloud. This example was shown
to the user; the full census leftovers must still be measured before a fallback proposal.

Build45/46/47 succeeded. Initial46 strict/SAFE fixture failed because the direct augment route chose green
for Alchemist (three G pips versus one U), while full-choice solve proved blue pays. The corrected all-green
fixture isolates ordering. Final47 focused29cases/649assertions and full4776cases/3852449assertions pass,
tool98048 rc0. pc8ideal48 completes18jobs/144games (67602 rc0), no win-turn change, seven fps changed,
kcx0/pfu0, no board mismatch. Final cert totals augpc asks2109/pay2097/pass2069/fail28/old59/rescue53;
augideal2071/2071/2055/16/30/28. Different candidate populations: fewer failures do not alone prove recovery.
The72 augpc games exactly match i11; 96-game all-off identity also exact (52731 rc0, small-lane2threads).
Canonical summary logs/mana-proto-a/ideal48-audit.json. Inplay reports now use the first arm as baseline if
`off` is absent; earlier no-off reports printed zeros without a comparator. Re-rendered pc8ideal48 reports
its seven real fingerprint changes. Historical manifests remain exact, treating only missing ideal=false
as equivalent; resume preserves their original flag dictionaries.

LIVE big chain: tool28456, s8/ideal_census48.sh, under heavy lock,32workers/40GB, i12. Runs baseline resource
and same-board diagnostic alias resource-ideal on the original corpus (Sea200, EDF/AA20 each, Jumbo/Elves/Niv10
each), sample4, ORDER_SEARCH1; each gets a plain identity arm. Alias forces ideal only within Solve, restoring
it afterwards, so ordinary game boards stay identical. Scratch is this worktree's build/scratch/mana-shadow/
ideal48-*, not the primary scratch; driver logs in primary s8/ideal48-*.log. Baseline EA finished identityTrue;
baseline Sea engine arms finished and Python is still producing its large report (~23GB RSS). Do not restart
or use a second big engine while the chain can launch its next phase. Two-slot small checks beside it are allowed.

Current uncommitted generic source extension admits a land into an ETB untap when all its in-line Auras have
arrived. Its second tap includes those bonuses. Future-Aura windows remain excluded. Classes prefer largest
yield first, with the same existing untap-select domain. No new choice kind or cast-order search. A strict/SAFE
Trace ->Cloud ->Displacer fixture pays on Coast/Mountain/Forest, and a future Overgrowth cannot pay itself.
Initial i13 build49/50 passed full4777cases/3852475assertions (74309 rc0), but audit pc8aura50 exposed18 extra
failed EDF certs (950006) and four lost normal-augment rescues, despite unchanged game fps/wts. Exact trace
edf6-aura51-trace confirms two Clouds naming an untapped land at the second receipt. Fixed the general chain:
EVERY source tap precedes its next untap, including intermediate taps whose mana is banked or unused.
Native diagnostic ordering lines also now show the ACTUAL failed ideal as `plan=`, with raw `input=` retained;
legacy raw-vector comparison misleadingly printed empty moved groups. mana_order_cases.py accepts both formats.

Final build52 succeeds (28221 rc0); focused30cases/687assertions pass. Frozen i14 SHA256
010c37aa0166dba74e2a128cd776c6cc3fbe75dbbe073d5ddb184015cd85e627. Full52 passes4777cases/3852487assertions (68515 rc0). pc8aura52 and EDF15 after52 both finish rc0, all144
audit games unchanged and checks0. Intermediate tap forcing removes the18 extra ideal-arm cert failures.
The class ordering still replaced four normal-augment proofs. Final53 preserves legacy classes first outside
the ideal experiment; focused30cases/687assertions pass, pc8aura53 completes144games (81878 rc0), all fps/wts
and ALL final cert counts exactly match i12. No new failure or lost rescue in that audit. Source b7f5d18cb,
src treeec1e2263b5c63c4973c3e73f238a02db0e08c58a. Frozen i15 SHA256
62b99459b4c3e159824282f82fca464956fbe2eaa0c313f48f87a452aae33166. Full52 precedes only that legacy-first
class-order correction; final53 source has focused tests plus complete144game audit. i13 remains a rejected
intermediate snapshot. Do not call its extra failures validated recovery.

Cost-mode focus ideal-edf15-cost53 passes identity (21485 rc0); mana_shadow.py now ignores solver_* five-value
fields when reading three-value site metrics (commit6d1cbcf42). Cost mode avoids million-record reports but
omits certificate replay: use it for future order counts/CPU only, never universal certificate success.
Queued big held-out ip500ideal54 (tool70031) after census48 under same heavy lock: i15, nine decks
x500x off/augpc/augideal=13500games, nproc32/40GB. Compare off/augpc to ip500fodder43, ideal vs same-poolaugpc.
New reference safety scan references_safe54 (tool51234) is running. Inspect own exits.

Windows9c5c7ee4f run48590533129 PASSED, watcher81787 own rc0. Fodder ea493ee74 run48601671879 is now building
(watch44044).
Neither validates41976da64 or the new Aura source. Reference scan references_safe43 passed all145 trees,
own79167 rc0. Before ending, run/check the required safety scan and update handoff. EDF15 full shadow comparison is UNALIGNED (165930 vs166231 records); do NOT use its gained/broke totals.
Need a diagnostic alias that runs normal/ideal solvers on each identical query in ONE callback, with exact
paired proof/route counters and only changed examples. This can reuse the existing shadow harness; avoid a
new frozen-state serialization format. Ordinary cost mode skips certificate checks, so paired proof mode
must check the two returned witnesses itself if combined with that mode.
Next: finish/push the
validated ordering/Aura milestone, finish the census, surface B leftovers before encoding,
then held-out quality/CPU and structural internal events/continuations/source bindings. Existing AA/Mirror
regressions and few-percent CPU target remain unresolved. Goal stays active; no adoption, GT/ledger edits
or old c8 resume.

## Session 14 checkpoint: sacrifice-fodder resources

The source now models existing fodder and cast creature bodies through canonical LiveSacPayOutlet /
IsSacPayFodder gates. Tapped/new bodies are one-use sources. Hand copies can be skeletal; instantiate the
printed body from its definition and bind its actual hand-copy id. Live outlet identity, reserved bodies and
staged hand copies enter the memo identities. Unsupported counted-source interactions retain ordinary-mana
proofs while withholding the problematic fodder supply. Action-owned sources/victims are conservatively
withheld for the whole line. New outlets and token identities remain open.

The selected outlet has an explicit retirement choice. Normal direct solve keeps it to the final bill;
only failure tries earlier payment positions, all other choices fixed. Bodies must exist before that cut
and be converted before it; mana can float afterwards. The script eats the selected outlet last within
that payment. This is a NEW bounded extra-search site (`outlet-retire`) for user review. It is inside the
existing default-off prototype. No cast permutation search was added.

The exact Goblins seed30145054 /gi145054 T2 probe is now uncapped with ENUM-GAP1 off ->0 augpc. All four final
certificates pass strict+SAFE checks; both games still winT3 with identical final state/digest. Initial test
fixtures failed because generic GameState defaults disable the canonical outlet through reanimation traits;
corrected fixtures assert the live outlet. The first real replay still failed because skeletal hand cards
lost their Goblin subtype in the model; the fixed fixture reproduces that runner representation.

Frozen i10 (build43), SHA256836ab5dc00ab42e0b62129adcb23f615f3d5fc2369c8151ac9fbab522000a41a:
full units4773cases/3852348assertions, tool49247 rc0. Matched pc8fodder-old42/new43 audits complete18jobs/144games
each, tools10055/80423 rc0, every win turn/fingerprint identical, kcx0/pfu0, board mismatches0. Final-plan counts
unchanged: asks2109/payable2097/pass2069/fail28, olddrop59/rescued53. These are not all certified candidates.
ip500fodder43 completes27jobs/13500games (nine decks,500 x off/augd/augpc),32workers/40GB, engine+wrapper rc0
(tool52766). Every game matches prior i6 results (ip500composite34 plus ip500sacbase40). 96-game default-off
identity is exact (ident_fodder43, tool82020 rc0). Retire fallback: Goblins augd485fires/677attempts/0.334ms,
augpc489/686/0.357ms, all other augmented arms zero; timings are physical steady elapsed including cert queries,
not isolated thread CPU. Whole-prototype overhead is still above the user's few-percent target on several decks.

Review then removed an incorrect restriction inherited from a sacrificed body's own tap ability: the outlet
makes that mana. Build44 succeeds (tool52640 rc0), focused26cases/563assertions pass. Frozen i11 SHA256
f24706149cd8a5e16acd081044ce318ddf30fb71b4d85982043e1ebc1911c999. Source commit ea493ee74, src tree432b530d55620232b027333b57db98bbc1c72a4c. Final-source strict/SAFE target replay passes
again (goblins_fodder44, own rc0). Full44 units pass4773cases/3852357assertions (80214 rc0). Final audit
pc8fodder-new44 passes18jobs/144games (26029 rc0), all wts/fps identical to i6 and kcx0/pfu0, no board mismatch. Large held-out evidence is i10, before this restriction correction, and is labelled
as such. Final reference scan references_safe43 (79167) is running. Windows d3331d05b run48571968680 passed
(watcher1848 rc0);9c5c7ee4f run48590533129 remains in progress (watcher81787).

Next: finish final-source checks, commit/push this slice with report§16 and inspect Windows; then implement
the approved ordering ideals and repeat the diagnostic census (case B fallback examples BEFORE encoding it),
followed by ordered internal mana events / new source identities / continuations and search-quality preservation.
AA and Mirrorwing regressions remain adoption blockers. Full-gamut goal stays active. No adoption, GT/ledger
edits or old c8 resume. Report§16 and logs/mana-proto-a/fodder43.json preserve the current measurements.

## Session 13 checkpoint: composite activation bills

Source `2e2efff2e` adds ordered extra bills within a declared action. Investigate uses the
shared FusedClueCrackCost policy and EffectiveActivationCost, so a funded operation prices its own activation,
then the fused crack, then later declared actions. Native scripts carry the distinct labels. The relaxed and
order-free bounds omit the conditional crack; a full solve that cannot fund it returns Unmodeled rather than
falsely declaring the legal banked-token case Unpayable. Banked-token certificates and library changes earlier
in the line remain unresolved. This adds no cast or payment search.

Initial source build/test `build_composite31.log` / `test_composite31.log` passes 23 cases / 485 assertions,
including strict+SAFE `{4},{2},{2}` execution and the four-mana banked case. Initial frozen engine i5 removes
the six EDF false-payable certificates: gi950003 final-plan payable117 ->111, passes stay111, old drops8 ->2,
rescues stay2, same T5/final fingerprint, kcx0/pfu0. Old-source matched focus is edf_three_composite32-old;
new traced focus edf_three_composite31. This is correction of underpriced candidates, not six new rescues.

Additional tests cover the relaxed bound, augment's optional refusal, scalar prefilter and the library guard
changing the memo answer. Builds32/33 failed on test-only misuse of Library's API (resize/clear do not exist).
test_composite33-stale.log ran the prior binary and is NOT current evidence. Corrected build34 and isolated
tests passed (23 cases /493 assertions). Full units passed 4,770 cases /3,852,287 assertions, own rc0
(`test_all34.log`). Seven-deck eight-game audits pc8composite-old32 / pc8composite-new34 both completed rc0:
all112 game win turns/fingerprints identical, kcx0/pfu0. EDF payable494 ->488 and passing488 ->488, six failing
certificates ->0; old drops28 ->22, rescues18 ->18. Other decks' certificate counts unchanged. This corrects
false-payable accounting, not six newly recovered plays. Frozen i6 SHA256
138ecb8dba6f5c98cc85a986310cf0e24b03da7f32b88b89807eedcc45b2262a; src tree
2727e89307d76e7e054e8000a621c70e91bae839. `ip500composite34` completed all21 jobs /10,500 games with engine/wrapper
rc0. Every win turn matches i4; only EDF gi950321 and950451 change final fingerprints in each augmented arm,
all stillT6. Existing AA/Mirrorwing quality blockers remain. 96-game off identity is exact (ident_composite34).
The bounded later AA probe (aa_late35, T4 only, 20-priced-second oracle budget) completes both games T4 but both
audits cap: one unmodeled macro and79 CAPPED-DECISION reports each. It is cost evidence, not a clean result.
The Goblins seed30145054 /gi145054 turn-2 probe completes both audits without a cap and confirms the old
Bolt/Stingscourger/Sniper fodder-sacrifice ENUM-GAP in current off and augpc; both T3 games have the same digest.
Report§15 records these results. Reference scan references_safe34.log passed, own rc0 (23975).
All scratch is under s8; no adoption, GT or ledger edits. Existing AA/Mirrorwing quality blockers remain.

## Session 12 checkpoint: whole-apply draw certificates

The opening census is committed and pushed as `dfba1ed72`. Source commit `0a039ac95` removes the blanket
`PlanOpensBreakpointForPayment` exclusion from both apply worlds. It still requires the existing strict
whole-apply replay and the SAFE replay on the original board; an explicit continuation remains Unmodeled and
an extra payment fails as ScriptShort. This is not general segment support: it admits a draw plan only when
the complete apply is already covered by the listed certificate.

Focused Mirrorwing seed 30024008 / gi24008 T2: APPLY-DROP 28 -> 0, with 24 now DROP-COVERED by another menu entry
with the same actions/resources. Plan audit passes/rescues 8 -> 12; do not call all 28 individually certified.
The game remains T3 with the same final state. Unit coverage also rejects a generic plan whose actual order
tries Anger before Gold Rush, accepts the explicitly funded order, and rejects an explicit continuation.
The isolated solver tests pass (`s8/test_draw29_fixed.log`); an initial version of that test used the generic
wrong order and correctly failed its SAFE preflight.

Frozen experimental engine `s8/mtg-i4`, src tree `effe053414cc5b9c58a71496d72f97824f5d4251`, SHA256
`d8ef0a3adb2a2580ff324f4766a004c198436b9947c02ea987958f4df7718a20`. Full units pass 4,769 cases / 3,852,245
assertions (`s8/test_all29.log`, rc=0). The six-deck 9,000-game comparison (`s8/ip500draw29.log`, rc=0) has no
win-turn changes against i3 in any arm; only Niv augpc gi950351 changes its final-state fingerprint, still T4.
The 96-game default-off identity is exact (`s8/ident_draw29.out`). Mirrorwing's 500-per-arm comparison finished:
`ip500mirror-pre29` versus `ip500mirror-draw29`, all off/augd games identical; augpc changes two fingerprints
and delays seed/gi950363 from T6 to T7 (+0.002 deck average). Therefore quality is unresolved. Budget diagnostic
`s8/mirror_budget29.json` completed on old i3 and experimental i4 (both rc=0): i4 returns to T6 at profile d6/b40
and explicit d8/b0. Initial commands with both value_play and an explicit depth were rejected before any game;
corrected manifests preserve the profile at d6 and use ignore_play_profile only for d8. A temporary bounded
trace found no change to the live root budget during certificate verification on the slower replay; it was
removed, and the normal targets rebuilt. No global budget change is proposed.

Fresh same-input opening followup `c12-t2-pc` completed 97 jobs / 621 games with driver and engine rc=0.
APPLY-DROP 28 -> 0; the other issue counts are unchanged: ordering 2, ENUM-GAP 1, ORACLE-GAP 2, UNMODELED 20.
65/69 decks have no observed turn-2 issue in this small sample, not a full-game clean result. Inputs/summaries
are preserved under `logs/mana-proto-a/conv12/`; report §14 records quality, CPU and the scope limits.
Next: remaining late-game mechanics and segment support, agreed ordering ideals, Cyclone's dig/drop admission,
and preserving search quality when the additional lines enlarge a budgeted menu. AA's prior gi950077 regression
and Mirrorwing's new gi950363 regression both remain adoption blockers. The full-gamut goal stays active.

## Session 11 checkpoint: bill labels and cast-source binding

Local commit `474ec4609` labels creature payments after the existing haste-tagged {C} take. It passes 25 solver
cases / 622 assertions (`s8/test_bill27.log`) and 96-game lever-off identity (`s8/ident_bill27.out`). Niv gi950004
safe certificates improve 22/24 -> 23/24; its physical-source failure remains. Saved binaries: `mtg-i1` = R11
source, `mtg-i2` = bill fix. No new flow demand or tap attribution was introduced by the label correction.

Binding commit `d0d5166fa` tracks the declared hand in realised order, choosing by name and staged expiry
as both engine cast worlds do. It stops trusting Action::hand_index for new source identity. The per-candidate
key includes all same-named source copies' ids and staging/expiry fields, so the augment fast memo can construct
the identical key without a whole-hand key. This can also correct a later FindSrc association, so verify gate
and prefilter checks and include augd in the final paired measurement. Drawn/tutored cards and other unrepresented
hand mutations remain subject to strict/safe replay; this is not a claim to simulate arbitrary zone effects.

Current-source targets built (`s8/build_bind28.log`). The solver cases pass 26 / 664 assertions. Niv gi950004
now passes 24/24 certificates and rescues its marked old-payer drop; six-deck audit `pc8bind-new` improves Niv
59/78 -> 78/78 and total rescue 42/49 -> 43/49. Other decks' counts and all 96 game final states / win turns are
unchanged. Key and prefilter checks both zero. Full units pass 4,768 cases / 3,852,229 assertions
(`test_all28.log`); 96-game default-off identity passes (`ident_bind28.out`).

Pooled `ip500bind` completed: 500 x six decks x off/augd/augpc, 32 workers,
`s8/ip500bind.log`, `inplay/ip500bind/batch.{out,err}`. That attempt hit its 16 GB RSS cap (engine rc=137); its
partial report was invalidated. `mana_inplay.py` now propagates failure, refuses incomplete reports, and resumes
every arm of an incomplete deck while preserving completed decks. The retry reruns all six Niv/Sea jobs (3,000
games) at 40 GB, `s8/ip500bind-resume.log`, with the same binary/settings. Its engine and wrapper exited zero.
The final report has exactly 9,000 records; every win turn and final-state fingerprint matches ip500s9n in all
three arms. There is no newly slower game; AA's prior slowdown remains. The incomplete-report
guard fails as expected, while the completed ip500s9n report still succeeds.

The old sweep's driver 197042 and child 197043 are absent. Coordinator commit `d3331d05b` explains that it was
deliberately stopped after a 12-hour completion projection; the updated original handoff asks for a smaller
current-binary convergence measurement after the ENUM-GAP diagnosis. Do not resume the obsolete c8 sweep.
Reference safety passed all 145 checkouts/worktrees (`s8/references_safe28.log`). Next: push the validated source
and report, inspect CI, and run a smaller current convergence measurement. Harness commits `3bb3ef732` and
`68a07cb42` retain only metrics from each job's completing attempt; a replacement with a missing metrics line
is rejected rather than patched with stale data. The original failed-child and incomplete-report guards also
pass, as does report-only rendering of a completed historical run.
Windows run 48558800241 passed (watch rc=0). Run 48568827261 was cancelled while queued, without any jobs
(watch rc=1); it was replaced by d3331d05b's run 48571968680. No adoption or GT edits.

The validated source and report are pushed through `edefba3ed`. Its Windows run is 48577349199 (watch session
34572), queued behind d3331d05b's active run (watch session 83696). Fresh turn-2 census `c11-t2` and certificate
followup `c11-t2-pc` both completed with engine/driver rc=0: 621 games per arm across all 69 decks. Admission-gap
reports are 11 off -> 1 augd -> 1 augpc; payer-drop reports 0 -> 41 -> 28. All remaining Mirrorwing drops contain
Ancestral Anger + Gold Rush, so breakpoint payment segments are the next recovery investigation. Elves has two
ordering reports; Cyclone one dig/land admission gap; Anti-Lifegain two oracle gaps; EDF 20 unmodeled tap-ahead
reports. These are sampled turn-2 decisions, not a full-game clean result. Report §13 and
`mana-current-convergence-scope.md` record coverage and next obligations; inputs and summaries are committed
under `logs/mana-proto-a/conv11/`.

The first marked-plan audit (eight held-out games on each of six decks) found 235 applied marked plans whose old payer dropped an action; 42 replayed with A's checked certificate. EDF supplied 12 of 40, Niv 5 of 49, Sea 25 of 55, and Elves and Jumbo 0 of 17 and 74. All 48 games had the same final state and win turn with the certificate flag off and on, so the sample shows a real capability at candidate applies, not yet a selected-game improvement. EDF's failing certificates often try to tap a land that the engine's deterministic Cloud of Faeries untap did not return; the resource model searches an untap selection the engine does not necessarily make. A successful flow is therefore only a proposed payment, and full replay remains mandatory.

That initial audit checked the oracle's strict hook, while the live `RealPayScope` safe hook also requires each
script entry's `what` field to equal the actual cost. The derived entries said `step N`, so the safe hook abandoned
them and the 42 were **potential** rescues only. The implementation now maps those labels to pinned bill strings
and preflights the safe hook on a copy of the original start board. On ten Mirrorwing seeds this changes the
oracle's `APPLY-DROP` count from 83 under augment alone to 56 with the corrected certificate path; 27 of 46 marked
old-payer drops passed safe replay. The corrected six-deck eight-game paired audit passed final-state and win-turn
identity on all 48 games, with 42 of 243 marked old-payer drops safely replayed during search. Its measured helper
time was 2.3% of Sea and 0.4% of EDF game CPU, with smaller shares elsewhere; the sample is too small and contended
for a quality or net CPU conclusion.

The precise untap mismatch is a choice coupling. A's `UntapSelect` explores a count vector over land classes, while
`EtbUntapLands` chooses the highest-yield *currently tapped* lands after the preceding payments. Which lands are
currently tapped depends on the earlier flow choice, so simply sorting A's classes by yield did not repair the
EDF sample (the experimental change was reverted). A later certificate-repair pass could let engine replay reject
an unfaithful untap candidate and ask A for another candidate. That search belongs at the final-plan payment
boundary, where the sample shows it is rare, with a measured retry cap; it should not multiply every gate query.

## Coverage boundary and design decision

A models common resource-time effects. It can return `Unmodeled` for dynamic effects, and its scalar prefilter must stand aside for any one-step model with `soft_unmodeled` supply. Otherwise the prefilter may reject a line the engine can pay without ever asking A. The Mirrorwing trace exposed this: all 748 augment asks in that game stopped at the prefilter before Gold Rush's Treasure was modelled.

Prototype D's engine replay is a strong certificate source for an unsupported mechanic, but its measured cost as a general enumerator check is structural: Sea +235% and Jumbo +9,550% estimated whole-game CPU, with 79.2% of its queries proving unpayability by an average 160 applies. D may be useful as a rare, explicit fallback after an A `Unmodeled` verdict, subject to an in-play frequency and cost measurement; it cannot silently become the ordinary gate. The complete mana-clean ledger, grouped by root cause, remains the acceptance measure for whether A plus a bounded fallback covers the full gamut at a reasonable development cost.

No adoption or ground-truth change follows from this scope document. The prototype branch remains separate until the quality, recovery and CPU measurements are available for the user's decision.
