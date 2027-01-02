cmake_minimum_required(VERSION 3.20)

# Guard against the silent -O0 footgun: a bare `cmake -S . -B build/Release` with no
# -DCMAKE_BUILD_TYPE leaves the type EMPTY, which compiles with NO optimization (~10x
# slower -- this cost us a ~26h Hinata gen chunk that should have been ~2h). Default an
# unset type to Release so even an unqualified configure is optimized. The canonical
# entry point is ./build.sh, which always sets an explicit optimized build type.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING
      "Build type (Release / RelWithDebInfo)" FORCE)
  message(STATUS "CMAKE_BUILD_TYPE was unset -> defaulting to Release (optimized). "
                 "Prefer ./build.sh to choose a mode.")
endif()

project(MagicDeckTester CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# A "Profile" configuration = Release (-O3) + debug symbols, for FAITHFUL profiling: -g does not
# change codegen, so this is instruction-identical to the shipped Release binary plus symbols. It is
# kept SEPARATE from RelWithDebInfo (which stays CMake-standard -O2 -g for friendlier crash stacks),
# so profiling reflects the real binary while debugging keeps its faithful stacks. Registered on
# multi-config generators (Ninja Multi-Config / MSVC) as `--config Profile`; `./build.sh profile` uses it.
if(CMAKE_CONFIGURATION_TYPES AND NOT "Profile" IN_LIST CMAKE_CONFIGURATION_TYPES)
  list(APPEND CMAKE_CONFIGURATION_TYPES Profile)
  set(CMAKE_CONFIGURATION_TYPES "${CMAKE_CONFIGURATION_TYPES}" CACHE STRING "" FORCE)
endif()

# Multi-config side of the -O0 guard above (the `if(NOT CMAKE_BUILD_TYPE ...)` branch never runs
# when CMAKE_CONFIGURATION_TYPES is set). Ninja Multi-Config builds the FIRST listed config when
# `cmake --build build` is given no --config, and the generator's stock list starts with Debug --
# so a bare build silently produced -O0 objects, and compile_commands.json was emitted with the
# Debug (-O0) flags. Drop Debug from the offered configs (CLAUDE.md: there is deliberately no -O0
# mode; a debug build must be a separate single-config tree, e.g.
# `cmake -DCMAKE_BUILD_TYPE=Debug -B build/Debug`) and pin the default config to Release as a
# backstop in case Debug is ever re-added.
if(CMAKE_CONFIGURATION_TYPES AND "Debug" IN_LIST CMAKE_CONFIGURATION_TYPES)
  list(REMOVE_ITEM CMAKE_CONFIGURATION_TYPES Debug)
  set(CMAKE_CONFIGURATION_TYPES "${CMAKE_CONFIGURATION_TYPES}" CACHE STRING "" FORCE)
  message(STATUS "mtg: removed Debug (-O0) from CMAKE_CONFIGURATION_TYPES -- use ./build.sh")
endif()
# CMAKE_DEFAULT_BUILD_TYPE is a NINJA MULTI-CONFIG-ONLY variable: the Visual Studio generators
# reject it outright ("does not support variable CMAKE_DEFAULT_BUILD_TYPE but it has been
# specified") and fail the generate step, so it must be scoped to the generator that has it.
# Nothing is lost on Windows -- a VS generator with no --config builds the FIRST entry of
# CMAKE_CONFIGURATION_TYPES, and both the preset and the list above put Release first, which is
# the same protection by ordering.
if(CMAKE_GENERATOR STREQUAL "Ninja Multi-Config" AND NOT CMAKE_DEFAULT_BUILD_TYPE)
  set(CMAKE_DEFAULT_BUILD_TYPE Release CACHE STRING
      "Config built by a bare `cmake --build build` (no --config)" FORCE)
endif()
# Profile config flags, per toolchain. GCC/Clang spell "optimize + symbols" as -O3 -g; MSVC as
# /O2 /Zi with /DEBUG on the link. An unguarded -O3 here made the whole Windows configure fail.
#
# FORCE IS LOAD-BEARING, NOT TIDINESS (2026-09-08). CMakePresets.json seeds
# CMAKE_CONFIGURATION_TYPES (which lists Profile) as a CACHE variable, so by the time this file
# runs, `project()` above has ALREADY created an EMPTY `CMAKE_CXX_FLAGS_PROFILE` cache entry for
# the custom config -- and a plain `set(<var> <value> CACHE STRING ...)` never overwrites an
# existing cache entry. The result was silent and total: `./build.sh profile` compiled with
# `FLAGS = -std=gnu++20` -- i.e. -O0, no -g -- so every "faithful profile" taken through it was a
# ~6x-slower UNOPTIMIZED binary whose hot symbols are non-inlined STL accessors
# (std::__is_constant_evaluated, vector<Counter>::begin) that do not exist in the shipped build.
# That is exactly the -O0 footgun the guard at the top of this file exists to prevent, one config
# over. FORCE makes the intended flags win over the empty auto-created entry.
if(MSVC)
  set(CMAKE_CXX_FLAGS_PROFILE "/O2 /Zi /DNDEBUG" CACHE STRING "Release + debug symbols (faithful profiling)" FORCE)
  set(CMAKE_C_FLAGS_PROFILE   "/O2 /Zi /DNDEBUG" CACHE STRING "Release + debug symbols (faithful profiling)" FORCE)
  set(CMAKE_EXE_LINKER_FLAGS_PROFILE    "/DEBUG /INCREMENTAL:NO" CACHE STRING "" FORCE)
  set(CMAKE_SHARED_LINKER_FLAGS_PROFILE "/DEBUG /INCREMENTAL:NO" CACHE STRING "" FORCE)
else()
  set(CMAKE_CXX_FLAGS_PROFILE "-O3 -g -DNDEBUG" CACHE STRING "Release + debug symbols (faithful profiling)" FORCE)
  set(CMAKE_C_FLAGS_PROFILE   "-O3 -g -DNDEBUG" CACHE STRING "Release + debug symbols (faithful profiling)" FORCE)
  set(CMAKE_EXE_LINKER_FLAGS_PROFILE    "" CACHE STRING "" FORCE)
  set(CMAKE_SHARED_LINKER_FLAGS_PROFILE "" CACHE STRING "" FORCE)
endif()
set(CMAKE_STATIC_LINKER_FLAGS_PROFILE "" CACHE STRING "" FORCE)
mark_as_advanced(CMAKE_CXX_FLAGS_PROFILE CMAKE_C_FLAGS_PROFILE
  CMAKE_EXE_LINKER_FLAGS_PROFILE CMAKE_SHARED_LINKER_FLAGS_PROFILE CMAKE_STATIC_LINKER_FLAGS_PROFILE)

# Opt-in deterministic hot-path profiling (see src/ai/Profiler.h). OFF by default
# so normal builds carry zero instrumentation overhead. NOTE: this is the COUNTER
# instrumentation, distinct from the Profile config above (-O3 -g, uninstrumented,
# via `./build.sh profile`). If counters are needed, configure a separate tree:
#   cmake -S . -B build-instr -DMTG_PROFILE=ON -DCMAKE_BUILD_TYPE=Release
option(MTG_PROFILE "Enable deterministic search profiling counters" OFF)

include(FetchContent)

FetchContent_Declare(
    pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG        v1.14
)
FetchContent_MakeAvailable(pugixml)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG        v3.11.3
)
FetchContent_MakeAvailable(nlohmann_json)

