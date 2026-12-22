# Shared compile cache across worktrees (`MTG_CCACHE=1`)

Status: OPT-IN, default OFF (2026-12-22). Nothing changes for a worktree that has never been built with it.

## Use

```
MTG_CCACHE=1 ./build.sh                 # in a linked worktree under .claude/worktrees/<name>
bash scripts/box_lane.sh --slots 2 -- env -C <worktree> MTG_CCACHE=1 ./build.sh
<ccache> -d /workspaces/MagicDeckTester/build/ccache -s     # cache statistics
```

`<ccache>` is the official 4.14.4 release binary unpacked on the build volume at
`build/tools/ccache-dl/ccache-4.14.4-linux-x86_64-glibc/ccache` (apt has no network in the devcontainer).
`build.sh` finds it there, else uses `MTG_CCACHE_BIN`, else `ccache` on `PATH`.

Knobs: `MTG_CCACHE_DIR` (default `<primary>/build/ccache`), `MTG_CCACHE_MAXSIZE` (default `20G`),
`MTG_CCACHE_BIN`. Modes: `release`, `relwithdebinfo`, `profile`. `pgo` ignores it, with a message: its
profile-use objects depend on the training run, so there is nothing to share. The primary checkout is refused
(exit 2): its `build/` is the volume that holds every worktree's tree, the cache and the view mount points.

## Why plain ccache shares nothing here, and why a mount namespace

ccache's key includes the compile command. In our layout every command names the worktree twice: the
sources and `-I` (`<primary>/.claude/worktrees/<name>/src`), and the build dir, because `build.sh` makes a
worktree's `build/` a link onto the ext4 volume (`<primary>/build/wt/<name>`, the 9p rule in CLAUDE.md), so the
compile cwd and `-I.../generated` are under `build/wt/<name>`. `CCACHE_BASEDIR` rewrites absolute paths
relative to the cwd, but the cwd is the volume path, so the relative paths still name the worktree
(`-I../../../.claude/worktrees/duel-int/src` vs `.../duel-castorder/src`, seen with `CCACHE_DEBUG`).

So `build.sh` re-execs itself inside `unshare -rm` (an unprivileged user + mount namespace; a kernel bind
mount outside one needs `CAP_SYS_ADMIN`, which the container lacks) and bind-mounts:

| view path (fixed)                                   | real path                                  |
|-----------------------------------------------------|--------------------------------------------|
| `/workspaces/MagicDeckTester/build/ccache-view/src` | the worktree, `.claude/worktrees/<name>`   |
| `/workspaces/MagicDeckTester/build/ccache-view/bld` | its build dir, `build/wt/<name>`           |

CMake is configured from the view paths (`-S view/src -B view/bld`), with `CMAKE_{C,CXX}_COMPILER_LAUNCHER`
set to ccache. Every worktree's compile commands are then byte-identical, so a TU whose inputs are identical
is a direct-mode hit no matter which worktree compiled it first. The mounts are private to the namespace:
parallel builds of different worktrees each see their own view, and outside every namespace the two view
dirs are empty mount points. Inside, the invoking uid maps to root, so every file written there belongs to
`vscode` outside.

ccache settings (env, set by `build.sh`): `CCACHE_DIR`, `CCACHE_MAXSIZE`, `CCACHE_NOHASHDIR=1`, and
`CCACHE_SLOPPINESS=pch_defines,time_macros,include_file_mtime,include_file_ctime` (the first two are required
before ccache will cache anything that uses mtg-test's precompiled header; CMake passes it with `-include`,
so `-fpch-preprocess` is not needed).

## What stays exactly as before

