# Donate K18 preparation

## K17 (Claude, 2026-12-19) -- PREPARED, NOT LAUNCHED

Branch `wip/donate-k17-20261219-claude`, worktree
`.claude/worktrees/donate-k17-20261219-claude` (from `origin/wip/donate-k18-20261216-codex`
51559aa29). The K18 and the 2026-12-15 Codex worktrees were not touched. The K18 scout archive is
unchanged.

USER 2026-12-17 12:44 UTC (verbatim): "Finish Triple Triad readiness FIRST. Then seek easy Donate
provider prunes to improve normal play cost, check quality/cost and adopt supported changes. After that
run Donate generation using 17 buckets: combine Memory Lapse, Thoughtseize, Toxic Deluge and Innocent
Blood." USER 2026-12-19: "If you run out of Triple Triad work ... then you can feel free to continue the
Donate mulligan profile with the settings discussed."

**1. Easy provider prunes: none left; src unchanged.** I reviewed the existing evidence in
`analysis-Donate.md` and `donate-branching-profile-2026-12-11.md` without running new trials:
- Sound folds: "none left of consequence" (PERF part 2, Step 2). The F3 put-back mirror never fires
  (`groups=0`). The node-level mirror is already discarded by post-apply dedup (577,884 of 1.34M
  children), and a pre-apply fold would leave units unchanged. Gitaxian Probe's pay-life/pay-U twins are
  already folded by `SubsetPhyrexianDominated`. Ordered put-backs over an unshuffled library are real
  breadth. Exact repeated plans are 0.2%. The cross-list main-2 fold (`MTG_XTURN_M2_FOLD`) removed nothing
  and was deleted.
- Already adopted: control-cast pruning (Thoughtseize and Memory Lapse are omitted; Innocent Blood and
  Toxic Deluge are offered only with our Persecutor), the Brainstorm single pair, the Dig first-two
  pairs, `MTG_NESTED_EXH_PUTBACK`, the Donate-target land omission, the echo-pay restriction and the
  upkeep-exchange dominance order.
- Already rejected (measured): the Donate target restriction (+10.7% d5 CPU), Deluge X restricted to
  0/lethal (+1.9%; +19.8% combined with the target restriction), Ponder keep/shuffle, Preordain
  keep/skip, the main-2-only, main-2-on-damage, Persecutor-presence and draw-aware second-main gates,
  keep buckets with or without the bucket restriction (blind losses, 3.45x and 4.85x cost-gate
  failures), and Brainstorm plan grouping / state-conditioned / discard-ranked variants.
- Normal play already passes the cost gate (final-source PGO 1.57x Hinata; six-worker regression
  2.33x). Generation rolls out at d1/b1, where nested-lookahead prunes have little to bite on.
So src stays at the frozen tree `82fe9c4c`, and no build or validation is owed.

**2. K17 bucket policy (commit bc2cc5be2).** `Donate.buckets.json` now has one merge group: Memory
Lapse, Thoughtseize, Toxic Deluge and Innocent Blood. The four K18 `keep_apart` pairs (Deluge/Seize,
Deluge/Lapse, Blood/Seize, Blood/Lapse) were removed because every one names two cards now in the same
bucket. That Persecutor-removal separation is exactly what the user's merge gives up. Abyssal
Persecutor keeps its own bucket. Policy SHA
`1a406e2a7c36a68ddc8077dcc0b112628b02140519b6183ae9de5eb0ca1eba4b`.

Discovery used the canonical `discover_k` (not `main()`) with `play=value_play` (no target_depth, so the
built-in PLAY d5/b20 discovery), under `build/heavy.lock` with `MTG_RSS_CAP_GB=17`, all 32 cores, and
`MTG_HEURISTIC_DEFAULTS_FILE` pinned to this worktree. The frozen PGO `mtg-analyze` `01eacbfd...` was used.
- Pass 1 (12m45s, max RSS 3.68 GB): play digest `b014e081cca066fc`, which is identical to the K18
  discovery. It found 20 raw buckets (745 s) and the force-merge gave 17. The engine K guard then refused
  (rc 1) because the profile still recorded K18, so `discover_k` returned None. It wrote the gencache
  (SHA `e0efc378...`).