# Build-time engine fingerprint (see cmake/EngineFingerprint.cmake and
# docs/design/execution-trace-carry.md, Phase B). Regenerated on every build via a custom
# command so it tracks the real source on disk; only rewrites the header when it changes.
# mtg-core depends on it and exposes the generated include dir PUBLIC-ly, so both the runner
# and the analyzer see MTG_ENGINE_FP.
set(MTG_GENERATED_DIR "${CMAKE_BINARY_DIR}/generated")
set(MTG_ENGINE_FP_HEADER "${MTG_GENERATED_DIR}/engine_fp.h")
file(MAKE_DIRECTORY "${MTG_GENERATED_DIR}")
# The source tree this build belongs to, baked in so a binary reads ITS OWN tree's committed data files
# (src/ai/data/heuristic_defaults.env, and the unit tests' cards.json / decks) wherever the build dir lives.
# Walking up from the executable alone reached the PRIMARY checkout from a worktree whose build/ is a link
# onto the shared build volume. Configure-time and rewritten only when the path changes (no rebuilds).
# Resolution order and reasoning: src/core/HeuristicDefaults.h.
configure_file("${CMAKE_SOURCE_DIR}/cmake/build_source_dir.h.in" "${MTG_GENERATED_DIR}/build_source_dir.h" @ONLY)
add_custom_target(mtg_engine_fp
    BYPRODUCTS "${MTG_ENGINE_FP_HEADER}"
    COMMAND ${CMAKE_COMMAND}
            -DSRC_DIR=${CMAKE_SOURCE_DIR}/src
            -DOUT_FILE=${MTG_ENGINE_FP_HEADER}
            -P ${CMAKE_SOURCE_DIR}/cmake/EngineFingerprint.cmake
    COMMENT "Computing engine fingerprint (MTG_ENGINE_FP)"
    VERBATIM)

# Build-time MTG_* flag registry (same pattern): scanned from the source literals so the startup
# typo validator (src/core/FlagRegistry.cpp) and --list-flags can never drift from the code.
set(MTG_FLAG_REGISTRY_HEADER "${MTG_GENERATED_DIR}/flag_registry.h")
add_custom_target(mtg_flag_registry
    BYPRODUCTS "${MTG_FLAG_REGISTRY_HEADER}"
    COMMAND ${CMAKE_COMMAND}
            -DSRC_DIR=${CMAKE_SOURCE_DIR}/src
            -DOUT_FILE=${MTG_FLAG_REGISTRY_HEADER}
            -P ${CMAKE_SOURCE_DIR}/cmake/FlagRegistry.cmake
    COMMENT "Generating MTG_* flag registry"
    VERBATIM)

# Shared game engine library — linked by both the runner and the analyzer
add_library(mtg-core STATIC
    # Ninja emits object edges in this order. Start the two longest Release compiles early so
    # smaller engine objects can finish while they run instead of leaving a long link tail.
    src/ai/TurnSolver.cpp
    src/ai/DecisionProviders.cpp
    src/core/GameEngine.cpp
    src/core/SpellEffects.cpp
    src/core/GameLogger.cpp
    src/core/EffectHandler.cpp
    src/deck/DeckLoader.cpp
    src/ai/AIEngine.cpp
    src/ai/ProviderHeuristicRequired.cpp
    src/ai/ReviewedCastOrders.cpp
    src/ai/DiscardKeepLines.cpp
    src/ai/ManaPayment.cpp
    src/ai/ManaOracle.cpp
    src/ai/LinePayProbe.cpp
    src/ai/PlanContext.cpp
    src/ai/LandPlay.cpp
    src/ai/Combat.cpp
    src/ai/KeepModel.cpp
    src/runner/GoldFishRunner.cpp
    src/runner/BatchRunner.cpp
    src/runner/BatchPartial.cpp
    src/cards/CardDatabase.cpp
    src/core/NameRegistry.cpp
    src/core/PoolAllocator.cpp
    src/core/FlagRegistry.cpp
    src/core/MemBudget.cpp
    src/core/Tier2Overflow.cpp
)
target_include_directories(mtg-core PUBLIC src "${MTG_GENERATED_DIR}")
target_link_libraries(mtg-core PUBLIC pugixml::pugixml nlohmann_json::nlohmann_json)
add_dependencies(mtg-core mtg_engine_fp mtg_flag_registry)

# MSVC settings that are REQUIRED, not stylistic -- each one is a hard build failure without it:
#   /bigobj     src/ai/TurnSolver.cpp is ~25k lines and blows past COFF's 65,535-section limit.
#   /utf-8      23 sources contain non-ASCII (em-dashes, arrows) in comments and literals; MSVC
#               otherwise decodes them in the system codepage (C4819, and mangled literals).
#   /EHsc       the engine uses exceptions (nlohmann::json throws); MSVC's default is no model.
#   /permissive- conformance, so the code that GCC accepts is held to the same standard rules.
# PUBLIC so the runner, analyzer and unit tests inherit them (they compile the same headers).
if(MSVC)
    target_compile_options(mtg-core PUBLIC /bigobj /utf-8 /EHsc /permissive-)
endif()

# Lay the diagnostic print branches out away from the hot code (src/core/ColdDiagnostics.h; GCC/Clang attributes).
# Layout only: games are byte-identical. The compiler's depfile tracks the header.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(mtg-core PRIVATE "SHELL:-include \"${CMAKE_CURRENT_SOURCE_DIR}/src/core/ColdDiagnostics.h\"")
endif()

# /STACK:8388608 -- an 8 MB stack RESERVE, the Linux default (ulimit -s 8192), so a Windows binary
# recurses as deep as the Linux one every limit was sized on. Windows reserves 1 MB per thread
# otherwise, and std::thread workers inherit the executable's reserve, so this covers the batch
# workers too. Reserve only: pages are committed as the stack grows. Without it the executor's
# draw-breakpoint recursion (AIEngine::TakeTurn resolve_draw_breakpoint, capped at 40 levels, a full
# TurnSolver::Plan per frame) overflowed on Windows at 906d3c0a4 (CI 44850211999: unit test "Executor
# d0: an UNPAID draw-engine cast opens no breakpoint re-solve", SIGSEGV - Stack overflow) while
# passing on Linux. INTERFACE so every executable linking mtg-core gets it (mtg, mtg-analyze, mtg-test).
if(MSVC)
    target_link_options(mtg-core INTERFACE /STACK:8388608)
endif()

# /MP: compile a target's sources in parallel. NOT required, but the Visual Studio generator
# otherwise builds each project's files one at a time (`--build -j N` only parallelises across
# projects), so mtg-test's ~150 test TUs compiled serially and the Windows CI build took 2-3x
# Linux's. Under Ninja (cl is invoked per file) it is a no-op. PUBLIC, like the block above, so
# every target that links mtg-core (the runner, the analyzer, mtg-test) gets it.
if(MSVC AND CMAKE_GENERATOR MATCHES "Visual Studio")
    target_compile_options(mtg-core PUBLIC /MP)
endif()

# zlib, so the runtime can read gzipped deck profiles (.json.gz). This is NOT optional in
# practice: EVERY deck ships its exhaustive keep/bottom mulligan table as
# decks/<name>/<name>.keepmodel.exhaustive.profile.json.gz (the raw table is ~13 MB; gzip -> ~1-2 MB).
# A build without zlib reads those as an EMPTY default profile, so the deck silently plays
# different mulligans -- a behaviour divergence with no visible cause. That is exactly what a
# stock Windows box (no system zlib, no vcpkg) used to get.
#
# So: prefer the system zlib, and FALL BACK to building it via FetchContent when absent. Either
# way MTG_HAVE_ZLIB is defined and .gz reading works, on every platform, with no user setup.
# -DMTG_FETCH_ZLIB=OFF opts out of the fallback (the no-zlib path then warns loudly at runtime --
# see ReadProfileText in src/ai/MulliganProfileIO.h).
option(MTG_FETCH_ZLIB "Build zlib via FetchContent when the system has none" ON)
find_package(ZLIB QUIET)
if(ZLIB_FOUND)
    message(STATUS "mtg: linking zlib (${ZLIB_VERSION_STRING}) -- gzipped profiles enabled")
    target_link_libraries(mtg-core PUBLIC ZLIB::ZLIB)
    target_compile_definitions(mtg-core PUBLIC MTG_HAVE_ZLIB)
