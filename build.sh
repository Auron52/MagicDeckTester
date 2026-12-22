#!/usr/bin/env bash
# Canonical build entry point for MagicDeckTester. USE THIS, not raw cmake.
#
# Why this exists: the binary path the harness/scripts use is build/<Config>/mtg. That path
# was once overwritten by a stray Unix-Makefiles `build/Release` dir configured with an EMPTY
# CMAKE_BUILD_TYPE -> NO optimization (-O0) -> a silent ~10x slowdown (it once turned a ~2h
# Hinata gen chunk into ~26h). This script drives the project's Ninja **Multi-Config** `build/`
# tree, whose Release/RelWithDebInfo configs are always optimized -- so an unoptimized binary
# cannot happen by mistake.
#
# Modes (optimized only):
#   release          -O3            -> build/Release/          (DEFAULT; use this for almost everything)
#   relwithdebinfo   -O2 + symbols  -> build/RelWithDebInfo/   (debugging a crash with a faithful stack)
#   profile          -O3 + symbols  -> build/Profile/          (faithful profiling: same codegen as Release + symbols)
#   pgo [deck-dir..] -O3 + PGO+LTO  -> build/PGO/              (~1.3x faster, byte-identical results; Linux only;
#                                                               trained on the whole suite, or on the named decks --
#                                                               scripts/build_pgo.sh. The engine for every LONG run:
#                                                               test/lib/harness.sh picks it while it matches HEAD:src)
#
# There is deliberately NO debug (-O0) mode here: an unoptimized build must be a separate,
# deliberate route (e.g. `cmake --build build --config Debug`), never the default.
#
# The Windows mirror of this script is build.cmd (-> build.ps1): same modes (except pgo, Linux-only), same build/<Config>/
# layout, same guards. Both configure through CMakePresets.json so there is one source of truth.
#
# Usage:
#   ./build.sh                       # release (optimized) -> build/Release
#   ./build.sh release
#   ./build.sh relwithdebinfo
#   ./build.sh profile
#   ./build.sh pgo                       # PGO+LTO, trained on the whole regression suite -> build/PGO
#   ./build.sh pgo decks/<Deck>          # PGO+LTO, trained on that deck only
#   ./build.sh <mode> -- --target mtg     # forward extra args to the build step
#   MTG_CCACHE=1 ./build.sh [mode]       # OPT-IN shared compile cache across linked worktrees (not pgo, not
#                                        # the primary checkout). Sticky per worktree; MTG_CCACHE=0 switches
#                                        # back. See "Shared compile cache" below, docs/design/shared-ccache.md.
set -euo pipefail
cd "$(dirname "$0")"
orig_args=("$@")

mode="${1:-release}"
[ "$#" -gt 0 ] && shift

case "$mode" in
  release|Release)                        cfg=Release ;;
  relwithdebinfo|RelWithDebInfo|symbols)  cfg=RelWithDebInfo ;;
  profile|Profile)                        cfg=Profile ;;
  pgo|PGO)                                cfg=PGO ;;
  -h|--help|help)
    sed -n '2,36p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
  *)
    echo "build.sh: unknown mode '$mode'" >&2
    echo "  allowed (optimized only): release (default), relwithdebinfo, profile, pgo [deck-dir...]" >&2
    echo "  most tasks just need:  ./build.sh" >&2
    exit 2 ;;
esac

# Any args after a literal `--` are forwarded to the build step (e.g. --target mtg).
build_args=()
if [ "${1:-}" = "--" ]; then shift; build_args=("$@"); fi

# Prerequisites, checked BY NAME with an install hint. Letting cmake's own error surface
# ("No CMAKE_CXX_COMPILER could be found") tells a first-time user nothing about which of
# several things they are missing.
need() {
  command -v "$1" >/dev/null 2>&1 && return 0
  echo "build.sh: '$1' not found on PATH -- $2" >&2
  echo "  see docs/INSTALL.md" >&2
  exit 1
}
need cmake  "install it (Debian/Ubuntu: sudo apt install cmake)"
need ninja  "install it (Debian/Ubuntu: sudo apt install ninja-build)"
need git    "the build fetches pugixml/nlohmann_json/doctest via CMake FetchContent, which uses git"
if ! command -v c++ >/dev/null 2>&1 && ! command -v g++ >/dev/null 2>&1; then
  echo "build.sh: no C++ compiler on PATH -- install one (Debian/Ubuntu: sudo apt install g++)" >&2
  echo "  the engine is C++20; developed on g++ 13, and g++ >= 11 / clang >= 14 should work." >&2
  echo "  see docs/INSTALL.md" >&2
  exit 1
