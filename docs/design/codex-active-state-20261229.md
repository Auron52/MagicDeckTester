# Active deck workflow: Codex continuation

Updated 2026-12-29 19:38 UTC. Work and the existing goal remain **ACTIVE**.
ROOT is sole source integrator, runtime owner, native-result collector and pusher.
This checkpoint supersedes the chronological entries in the
[19:38 archive](codex-active-state-history-20261229-1938.md), which preserves every
prior command, source identity, review and evidence hash. Earlier full history:
[15:02 archive](codex-active-state-history-20261229-1502.md).
Original objective: [Claude handoff](claude-to-codex-handoff-20261228.md).

## Objective and continuity

Goal thread `01a2be46-8058-7091-9a4a-e610d6d5c9d0`: current-source PGO, final baseline
profiles, quality/cost/recovery/Codex-play/GT/viewer gates; land Planeswalkers,
Curses and Triple Triad. Cantrips/WildPair already landed. Then authorized
Coin/bucket/keep work. Donate K17 comes only after all five landings, a repaired
FULL order and USER acceptance. No early exhaustive keep/value generation.

All four same-Codex agents are active: ROOT, first standby `continuity_backup`,
fallback/reviewer `curses_resume`, Triple verifier `triple_play_s10510003`.
One active owner; no simultaneous writes/runs. Backups take over the SAME goal
only when ROOT ends/inactive. The host scheduler was tested and lacks repository
access: closed-host continuation is unavailable. Active-session timers, completion
cells and acknowledged backups are verified. Keep this turn active; a started
process or a status update is never completion.

ROOT ownership timer1526885/start16718807: actual19:33:32 fire audited19:34:13,
fresh ACTIVE goal/all4/exact19 current+closed-phase identities, clean W3/W4,
5908 W4 input hashes, protected hashes/references stable, normal PSI/ownedSwap0.
Journal: `build/scratch/codex-root-resume-20261229/ownership-audits.jsonl`.
Next ROOT ownership20:03:32, separate two-hour status20:33:32.
Backup1477214/start15462477 audited19:24:38; next19:44:11, separate21:04:11.
Curses1316224/start14370717 audited19:22:47; next19:42:16, separate20:59:41.
Triple timercell3 verified19:18; next audit by19:48. Backup file relay1012 and
Curses active relay1591 observe exact identities/markers; never consume ROOT natives.
No actual context/subagent_tokens counter is exposed to Curses; cumulative goal
usage is not that metric. Apply the250K handoff trigger when actually observable,
never invent an earlier threshold.

## Current source and actual W4 build

W3 `.claude/worktrees/triple-dig-lazy-20261229-codex`, branch
`codex/triple-dig-lazy-20261229`, clean/pushed/frozen3e19c4f92f12f013a184fa886c5c33bc1d12bd2b,
source f2f9ce82f54cc8adccaaba9dfea020221fa0262c. Preserve its source, dependencies,
PGO binaries, profdata and actual active Curses evidence unchanged.

W4 `.claude/worktrees/curses-upkeep-search-20261229-codex`, branch
`codex/curses-upkeep-search-20261229`, clean/pushed81534bc0ffab096267c08c6d62a2b8c706ac1707,
source61ec964d9cba4a29bb6a5cef1339f92a7d23d533. ROOT created it from3e19 to fix
required viewer/rules findings without altering W3. Never start a viewer here.

W4 commits:8d8c90946a fixes the audit's loyalty set precedence and adds elk_transform;
2674ccdd1f adds Misfortunes search/fail/shuffle as a distinct searched and human
choice, including empty legal menus;81534bc0ff corrects the provider comment.
Decline remains no-search/no-shuffle. Failed search never closes later puts.
The obsolete forced-later-fetch suffix trim is removed. Full names/failure/decline
exist in the unpruned arm, provider pruning removes only USER-approved decline.
Existing4-bit pin checked capacity is14names+failure+decline15; current database
has7Curse definitions. No silent cap/drop, new flag or invented USER ruling.
Human replies retain candidate indices and -1; serializer adds search_fail:true,
viewer uses text-only failure outcome and accurate history/decline labels.