elseif(MTG_FETCH_ZLIB)
    message(STATUS "mtg: no system zlib -- building it via FetchContent (gzipped profiles enabled)")
    set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(
        zlib
        GIT_REPOSITORY https://github.com/madler/zlib.git
        GIT_TAG        v1.3.1
    )
    FetchContent_MakeAvailable(zlib)
    # zlib's own CMake exports `zlibstatic` (and `zlib` for the shared build) but no ZLIB::ZLIB,
    # and its generated zconf.h lands in the BINARY dir -- both include dirs are needed.
    target_include_directories(mtg-core PUBLIC "${zlib_SOURCE_DIR}" "${zlib_BINARY_DIR}")
    target_link_libraries(mtg-core PUBLIC zlibstatic)
    target_compile_definitions(mtg-core PUBLIC MTG_HAVE_ZLIB)
else()
    message(WARNING "mtg: zlib not found and MTG_FETCH_ZLIB=OFF -- gzipped mulligan tables will "
                    "NOT be read; decks fall back to default mulligans (the runtime warns).")
endif()

if(MTG_PROFILE)
    target_compile_definitions(mtg-core PUBLIC MTG_PROFILE)
endif()

# Optional: a fast general allocator. The simulator is malloc/free-bound on the search
# hot path (the per-node GameState deep-copy is millions of small short-lived
# allocations), so a small-object-pool allocator cuts a large slice of wall time. Linked
# CONDITIONALLY and allocator-agnostically so the build works on any platform with or
# without one -- it only changes WHERE memory lives, never the data/logic, so results stay
# byte-identical regardless of which (or no) allocator each platform uses.
#
# Preference order: jemalloc (first-class on Linux/Unix; the dev container installs
# libjemalloc-dev, so a rebuild turns it on) -> mimalloc (first-class on Windows AND
# cross-platform, so a future MSVC build can opt in) -> the system allocator. Override
# with -DMTG_USE_FAST_ALLOC=OFF.
#
# NOTE (Windows): linking mimalloc overrides new/malloc automatically on Linux via symbol
# interposition; an MSVC build additionally needs mimalloc's redirect/override mechanism
# (mimalloc-redirect.dll, or the mimalloc-new-delete header for static linking) -- wire
# that up when the Windows build is actually set up.
option(MTG_USE_FAST_ALLOC "Link a fast allocator (jemalloc, else mimalloc) if available" ON)
if(MTG_USE_FAST_ALLOC)
    find_library(JEMALLOC_LIB jemalloc)
    if(JEMALLOC_LIB)
        message(STATUS "mtg: linking jemalloc (${JEMALLOC_LIB})")
        # --no-as-needed around jemalloc ONLY (GNU ld). Ubuntu's GCC links with --as-needed by default,
        # and under -flto (the PGO build, scripts/build_pgo.sh) GCC's LTO symbol table does not list the
        # builtin malloc/free references, so the linker saw nothing it needed from libjemalloc and dropped
        # it from DT_NEEDED: every build/PGO binary ran on GLIBC malloc while Release ran on jemalloc. Its
        # per-arena high-water retention is the RSS ratchet of long PGO runs whose tracked pools sit empty
        # (Shades mullgen 2026-12-16: 7.9 of 8.5 GB in glibc arena heaps, cap abort after 1.5 h).
        # build_pgo.sh refuses to install a PGO binary without jemalloc in DT_NEEDED.
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            target_link_libraries(mtg-core PUBLIC "-Wl,--push-state,--no-as-needed" ${JEMALLOC_LIB} "-Wl,--pop-state")
        else()
            target_link_libraries(mtg-core PUBLIC ${JEMALLOC_LIB})
        endif()
    else()
        # Prefer mimalloc's own CMake package (exports the `mimalloc` target), else a bare lib.
        find_package(mimalloc CONFIG QUIET)
        if(TARGET mimalloc)
            message(STATUS "mtg: linking mimalloc (CMake package)")
            target_link_libraries(mtg-core PUBLIC mimalloc)
        else()
            find_library(MIMALLOC_LIB mimalloc)
            if(MIMALLOC_LIB)
                message(STATUS "mtg: linking mimalloc (${MIMALLOC_LIB})")
                target_link_libraries(mtg-core PUBLIC ${MIMALLOC_LIB})
            else()
                message(STATUS "mtg: no fast allocator found -- using the system allocator")
            endif()
        endif()
    endif()
endif()

# Runner: goldfish simulator
add_executable(mtg src/main.cpp)
target_link_libraries(mtg PRIVATE mtg-core)

# Analyzer: search-based deck analysis, outputs DeckProfile JSON
add_executable(mtg-analyze
    src/analyzer/main.cpp
    src/analyzer/AnalyzerEngine.cpp
    src/analyzer/KeepModelTrainer.cpp
    src/analyzer/EquivalenceDiscovery.cpp
    src/analyzer/ExhaustiveKeep.cpp
)
target_link_libraries(mtg-analyze PRIVATE mtg-core)