- Pass 2 (21 s, cache hit, `MTG_KEEP_ACCEPT_K=1` as the guard instructs): `discovery-only: K=17`, rc 0.
  Classes: [0] Bloodstained Mire/Flooded Strand/Polluted Delta, [1] Watery Grave, [2] Abyssal Persecutor,
  [3] Treasure Cruise, [4] Swamp, [5] Puca's Mischief, [6] Preordain, [7] Ponder, [8] Memory Lapse/
  Thoughtseize/Toxic Deluge/Innocent Blood, [9] Island, [10] Illusions of Grandeur, [11] Gitaxian
  Probe, [12] Drowned Catacomb, [13] Donate, [14] Dimir Aqueduct, [15] Dig Through Time, [16]
  Brainstorm. The cache `policy_fp` is `merge|Innocent Blood|Memory Lapse|Thoughtseize|Toxic Deluge`
  (no apart rules).
- `write_expected_buckets(profile, 17)` changed only that field. `value_play` is now
  `{expected_buckets 17, mull_gen_depth 1, mull_gen_budget_ms 1}`, and the rest of the profile is
  byte-identical. Profile SHA `0d41337f6e5d2c6d9ac338a62d54f1cdb1c7d318d1cea8abaeec2a598b5e9afc`.
- Receipts: `logs/donate-k17/` (driver scripts, both passes' output and result.json).

**3. Readiness.** `suite_gate.py --require decks/Donate` reports ok (key `donate`). The goldfish check
reports ok. No journal exists in this deck path, so there is nothing to copy aside. The profile holds
the d1/b1 pair, so the settings screen is skipped. `HEAD:src` is `82fe9c4c` with `src/` clean. The
official PGO images were copied from the K18 build volume into this worktree's `build/PGO` (`build` is a
symlink to `/workspaces/MagicDeckTester/build/offmount/worktrees/donate-k17-20261219-claude`) and
rehashed: `mtg` b1dd92c0..., `mtg-analyze` 01eacbfd..., SRC_TREE 82fe9c4c. `harness_pgo_fresh` is true,
so `harness_pgo_ensure` will not build. There is no K17 `recommend` scout. The K18 probe cannot carry
over (different K), and `mullgen.sh run` does not require a scout.

**Launch (parent, when the box is free).** Run from this worktree under the heavy lock:

    cd /workspaces/MagicDeckTester/.claude/worktrees/donate-k17-20261219-claude
    flock /workspaces/MagicDeckTester/build/heavy.lock env MTG_RSS_CAP_GB=17 \
      MTG_HEURISTIC_DEFAULTS_FILE=$PWD/src/ai/data/heuristic_defaults.env \
      bash scripts/mullgen.sh run decks/Donate fast

`MTG_HEURISTIC_DEFAULTS_FILE` is REQUIRED. Without it the PGO binary resolves the defaults file
through its compiled-in source dir, which is the PRIMARY checkout's `heuristic_defaults.env`. That file
currently carries `MTG_STUFFY_ESCAPE_SCRY_LAST=1` and two other lines, where the frozen tree has none, so
generation would not run on the frozen play identity. Logs: `logs/Donate_mullgen/` (gen.log,
VALIDATION.txt). The gencache's discovery fingerprint is the d5/b20 discovery digest. Generation's d1/b1
config digest differs (K18: `7923f378bab85c02`), so expect a ~12-13 min re-discovery at start, with the
K guard checking for 17.


### Latest user authorization — December17,12:44UTC

Finish Triple Triad readiness FIRST. Then seek easy Donate provider prunes to
improve normal play cost, check quality/cost and adopt supported changes. After
that run Donate generation using17buckets: combine Memory Lapse, Thoughtseize,
Toxic Deluge and Innocent Blood. This explicitly supersedes the earlier full-gen
cost HOLD once those preceding steps are done. No generation or new Donate run
started yet. Reuse existing cost/quality/rejected-prune evidence; no manufactured
broad comparison or repeated unsuccessful prune trials. Preserve frozen K18
scout/probe/journal/cache in its archive; K17 needs its own identity and frozen
validated source. Root owns stages under the active main goal.

### Completed-generation analogy — December17,12:43UTC