ROOT read/rehashed the complete19-artifact Misfortunes proposal; independent Triple
static review found no production blocker. Full fold proof and cross-source replay
limits are in `build/scratch/codex-misfortunes-fail-to-find-proposal-20261229/`:
PREPARATION3a99633f3643c2df1b631774480760ce433fb45ce85c56b3865f87d8c719a4f6.
The new choice can change play/breadth/cost; no neutrality claim. No old-source PASS
certifies it. Earlier Misfortunes gap was explicitly provisional, never USER-accepted.

Actual canonical build scope `build/scratch/codex-curses-failsearch-build-20261229/`:
release8fc6643300dea44285c6f8736af2fa39fa80b3addbd98a4feeeaa82ff0442fae,
5908source/deck/cache inputs and5recipe hashes. Original R3 guard/supervisor/blocked
child copied byte-identically; driver only binds W4/local lock/cache/timer.
Exact outer command, cwd W4:
`bash /workspaces/MagicDeckTester/scripts/box_lane.sh --slots 2 --cap-gb 4 -- taskset -c 20,21 /usr/bin/python3.12 -B /workspaces/MagicDeckTester/build/scratch/codex-curses-failsearch-build-20261229/build.py`
Driver invokes ONLY `bash ./build.sh release -- --target mtg mtg-analyze mtg-triple-dig-lazy-test mtg-triple-gi67-diagnostic mtg-test`.
Actual STARTED19:22:18; driver1749244/start22049578, ownedroot1749353 andguard1749354
bothstart22051579; outer box_lane1749231. Separate W4 Linux-volume output/local
build lock preserve W3's own ongoing global leases. Two compile jobs/CPU20,21 are
measured RAM/small-lane exceptions; full fresh host affinity32. Whole owned8GiB,
soft2048MiB/fresh14GiB/floor6GiB/ownedSwap0/hostgrowth64MiB, unchanged R3 PSI policy.
Compile95/502 at19:37:54, no abort. No build/C++PASS yet.

**Native73997, completioncell2415 ACTIVE; ROOT sole consumer.**
When cell completes inspect `load("w4_build_native_result")`; never consume native
separately. Timer1748782/start22042120 armed19:20:43, nextownership19:50:43 and
separate2h21:20:43; native54392 sole relaycell2412 ACTIVE. It closes after DONE.
Backup acknowledged exact new identities/markers. After actual build collection,
write true NATIVE-COMPLETION.json (native73997/cell"2415"/actual exit), wait watcher
closure, then run external ROOT helper `close_w4_build.py` SHA
911df3e7e6d49a6cd0e62fc6c86a2d6783a8c69b40043c9e06ca9cfcb9ee05e0.
It rehashes all inputs/binaries, actual compiled deps, samples and all exact closed
owned identities. It is OUTSIDE frozen runtime recipes and remains UNRUN.

Actual pure checks: loyalty4tests PASS, Misfortunes mapping2tests PASS, real jsdom
`tutorPanelHtml`/commit history fixture PASS including empty-menu option/index/
legacy sentinel/no image/accurate decline. No engine/server was run by fixture.
All3 current-source static viewer audits actual0/no unmodeled oracle advisories.
Receipt `ROOT scratch/W4-PURE-AND-STATIC-TESTS.json` SHA94ce819a598e58ec8ca3eb068a88b55755a5f9f886215ee22b8b57c26117530b.
Actual Curses cost audit0:14costed/14compared match Scryfall; offline fields0:
1145cards, no hard mismatch,24existing allowlisted divergences and existing oracle
text advisories retained. Receipt `W4-CARD-AUDITS.json` SHA
d78dfc64e91a81f9d1f5e8be156dd60ad0322ad86400122b4f9a349f856c4cd4.

CI watches ACTIVEcell2431, sole consumers native54702/run52594960011 (2674ccdd1f)
andnative64590/run52595468412 (81534bc0ff), `gh run watch --interval 60 --exit-status`.
Inspect stored `w4_ci_<runid>` and actual per-OS results when done; pivot on red.
No Windows result yet. No CI wait blocks local work.