# Full unit suite: direct rules, executor/rollout, and search checks. Ordinary build.sh calls
# select mtg and mtg-analyze; regression builds the small target below, and overnight/CI build
# this complete target explicitly.
#   ctest --test-dir build -C Release        (or just run build/Release/mtg-test)
FetchContent_Declare(
    doctest
    GIT_REPOSITORY https://github.com/doctest/doctest.git
    GIT_TAG        v2.4.11
)
# doctest v2.4.11's own CMakeLists declares a cmake_minimum_required below 3.5. CMake 3.x only
# WARNS about that; CMake >= 4.0 REMOVED the compatibility and errors out, which is a hard
# configure failure on any machine with a current CMake (it is what broke the first Windows CI
# run, whose runner ships CMake 4.x -- our container's 3.28 merely warned, so this was invisible
# locally). CMAKE_POLICY_VERSION_MINIMUM is CMake's own documented escape hatch. Scoped to this
# dependency and unset immediately after, so OUR policy scope is untouched -- the other three
# FetchContent deps configure clean and must not be silently relaxed too.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_MakeAvailable(doctest)
unset(CMAKE_POLICY_VERSION_MINIMUM)
enable_testing()
add_executable(mtg-test
    test/unit/test_cantrips.cpp
    test/unit/test_curses.cpp
    test/unit/test_mana_payment.cpp
    test/unit/test_deeproot_pilgrimage.cpp
    test/unit/test_hand_demand_pay.cpp
    test/unit/test_odo_flat_gate_cut.cpp
    test/unit/test_rollout_cut_store.cpp
    test/unit/test_rgc_widen.cpp
    test/unit/test_repeat_abort.cpp
    test/unit/test_shadowborn_lakeprof.cpp
    test/unit/test_mana_oracle.cpp
    test/unit/test_dragons_eng.cpp
    test/unit/test_board_identity.cpp
    test/unit/test_sac_land_class_pin.cpp
    test/unit/test_bloodsun_fastbond.cpp
    test/unit/test_bloodsun_step5.cpp
    test/unit/test_bloodsun_revelation.cpp
    test/unit/test_ordered_tutor.cpp
    test/unit/test_triad_permissions.cpp
    test/unit/test_free_cast_sources.cpp
    test/unit/test_triad_land.cpp
    test/unit/test_life_changes.cpp
    test/unit/test_searing_legacy_deaths.cpp
    test/unit/test_bloodsun_lotus.cpp
    test/unit/test_bloodsun_suppression.cpp
    test/unit/test_land_type_grant.cpp
    test/unit/test_laststand_sideboard.cpp
    test/unit/test_bring_to_light.cpp
    test/unit/test_bloodsun_userprune.cpp
    test/unit/test_bloodsun_nestedbp.cpp
    test/unit/test_bloodsun_step7.cpp
    test/unit/test_bloodsun_perf.cpp
    test/unit/test_counter_list.cpp
    test/unit/test_batch_partial.cpp
    test/unit/test_fill_gate.cpp
    test/unit/test_helper_engine.cpp
    test/unit/test_dup_action_fold.cpp
    test/unit/test_kitty_discard.cpp
    test/unit/test_bucket_policy.cpp
    test/unit/test_equiv_legal_probes.cpp
    test/unit/test_morph_doubler_exalted.cpp
    test/unit/test_cost_reducers.cpp
    test/unit/test_escalation_budget.cpp
    test/unit/test_fit_gate.cpp
    test/unit/test_rollout_from.cpp
    test/unit/test_sampled_gate.cpp
    test/unit/test_subtype_registry.cpp
    test/unit/test_greedy_window.cpp
    test/unit/test_cumulative_upkeep.cpp
    test/unit/test_terastodon_k.cpp
    test/unit/test_upkeep_tutor_search.cpp
    test/unit/test_swords_redirect.cpp
    test/unit/test_sac_rank_hook.cpp
    test/unit/test_provider_relocations.cpp
    test/unit/test_provider_prunes.cpp
    test/unit/test_m2_land_drop.cpp
    test/unit/test_staged_lockstep.cpp
    test/unit/test_sac_mana_act_demand.cpp
    test/unit/test_sac_outlet_pay.cpp
    test/unit/test_bp_resume_line_hold.cpp
    test/unit/test_rollout_land_act_color.cpp
    test/unit/test_opponent_deck.cpp
    test/unit/test_mill_rules.cpp
    test/unit/test_breaching_clauses.cpp
    test/unit/test_midrange_burn_permanents.cpp
    test/unit/test_figure_of_destiny.cpp
    test/unit/test_kithkin_cards.cpp
    test/unit/test_martyr_lifegain_cards.cpp
    test/unit/test_spirits_cards.cpp
    test/unit/test_spirit_labyrinth.cpp
    test/unit/test_held_fetch_crack_first.cpp
    test/unit/test_spirits_souls.cpp
    test/unit/test_spirits_geist_wanderer.cpp
    test/unit/test_spirits_millicent.cpp
    test/unit/test_spirits_skyclave_orchid.cpp
    test/unit/test_enchanted_evening_simple.cpp
    test/unit/test_enchanted_evening_lock1.cpp
    test/unit/test_enchanted_evening_lock2.cpp
    test/unit/test_enchanted_evening_lock35.cpp
    test/unit/test_enchanted_evening_lock4.cpp
    test/unit/test_enchanted_evening_grove_prune.cpp
    test/unit/test_keep_mana_search_prunes.cpp
    test/unit/test_spirits_usher.cpp
    test/unit/test_spirits_fetch_rule.cpp
    test/unit/test_spirits_discard.cpp
    test/unit/test_lurrus.cpp
    test/unit/test_jumbo_cactuar.cpp
    test/unit/test_edf_blink_target.cpp
    test/unit/test_flicker_rules.cpp
    test/unit/test_endstep_human.cpp
    test/unit/test_edf_d0_play.cpp
    test/unit/test_critter_lifegain.cpp
    test/unit/test_mass_death_sba.cpp
    test/unit/test_selesnya_lifegain.cpp
    test/unit/test_lifegain_instants.cpp
    test/unit/test_accomplished_alchemist.cpp
    test/unit/test_bottom_pref_order.cpp
    test/unit/test_placeholder_hands.cpp
    test/unit/test_bottom_via_discard.cpp
    test/unit/test_karoo_tap_in_response.cpp
    test/unit/test_cont_unseen_pending.cpp
    test/unit/test_karoo_bounce_search.cpp
    test/unit/test_karoo_position.cpp
    test/unit/test_grozoth_amulet_karoo.cpp
    test/unit/test_grozoth_cards.cpp
    test/unit/test_grozoth_provider.cpp
    test/unit/test_human_sequence_pin.cpp
    test/unit/test_hinata_crackle_count.cpp
    test/unit/test_restrictor_order.cpp
    test/unit/test_hinata_cast_order.cpp
    test/unit/test_fungus_revision.cpp
    test/unit/test_paradise_mantle.cpp
    test/unit/test_badger_grant_sites.cpp
    test/unit/test_land_tap_bonus.cpp
    test/unit/test_x_hydras.cpp
    test/unit/test_hydras_walkers.cpp
    test/unit/test_hydras_cast_order.cpp
    test/unit/test_hydras_discard.cpp
    test/unit/test_cache_read_guard.cpp
    test/unit/test_domain_widen_partial.cpp
    test/unit/test_ramp_filter_c_feed.cpp
    test/unit/test_land_aura_order_hold.cpp
    test/unit/test_land_aura_domain.cpp
    test/unit/test_domain_open_exact.cpp
    test/unit/test_dork_atk_provider_hold.cpp
    test/unit/test_first_pass_stage.cpp
    test/unit/test_kicker_additional_cost.cpp
    test/unit/test_walls_cards.cpp
    test/unit/test_morph_pumps.cpp
    test/unit/test_morph.cpp
    test/unit/test_boars_cards.cpp
    test/unit/test_beasts_cards.cpp
    test/unit/test_fetch_crack_first.cpp
    test/unit/test_boars_zhurtaa.cpp
    test/unit/test_boars_herald.cpp
    test/unit/test_needle_drop_vexing_devil.cpp
    test/unit/test_creature_burn_batch1.cpp
    test/unit/test_creature_burn_batch2.cpp
    test/unit/test_creature_burn_batch3.cpp
    test/unit/test_creatureless_burn.cpp
    test/unit/test_creature_burn_browbeat_m2.cpp
    test/unit/test_boars_endraze.cpp
    test/unit/test_boars_raggadragga.cpp
    test/unit/test_boars_decimator.cpp
    test/unit/test_boars_ilharg.cpp
    test/unit/test_boars_i5b.cpp
    test/unit/test_boars_fetch_rank.cpp
    test/unit/test_flicker_fetch_rank.cpp
    test/unit/test_sea_creatures_mana.cpp
    test/unit/test_sea_combat.cpp
    test/unit/test_sea_sagas.cpp
    test/unit/test_sea_bounce.cpp
    test/unit/test_sea_sin.cpp
    test/unit/test_sea_gorger.cpp
    test/unit/test_sea_sin_dies.cpp
    test/unit/test_provider_heuristic_required.cpp
    test/unit/test_plan_pool_floor.cpp
    test/unit/test_keep_table.cpp
    test/unit/test_probe_carry_gate.cpp
    test/unit/test_angels_tribal.cpp
    test/unit/test_game_work_meter.cpp
    test/unit/test_keyword_mask.cpp
    test/unit/test_pirates.cpp
    test/unit/test_vial_target_from_decklist.cpp
    test/unit/test_passive_opponent_lands.cpp
    test/unit/test_opponent_land_entry.cpp
    test/unit/test_pirates_provider.cpp
    test/unit/test_shadowborn_int1.cpp
    test/unit/test_shadowborn_int2.cpp
    test/unit/test_shadowborn_int3.cpp
    test/unit/test_shadowborn_int4.cpp
    test/unit/test_shadowborn_int5.cpp
    test/unit/test_shadowborn_int6.cpp
    test/unit/test_shadowborn_int8.cpp
    test/unit/test_shadowborn_int9.cpp
    test/unit/test_shadowborn_mainphase.cpp
    test/unit/test_sea_main_phase.cpp
    test/unit/test_sea_discard.cpp
    test/unit/test_etb_dig_breakpoint.cpp
    test/unit/test_etb_treasure_spend.cpp
    test/unit/test_payable_order.cpp
    test/unit/test_etb_target_carriage.cpp
    test/unit/test_panharmonicon_hard_stop.cpp
    test/unit/test_in_place_rename.cpp
    test/unit/test_battle_cry.cpp
    test/unit/test_vampires_combat.cpp
    test/unit/test_stompy_order.cpp
    test/unit/test_jorn_untap.cpp
    test/unit/test_snow_prepay.cpp
    test/unit/test_double_strike_grants.cpp
    test/unit/test_equip_all_free.cpp
    test/unit/test_begin_combat_attach.cpp
    test/unit/test_reconfigure.cpp
    test/unit/test_magnetic_theft.cpp
    test/unit/test_vampires_outlets.cpp
    test/unit/test_vampires_madness.cpp
    test/unit/test_vampires_lords.cpp
    test/unit/test_vampires_convoke.cpp
    test/unit/test_vampires_sweep.cpp
    test/unit/test_vampires_payer.cpp
    test/unit/test_vampires_order_discard.cpp
    test/unit/test_vampires_perf.cpp
    test/unit/test_leaf_kill_only.cpp
    test/unit/test_playout_bp_resolve.cpp
    test/unit/test_leafless_reads_leafed.cpp
    test/unit/test_leaf_game_over.cpp
    test/unit/test_vampires_perf_p.cpp
    test/unit/test_po_w0_fold.cpp
    test/unit/test_vampires_madness_arms.cpp
    test/unit/test_sigardas_aid.cpp
    test/unit/test_cast_riders.cpp
    test/unit/test_remand_self_target.cpp
    test/unit/test_forge_anew.cpp
    test/unit/test_attach_folds.cpp
    test/unit/test_site9_cycle_stop.cpp
    test/unit/test_equip_host_fold.cpp
    test/unit/test_attach_order.cpp
    test/unit/test_attack_attach_equipment.cpp
    test/unit/test_d0_epoch.cpp
    test/unit/test_equip_route_key.cpp
    test/unit/test_prevent_damage.cpp
    test/unit/test_prevent_damage_spells.cpp
    test/unit/test_prevent_damage_creatures.cpp
    test/unit/test_red_elementals.cpp
    test/unit/test_unearth_leave_paths.cpp
    test/unit/test_prevent_damage_discard.cpp
    test/unit/test_prevent_damage_wish.cpp
    test/unit/test_black_drain_blood_bond.cpp
    test/unit/test_black_drain_removal.cpp
    test/unit/test_black_drain_cast_order.cpp
    test/unit/test_soldiers_cathar.cpp
    test/unit/test_soldiers_vial_order.cpp
    test/unit/test_soldiers_breach_cast_order.cpp
    test/unit/test_kitty_cast_order.cpp
    test/unit/test_dork_growth_x.cpp
    test/unit/test_snow_scry.cpp
    test/unit/test_bruna.cpp
    test/unit/test_bruna_sweep.cpp
    test/unit/test_bruna_sideboard.cpp
    test/unit/test_mycotyrant.cpp
    test/unit/test_landfall.cpp
    test/unit/test_mossborn_hydra.cpp
    test/unit/test_scute_cub.cpp
    test/unit/test_moraug.cpp
    test/unit/test_combat_staged_out.cpp
    test/unit/test_combat_entry_markers.cpp
    test/unit/test_sac_fodder_menu.cpp
    test/unit/test_kessig_wolf_run.cpp
    test/unit/test_landfall_self_payoffs.cpp
    test/unit/test_galadriel.cpp
    test/unit/test_lfe_etb.cpp
    test/unit/test_lfe_enum_fixes.cpp
    test/unit/test_courser.cpp
    test/unit/test_land_search.cpp
    test/unit/test_fetched_land_entry.cpp
    test/unit/test_land_search_gaps.cpp
    test/unit/test_tutor_fail_to_find.cpp
    test/unit/test_colossus_cast_order.cpp
    test/unit/test_giants_discard.cpp
    test/unit/test_tectonic_axis.cpp
    test/unit/test_lackey_axis.cpp
    test/unit/test_combat_stable_sources.cpp
    test/unit/test_antilife_tutor.cpp
    test/unit/test_martyr_tutor_prune.cpp
    test/unit/test_fluctuator_discard.cpp
    test/unit/test_fluctuator_order.cpp
    test/unit/test_melira_pod_discard.cpp
    test/unit/test_tutor_merit_rules.cpp
    test/unit/test_auras_discard.cpp
    test/unit/test_auras_cast_order.cpp
    test/unit/test_auras_restricted_new_creature.cpp
    test/unit/test_equip_one_host_ds_gate.cpp
    test/unit/test_eldrazi_flicker_discard.cpp
    test/unit/test_midrange_burn_spells.cpp
    test/unit/test_elves.cpp
    test/unit/test_wellwisher_elves.cpp
    test/unit/test_elves_provider.cpp
    test/unit/test_worldfire.cpp
    test/unit/test_storage_lands.cpp
    test/unit/test_storage_lands_policy.cpp
    test/unit/test_worldfire_ltb.cpp
    test/unit/test_burn_discard.cpp
    test/unit/test_burn_cast_order.cpp
    test/unit/test_cmc_burn_cast_order.cpp
    test/unit/test_firebreathing_order.cpp
    test/unit/test_reviewed_cast_orders.cpp
    test/unit/test_creature_giving_discard.cpp
    test/unit/test_creature_giving_cast_order.cpp
    test/unit/test_goblins_discard.cpp
    test/unit/test_dragonstorm_discard.cpp
    test/unit/test_dragonstorm_ritual_order.cpp
    test/unit/test_dragonstorm_user_order.cpp
    test/unit/test_dragonstorm_followups.cpp
    test/unit/test_line_reducer_keep.cpp
    test/unit/test_line_keep_all.cpp
    test/unit/test_line_keep_rock.cpp
    test/unit/test_line_keep_crit.cpp
    test/unit/test_worldfire_line_keep.cpp
    test/unit/test_worldfire_cont_line.cpp
    test/unit/test_dragonstorm_line_keep.cpp
    test/unit/test_breaching_dragonstorm_discard.cpp
    test/unit/test_angels_discard.cpp
    test/unit/test_angels_cast_order.cpp
    test/unit/test_line_payer.cpp
    test/unit/test_stated_rest.cpp
    test/unit/test_critterlifegain_discard.cpp
    test/unit/test_lhc_rules.cpp
    test/unit/test_critterlifegain_cast_order.cpp
    test/unit/test_fungus_discard.cpp
    test/unit/test_selesnyalifegain_discard.cpp
    test/unit/test_knights_discard.cpp
    test/unit/test_knights_cast_order.cpp
    test/unit/test_whiteknights_discard.cpp
    test/unit/test_whiteknights_cast_order.cpp
    test/unit/test_slivers_discard.cpp
    test/unit/test_zombies_discard.cpp
    test/unit/test_slivers_replicate_searched.cpp
    test/unit/test_discard_distance.cpp
    test/unit/test_selesnya_d0_defects.cpp
    test/unit/test_attack_projection.cpp
    test/unit/test_edf_prospective_null.cpp
    test/unit/test_edf_untap_credit.cpp
    test/unit/test_edf_prepay_energy.cpp
    test/unit/test_prepay_colours.cpp
    test/unit/test_prepay_c_not_wild.cpp
    test/unit/test_prepay_wild_true.cpp
    test/unit/test_line_generic.cpp
    test/unit/test_line_payer_attack.cpp
    test/unit/test_pay_refine.cpp
    test/unit/test_edf_aura_payer.cpp
    test/unit/test_edf_route_board_deploy.cpp
    test/unit/test_edf_goff_verify.cpp
    test/unit/test_edf_tapahead_pending_pip.cpp
    test/unit/test_edf_pay_rescue.cpp
    test/unit/test_edf_aura_payer_as_executed.cpp
    test/unit/test_dig_searched_choice.cpp
    test/unit/test_th_held_drop.cpp
    test/unit/test_freecast_x_zero.cpp
    test/unit/test_bp_wave_empty.cpp
    test/unit/test_bp_dev_seq.cpp
    test/unit/test_dev_seq_tail_skip.cpp
    test/unit/test_edf_cast_order.cpp
    test/unit/test_speaker_of_the_heavens.cpp
    test/unit/test_ancestors_prophet.cpp
    test/unit/test_westvale_abbey.cpp
    test/unit/test_path_to_exile.cpp
    test/unit/test_human_prepay_demand.cpp
    test/unit/test_human_shock_default.cpp
    test/unit/test_human_line_joint_pay.cpp
    test/unit/test_niv_draw_trigger.cpp
    test/unit/test_sulfur_falls_probe.cpp
    test/unit/test_generator_servant.cpp
    test/unit/test_garth_lotus_crack.cpp
    test/unit/test_opponent_draw_targets.cpp
    test/unit/test_coin_route.cpp
    test/unit/test_passive_bp_records.cpp
    test/unit/test_observed_continuation.cpp
    test/unit/test_rock_seq_credit.cpp
    test/unit/test_rock_feed_order.cpp
    test/unit/test_servant_haste_keep.cpp
    test/unit/test_niv_cast_order.cpp
    test/unit/test_seq_free_attach.cpp
    test/unit/test_echo_staged_gas.cpp
    test/unit/test_echo_axis.cpp
    test/unit/test_doth_axis.cpp
    test/unit/test_placeholder_reads.cpp
    test/unit/test_manual_tap_sources.cpp
    test/unit/test_niv_payment_holes.cpp
    test/unit/test_brainstorm.cpp
    test/unit/test_one_applier_log.cpp
    test/unit/test_gods_careful_study.cpp
    test/unit/test_gods_replenish.cpp
    test/unit/test_gods_coliseum.cpp
    test/unit/test_gods_dredge.cpp
    test/unit/test_gods_timing.cpp
    test/unit/test_gods_targeted.cpp
    test/unit/test_keep_mana.cpp
    test/unit/test_keep_mana_b.cpp
    test/unit/test_keep_mana_provider.cpp
    test/unit/test_niv_brainstorm_rule.cpp
    test/unit/test_depletion_sba.cpp
    test/unit/test_rfx_pipeline.cpp
    test/unit/test_rollout_burn_kill.cpp
    test/unit/test_owner_graveyard.cpp
    test/unit/test_nc_scry_unseen.cpp
    test/unit/test_cast_scry_search.cpp
    test/unit/test_burn_scry.cpp
    test/unit/test_izzet_mana_fidelity.cpp
    test/unit/test_depletion_hold.cpp
    test/unit/test_lfe_fury.cpp
    test/unit/test_lfe_fixpay.cpp
    test/unit/test_clerics_cavern_type.cpp
    test/unit/test_clerics_linked_exile.cpp
    test/unit/test_clerics_well.cpp
    test/unit/test_clerics_cast_order.cpp
    test/unit/test_lfe_integration.cpp
    test/unit/test_cyclone_phase1.cpp
    test/unit/test_extra_turns_big_spells.cpp
    test/unit/test_extra_turns_permanents.cpp
    test/unit/test_cyclone_phase2.cpp
    test/unit/test_cyclone_phase3.cpp
    test/unit/test_sacdraw_refind.cpp
    test/unit/test_cyclone_phase4.cpp
    test/unit/test_cyclone_phase5.cpp
    test/unit/test_cyclone_stage5.cpp
    test/unit/test_cyclone_cantrip_order.cpp
    test/unit/test_cyclone_remand_chain.cpp
    test/unit/test_cyclone_refs.cpp
    test/unit/test_cyclone_sound_folds.cpp
    test/unit/test_known_library.cpp
    test/unit/test_cyclone_cantrip_plans.cpp
    test/unit/test_spell_copy_id.cpp
    test/unit/test_cyclone_discard_buckets.cpp
    test/unit/test_cyclone_cast_order.cpp
    test/unit/test_tier2_overflow.cpp
    test/unit/test_merfolk_turns.cpp
    test/unit/test_mazes_end.cpp
    test/unit/test_mazes_end_i2.cpp
    test/unit/test_mazes_end_i3.cpp
    test/unit/test_shrines.cpp
    test/unit/test_shrines_rest.cpp
    test/unit/test_mazes_end_i4.cpp
    test/unit/test_mazes_end_p1d.cpp
    test/unit/test_mazes_end_summit_pay.cpp
    test/unit/test_mazes_end_p5.cpp
    test/unit/test_mazes_end_p7.cpp
    test/unit/test_mazes_end_p7d.cpp
    test/unit/test_mazes_end_p5b.cpp
    test/unit/test_mazes_end_f1.cpp
    test/unit/test_mazes_end_p6.cpp
    test/unit/test_mazes_end_p5d6.cpp
    test/unit/test_mazes_end_f5.cpp
    test/unit/test_summit_twin_fold.cpp
    test/unit/test_mazes_end_f6.cpp
    test/unit/test_mazes_end_rank_object.cpp
    test/unit/test_greedy_tie_scoring.cpp
    test/unit/test_free_turns.cpp
    test/unit/test_heuristic_defaults_path.cpp
    test/unit/test_black_drain_bodies.cpp
    test/unit/test_black_drain_discard.cpp
    test/unit/test_black_drain_liliana.cpp
    test/unit/test_planeswalkers_batch_a.cpp
    test/unit/test_planeswalkers_batch_b1.cpp
    test/unit/test_planeswalkers_batch_b2.cpp
    test/unit/test_planeswalkers_batch_c1.cpp
    test/unit/test_planeswalkers_batch_c2.cpp
    test/unit/test_planeswalkers_batch_d.cpp
    test/unit/test_planeswalkers_cost_folds.cpp
    test/unit/test_planeswalkers_batch_e.cpp
    test/unit/test_planeswalkers_batch_f.cpp
    test/unit/test_black_drain_deluge.cpp
    test/unit/test_donate_control.cpp
    test/unit/test_cipher.cpp
    test/unit/test_donate_buckets.cpp
    test/unit/test_delve_dig.cpp
    test/unit/test_recursion_gy_order.cpp
    test/unit/test_recursion_returns.cpp
    test/unit/test_recursion_cast_discard.cpp
    test/unit/test_recursion_buckets.cpp
    test/unit/test_shades_cards.cpp
    test/unit/test_panglacial_ramp.cpp
    test/unit/test_panglacial_wurm.cpp
    test/unit/test_greenstompy_cards.cpp
    test/unit/test_greenstompy_primalcrux.cpp
    test/unit/test_greenstompy_stampede.cpp
    test/unit/test_greenstompy_indrik.cpp
    test/unit/test_greenstompy_forgotten_ancient.cpp
    test/unit/test_greenstompy_garruk.cpp
    test/unit/test_greenstompy_mosswort.cpp
    test/unit/test_wildpair_b1.cpp
    test/unit/test_wildpair_b2.cpp
    test/unit/test_wildpair_b3.cpp
    test/unit/test_wildpair_b4.cpp
    test/unit/test_wildpair_b5.cpp
    test/unit/test_wildpair_b6a.cpp
    test/unit/test_wildpair_b6b.cpp
    test/unit/test_wildpair_b6c.cpp
    test/unit/test_wildpair_rulings.cpp
    test/unit/test_wildpair_discard.cpp
    test/unit/test_triple_discard.cpp
    test/unit/test_discard_keep_lines.cpp
    test/unit/test_order_fixes.cpp
    test/unit/test_atsushi.cpp
    test/unit/test_triple_tutor_sequencing.cpp
    test/unit/test_orchard_prefix_pool.cpp
    test/unit/test_legend_keep_storage.cpp
    test/unit/test_land_scry_storage.cpp
    test/unit/test_wildpair_rulings1226.cpp
    test/unit/test_curses_landwipe.cpp
)
target_link_libraries(mtg-test PRIVATE mtg-core doctest::doctest)
# Focused rules and searched-choice gate for the Cantrips integration.
add_executable(mtg-cantrips-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_cantrips.cpp test/unit/test_repeat_abort.cpp
    test/unit/test_bottom_via_discard.cpp)