fi

# Compile output stays OFF the 9p host mount (USER rule, 2026-10-10). In the devcontainer the checkout is a
# 9p/drvfs bind of the Windows drive: one connection shared by every container, with no reconnect. On 10-10 it
# died under heavy agent build + batch I/O (four worktrees compiling into their own build/ on it) and took both
# containers down for hours. Compile output is regenerable, so it belongs on the ext4 build volume mounted at the
# primary checkout's build/; source, commits and results stay on the host drive, which is what keeps them safe.
# A linked worktree on 9p therefore gets build/ -> <primary>/build/wt/<worktree> before anything compiles. An
# existing 9p build/ is renamed to build.9p-old (kept, not deleted). Nothing changes off 9p or in the primary.
if [ ! -L build ] && [ "$(stat -f -c %T . 2>/dev/null)" = v9fs ] \
   && { [ ! -e build ] || [ "$(stat -f -c %T build 2>/dev/null)" = v9fs ]; }; then
  common="$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || true)"
  primary="$(dirname "${common:-/nonexistent/.git}")"
  if [ -n "$common" ] && [ "$primary" != "$(pwd -P)" ] && [ -d "$primary/build" ] \
     && [ "$(stat -f -c %T "$primary/build")" != v9fs ]; then
    vol="$primary/build/wt/$(basename "$(pwd -P)")"
    if [ -e build ]; then
      if [ -e build.9p-old ]; then
        echo "build.sh: build/ is on the 9p host mount and build.9p-old already exists; move one of them aside" >&2
        exit 1
      fi
      mv build build.9p-old
    fi
    mkdir -p "$vol"
    ln -s "$vol" build
    # The build/ ignore pattern matches directories only, so git would list the symlink as untracked.
    ex="$common/info/exclude"
    grep -qx '/build' "$ex" 2>/dev/null || echo '/build' >> "$ex"
    grep -qx '/build.9p-old/' "$ex" 2>/dev/null || echo '/build.9p-old/' >> "$ex"
    echo ">>> build/ -> $vol (ext4 build volume; compile output stays off the 9p host mount)"
  else
    echo "build.sh: WARNING: build/ is on the 9p host mount and no ext4 build volume was found at the" >&2
    echo "  primary checkout's build/. Heavy compile I/O on 9p can kill the mount for every container." >&2
  fi
fi
# A build dir outside the tree must still find THIS tree's src/ai/data/heuristic_defaults.env. The engine
# now reads it from the source tree baked in at configure time (HeuristicDefaults.h, rule c); its fallback
# walks UP from the binary's real path, which from <primary>/build/wt/<name>/<Config>/ would otherwise reach
# the PRIMARY checkout's copy -- silently the wrong tree. A `src` link beside the configs keeps that
# fallback on this tree's file too.
# `decks` the same way: the unit tests that load a decklist (ResolveHeuristicDefaultsPath("decks/...")),
# among them the every-deck routing table, otherwise read the PRIMARY checkout's lists -- 2026-10-17 a
# rebased worktree failed that table on a deck folder the primary had not pulled yet.
# (Skipped inside the MTG_CCACHE namespace: $PWD there is the view path, which does not exist outside it.
# The outer run already made both links with the real path.)
if [ -L build ] && [ -z "${MTG_CCACHE_INNER:-}" ]; then
  bt="$(readlink -f build)"
  if [ -L "$bt/src" ] || [ ! -e "$bt/src" ]; then ln -sfn "$PWD/src" "$bt/src"; fi
  if [ -L "$bt/decks" ] || [ ! -e "$bt/decks" ]; then ln -sfn "$PWD/decks" "$bt/decks"; fi
fi

# PGO+LTO mode: its own single-config tree (build/pgo-work/ -> binaries in build/PGO/), trained on the
# named decks. Explicit Release type, so it can never be the -O0 tree the guard below exists for.
# See scripts/build_pgo.sh for the why/how and the SRC_TREE stamp scripts/mullgen.sh checks.
if [ "$cfg" = PGO ]; then
  if [ "${MTG_CCACHE:-}" = 1 ]; then
    echo ">>> MTG_CCACHE=1 is ignored for pgo: build_pgo.sh builds its own single-config tree (build/pgo-work)" >&2
    echo "    whose profile-use objects depend on the training run, so there is nothing to share across worktrees." >&2
  fi
  exec bash scripts/build_pgo.sh "$@"
fi