User asks for actual other-deck comparison. Matched FAST R30 examples reusing
R1 recommend scouts: Red Elementals printed4h/actual2h17m; Soldiers5.7h/3h51m;
Pirates5.8h/~3h52m. Their actual/printed ratios0.57–0.68 applied to Donate81.3h
suggest46–55h MORE atK18 after its already-paid scout. Add4h04m floor for
whole-generation~50–60h. Apply exactK17 total-cell ratio426362/620534 to that
whole cost: ~35–41h fresh generation, excluding validation. K17 therefore looks
plausibly within48h; K18 borderline. This corrects the prior conservative
81.3h/55.9h count-only guides, not a measured Donate runtime or confidence bound.
R2 size7 floor ratios (Clerics3.5x etc) cannot be directly multiplied by this
all-cell R1 scout. No additional merges, scout or generation launched. Triple
priority and current cost HOLD remain. Arithmetic/source pointers preserved in
R/donate-k18-scout-20261217/completed-fast-analogy-20261217.json.

## USER COST HOLD — do not launch full generation (2026-12-17 08:30 UTC)

### ETA provenance clarified — 2026-12-17 08:43 UTC

User prefers generation within two days and asks whether the quoted ETA was
measured or merely the printed projection. It was the PRINTED projection;
there has been no completed full K18 or K17 generation. Actual scout floor
elapsed was14637s (4h03m57s), covering620534 cell-sides at R1. Total scout
process elapsed including setup/discovery was about4h15m10s.
Frozen src/analyzer/ExhaustiveKeep.cpp:5224 computes complete_h as
total_cells*40/floor_rate/3600, then fast_h=complete_h*0.5. Thus81.3h is a
generic assumed half of the162.6h uniform-R40 extrapolation, NOT a measurement
of Donate's adaptive refinement needs. It is not a firm lower bound or a
calibrated ETA; current evidence cannot establish whether fast finishes within
48h. Likewise K17's31.3% reduction is exact hand-space arithmetic, not measured
wall-time savings, and55.9h is only that uncertain projection scaled by count.
Do not represent an approximately four-day generation as established fact or
require enough optimizations to cross48h from that projection alone. Preserve
the cost hold and Blood Sun priority. No new run, policy or recipe change was
made to answer this question. Normal validation cost is separate from this
generation-only projection.

### Existing performance work to reuse, not repeat

Read-only review on2026-12-17 confirms the current d1/b1 generation pair was
already selected by the standard48-hand/R24 screen:0.345x search units,
raw rho0.9629 versus reference noise ceiling0.9581, normalized fidelity1.0.
See donate-mulligan-20261215-codex-handoff.md and its bound settings review.
Lower generation settings are therefore not an unclaimed saving. The adopted
BSKD provider defaults already include the Brainstorm single-pair and Dig
first-two-pairs reductions with next-draw/known-top repairs; analysis-Donate.md
records their adoption. Ponder/Preordain and main-2 cuts have documented quality
losses or unresolved tradeoffs and must not be switched on as free optimizations.
The older donate-branching-profile-2026-12-11.md measures d3/d5 tail cases,
not the current d1 generation floor; its42.6% repeated post-apply state share
did not translate into a net cache saving, and exact repeated plans were0.2%.
Do not count those historical percentages as available current speedups.
Value-leaf generation belongs AFTER the mulligan profile under the canonical
workflow, so it is not a prerequisite shortcut for this run. Further engine
headroom remains possible but unmeasured; no new source experiment or engine
job was launched. Reuse these findings before spending another comparison.

Latest user: "When we have days available for generation I would probably
prefer to do Blood Sun, which we have fought long and hard and is still
expensive. Donate likely has some additional headroom or we could get more
aggressive with the buckets."
Reserve a future multi-day window for Blood Sun. Donate needs a cheaper
approach. More aggressive bucket proposals may now be explored, but no specific
new groups have been adopted. Triple's running standard profile stays first.

### Arithmetic proposals, not timed runs or adopted policies

All proposals below first merge Memory Lapse, Thoughtseize, Toxic Deluge and
Innocent Blood. Further merges are cumulative:

| K | Additional groups | Cell-sides | Count-scaled hours |
|---|---|---:|---:|
| 17 | None | 426362 | 55.9 |
| 16 | Ponder + Preordain | 286292 | 37.5 |
| 15 | Also Dig Through Time + Treasure Cruise | 229336 | 30.0 |
| 14 | Also Brainstorm with Ponder/Preordain | 148512 | 19.5 |
| 13 | Also Watery Grave + Drowned Catacomb | 107240 | 14.1 |
| 12 | Also Gitaxian Probe with the other cantrips | 65942 | 8.6 |