## Actual old-source Curses Stage4 still running

Scope `build/scratch/codex-w3-stage4-longtail-20261229/`, config7e7a59df4cd67ae76505bba3fcdda068965c1ba423227530a5d4b77ec7a9e05d,
source acceptancef2006e12516d34527081fb33e19f7ba0407d658d989e06142d4f7f3604ec2710.
Curses activation3542a7f64f65c8a66284239aacfc1023eaf03cd9618d4a0856ceb057d8c83aaa.
Runner1739773/start21809152; **native19101/completioncell2339 ACTIVE**, ROOT sole
consumer. Cell stores `stage4_curses_native_result` on actual collection.
Three armed watchers1739758/1739759/1739757 allstart21808675 (ownership/status/completion).
Next row ownership19:41:49, separate2h20:41:49. ROOT audit helper is external
`audit_stage4_live.py`; handles global or explicit per-row fire file and W4 build.

Provider PASS; all1000/d5 scoring complete/profile written; cost NO_COST_INTERACTIONS;
400/d3b10 discard evidence complete. Conditional40/d3b0 census39/40, onlygi29 pending.
Actual native1740579/start21827678, worker1740611/start21827693 advancing CPU;
analysis ownedroot1740266/guard1740267 bothstart21819110 remain live. Memory/PSI
normal, ownedSwap0/noabort. Do not cancel or edit source/recipes/settings.
Actual log `W3/logs/discard_analysis/Curses/shed_census/batch.err` has `[win] job=... gi=...`.
Do not mistake absent unpublished batch.out for failure. Further canonical conditional
branches and terminal verification remain owed. No Triple/PW row activated.

After actual2339 collection write true NATIVE-COMPLETION.json then let watchers close.
Run external ROOT `close_stage4.py` SHA
f7a3e660730654d4836c22a1f66c6c26ca2a193ee92bb016d56f2cc011a8d4f0.
Requires true native0/typed all3DONE/noabort, exact products/settings/rawdiagnostics/
resources/input/binary closure and profile-only asset delta. Immutable review status
ACCEPTED_BASELINE_PRODUCT_ONLY is OLD SOURCE after W4 fix; never adopt it as current.
Do not automatically activate old-source Triple/PW. Preserve W3 evidence unchanged.

## Next work, in order

1. Collect/review actual W4 build. Seven fresh verification constructions exist,
   UNACTIVATED: `codex-curses-failsearch-verification-construction-20261229/`,
   PREPARATION09e3d2b4c5a0902527d970f2cdb44e1a60ed9f59bc76e21e98c3e7358aabb0c1.
   ROOT read all runner deltas and rehashed35 artifacts. All21 R3 helper transfers
   byte-identical. Run Misfortunes focus first, then original default/eager/unsearched/
   explicitON/full units, then exactgi67 seed23261297/gi67/d5b20/T8. Fresh CPU20/lane1/
   cap8/fresh14/floor6/soft2048 allocations, releases, completion/status timers and
   actual binary hashes remain unset. No old outputs copied. External ROOT helpers
   `prepare_w4_unit.py` SHAde5641bfce7120f6509d1a72e808c92c108bea54e38da44872074e9da2febb8c
   and `close_w4_unit.py` SHA6be04a3a20cc8aea06001cadd6bbf173fff99a4e0c7b76d4f5409751ff97287f
   are AST-checked and UNRUN. Keep every failed attempt; fix causes, no cap-raise workaround.
2. Fresh W4 bootstrap construction already actual0 (native74844):
   `codex-w4-source-bootstrap-pgo-20261229/` contains exactly11 unchanged reviewed
   recipes plus truthful CONSTRUCTION. Proposalb5f459ff09026002d2e77d41e5cab92bf9a247157cb67641dbc900885795e5d4
   fully read/rehashed. No pins/config/acceptance/resources/preview/watchers/activation.
   After real build/unit/gi67 closures capture actual W4 source plus changed viewer,
   WHOLE assets and actual prepared/compiled deps, fresh tool/PATH/interpreter/cache,
   source acceptance and exact closedIDs. Use canonical noarg whole-suite preview,
   ordinary ./build.sh pgo/fulltraining, compile2/full fresh-affinity workers/14GiB/
   soft2048/fresh16/floor6/R3/no fit claim. Retain exact TailBoxLease checks if inherited
   USER box lease persists. Do not queue forever behind an own old tail: inspect the
   actual blocking lease and use the existing longtail CPU rule only with concrete,
   reviewed fresh proof; never change USER settings or a frozen running recipe.