# ---- Shared compile cache (OPT-IN: MTG_CCACHE=1) -----------------------------------------------------------
# WHAT: compiles go through ccache with ONE cache on the build volume, shared by every linked worktree, so a
# worktree branched from the same tip as one already built recompiles only the TUs whose inputs really differ.
#
# WHY A MOUNT NAMESPACE: plain ccache shares nothing between our worktrees. The compile command is part of the
# cache key, and every -I and source path names the worktree (<primary>/.claude/worktrees/<name>/src, and the
# build dir <primary>/build/wt/<name>/generated); CCACHE_BASEDIR cannot help because the build dir is a link
# onto the volume, so the relative paths still contain <name>. So the build re-execs itself inside
# `unshare -rm` (an unprivileged user + mount namespace; kernel bind mounts outside one need CAP_SYS_ADMIN,
# which the devcontainer does not have) with the worktree bind-mounted at ONE fixed path ($VIEW/src) and its
# build dir at another ($VIEW/bld). CMake is configured from those view paths, so every worktree's compile
# commands are byte-identical and a TU with identical inputs is a direct cache hit. The mounts are private to
# the namespace, so parallel builds of different worktrees do not see each other's views; outside, the view
# dirs are just empty mount points. Files written in the namespace belong to the invoking user outside.
#
# WHAT STAYS THE SAME: outputs land where they always do (build/Release/mtg, build/Profile/... through the
# worktree's build/ link), and every binary still bakes the worktree's REAL source path (MTG_BAKED_SOURCE_DIR;
# the path literal lives in one generated TU, see CMakeLists.txt), so data-file lookup is unchanged.
#
# STICKY: the build dir remembers it was configured from the view (CMakeCache's CMAKE_HOME_DIRECTORY), and
# its ninja files name view paths that exist only inside the namespace. So a later ./build.sh in that worktree
# WITHOUT MTG_CCACHE stays in cache mode (and says so); MTG_CCACHE=0 switches back. Switching either way resets
# the CMake state of THAT build dir only (cache, CMakeFiles/ with its objects, ninja files, _deps/, generated/;
# never Release/ RelWithDebInfo/ Profile/), i.e. one full rebuild. A raw `cmake --build build` outside the
# namespace fails in a cache-mode tree: use ./build.sh.
#
# DIAGNOSTICS: compiler messages name view paths; the build output is rewritten view -> real on the fly, and
# the mapping is printed first. Debug info (relwithdebinfo/profile) records the view paths: in gdb use
#   set substitute-path <VIEW>/src <worktree>
#
# Knobs: MTG_CCACHE_DIR (cache, default <primary>/build/ccache), MTG_CCACHE_MAXSIZE (default 20G),
# MTG_CCACHE_BIN (ccache binary; default the unpacked release under <primary>/build/tools/, else PATH).
# Stats: <ccache> -d <primary>/build/ccache -s
ccache_reset_cmake_state() {   # $1 = the REAL build dir of this worktree; removes CMake state there only
  local d="$1"
  [ -n "$d" ] && [ -f "$d/CMakeCache.txt" ] || return 0
  echo ">>> resetting the CMake state of $d (switching shared-cache mode; outputs in $d/<Config>/ are kept)"
  rm -rf -- "$d/CMakeCache.txt" "$d/CMakeFiles" "$d/_deps" "$d/generated" "$d/build.ninja" \
            "$d"/build-*.ninja "$d/.ninja_deps" "$d/.ninja_log" "$d/cmake_install.cmake" \
            "$d/CTestTestfile.cmake" "$d/compile_commands.json"
}
if [ -z "${MTG_CCACHE_INNER:-}" ]; then
  case "${MTG_CCACHE:-}" in ''|0|1) ;; *) echo "build.sh: MTG_CCACHE must be 0 or 1 (got '${MTG_CCACHE}')" >&2; exit 2 ;; esac
  cc_common="$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || true)"
  cc_primary="$(dirname "${cc_common:-/nonexistent/.git}")"
  cc_view="$cc_primary/build/ccache-view"
  cc_bt=""; cc_in_view=0
  if [ -L build ]; then
    cc_bt="$(readlink -f build)"
    if [ -f "$cc_bt/CMakeCache.txt" ] \
       && grep -qx "CMAKE_HOME_DIRECTORY:INTERNAL=$cc_view/src" "$cc_bt/CMakeCache.txt"; then
      cc_in_view=1
    fi
  fi
  cc_on=0
  if [ "${MTG_CCACHE:-}" = 1 ]; then
    cc_on=1
  elif [ -z "${MTG_CCACHE:-}" ] && [ "$cc_in_view" = 1 ]; then
    echo ">>> this worktree's build dir is in shared-cache mode (configured with MTG_CCACHE=1): staying in it."
    echo "    MTG_CCACHE=0 ./build.sh switches back (one full rebuild)."
    cc_on=1
  elif [ "${MTG_CCACHE:-}" = 0 ] && [ "$cc_in_view" = 1 ]; then
    ccache_reset_cmake_state "$cc_bt"
  fi
  if [ "$cc_on" = 1 ]; then
    if [ ! -L build ] || [ "$(pwd -P)" = "$cc_primary" ] || [ "${cc_bt#"$cc_primary/build/wt/"}" = "$cc_bt" ]; then
      echo "build.sh: MTG_CCACHE=1 needs a linked worktree whose build/ links onto <primary>/build/wt/<name>" >&2
      echo "  (what ./build.sh sets up for a worktree on the 9p host mount). The primary checkout's build/ IS the" >&2
      echo "  volume holding every worktree's tree, the cache and the view mount points, so it is not supported." >&2
      echo "  Build here without it:  MTG_CCACHE=0 ./build.sh" >&2
      exit 2
    fi
    cc_bin="${MTG_CCACHE_BIN:-}"
    if [ -z "$cc_bin" ]; then
      for f in "$cc_primary"/build/tools/ccache-dl/ccache-*/ccache; do [ -x "$f" ] && cc_bin="$f"; done
    fi
    [ -n "$cc_bin" ] || cc_bin="$(command -v ccache 2>/dev/null || true)"
    if [ -z "$cc_bin" ] || [ ! -x "$cc_bin" ]; then
      echo "build.sh: MTG_CCACHE=1 but no ccache binary (set MTG_CCACHE_BIN, or unpack one under" >&2
      echo "  $cc_primary/build/tools/ccache-dl/ccache-<ver>-linux-x86_64-glibc/)" >&2
      exit 2
    fi
    if ! unshare -rm true 2>/dev/null; then
      echo "build.sh: MTG_CCACHE=1 needs unprivileged user namespaces ('unshare -rm' failed here)." >&2
      echo "  Build without it:  MTG_CCACHE=0 ./build.sh" >&2
      exit 2
    fi
    # A build dir configured from the real path must be re-configured from the view (one full rebuild).
    if [ "$cc_in_view" = 0 ]; then ccache_reset_cmake_state "$cc_bt"; fi
    mkdir -p "$cc_view/src" "$cc_view/bld"
    cc_dir="${MTG_CCACHE_DIR:-$cc_primary/build/ccache}"
    mkdir -p "$cc_dir"
    export MTG_CCACHE_INNER=1 MTG_CCACHE_BIN_RESOLVED="$cc_bin" \
           MTG_CCACHE_REAL_SRC="$(pwd -P)" MTG_CCACHE_REAL_BLD="$cc_bt" \
           MTG_CCACHE_VS="$cc_view/src" MTG_CCACHE_VB="$cc_view/bld"
    # The cache key must not depend on the build's directory (hash_dir is only relevant with -g; the view
    # makes it identical anyway). PCH (mtg-test's cmake_pch.hxx.gch) needs pch_defines,time_macros to be
    # cacheable at all; include_file_mtime/ctime keep direct mode on for headers a build just regenerated.
    export CCACHE_DIR="$cc_dir" CCACHE_NOHASHDIR=1 CCACHE_MAXSIZE="${MTG_CCACHE_MAXSIZE:-20G}" \
           CCACHE_SLOPPINESS="pch_defines,time_macros,include_file_mtime,include_file_ctime"
    echo ">>> shared compile cache: $CCACHE_DIR (max $CCACHE_MAXSIZE, $cc_bin)"
    echo ">>> view: $MTG_CCACHE_VS = $MTG_CCACHE_REAL_SRC ; $MTG_CCACHE_VB = $MTG_CCACHE_REAL_BLD"
    # shellcheck disable=SC2016
    exec unshare -rm -- bash -c '
      mount --bind "$MTG_CCACHE_REAL_SRC" "$MTG_CCACHE_VS" || { echo "build.sh: bind mount of the worktree failed" >&2; exit 2; }
      mount --bind "$MTG_CCACHE_REAL_BLD" "$MTG_CCACHE_VB" || { echo "build.sh: bind mount of the build dir failed" >&2; exit 2; }
      exec bash "$MTG_CCACHE_VS/build.sh" "$@"' build.sh "${orig_args[@]}"
  fi