These scale the native81.3h guide by hand-space size ONLY; changed hand mixtures
and adaptive sampling can change cost. They are not ETAs or quality evidence.
K13 preserves Probe's free-cast distinction. K12 loses it. The common aggressive
groups also lose Brainstorm's fetch/put-back distinction, Dig's selection versus
Cruise's raw draw and double-blue cost, and checkland versus shockland opening
behavior. Casting still uses each actual card's effects and costs; the keep and
bottom table would share their statistical bucket. Review these tradeoffs
before a new scout; do not launch another multi-hour comparison or silently
reduce sample quality. Engine headroom is a separate possible remedy, to be
investigated from existing cost evidence first. No engine source was changed.
Actual native card data was read before these role comparisons. Detailed
arithmetic: R/donate-k18-scout-20261217/aggressive-bucket-space-arithmetic.json.

User: "I feel like Donate is likely still too slow to generate, unfortunately.
We can't afford almost 4 days just for a generation."
This supersedes all generation/fallback launch instructions below. Full Donate
generation has NOT started; its output directory is absent. Preserve the
reviewed K18 scout and rehashed backups; do not launch the queued81.3h job.

Cheap arithmetic using the complete native buckets/deck caps gives426362
cell-sides for the approved K17 all-four-spell merge, versus620534 at K18:
31.3% fewer. Scaling81.3h by this count ratio gives55.9h at unchanged average
cost; this is NOT a timed K17 ETA and still does not establish an affordable
generation. No extra scout, simulation, bucket/profile change or generation
was run. Evidence R/donate-k18-scout-20261217/k17-space-arithmetic.json.
Do not automatically start either configuration after Triple finishes/fails.
Root's main goal still owns the running Triple profile. Revisit Donate only
with an affordable approach; preserve sample quality and normal validation.

## Scout complete; generation queued behind Triple — 2026-12-17 06:56 UTC

Root's main conversation goal is ACTIVE and owns the workflow. Donate scout
actually finished06:53:58 rc0/no guard; exact681593/681652 identities absent.
Independent terminal reviewer PASS06:54:18 binds all620534 physical cell-sides,
K18, source82fe9, digest7923f378bab85c02, profile/cache/probe/log. Review:
R/donate-k18-scout-20261217/terminal-reviewed.json. Peak5,060,403,200bytes.
Native FAST estimate81.3h / COMPLETE162.6h are rough guides. No table adopted.
The executed runner (SHAdec32af8...), cache, complete probe and both journal
backups were copied and independently rehashed under that scout directory's
preserved-before-next-stage/; manifest.json records originals and backups.

The user asked to finish Triple readiness first. Its same-source/resource-only
14GiB standard baseline is now running, controlled by root; full Donate
generation has NOT launched. Once Triple succeeds or genuinely fails again,
use this checkout's existing phase helper with `generate --review` and the
absolute reviewed scout path above. Future helper adds only MTG_BUILD_JOBS=2
for normal validation compiler memory; simulation remains all available CPUs.
Source, binary, bucket policy, profile and generation recipe are unchanged.
Archive preserves the exact old helper required by the scout receipt's pins.
No new discovery, scout or policy-ranking screen is needed.

## Donate K18 confirmed; actual scout running — 2026-12-17 02:39 UTC

Root sole active owner. Native discovery ACTUALrc0,02:26:02.895->02:37:26.452
(11m24s), peak3,802,091,520bytes. Driver678957/worker678985/analyzer678986 ABSENT;
review R/donate-k18-discovery-20261217/terminal-reviewed.json binds receipt,
fulloutput, native rc0, cache, policy, all original pins unchanged before K edit.
Raw20classes cover22distinctcards; explicit policy yields18 and preserves four
cross-role separations. Cache policy_fp has both requested merge groups. Canonical
write_expected_buckets wrote only expected_buckets18; d1/b1 pair/other JSON
unchanged. Profile SHAa62bdffe0f7d62366bc0b5917d9c3e0c59138834f3aea3c33a23d8ff56f65312,
committed/pushed Donate d558d0938. This is a recorded K contract, no keep table.

