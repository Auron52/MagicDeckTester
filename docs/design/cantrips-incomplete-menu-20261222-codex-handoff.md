# Incomplete human-menu proposal diagnosis

Owner: `/root/triad_incomplete_menu_repair` (Codex), backup `/root` (ACK received).
Goal: diagnose and resolve the existing `native human priority: incomplete menu proofs preserve proposals without escaping into real play` failure, without weakening a legal distinct-order expectation.

Stage: mechanism confirmed, test-only precondition repair prepared. `OrderingSearchEnabled` requires explicit env/unpruned gate or provider opt-in. Production `--claude-play` sets both MTG_UNPRUNED and MTG_HUMAN_PLAY; the failing unit invocation sets only MTG_HUMAN_PLAY. The fixture returned before the ordering expansion, so Bolt-first was never generated. No identity/illegality claim and no production source change.

Unchanged current binary + `MTG_HUMAN_PLAY=1 MTG_SEARCH_ORDER=1` passes61/61 assertions for both karoo variants: `build/scratch/cantrips-incomplete-menu/original-search-order.log`. Root ACKed mechanism and test-local provider opt-in, retain all original61assertions. New test-local GenericProvider explicitly supplies both candidate orders, pins state.m_provider, and verifies emitted two-action proposals are searched and have no drop certificate. No global env mutation/cached flag dependence.
Base: `cd8bb1961c106535ad327ce71ab639b823dd6271`; source tree `39151008149b3564bbc0c9bde3db7bec66196bbe`; test tree `68b3d20d5d13887f40032c10144822b6ad83ff73`.
Goal thread: `01a29e23-63f6-7f63-9353-89a499a91898`.
Active-turn 25-minute status timer: functions cell `6`, verified running. Root is same-type backup, checks <=30min. A wakeup after this conversation closes is not verified; keep current turn active through this bounded task.
Build completed rc0: wrapper PID135493, session84099, command `MTG_BUILD_JOBS=2 bash scripts/box_lane.sh --slots 2 --cap-gb 3 -- ./build.sh release -- --target mtg-regression-test`, log `build/scratch/cantrips-incomplete-menu/build.log`. Verified completion waiter cell23 and separate two-hour status timer cell24; status timer cell6 remains active. Old unit binary copied before link to `build/scratch/cantrips-incomplete-menu/original-mtg-regression-test` with original c8e23ff... hash.

Existing evidence preserved: `docs/design/cantrips-validation-boundary-20261222-codex-receipt.json`; all `build/scratch/cantrips-validation-boundary/` artifacts, especially immutable `proposal-repair/mtg` sha256 `52d5d1fa2759c080660f98a162870a2d3d9e0766ed7f5e9107d960d598f59daf`. Existing regression unit binary sha256 `c8e23ff4638f79352a2f5853817278aa9676ae82b92d3d5c80a2e11edb1156c8`.
The exact baseline and current binary both fail only `CHECK(bolt_first)` twice (karoo false/true). Do not claim broader Triad PASS until resolved.

Next: inspect generic proposal sequence/dedup and priority proof handling, report mechanism to root before changing behavior, implement narrow correctness fix or prove obsolete assertion, build via `MTG_BUILD_JOBS=2 ./build.sh` in box lane 2 slots/cap3GB; serial tests lane 1/cap3GB; commit each behavior separately and export source/test-only relative to cd8bb. Push private branch and notify root head/CI before closing.

Ownership boundaries: only assigned private worktree source/tests; no PRIMARY runtime, references, cards, decks, defaults, suite/GT, scripts or other worktrees. Root owns integration and CI watch. No viewer server. Preserve old evidence/binaries; no ref removal/reset/revert. No unrelated lethal-policy work. Root authorized private push. At ~250K context finish step and hand off fresh; never resume old owner, never exceed400K.


Validation complete: `MTG_HUMAN_PLAY=1 build/Release/mtg-regression-test --test-case="native human priority:*"` in one-slot cap3 lane passed4cases262assertions, including the previously failing incomplete-menu case. Test-only commit `c77e0796354de658294bc8b892bb20e710f3ac06`; src tree remains `39151008149b3564bbc0c9bde3db7bec66196bbe`; test tree `b30f0eb94efbc74e7f4868563dddb6225f4ebd40`. Exact pins, commands, logs and source/test-only export are in `docs/design/cantrips-incomplete-menu-20261222-codex-receipt.json`.

Remaining bounded step: commit receipt/handoff, push private branch, send root exact head and new CI run for root-owned watcher, then mark bounded goal complete. Root retains overall integration/convergence objective and fresh final global reference scanner. Reference safety reuse authorized for root223-tree scan normal0at13:39:45UTC; no reference events/writes here.