target_link_libraries(mtg-cantrips-test PRIVATE mtg-core doctest::doctest)
add_executable(mtg-linepay-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_line_payer.cpp test/unit/test_line_generic.cpp)
target_link_libraries(mtg-linepay-test PRIVATE mtg-core doctest::doctest)
add_executable(mtg-cast-scry-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_cast_scry_search.cpp)
target_link_libraries(mtg-cast-scry-test PRIVATE mtg-core doctest::doctest)
add_executable(mtg-cipher-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_cipher.cpp)
target_link_libraries(mtg-cipher-test PRIVATE mtg-core doctest::doctest)
add_executable(mtg-panglacial-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_panglacial_ramp.cpp)
target_link_libraries(mtg-panglacial-test PRIVATE mtg-core doctest::doctest)
# The drafted keep-line discard policy (Flicker).
add_executable(mtg-keepline-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_discard_keep_lines.cpp)
target_link_libraries(mtg-keepline-test PRIVATE mtg-core doctest::doctest)
# Name-only hands: the code that reads types, costs and colours of hand / library cards (docs/design/placeholder-card-reads.md).
add_executable(mtg-placeholder-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_placeholder_hands.cpp test/unit/test_planeswalkers_cost_folds.cpp
    test/unit/test_extra_turns_permanents.cpp test/unit/test_burn_scry.cpp test/unit/test_coin_route.cpp
    test/unit/test_flicker_rules.cpp test/unit/test_cipher.cpp test/unit/test_curses.cpp)