Canonical recommend scout ACTUALLY RUNNING since02:38:48.622, driver681593/
start13763655 and actual analyzer681652/start13764071, session66810. Command:
`python3 -u docs/design/donate-k18-phases-20261217-codex.py scout --review R/donate-k18-discovery-20261217/terminal-reviewed.json`
(absolute R path). Runner4311aa736 pushed. Output/receipt
R/donate-k18-scout-20261217. Source82fe9/officialPGO01eac frozen, all32workers,
box alone/big lock,12GiBwhole guard, originalallocator, work ceiling1000 matching
canonical generation driver. Effective native generationd1/b1, PLAYdiscoveryd5/b20,
seed1000000, recommendfloor1. Generation-config digest7923f378bab85c02 differs
from discovery-only d5 digestb014e081cca066fc: native cache correctly refuses
that incompatible fingerprint and re-discovers; do not force cache reuse or
change recipe. Scout's own compatible cache/probe can then serve generation.
No table written yet. Observer265 physical heartbeat02:38:56 verified driver/
engine recurring2h timers due04:38:56. Root29min next02:56:52/global2h02:43:52;
standby read-only. Next actual scoutterminal -> independent recipe/K/digest/
projection/process/evidence review -> canonical mullgen.sh run fast + normal
validation/adoption. No oldK20artifactreuse or ranking screen repetition.
Triple baseline remains failed at12GiB/no profile; manual viewer option available.
Coin/Orchard delivered. No blind Triple retry/newcomparison/source mutation.

## Actual Donate native discovery started — 2026-12-17 02:26 UTC

Root remains sole active owner. After actual Triple baseline memory failure
(reviewed, all its processes absent), the user-authorized Donate fallback is
RUNNING_CANONICAL_NATIVE_DISCOVERY since02:26:02.895. Driver678957/start13687151,
worker678985/start13687305, actual PGO analyzer678986/start13687315. Exact command:
`python3 -u docs/design/donate-k18-discovery-20261217-codex.py` from the Donate K18
checkout. Runner commit1468e8590 pushed. Receipt/logs in
R/donate-k18-discovery-20261217; root exec session42800. The canonical discover_k
function uses unchanged PLAYd5/b20, policy SHA3a058e56b9576b4aa0716348c79c997e97f3af9851d3c1470d15cb01f65c0c4e,
actual frozen source82fe9/official PGO01eac..., nproc32/workers32, sole big lock,
original allocator,12GiB whole guard and host headroom. No other big/small engine
runs. Current result K remains UNPROVEN. No profile K edit, generation scout or
generation started, no old cache/journal copied. Existing d1/b1 generation pair
unchanged. Canonical script captures full output/actual native rc for review.

Exact completion observer265 registered driver+worker and separate engine
identity file, with per-process recurring2h status timers. Root212/standby22
provide29min owner checks; verify dynamic heartbeat registrations. Next actual
discovery terminal -> process absence/input/output/rc/classes review -> write K
only if actual17/18 -> canonical recommend scout alone -> mullgen.sh run fast
and normal validation/adoption. Triple remains missing its real baseline due to
memory guard; no blind1000 retry/source mutation/extra comparison selected.
Coin/Orchard delivered; PRIMARY viewer retained, unprofiled Triple option works.
Current turn active, no closed-conversation wake guarantee.

Owner: Codex `/root`; standby: `/root/resume_continuity_backup`. The active
objective, status timer, two-hour timer and ownership ledger are maintained in
the `triple-triad-codex` worktree's `docs/design/triple-orchard-codex-handoff.md`.
This preparation does not start generation or change that priority order.

The user requested autonomous overnight work, prioritizing Coin Flip/Orchard
and Triple Triad, followed by mulligan profiles. Donate must use the proposed
17- or 18-bucket grouping. This candidate selects 18: Toxic Deluge with Innocent
Blood, and Thoughtseize with Memory Lapse. Cross-group constraints preserve the
ability to remove our own Abyssal Persecutor as a separate mulligan role. Actual
card costs and effects remain distinct.