fi

# Stale single-config tree guard. build/<Config>/ is an OUTPUT dir of the multi-config generator,
# NOT a build tree -- a CMakeCache.txt there came from a bare `cmake -S . -B build/Release`, which
# leaves CMAKE_BUILD_TYPE empty and compiles at -O0 (the ~10x slowdown in the header). Refuse
# rather than let the two trees fight over the same binary path.
for c in Release RelWithDebInfo Profile; do
  if [ -f "build/$c/CMakeCache.txt" ]; then
    echo "build.sh: stale single-config CMake tree at build/$c/" >&2
    echo "  build/<Config>/ is an OUTPUT directory of the multi-config generator, not a build tree." >&2
    echo "  A CMakeCache.txt there came from a bare 'cmake -S . -B build/$c', which compiles with" >&2
    echo "  NO optimization (~10x slower). Delete it and re-run:  rm -rf build/$c" >&2
    exit 1
  fi
done

# Configure/regenerate the Multi-Config tree. Always regenerate (cheap when nothing changed) so a
# newly-added config -- e.g. Profile -- gets its per-config ninja file before we build it. Reuse the
# existing generator if already configured; otherwise configure from CMakePresets.json (the same
# preset file the Windows build and the CI matrix use, so all three agree by construction).
if [ -n "${MTG_CCACHE_INNER:-}" ]; then
  # Inside the shared-cache namespace (above): configure from the fixed view paths, compile through ccache,
  # and bake the worktree's REAL path into the binaries (the view path does not exist outside the namespace).
  cc_defs=(-DCMAKE_C_COMPILER_LAUNCHER="$MTG_CCACHE_BIN_RESOLVED" -DCMAKE_CXX_COMPILER_LAUNCHER="$MTG_CCACHE_BIN_RESOLVED"
           -DMTG_BAKED_SOURCE_DIR="$MTG_CCACHE_REAL_SRC")
  cc_real() { sed -u -e "s#$MTG_CCACHE_VS#$MTG_CCACHE_REAL_SRC#g" -e "s#$MTG_CCACHE_VB#$MTG_CCACHE_REAL_BLD#g"; }
  if [ -f "$MTG_CCACHE_VB/CMakeCache.txt" ]; then
    cmake -S "$MTG_CCACHE_VS" -B "$MTG_CCACHE_VB" "${cc_defs[@]}" 2>&1 >/dev/null | cc_real >&2
  else
    echo ">>> configuring build/ from the shared-cache view (preset: linux -- Ninja Multi-Config)"
    cmake -S "$MTG_CCACHE_VS" --preset linux -B "$MTG_CCACHE_VB" "${cc_defs[@]}" 2>&1 >/dev/null | cc_real >&2
  fi