target_link_libraries(mtg-placeholder-test PRIVATE mtg-core doctest::doctest)
# The 2027-01-02 order-audit fixes, with the existing discard tests of the decks they touch.
add_executable(mtg-orderfix-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_order_fixes.cpp test/unit/test_sea_discard.cpp
    test/unit/test_eldrazi_flicker_discard.cpp test/unit/test_recursion_buckets.cpp
    test/unit/test_cyclone_discard_buckets.cpp test/unit/test_kitty_discard.cpp test/unit/test_pirates_provider.cpp
    test/unit/test_selesnyalifegain_discard.cpp test/unit/test_storage_lands_policy.cpp
    test/unit/test_keep_mana_provider.cpp test/unit/test_walls_cards.cpp test/unit/test_atsushi.cpp)
target_link_libraries(mtg-orderfix-test PRIVATE mtg-core doctest::doctest)
add_executable(mtg-orchard-prefix-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_orchard_prefix_pool.cpp test/unit/test_legend_keep_storage.cpp)
target_link_libraries(mtg-orchard-prefix-test PRIVATE mtg-core doctest::doctest)
add_executable(mtg-land-scry-test EXCLUDE_FROM_ALL
    test/unit/cantrips_main.cpp test/unit/test_land_scry_storage.cpp test/unit/test_legend_keep_storage.cpp)