This new checkout starts at `3186a4a9dba0d05d330bfa74818c9b6e9f7bef25`, retaining
the validated Donate source `82fe9c4cabdb79991b4363ecc66f38fd036751fb`, decklist
and baseline profile. The previously measured d1/b1 generation pair stays in the
profile. A bucket-policy-only change does not require repeating that play-policy
ranking screen. The old expected K20 contract is removed; K18 is an expectation
until native discovery records its actual result. No table, cache or journal
from the separate K20 checkout is copied or reused.

The matching official PGO images remain in the original frozen checkout,
`../donate-mulligan-20261215-codex/build/PGO/`:

- `mtg`: `b1dd92c0ff65aec518c5fc89b4334b5552ecbba5dfdaa7fcd7203e90cbe2b16d`
- `mtg-analyze`: `01eacbfdba5013dede42bb3e1856a98cd807905e823b0aa2b279b543aa78b98e`

Both hashes and its source stamp were physically checked during preparation.
The same images and source stamp are now copied and rehashed in this candidate's
`build/PGO`, whose `build` symlink targets the ext4 build volume at
`/workspaces/MagicDeckTester/build/offmount/worktrees/donate-k18-20261216-codex`.
`harness_pgo_fresh`, `harness_bin` and `harness_analyze_bin` all resolve that
installed PGO successfully without running a game. The physical provenance
receipt is `preparation.json` in that build-volume directory. This avoids a
duplicate build for unchanged source. Do not rebuild or mutate the original
checkout. When the priority work finishes or is
genuinely blocked, admit the next Donate phase only with the box alone and the
shared big-run lock held. Use `mullgen_finalize.py`'s canonical discovery and K
writer against this new native deck path, preserving the already measured
generation pair. Verify the printed buckets and new policy fingerprint. Then
price a compatible `--gen-mulligan recommend` scout before canonical
`scripts/mullgen.sh run decks/Donate fast`, with its normal validation and
artifact checks. Keep actual PGO binaries on the build volume and use immutable
provenance, resource guards, completion waiters and current continuity timers.

Current stage: **PREPARED, NOT LAUNCHED**. No new engine, discovery, timing,
generation or adoption result is claimed. There is no new process ID. Files
under other Coin, Orchard, Triple, CMC and original Donate checkouts remain
with root's coordinating workflow; this candidate owns only its bucket policy,
the retired K20 contract removal and this handoff. Never run a viewer here.

## Exact next discovery route (reviewed 2026-12-17)

Use the canonical **functions** `discover_k` and `write_expected_buckets` from
`scripts/mullgen_finalize.py`, not its full command-line `main()`: the latter
unconditionally runs `derive_mullgen_setting.py` again before discovery. The
bucket-only change retains the already measured d1/b1 pair and needs no repeated
ranking screen. After admission with the box alone and the shared lock held,
import those two functions, load this checkout's `Donate.profile.json`, and call:

```python
k, output = discover_k(deck, str(cards_json), str(binary), play=profile['value_play'])
```

Here `deck` is this native checkout's `decks/Donate/Donate.cod`, `cards_json` is
its `src/cards/data/cards.json`, and `binary` is its verified matching
`build/PGO/mtg-analyze` (hash above). Preserve the complete returned output and
actual process/resource evidence, inspect its printed classes and new policy
fingerprint, then use `write_expected_buckets(profile_path, k)` only for the
user-authorized17/18 result. With no target_depth/budget_ms in this profile's
value_play, native discovery keeps the built-in PLAY defaults; do not substitute
the d1/b1 GENERATION pair. Assert that those measured generation fields remain
unchanged after the byte-preserving K edit. If discovery finds a different K,
resolve the actual classes before generation. No discovery or timing process
has been launched by this documentation clarification.


## Admission remains serial (2026-12-17)

The prior actual K20 scout's `logs/Donate_mullgen/fallback-20261215/scout/phase.log`
shows native discovery doing8,800 rollouts (400probes x22distinct cards) at PLAYd5,
finishing in694seconds on32cores. Discovery is not just counting policy rows;
it is too large to admit as a few-game small-lane task alongside Triple's
baseline. Keep native discovery queued for the box alone, followed by the timed
recommend scout and generation. No discovery/scout/generation was launched by
this review, and no old K20 cache or signatures were reused for the new policy.
The earlier694second discovery and7h8m13s total scout are historical measurements,
not timing forecasts for the new K17/18 run.