* Outputs: `build/Release/mtg`, `build/Profile/...` etc., through the worktree's `build/` link.
* The baked source tree. Binaries find their own tree's data files (heuristic defaults, the unit tests'
  `cards.json` and decks) by a path baked at configure time (rule (c), `src/core/HeuristicDefaults.h`). Built
  from the view, `CMAKE_SOURCE_DIR` is the view path, which does not exist outside the namespace, and a COPIED
  binary (harness snapshots under `build/offmount/`) would then fall through to the walk-up rule and read the
  PRIMARY checkout's file. So the literal moved out of `build_source_dir.h` into one generated TU
  (`build_source_dir.cpp`, in mtg-core), and the view build passes the worktree's real path as
  `MTG_BAKED_SOURCE_DIR` (empty = `CMAKE_SOURCE_DIR`, as before). This also keeps the header path-free; it is
  included by `src/main.cpp`, the analyzer and mtg-test's PCH, so a path in it would make all of those differ
  per worktree (the PCH alone feeds ~150 test TUs). The unit test "this test binary bakes a source tree that
  holds the real file" guards it.

## Sticky per worktree; switching back

The build dir records that it was configured from the view (`CMAKE_HOME_DIRECTORY` in `CMakeCache.txt`), and
its ninja files name view paths that only exist inside the namespace. So:

* a later `./build.sh` in that worktree WITHOUT `MTG_CCACHE` stays in cache mode and says so (a harness or
  `analyze_deck.py` rebuild does not silently trigger a cold full rebuild);
* `MTG_CCACHE=0 ./build.sh` switches back;
* switching either way resets the CMake state of THAT build dir only (`CMakeCache.txt`, `CMakeFiles/` with
  its objects, the ninja files, `_deps/` which FetchContent re-clones, `generated/`, `compile_commands.json`),
  never `Release/`, `RelWithDebInfo/`, `Profile/` or anything outside it. One full rebuild.
* A raw `cmake --build build` outside the namespace fails in a cache-mode tree. Use `./build.sh`.
  (`scripts/analyze_deck.py`'s rebuild detects a cache-mode tree and goes through `build.sh`.)

## Diagnostics

`build.sh` prints the mapping first:

```
>>> view: .../build/ccache-view/src = .../.claude/worktrees/<name> ; .../build/ccache-view/bld = .../build/wt/<name>
```

and rewrites view paths to real ones in the configure and build output as it streams (compiler errors and
warnings name real files). `compile_commands.json` is rewritten the same way after each build, so editor
tooling sees real paths. The build output comes on stdout only (stderr merged) in cache mode. At the end:
`>>> ccache during this build: N hits, M misses` (cache-wide counters, so a concurrent cache build is
included).

Not rewritten: debug info (`relwithdebinfo`, `profile`) records view paths; in gdb use
`set substitute-path /workspaces/MagicDeckTester/build/ccache-view/src <worktree>`. doctest failure messages
from `mtg-test` name the view path of the test file (its `__FILE__`).

## Measured (2026-12-22)

PENDING. The verification is queued in the box lane (2 slots each): build 1 = this branch's worktree with a
cold cache, build 2 = a throwaway worktree of the same commit plus one trivial `.cpp` change, then the unit tests
from build 2 and a behaviour-identity batch (the cache-built `mtg` against a plain build of the same `HEAD:src`).
Fill in: wall time and `ccache -s` of both builds, the unit-test result, and the identity diff.

Verified so far (configure-only runs, no compile): the namespace re-exec, the view configure, the baked real
path in `generated/build_source_dir.cpp`, real paths in `compile_commands.json`, sticky mode without the env
var, and both mode switches (`MTG_CCACHE=0` back to real paths, `MTG_CCACHE=1` back to the view).

## Caveats

* The first cache build of anything is a full build (plus the ccache bookkeeping).
* Sharing is per TU by content: branches on different integration tips share only the TUs whose sources and
  every included header are identical. A change to a widely included header (`GameState.h`, `TurnSolver.h`)
  misses everything that includes it. The estimate from the duel-int ninja deps: branches on the same int tip
  recompile 7-34% of compile time.
* Switching an existing worktree into (or out of) cache mode costs one rebuild of that worktree (a cache
  hit for whatever another worktree already compiled).
* The cache is capped at 20 GB (`MTG_CCACHE_MAXSIZE`); ccache evicts least-recently-used entries itself.
* Needs unprivileged user namespaces (`unshare -rm`); `build.sh` checks and says so if they are missing.
* Linux only; `build.cmd` / `build.ps1` are unchanged.