target_link_libraries(mtg-land-scry-test PRIVATE mtg-core doctest::doctest)
# Curses onboarding (2026-12-24): the Enchant-player Curse model, Kodama's Reach / Savage Lands, Brainspoil and
# CursesProvider. Focused target so an integrator need not build the full mtg-test.
add_executable(mtg-curses-test EXCLUDE_FROM_ALL
    test/unit/curses_main.cpp test/unit/test_curses.cpp)
target_link_libraries(mtg-curses-test PRIVATE mtg-core doctest::doctest)
# Focused gate for the Curses land wipes (Jokulhaups, Wildfire; int-b 2026-12-24).
add_executable(mtg-curses-landwipe-test EXCLUDE_FROM_ALL
    test/unit/curses_landwipe_main.cpp test/unit/test_curses_landwipe.cpp
    test/unit/test_free_turns.cpp)   # its lock-trait checks for the wipes
target_link_libraries(mtg-curses-landwipe-test PRIVATE mtg-core doctest::doctest)

# Focused Shrines tests: the deck's own files plus the shared files its engine work touches.
add_executable(mtg-shrines-test EXCLUDE_FROM_ALL
    test/unit/test_shrines.cpp test/unit/test_shrines_rest.cpp test/unit/test_panglacial_ramp.cpp
    test/unit/test_mana_payment.cpp test/unit/test_pirates_provider.cpp test/unit/test_donate_control.cpp
    test/unit/test_land_search.cpp test/unit/test_black_drain_removal.cpp test/unit/test_shadowborn_int3.cpp
    test/unit/test_bottom_via_discard.cpp test/unit/test_pay_refine.cpp test/unit/test_plan_pool_floor.cpp)
target_link_libraries(mtg-shrines-test PRIVATE mtg-core doctest::doctest)