3. Serial NEW-source Stage4 Curses20261229/Triple20261230/PW20261231. Rebind fresh
   source/bootstrap/assets/inputs/resources; old W3 scope is not editable/reusable.
   Canonical1000d5b20, cost200x2 if relevant, discard400d3b10 plus canonical conditional
   census40d3b0 and A/B4000d0+800d3 each; explicit full workers/no skipped diagnostics.
   Default static keep min1/max5/playable0/stop4/twodrop/defaultcolors/no required,
   threshold-1e18 and exact4profilekeys. Strict raw/native/typed completion proof.
4. Adopt ONLY three reviewed profiles in one linear commit. SECOND ordinary
   final-profile PGO with whole assets/noarg/fulltraining; bootstrap is ineligible
   for formal use. Preserve old immutable runs/binaries/deps before any overwrite.
5. ONE amended formal pool:11212jobs/11650games,11200quality+450canonicalcost,
  1600pairs/6components. Reuse original400ON eachPW/Curses/Triple/FiveColour, append
  1600OFF. Preserve original jobs/order/settings/ALL sidecars; FiveColour actually
   ships d7b40. Every searched slower case gets b80/b320/d8b0 recovery; each deck
   net<=0, no cross-deck offset. Shared Hinata canonical cost <=.65, no extra control
   or cost batches. Then24K5c2/deck, Codex-play/viewer/order-unpruned/miner/discard,
   GT/all-tier membership/landing. Full preparation/proposal hashes and limits are
   in the19:38 archive; actual formal factory/capture/activation/runtime UNSET.

## Protected inherited work and PRIMARY

Never signal/unlock/restart/retune USER shell737432/start10125292,
controller738193/start10128183, worker1669191/start19945512. Original source Release
400game d3b10 discard tail, threads1/affinity0-19/cap18/admit25 unchanged. CPU
advancing; stage4.done absent. Shell/controller inherit FD9 FLOCK EX on
build/claude-box.lock dev2128/inode1311483; fdinfo PID0 row omitted by lslocks and
/proc/locks. /proc/1/fdinfo inaccessible: no all-/proc visibility claim. If roles
change while leased, reviewed helper stops ONLY our new work. Take normal EX if free.

Viewer749450/start10229910 stays PRIMARY; never restart/reload unfinished game.
Primaryclient SHAb204f6e6ec05a5da74c306a412bdf3cbb2f63e4ff5bf94234cf363d0022c4901,
userbench SHAc3881193ecb4f7d70ab178b974dcd797c24064254fac0d4a05f1ca8b28403ebb.
Preserve modified test/ref_bench.json and untracked build.lock/run4.pid/decks/Curses/
decks/Planeswalkers; never stage/revert/move them. References scanner native62941
collected0 at19:25: all protected onorigin/autosave, references status clean. Commit
and push new references immediately in their own tree, never move/delete/revert.
PRIMARY branch primary/phase-1-2-20261228, last pushedb09c4efc35 to existing
origin/wip/cantrips-ckpt-20261228. Batch later checkpoint pushes with meaningful work.

Ordinary viewer plans cast and resolve one spell at a time, required card choices
stay interactive; no automatic self-response. Upkeep defaultOFF/deck opt-in BOARD
plans/Braid of Fire. Future explicit in-response belongs to1v1 control Enchanted
Evening work. Donate was NEVER accepted OFF: repair and show FULL distinct order,
one item per line, get USER acceptance before post-five-landings K17. W2 Donate
repair dirtyTurnSolver remains HOLD/preserved; see archive for exact witnesses.