elif [ -f build/CMakeCache.txt ]; then
  cmake -S . -B build >/dev/null
else
  echo ">>> configuring build/ (preset: linux -- Ninja Multi-Config)"
  cmake --preset linux >/dev/null
fi

# MTG_BUILD_JOBS caps the compile parallelism so several worktree builds can share the box without
# oversubscribing it (total threads <= cores; load ~75 has coincided with 9p mount drops). Default: nproc.
jobs="${MTG_BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}"
echo ">>> build: $cfg on $jobs jobs -> build/$cfg/"
if [ -n "${MTG_CCACHE_INNER:-}" ]; then
  cc_stats() {   # "<hits> <misses>" of the whole cache (other builds sharing it count too)
    "$MTG_CCACHE_BIN_RESOLVED" --print-stats 2>/dev/null | awk -F'\t' '
      $1=="direct_cache_hit"||$1=="preprocessed_cache_hit"{h+=$2} $1=="cache_miss"{m+=$2} END{print h+0, m+0}'
  }
  read -r cc_h0 cc_m0 < <(cc_stats)
  # Compiler messages name view paths; rewrite them to the real ones as they stream (pipefail keeps the
  # build's exit status). compile_commands.json gets the same rewrite so editor tooling sees real paths.
  cmake --build "$MTG_CCACHE_VB" --config "$cfg" -j"$jobs" "${build_args[@]}" 2>&1 | cc_real
  if [ -f "$MTG_CCACHE_VB/compile_commands.json" ]; then
    cc_real < "$MTG_CCACHE_VB/compile_commands.json" > "$MTG_CCACHE_VB/compile_commands.json.tmp"
    mv -f "$MTG_CCACHE_VB/compile_commands.json.tmp" "$MTG_CCACHE_VB/compile_commands.json"
  fi
  read -r cc_h1 cc_m1 < <(cc_stats)
  echo ">>> ccache during this build: $((cc_h1 - cc_h0)) hits, $((cc_m1 - cc_m0)) misses (cache-wide counters:" \
       "concurrent builds sharing $CCACHE_DIR are included)"
else
  cmake --build build --config "$cfg" -j"$jobs" "${build_args[@]}"
fi
echo ">>> done: build/$cfg/  (config=$cfg, optimized)"