# The test target has a large PCH and each concurrent GCC frontend consumed
# over 1 GiB in measured parallel builds on a 23 GiB host (2026-11-30).
# Retain the build's -j<nproc> setting; bound only these memory-heavy compiles.
if(CMAKE_GENERATOR MATCHES "Ninja" AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    cmake_host_system_information(RESULT _mtg_total_memory_mb QUERY TOTAL_PHYSICAL_MEMORY)
    if(_mtg_total_memory_mb GREATER 4096)
        # Leave 3 GiB for the OS/viewer; use peak rather than average RSS for
        # the compiler allowance. The measured host admits 15 test compiles.
        math(EXPR _mtg_test_compile_jobs "(${_mtg_total_memory_mb} - 3072) / 1400")
        if(_mtg_test_compile_jobs LESS 1)
            set(_mtg_test_compile_jobs 1)
        endif()
        set_property(GLOBAL APPEND PROPERTY JOB_POOLS mtg_test_compile=${_mtg_test_compile_jobs})
        set_property(TARGET mtg-test PROPERTY JOB_POOL_COMPILE mtg_test_compile)
    endif()
endif()
# Regression already runs the engine, scenario corpus, and saved-reference replay. Compile only
# this small set of direct engine checks for its routine gate; the full 377-source unit target
# remains available for the occasional complete run and Windows CI.
add_executable(mtg-regression-test EXCLUDE_FROM_ALL
    test/unit/test_accomplished_alchemist.cpp
    test/unit/test_jumbo_cactuar.cpp
    test/unit/test_mana_payment.cpp
    test/unit/test_manual_tap_sources.cpp
    test/unit/test_courser.cpp
    test/unit/test_mana_oracle.cpp
    test/unit/test_tutor_fail_to_find.cpp
    test/unit/test_plan_pool_floor.cpp
    test/unit/test_keep_table.cpp
    test/unit/test_provider_heuristic_required.cpp
    test/unit/test_rollout_cut_store.cpp
    test/unit/test_passive_bp_records.cpp
    test/unit/test_observed_continuation.cpp
    test/unit/test_bloodsun_nestedbp.cpp
    test/unit/test_combat_entry_markers.cpp
    test/unit/test_doth_axis.cpp
    test/unit/test_hinata_cast_order.cpp
    test/unit/test_ordered_tutor.cpp
    test/unit/test_extra_turns_permanents.cpp
    test/unit/test_triad_permissions.cpp
    test/unit/test_flicker_rules.cpp
    test/unit/test_free_cast_sources.cpp
    test/unit/test_triad_land.cpp
    test/unit/test_life_changes.cpp
    test/unit/test_searing_legacy_deaths.cpp
    test/unit/test_terastodon_k.cpp
    test/unit/test_cyclone_phase2.cpp
    test/unit/test_boars_raggadragga.cpp
    test/unit/test_mill_rules.cpp
    test/unit/test_rollout_burn_kill.cpp
    test/unit/test_burn_cast_order.cpp
    test/unit/test_rfx_pipeline.cpp
)
target_link_libraries(mtg-regression-test PRIVATE mtg-core doctest::doctest)
# Recursion quick iteration target (never built by build.sh's default, smoke or regression): only the Recursion
# deck's unit tests, for the integrator's edit-build-test loop. `./build.sh release -- --target mtg-test-recursion`.
add_executable(mtg-test-recursion EXCLUDE_FROM_ALL
    test/unit/test_recursion_gy_order.cpp
    test/unit/test_recursion_returns.cpp
    test/unit/test_recursion_cast_discard.cpp
    test/unit/test_recursion_buckets.cpp
    test/unit/test_leaf_kill_only.cpp
    test/unit/test_playout_bp_resolve.cpp
)
target_link_libraries(mtg-test-recursion PRIVATE mtg-core doctest::doctest_with_main)
# Focused check for the reviewed Firebreathing order and Akroma's cast modes.
add_executable(mtg-test-firebreathing-order EXCLUDE_FROM_ALL
    test/unit/test_firebreathing_order.cpp
)
target_link_libraries(mtg-test-firebreathing-order PRIVATE mtg-core doctest::doctest_with_main)
# The USER-reviewed complete cast orders (2026-12-31). Every file here is also in mtg-test.
add_executable(mtg-test-reviewed-orders EXCLUDE_FROM_ALL
    test/unit/test_reviewed_cast_orders.cpp
    test/unit/test_firebreathing_order.cpp
    test/unit/test_burn_cast_order.cpp
    test/unit/test_beasts_cards.cpp
    test/unit/test_elves.cpp
)
target_link_libraries(mtg-test-reviewed-orders PRIVATE mtg-core doctest::doctest_with_main)
# A narrow Karoo / Amulet unit target for quick iteration (Grozoth G1, 2026-12-25): the shared Karoo suites plus the
# Amulet-engine scenarios, without the full unit target's ~430 TUs. Every file here is also in mtg-test.
# G2 (same day) adds the deck's new cards (test_grozoth_cards.cpp); G3 the provider (test_grozoth_provider.cpp).
add_executable(mtg-test-karoo EXCLUDE_FROM_ALL
    test/unit/test_mana_payment.cpp
    test/unit/test_karoo_bounce_search.cpp
    test/unit/test_karoo_position.cpp
    test/unit/test_karoo_tap_in_response.cpp
    test/unit/test_grozoth_amulet_karoo.cpp
    test/unit/test_grozoth_cards.cpp
    test/unit/test_grozoth_provider.cpp
)
target_link_libraries(mtg-test-karoo PRIVATE mtg-core doctest::doctest)
# Grozoth G14: the no-win line (MTG_NOWIN_LINE) and the bp-node child loop refactor (MTG_BP_EMPTY_FIRST) -- the touched
# area's unit cases, buildable without the full 377-source mtg-test (./build.sh release -- --target mtg-test-g14).
add_executable(mtg-test-g14 EXCLUDE_FROM_ALL
    test/unit/test_mana_payment.cpp
    test/unit/test_leaf_kill_only.cpp
    test/unit/test_bp_wave_empty.cpp
    test/unit/test_bp_dev_seq.cpp
    test/unit/test_bloodsun_nestedbp.cpp
    test/unit/test_passive_bp_records.cpp
    test/unit/test_karoo_bounce_search.cpp
    test/unit/test_grozoth_amulet_karoo.cpp
    test/unit/test_grozoth_provider.cpp
)
target_link_libraries(mtg-test-g14 PRIVATE mtg-core doctest::doctest)
# Unit-test TUs are compile-heavy and are never used by the simulator. On the
# constrained development box, -O1 compiled representative tests 22-38% faster
# than Release's -O3 while keeping the engine library and binaries at -O3.
if(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    target_compile_options(mtg-test PRIVATE $<$<CONFIG:Release>:-O1>)
    target_compile_options(mtg-regression-test PRIVATE $<$<CONFIG:Release>:-O1>)
    target_compile_options(mtg-test-karoo PRIVATE $<$<CONFIG:Release>:-O1>)
    target_compile_options(mtg-test-g14 PRIVATE $<$<CONFIG:Release>:-O1>)
endif()
# Precompiled header for the unit tests ONLY (the engine binaries are untouched, so codegen and determinism
# are too). Nearly every test TU includes the same heavy engine headers; parsing them once instead of ~150
# times is most of mtg-test's compile time, which was 12 of the Windows CI build's 18 minutes.
# test_mana_payment.cpp defines DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN before it includes doctest, which a
# force-included doctest.h would pre-empt, so it skips the PCH.
option(MTG_TEST_PCH "Precompiled header for mtg-test" ON)
if(MTG_TEST_PCH)
    set(MTG_TEST_PCH_HEADERS
        <string> <vector> <algorithm>
        <doctest/doctest.h>
        [["cards/CardDatabase.h"]] [["core/HeuristicDefaults.h"]] [["core/GameState.h"]]
        [["core/SpellEffects.h"]] [["core/GameSetup.h"]]
        [["ai/DecisionProviders.h"]] [["ai/TurnSolver.h"]] [["ai/HeuristicArm.h"]])
    target_precompile_headers(mtg-test PRIVATE ${MTG_TEST_PCH_HEADERS})
    target_precompile_headers(mtg-regression-test PRIVATE ${MTG_TEST_PCH_HEADERS})
    set_source_files_properties(test/unit/test_mana_payment.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    # GCC 13 then reports a known false positive (-Wstringop-overread inside std::string's move, inlined
    # from SpellEffects.h's TopOption) in every TU that sees the header through the PCH. Test target only.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(mtg-test PRIVATE -Wno-stringop-overread)
        target_compile_options(mtg-regression-test PRIVATE -Wno-stringop-overread)
    endif()
endif()
# Run from the SOURCE dir: the tests load src/cards/data/cards.json, and ctest's default working
# directory is the build tree. It happened to work on Linux only because the loader walks up from
# /proc/self/exe -- a route Windows does not have -- so on MSVC every test threw "Cannot open card
# data file". Pinning the working directory makes it deterministic on both, independent of that walk.
add_test(NAME unit COMMAND mtg-test WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

# Scoped lazy-dig repair checks. Both targets use this checkout's canonical core;
# no imported archive, alternate core flags or ordinary-build dependency is added.
add_executable(mtg-triple-dig-lazy-test EXCLUDE_FROM_ALL
    tools/diagnostics/triple_dig_test_main.cpp
    test/unit/test_bloodsun_perf.cpp
    test/unit/test_triad_permissions.cpp
    test/unit/test_dig_searched_choice.cpp)
target_link_libraries(mtg-triple-dig-lazy-test PRIVATE mtg-core doctest::doctest)

# Linux-only observational jemalloc replay of analyzer gi67. This is a diagnostic,
# not a baseline; profiling must be enabled explicitly and validates itself at runtime.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND MTG_USE_FAST_ALLOC AND JEMALLOC_LIB)
    add_executable(mtg-triple-gi67-diagnostic EXCLUDE_FROM_ALL
        tools/diagnostics/triple_gi67.cpp)
    target_link_libraries(mtg-triple-gi67-diagnostic PRIVATE mtg-core)
    add_executable(mtg-triple-score-memory-diagnostic EXCLUDE_FROM_ALL
        tools/diagnostics/triple_score_memory.cpp)
    target_link_libraries(mtg-triple-score-memory-diagnostic PRIVATE mtg-core)
endif()
