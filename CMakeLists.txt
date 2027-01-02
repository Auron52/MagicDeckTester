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
    src/core/GameEngine.cpp
    src/core/ControlInject.cpp
    src/core/ControlSched.cpp
    src/core/SpellEffects.cpp
    src/core/GameLogger.cpp
    src/core/EffectHandler.cpp
    src/deck/DeckLoader.cpp
    src/ai/AIEngine.cpp
    src/ai/DecisionProviders.cpp
    src/ai/ProviderHeuristicRequired.cpp
    src/ai/TurnSolver.cpp
    src/ai/ManaPayment.cpp
    src/ai/ManaOracle.cpp
    src/ai/PlanContext.cpp
    src/ai/LandPlay.cpp
    src/ai/Combat.cpp
    src/ai/Blocking.cpp
    src/ai/DuelDefenderModel.cpp
    src/ai/KeepModel.cpp
    src/runner/GoldFishRunner.cpp
    src/runner/BatchRunner.cpp
    src/runner/BatchPartial.cpp
    src/duel/DuelChannel.cpp
    src/duel/DuelRunner.cpp
    src/duel/DuelCensus.cpp
    src/duel/DuelExchange.cpp
    src/duel/DuelXOp.cpp
    src/duel/DuelHold.cpp
    src/duel/DuelDpe.cpp
    src/duel/DuelWire.cpp
    src/duel/DuelProc.cpp
    src/duel/DuelLandForecast.cpp   # W3-LDF
    src/duel/NcKeepCond.cpp         # duel-nc.md 7.9 (mulligan-keep conditioning)
    src/duel/DuelZoneWire.cpp       # W3-LDF
    # Duel providers (docs/design/duel-provider.md B.1): the shared DuelBase + one class per deck
    src/ai/duel/AccomplishedAlchemistDuel.cpp
    src/ai/duel/AngelsDuel.cpp
    src/ai/duel/AntiLifegainDuel.cpp
    src/ai/duel/AurasDuel.cpp
    src/ai/duel/BeastsDuel.cpp
    src/ai/duel/BloodSunDuel.cpp
    src/ai/duel/BoarsDuel.cpp
    src/ai/duel/BreachingDragonstormDuel.cpp
    src/ai/duel/BrunaDuel.cpp
    src/ai/duel/BurnDuel.cpp
    src/ai/duel/ColossusHammerDuel.cpp
    src/ai/duel/CreatureBurnDuel.cpp
    src/ai/duel/CreatureGivingDuel.cpp
    src/ai/duel/CritterLifegainDuel.cpp
    src/ai/duel/CycloneDuel.cpp
    src/ai/duel/InstantWindows.cpp
    src/ai/duel/DragonsDuel.cpp
    src/ai/duel/DragonstormDuel.cpp
    src/ai/duel/DuelProviders.cpp
    src/ai/duel/LifeDanger.cpp
    src/ai/duel/ColourNeed.cpp
    src/ai/duel/EldraziFlickerDuel.cpp
    src/ai/duel/ElvesDuel.cpp
    src/ai/duel/EnchantedEveningDuel.cpp
    src/ai/duel/EeHandEval.cpp
    src/ai/duel/CardRoles.cpp
    src/ai/duel/Confounders.cpp       # spd-prunefw: the shared confounder table + context
    src/ai/duel/PruneGate.cpp         # spd-prunefw: the prune gate, census, deck opt-in
    src/ai/duel/PruneCategories.cpp   # spd-prunefw: LAND_CANON / TARGET_TWIN / EARLY_LAND_TAGS
    src/ai/duel/BucketKeep.cpp
    src/ai/duel/EquipmentDuel.cpp
    src/ai/duel/ExtraTurnsDuel.cpp
    src/ai/duel/FiveColourDuel.cpp
    src/ai/duel/FluctuatorDuel.cpp
    src/ai/duel/FungusDuel.cpp
    src/ai/duel/GaladrielDuel.cpp
    src/ai/duel/GenericDuel.cpp
    src/ai/duel/GiantsDuel.cpp
    src/ai/duel/GoblinsDuel.cpp
    src/ai/duel/GodsDuel.cpp
    src/ai/duel/HinataDuel.cpp
    src/ai/duel/HydrasDuel.cpp
    src/ai/duel/JumboCactuarDuel.cpp
    src/ai/duel/KithkinDuel.cpp
    src/ai/duel/KnightsDuel.cpp
    src/ai/duel/LandfallDuel.cpp
    src/ai/duel/LandfallElementalsDuel.cpp
    src/ai/duel/LifegainHeliodComboDuel.cpp
    src/ai/duel/MartyrLifegainDuel.cpp
    src/ai/duel/MazesEndDuel.cpp
    src/ai/duel/MeliraPodDuel.cpp
    src/ai/duel/MerfolkDuel.cpp
    src/ai/duel/MerfolkTurnsDuel.cpp
    src/ai/duel/OpponentResponses.cpp
    src/ai/duel/MidrangeBurnDuel.cpp
    src/ai/duel/MillDuel.cpp
    src/ai/duel/MinotaurDuel.cpp
    src/ai/duel/MirrorwingDuel.cpp
    src/ai/duel/ModernRwBurnDuel.cpp
    src/ai/duel/MorphDuel.cpp
    src/ai/duel/NivMizzetComboDuel.cpp
    src/ai/duel/OneDropBurnDuel.cpp
    src/ai/duel/PiratesDuel.cpp
    src/ai/duel/PreventDamageDuel.cpp
    src/ai/duel/RedElementalsDuel.cpp
    src/ai/duel/SeaCreaturesDuel.cpp
    src/ai/duel/SelesnyaLifegainDuel.cpp
    src/ai/duel/ShadowbornDuel.cpp
    src/ai/duel/SliversDuel.cpp
    src/ai/duel/SnowDuel.cpp
    src/ai/duel/SoldiersDuel.cpp
    src/ai/duel/SpiritsDuel.cpp
    src/ai/duel/StompyDuel.cpp
    src/ai/duel/StuffyDollDuel.cpp
    src/ai/duel/TreasureHuntDuel.cpp
    src/ai/duel/VampiresDuel.cpp
    src/ai/duel/VialDuel.cpp
    src/ai/duel/WhiteKnightsDuel.cpp
    src/ai/duel/WorldfireDuel.cpp
    src/ai/duel/WizardsDuel.cpp
    src/ai/duel/CounterspellsDuel.cpp
    src/ai/duel/AtemsisDuel.cpp
    src/ai/duel/BorosControlDuel.cpp
    src/ai/duel/CrucibleDuel.cpp
    src/ai/duel/SwampsDuel.cpp
    src/ai/duel/EightRackDuel.cpp
    src/ai/duel/IsochronDuel.cpp
    src/ai/duel/MadnessDuel.cpp
    src/ai/duel/BlueLifegainDuel.cpp
    src/ai/duel/ArtifactDestructionDuel.cpp
    src/ai/duel/RedLandDestructionDuel.cpp
    src/ai/duel/IndestructibleControlDuel.cpp
    src/ai/duel/DiscardLandDestructionDuel.cpp
    src/ai/duel/ArcaneDuel.cpp
    src/ai/duel/GrandeurDuel.cpp
    src/ai/duel/HumilityDuel.cpp
    src/ai/duel/PingerDuel.cpp
    src/ai/duel/ReduceCostSorceriesDuel.cpp
    src/ai/duel/DelverCounterspellDuel.cpp
    src/ai/duel/GorgonsDuel.cpp
    src/ai/duel/ZombiesDuel.cpp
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
        target_link_libraries(mtg-core PUBLIC ${JEMALLOC_LIB})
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
# `mtg --version` provenance (cmake/BuildInfo.cmake; docs/design/duel-protocol-v1.md section 6). A tiny generated .cpp
# linked into the runner only, regenerated every build and rewritten only when the commit / tree / dirty state changes.
set(MTG_BUILD_INFO_CPP "${MTG_GENERATED_DIR}/build_info.cpp")
add_custom_target(mtg_build_info
    BYPRODUCTS "${MTG_BUILD_INFO_CPP}"
    COMMAND ${CMAKE_COMMAND}
            -DREPO_DIR=${CMAKE_SOURCE_DIR}
            -DOUT_FILE=${MTG_BUILD_INFO_CPP}
            -DBUILD_MODE=$<CONFIG>
            "-DCOMPILER=${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}"
            -P ${CMAKE_SOURCE_DIR}/cmake/BuildInfo.cmake
    COMMENT "Stamping build provenance (mtg --version)"
    VERBATIM)
add_executable(mtg src/main.cpp "${MTG_BUILD_INFO_CPP}")
set_source_files_properties("${MTG_BUILD_INFO_CPP}" PROPERTIES GENERATED TRUE)
add_dependencies(mtg mtg_build_info)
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

# Unit tests (backlog C2): a SECONDS-long faithfulness check for the units the executor/rollout
# unification (Tier C) touches -- the cheap seam the 15-minute smoke run cannot provide. Scope is
# deliberately tiny: golden-value tests for twin units only, not a general test suite.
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
    test/unit/test_mana_payment.cpp
    test/unit/test_deeproot_pilgrimage.cpp
    test/unit/test_hand_demand_pay.cpp
    test/unit/test_odo_flat_gate_cut.cpp
    test/unit/test_rollout_cut_store.cpp
    test/unit/test_shadowborn_lakeprof.cpp
    test/unit/test_duel_suspend_burn.cpp
    test/unit/test_duel_parworlds.cpp
    test/unit/test_duel_combat_d.cpp
    test/unit/test_duel_fact_memo.cpp
    test/unit/test_duel_xdeck_rules.cpp
    test/unit/test_mana_oracle.cpp
    test/unit/test_dragons_eng.cpp
    test/unit/test_board_identity.cpp
    test/unit/test_sac_land_class_pin.cpp
    test/unit/test_bloodsun_fastbond.cpp
    test/unit/test_bloodsun_step5.cpp
    test/unit/test_ctl_p20.cpp
    test/unit/test_ctl_p24.cpp   # P24: the one "can't be countered" predicate + Veil (+ P25 next-upkeep draws)
    test/unit/test_bloodsun_revelation.cpp
    test/unit/test_ctl_p8.cpp   # P8: opponent-choice packages (Intuition, Gifts Ungiven, Fact or Fiction)
    test/unit/test_bloodsun_lotus.cpp
    test/unit/test_bloodsun_suppression.cpp
    test/unit/test_bloodsun_userprune.cpp
    test/unit/test_bloodsun_nestedbp.cpp
    test/unit/test_bloodsun_step7.cpp
    test/unit/test_bloodsun_perf.cpp
    test/unit/test_memspike_lazy.cpp
    test/unit/test_counter_list.cpp
    test/unit/test_batch_partial.cpp
    test/unit/test_duel.cpp
    test/unit/test_duel_nc.cpp
    test/unit/test_duel_dpe.cpp
    test/unit/test_duel_wire.cpp
    test/unit/test_duel_proc.cpp
    test/unit/test_duel_nck.cpp
    test/unit/test_duel_lifetwin.cpp
    test/unit/test_duel_rootkey.cpp
    test/unit/test_duel_winprob.cpp
    test/unit/test_duel_model_trace.cpp
    test/unit/test_duel_force_mulligan.cpp
    test/unit/test_duel_nckeep.cpp
    test/unit/test_duel_speed7.cpp
    test/unit/test_duel_terastodon.cpp
    test/unit/test_duel_s7fix_tera.cpp
    test/unit/test_duel_s8fix_wwh.cpp
    test/unit/test_duel_telepathy.cpp
    test/unit/test_duel_targets.cpp
    test/unit/test_knight_exemplar_indestructible.cpp
    test/unit/test_duel_leave.cpp
    test/unit/test_duel_provider.cpp
    test/unit/test_duel_wp18a.cpp
    test/unit/test_duel_deluge.cpp
    test/unit/test_duel_ee_handeval.cpp
    test/unit/test_apex_altisaur.cpp
    test/unit/test_duel_threat_tiers.cpp
    test/unit/test_duel_threat_q4.cpp
    test/unit/test_duel_wp16.cpp
    test/unit/test_duel_wp18b.cpp
    test/unit/test_duel_wp19e.cpp
    test/unit/test_plansig_target_keys.cpp
    test/unit/test_duel_wp20.cpp
    test/unit/test_duel_fetch.cpp
    test/unit/test_duel_life.cpp
    test/unit/test_duel_fetch_defer.cpp
    test/unit/test_duel_landchoice.cpp
    test/unit/test_duel_fetchhold.cpp
    test/unit/test_duel_heldup.cpp
    test/unit/test_duel_life_danger.cpp
    test/unit/test_duel_sweep_s4.cpp
    test/unit/test_duel_sweep2_fix3.cpp
    test/unit/test_duel_sweep2_fix4.cpp
    test/unit/test_duel_wp22.cpp
    test/unit/test_duel_wp4.cpp
    test/unit/test_duel_wp6.cpp
    test/unit/test_duel_sweep_s1.cpp
    test/unit/test_duel_forecast_threat.cpp
    test/unit/test_duel_wp7.cpp
    test/unit/test_duel_replaylog.cpp   # set6 review row B: duel replay log gaps (log only)
    test/unit/test_duel_wp8.cpp
    test/unit/test_duel_stage2_mill.cpp   # STAGE-2 MILL: mill triggers, end-step Archive Trap, cycle mill, off-turn Push/Drown
    test/unit/test_s7fix_exec.cpp
    test/unit/test_duel_s8fix_pin.cpp
    test/unit/test_duel_s8fix_hulk2.cpp   # s8fix-hulk2: freed Ghalta hold-back, chapter-I scope + rank 0
    test/unit/test_s7fix_v12.cpp
    test/unit/test_s8fix_block.cpp
    test/unit/test_duel_prunes.cpp
    test/unit/test_duel_prunegate.cpp   # spd-prunefw: the shared prune layer
    test/unit/test_s8fix_leaf.cpp
    test/unit/test_s8fix_wave.cpp
    test/unit/test_s8fix_cyc.cpp
    test/unit/test_s8fix_stompy.cpp
    test/unit/test_s8fix_floor.cpp
    test/unit/test_s9fix_deck.cpp   # s9fix-deck: EE fading-Wave tutor widening, the leaf calm-board mana key
    test/unit/test_s9fix_cycgap.cpp   # s9fix-cycgap: the addition counterfactual (Gap B)
    test/unit/test_addcf_bound.cpp   # addcf-bound: the addition counterfactual's blind fold and charge
    test/unit/test_s7fix_ce.cpp   # s7fix-ce: NC-K land-only twin, exchange redundant-counter fold
    test/unit/test_s8fix_lazyfc.cpp   # s8fix-lazyfc: lazy main forecast per world (MTG_FCAST_LAZY)
    test/unit/test_duel_midburn.cpp
    test/unit/test_w3_ldf.cpp   # W3-LDF
    test/unit/test_w3_zn.cpp    # W3-ZN opponent zones and defender choices
    test/unit/test_duel_hiddenhand.cpp   # duel hidden hand: targeted discard in the duel
    test/unit/test_duel_wp9.cpp
    test/unit/test_duel_wpa.cpp
    test/unit/test_duel_wp10a.cpp
    test/unit/test_duel_human.cpp
    test/unit/test_duel_sweep_s3.cpp
    test/unit/test_duel_sweep2_fix.cpp
    test/unit/test_duel_sweep2_fixb.cpp
    test/unit/test_duel_wp10b.cpp
    test/unit/test_ee_fix.cpp
    test/unit/test_duel_landdrop.cpp
    test/unit/test_ee_selfharm.cpp
    test/unit/test_duel_wp10c.cpp
    test/unit/test_s7fix_burn.cpp   # set7 burn group: combat-window lord kills, own-side burn pins, Vial ambush, cast log
    test/unit/test_s7fix_ee.cpp     # set7 ee group: Chandra +1 root key, punisher basic beside the ruled pick, deciding cells
    test/unit/test_s8fix_burn.cpp   # set8 burn group: PoP net value, idle pass value 0, after-attackers Bolt menu
    test/unit/test_s8fix_burn2.cpp  # set8 burn group 2: Incinerator order axis, suspended-burn node, vote neg-cast key
    test/unit/test_s8fix_eefov.cpp  # set8 eefov group: leaf cycle Force (lever), animated-noncreature forecast alt, Wave attack order
    test/unit/test_s9fix_vote2.cpp  # set9 vote2 group: appended idle pass value 0 (every host), spare-instant exact-tie key
    test/unit/test_s10fix_cyclone.cpp  # set10 cyclone group: dropping vote candidate not played (item 1 replaced by s10fix-cyc2)
    test/unit/test_prunes_cyc.cpp  # prunes-cyc: Remand top threat, duel put-back buckets, last Cyclone, instant windows
    test/unit/test_s12fix_levers.cpp  # s12fix-levers: set-11 lever amendments (#42-#47)
    test/unit/test_s10fix_cyc2.cpp  # s10fix-cyc2: the end-of-turn fetch rule (USER 12-31) and the Ponder one-sample hint
    test/unit/test_s11fix_repro.cpp  # s11fix-repro: the EOT fetch rule life exception (Lavamancer / Chandra reach; hold only where it saves the point)
    test/unit/test_tiefix_spare.cpp  # tiefix: the spare-instant exact-tie order at FSLineWin's pass root and SolveWithLookahead's root
    test/unit/test_s11fix_burn.cpp  # s11fix-burn: landfall Blaze not spare, Horizon-land surplus, MDFC land / expiring land yield keys
    test/unit/test_s10fix_nowin.cpp  # s10fix-nowin: the no-win survival order (MTG_NCK_NOWIN_SURVIVAL) and the committed-future-damage tie (MTG_NCK_FUTURE_DMG_TIE)
    test/unit/test_vote_adaptive.cpp  # vote-adaptive: super-majority, completeness gate, adaptive futures (NcK.h)
    test/unit/test_idea_worlds.cpp  # idea-worlds: paired closeness test + cost bound (NcK.h), unspent-mana factor (NcKeepCond.h)
    test/unit/test_spd_adaptk.cpp  # spd-adaptk: scaling futures -- the NC-K early stop below K (NcK.h Early*)
    test/unit/test_s11fix_vote.cpp  # s11fix-vote: no-win tops, idle yields + hold hints, alive lambda, early land-drop prune
    test/unit/test_duel_dragonstorm_stage2.cpp  # Dragonstorm stage 2: storm across players (S1), countered storm copies (S2), DragonstormDuel declarations
    test/unit/test_s12fix_vote.cpp  # s12fix-vote: idle yield (one main, land-only pick, land first), completeness no-win tops
    test/unit/test_s12fix_deck3.cpp  # s12fix-deck3: Wave answers its removal, Sink-on-Wave end step, payable hold hint, twin land-only yield, end-step cycle tie
    test/unit/test_s12fix_manaland.cpp  # s12fix-manaland: the early land-drop prune counts standing MANA; per-deck thresholds
    test/unit/test_idea_nck.cpp  # idea-nck: NC-K stage-2 reuse (dig-twin cell fold census, round proposer own value)
    test/unit/test_s12fix_cyc.cpp  # s12fix-cyc: bound leader never a dropping candidate, defender Force at a replaced cycle, surplus-Cyclone Remand predicate
    test/unit/test_s12fix_vote3.cpp  # s12fix-vote3: the sound bound vs the idle yield / levers (#37), the seed re-solve kept under nc_redraw (#38)
    test/unit/test_s11fix_cyc.cpp   # s11fix-cyc: cycle-walk cast-trigger key fold, walk life not saveable
    test/unit/test_s11fix_sb.cpp  # s11fix-sb: expiring staged spell not spare; Stompy/Burn set11 items
    test/unit/test_s11fix_fcast.cpp  # s11fix-fcast: the forecast side's end-step window (menu half)
    test/unit/test_s12fix_ee.cpp  # s12fix-ee: Wave vs a team-benefit enters trigger, bucket pitch, aura spread
    test/unit/test_s12fix_fc.cpp  # s12fix-fc: the opponent-turn model (Seas islandize stamp in the lookahead, forecast Hexcatcher)
    test/unit/test_s12fix_fc2.cpp  # s12fix-fc2: the forecast side's Wave in the lookahead (fading upkeep, refill sync, loop reserve lever)
    test/unit/test_s12fix_cf.cpp  # s12fix-cf: addition prefix resume (MTG_DUEL_FC_ADD_RESUME), permissive CF allowance (MTG_DUEL_CF_ALLOW)
    test/unit/test_s12fix_budget.cpp  # s12fix-budget: forecast resume carries the FIT R (MTG_DUEL_FC_CARRY_LEARNED), FIT reuses the calibration's d1 pass (MTG_FIT_CAL_REUSE)
    test/unit/test_s12fix_fullresume.cpp  # s12fix-fullresume: forecast snapshots carry the whole per-game state (MTG_DUEL_FC_FULL_RESUME); resumed == default forecast
    test/unit/test_fcfid.cpp  # fcfid: the read-side fidelity audit's classifier (MTG_DUEL_FC_FID, print only)
    test/unit/test_s12fix_tiefix.cpp  # s12fix-tiefix: Stompy threat tiers (removal order), land-swap twin fixture (S11__MBurn__EE__00 seq 31)
    test/unit/test_s12fix_fitr.cpp  # s12fix-fitr: forecast games carry the FIT R across half-turns instead of recalibrating (MTG_DUEL_FC_R_CARRY, ON since int13k-h; _VERIFY)
    test/unit/test_idea_quality_fov.cpp  # idea-quality: pitched Force at a 0-counter Vial needs a majority of the K worlds (MTG_DUEL_FOV_VIAL0_MAJORITY, OFF)
    test/unit/test_s12fix_calzero.cpp  # s12fix-calzero: an exhausted FIT R calibration does not pay its rollout half twice (MTG_FIT_CAL_ZERO, ON since int13k-h)
    test/unit/test_idea_mburn.cpp  # idea-mburn: W1 landfall window hold (OFF), R1 re-entry stop (ON), A window own-turn price (OFF), B no-win land keep (OFF)
    test/unit/test_idea_reuse.cpp  # idea-reuse: the copy fold of addition counterfactual sets (MTG_DUEL_CF_COPY_FOLD, OFF; _VERIFY)
    test/unit/test_spd_latency.cpp  # spd-latency: the world line cache's frozen read (MTG_DUEL_WORLD_LINE_CACHE, OFF; _VERIFY)
    test/unit/test_idea_cyclone.cpp  # idea-cyclone: cycler conservation tie order (MTG_NCK_CYCLER_CONSERVE, OFF): conservable cycles, hold twins, rival, bound mask
    test/unit/test_spd_prunecyc.cpp  # spd-prunecyc: Ulamog opponent-only targets, take the free cast, EE forecast Wave windows (all DEFAULT OFF)
    test/unit/test_spd_remand.cpp  # spd-remand: Cyclone self-Remand prune (MTG_DUEL_CYC_SELF_REMAND, OFF), exceptions (a)-(c); P2 confounder C3
    test/unit/test_s9fix_suspend.cpp  # s9fix-suspend: the upkeep suspended-burn / rebound nodes vote over the duel's K samples (MTG_DUEL_SUSPEND_KVOTE)
    test/unit/test_s10fix_exec.cpp  # s10fix-exec: breakpoint = phase re-search on a blind duel real turn, clean-loop tutor arm, SWL pass 0 never rolled back
    test/unit/test_s9fix_gatetest.cpp  # slow-merfolk sweep-axis gate: no "sweep anyway" variant on an armed board without a Purity / Tamanoa-class engine
    test/unit/test_s9fix_eecyc.cpp  # s9fix-eecyc: lookahead attack mill (Ulamog vs our library), Apply's reply carries the sender's leaves
    test/unit/test_s10fix_merfolk.cpp  # s10fix-merfolk: graveyard counters replay the forecast (MTG_DUEL_HOLD_GY_REPLAY), tax strikes
    test/unit/test_s10fix_counterhold.cpp  # s10fix-counterhold: held counters in the forecasts (leaf held counter, threat bar, Cyclone Remand rank)
    test/unit/test_prunes_deck.cpp  # prunes-deck: USER 12-31 items 7-11 (Vial windows, Stompy tutor shortlist, permanent ranking, Burn must-kill + T1 land)
    test/unit/test_duel_aggro_prunes.cpp  # spd-pruneaggro: Stompy / Merfolk / Midrange Burn confounder-gated prunes (AggroPrunes.h)
    test/unit/test_duel_wk_engine.cpp  # idea-wk-engine: WK-D1 Dauntless Bodyguard choice + sacrifice, WK-D2 duel Swords target, WK-D3 Silverblade partner
    test/unit/test_prunes_ee.cpp  # prunes-ee: the duel card-roles table, Parallax Wave own-turn windows, the EE cast-order V2 draft
    test/unit/test_s11fix_lethal.cpp  # s11fix-lethal: islandwalk through an opponent-made Island in the notional combat mirror; Terastodon own landwalk-enabler first
    test/unit/test_w3_trig.cpp
    test/unit/test_duel_wp10d.cpp
    test/unit/test_counterspells_cards.cpp
    test/unit/test_delver_of_secrets.cpp   # Delver of Secrets // Insectile Aberration: upkeep reveal-transform (Delver Counterspell)
    test/unit/test_baral.cpp   # Baral, Chief of Compliance: card-type cost reducer (clause 5) + the duel counter loot
    test/unit/test_spell_pierce.cpp   # Spell Pierce (noncreature tax counter) + Delver Counterspell routing
    test/unit/test_delver_stage2.cpp   # Delver stage 2: Gearhulk flash + recast (C1), Sanctuary order (DC-3)
    test/unit/test_ctl_w1_5.cpp
    test/unit/test_ctl_w1_6.cpp
    test/unit/test_ctl_p22.cpp   # P22: untap lands on resolve (Rewind, Unwind, Snap, Frantic Search) + W1-10 C2
    test/unit/test_ctl_w1_8.cpp   # W1-8 Confusion sideboard artifacts
    test/unit/test_ctl_w1_9.cpp  # W1-9: RCI tutors (S-FLASH), Curtains' Call (S-DESTROY-N, undaunted), Whir (improvise), Sprout Swarm (convoke, S-LOOP)
    test/unit/test_ctl_w1_10.cpp  # W1-10: Perplex (counter_unless_discards_hand: the goldfish rider twins, the duel DiscardHand counter, transmute)
    test/unit/test_w3_x.cpp  # W3-X: end-of-turn X spells + own-instant families in the duel windows (XSpellWindow.inc), re-priority, window_x_op mill
    test/unit/test_ctl_p4.cpp
    test/unit/test_ctl_p5.cpp   # P5: graveyard casts (Snapcaster, Gearhulk, delve, Commit // Memory)
    test/unit/test_ctl_cards4.cpp   # CARDS4: Dig Through Time (multi take + delve), the Embereth alias, Jaya, Fiery Negotiator
    test/unit/test_ctl_p13.cpp
    test/unit/test_ctl_p12.cpp
    test/unit/test_ctl_p18.cpp
    test/unit/test_ctl_p19.cpp
    test/unit/test_w3_modal.cpp
    test/unit/test_w3_cc.cpp  # W3-CC: the duel control-change core (C8 extended: exchange, steal-back, Unbinding ENTER)
    test/unit/test_w3_off.cpp
    test/unit/test_duel_wknights.cpp   # White Knights duel stage 1->2: own threat tiers, UA in a real duel, off-turn Swords / UA (duel-stage2-wknights.md)
    test/unit/test_duel_wpc2.cpp
    test/unit/test_w3_eot.cpp   # W3-EOT: end-step own-instant window + flash family (Teferi grant)
    test/unit/test_duel_vial_q9.cpp
    test/unit/test_duel_wave_attack.cpp
    test/unit/test_duel_wp10e.cpp
    test/unit/test_ctl_p11.cpp   # P11: control-deck cast lock (Orim's Chant) + E18 + E19
    test/unit/test_ctl_p10.cpp   # P10: control-deck grandeur (Oriss / Linessa / Korlash)
    test/unit/test_ctl_p23.cpp   # P23: overload (Cyclonic Rift) + the opponent-nonland mass bounce
    test/unit/test_duel_census.cpp
    test/unit/test_w3_r3.cpp
    test/unit/test_w3_r45.cpp
    test/unit/test_w3_r9.cpp
    test/unit/test_w3_hold.cpp
    test/unit/test_duel_sweep_s2.cpp
    test/unit/test_dup_action_fold.cpp
    test/unit/test_kitty_discard.cpp
    test/unit/test_bucket_policy.cpp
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
    test/unit/test_ee_lock_mana.cpp
    test/unit/test_enchanted_evening_cast_order.cpp
    test/unit/test_spirits_usher.cpp
    test/unit/test_spirits_fetch_rule.cpp
    test/unit/test_spirits_discard.cpp
    test/unit/test_lurrus.cpp
    test/unit/test_jumbo_cactuar.cpp
    test/unit/test_edf_blink_target.cpp
    test/unit/test_edf_d0_play.cpp
    test/unit/test_critter_lifegain.cpp
    test/unit/test_mass_death_sba.cpp
    test/unit/test_selesnya_lifegain.cpp
    test/unit/test_lifegain_instants.cpp
    test/unit/test_accomplished_alchemist.cpp
    test/unit/test_wizards_etb_choice.cpp
    test/unit/test_wizards_naban.cpp
    test/unit/test_bottom_pref_order.cpp
    test/unit/test_karoo_tap_in_response.cpp
    test/unit/test_cont_unseen_pending.cpp
    test/unit/test_karoo_bounce_search.cpp
    test/unit/test_karoo_position.cpp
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
    test/unit/test_kicker_additional_cost.cpp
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
    test/unit/test_creature_burn_browbeat_m2.cpp
    test/unit/test_boars_endraze.cpp
    test/unit/test_boars_raggadragga.cpp
    test/unit/test_boars_decimator.cpp
    test/unit/test_boars_ilharg.cpp
    test/unit/test_boars_i5b.cpp
    test/unit/test_wizards_misc.cpp
    test/unit/test_ctl_routing.cpp
    test/unit/test_8rack_cards.cpp
    test/unit/test_8rack_stage2.cpp
    test/unit/test_boars_fetch_rank.cpp
    test/unit/test_sea_creatures_mana.cpp
    test/unit/test_sea_combat.cpp
    test/unit/test_sea_sagas.cpp
    test/unit/test_sea_bounce.cpp
    test/unit/test_wizards_w1c.cpp
    test/unit/test_wizards_w1f.cpp
    test/unit/test_ctl_w1_2.cpp
    test/unit/test_ctl_w1_3.cpp
    test/unit/test_ctl_w1_4_copy.cpp
    test/unit/test_ctl_w1_4_land.cpp
    test/unit/test_ctl_w1_4_perm.cpp
    test/unit/test_ctl_w1_4_artifact.cpp
    test/unit/test_ctl_p2.cpp   # P2: control-deck destroy-all / sweepers
    test/unit/test_ctl_w0_5.cpp   # W0-5: batch-5 data-only cards (Glacial Fortress, Towers, Great Furnace, Cunning Wish, Exclude, Evacuation)
    test/unit/test_ctl_p3.cpp
    test/unit/test_ctl_p14.cpp
    test/unit/test_ctl_p15.cpp
    test/unit/test_ctl_p16.cpp
    test/unit/test_tezzeret_betrayer_of_flesh.cpp
    test/unit/test_indestructible_control.cpp
    test/unit/test_ctl_p17.cpp
    test/unit/test_ctl_p26.cpp   # P26: enchanted-player upkeep curses (Esper Curse Control)
    test/unit/test_ctl_p27.cpp   # P27: control exchange core (Confusion in the Ranks) + E36/E37/E45/E47
    test/unit/test_ctl_p27x.cpp  # P27-X: Confusion's exchange ENTRY STREAM (every non-cast, non-land-drop entry searched)
    test/unit/test_ctl_p21.cpp
    test/unit/test_ctl_p7.cpp
    test/unit/test_sea_sin.cpp
    test/unit/test_sea_gorger.cpp
    test/unit/test_sea_sin_dies.cpp
    test/unit/test_provider_heuristic_required.cpp
    test/unit/test_keep_table.cpp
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
    test/unit/test_sac_fodder_menu.cpp
    test/unit/test_kessig_wolf_run.cpp
    test/unit/test_landfall_self_payoffs.cpp
    test/unit/test_galadriel.cpp
    test/unit/test_lfe_etb.cpp
    test/unit/test_lfe_enum_fixes.cpp
    test/unit/test_courser.cpp
    test/unit/test_ctl_p6.cpp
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
    test/unit/test_elves_provider.cpp
    test/unit/test_worldfire.cpp
    test/unit/test_worldfire_ltb.cpp
    test/unit/test_burn_discard.cpp
    test/unit/test_burn_cast_order.cpp
    test/unit/test_creature_giving_discard.cpp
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
    test/unit/test_dragonstorm_line_keep.cpp
    test/unit/test_breaching_dragonstorm_discard.cpp
    test/unit/test_angels_discard.cpp
    test/unit/test_angels_cast_order.cpp
    test/unit/test_critterlifegain_discard.cpp
    test/unit/test_lhc_rules.cpp
    test/unit/test_critterlifegain_cast_order.cpp
    test/unit/test_fungus_discard.cpp
    test/unit/test_selesnyalifegain_discard.cpp
    test/unit/test_knights_discard.cpp
    test/unit/test_whiteknights_discard.cpp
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
    test/unit/test_path_to_exile.cpp
    test/unit/test_human_prepay_demand.cpp
    test/unit/test_human_shock_default.cpp
    test/unit/test_human_line_joint_pay.cpp
    test/unit/test_niv_draw_trigger.cpp
    test/unit/test_sulfur_falls_probe.cpp
    test/unit/test_generator_servant.cpp
    test/unit/test_garth_lotus_crack.cpp
    test/unit/test_opponent_draw_targets.cpp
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
    test/unit/test_gods_careful_study.cpp
    test/unit/test_gods_replenish.cpp
    test/unit/test_gods_coliseum.cpp
    test/unit/test_gods_dredge.cpp
    test/unit/test_gods_timing.cpp
    test/unit/test_gods_targeted.cpp
    test/unit/test_niv_brainstorm_rule.cpp
    test/unit/test_depletion_sba.cpp
    test/unit/test_rfx_pipeline.cpp
    test/unit/test_rollout_burn_kill.cpp
    test/unit/test_owner_graveyard.cpp
    test/unit/test_nc_scry_unseen.cpp
    test/unit/test_cast_scry_search.cpp
    test/unit/test_wizards_w1a.cpp
    test/unit/test_burn_scry.cpp
    test/unit/test_izzet_mana_fidelity.cpp
    test/unit/test_depletion_hold.cpp
    test/unit/test_lfe_fury.cpp
    test/unit/test_lfe_fixpay.cpp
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
    test/unit/test_control_inject.cpp
    test/unit/test_ctrl_block.cpp
    test/unit/test_ctl_p9.cpp
    test/unit/test_ctrl_perms.cpp
    test/unit/test_ctrl_evasion.cpp
    test/unit/test_control_sched.cpp
    test/unit/test_heuristic_defaults_path.cpp
    test/unit/test_ctl_p1a.cpp   # P1a: typed destroy-target route (control decks)
    test/unit/test_ctl_discardld_a.cpp   # Discard Land Destruction (a): Sinkhole, Rain of Tears, Rancid Earth, Helldozer, Victim of Night
    test/unit/test_ctl_discardld_b.cpp   # Discard LD b: Hypnotic Specter, Tourach (watcher, kicked ETB, protection in combat)
    test/unit/test_ctl_discardld_c.cpp   # Discard Land Destruction: Liliana Vess (owner-choice +1, -2 tutor to top, -8 mass reanimate)
    test/unit/test_ctl_discardld_d.cpp   # Discard Land Destruction (d): Consuming Vapors -- edict, LKI life, rebound
    test/unit/test_ctl_p1b.cpp   # P1b: typed destroy-target route, activations + combat triggers (control decks)
    test/unit/test_gorgons_monstrosity.cpp   # Gorgons: monstrosity (Keepsake Gorgon, Hythonia the Cruel)
    test/unit/test_gorgons_visara_vraska_gaze.cpp   # Gorgons: Visara the Dreadful, Vraska the Unseen, Gaze of Granite
    test/unit/test_gorgons_mender_damia.cpp   # Gorgons: Pharika's Mender (filtered/optional regrowth), Damia (skip draw + refill)
    test/unit/test_gorgons_reaper.cpp   # Gorgons: Reaper of the Wilds (death scry + look-back, temp deathtouch, duel windows)
    test/unit/test_gorgons_petrify.cpp       # Gorgons: petrify (Xathrid Gorgon)
    test/unit/test_gorgons_sisters.cpp       # Gorgons: Sisters of Stone Death (forced block, linked exile, return)
    test/unit/test_ctl_w1_7.cpp  # W1-7: Confusion creatures (S4 self-bounce, S5 Norin, S6 artifact tokens, Chamber, Ronin, Henge)
)
target_link_libraries(mtg-test PRIVATE mtg-core doctest::doctest)
# Precompiled header for the unit tests ONLY (the engine binaries are untouched, so codegen and determinism
# are too). Nearly every test TU includes the same heavy engine headers; parsing them once instead of ~150
# times is most of mtg-test's compile time, which was 12 of the Windows CI build's 18 minutes.
# test_mana_payment.cpp defines DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN before it includes doctest, which a
# force-included doctest.h would pre-empt, so it skips the PCH.
option(MTG_TEST_PCH "Precompiled header for mtg-test" ON)
if(MTG_TEST_PCH)
    target_precompile_headers(mtg-test PRIVATE
        <string> <vector> <algorithm>
        <doctest/doctest.h>
        [["cards/CardDatabase.h"]] [["core/HeuristicDefaults.h"]] [["core/GameState.h"]]
        [["core/SpellEffects.h"]] [["core/GameSetup.h"]]
        [["ai/DecisionProviders.h"]] [["ai/TurnSolver.h"]] [["ai/HeuristicArm.h"]])
    set_source_files_properties(test/unit/test_mana_payment.cpp PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
    # GCC 13 then reports a known false positive (-Wstringop-overread inside std::string's move, inlined
    # from SpellEffects.h's TopOption) in every TU that sees the header through the PCH. Test target only.
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(mtg-test PRIVATE -Wno-stringop-overread)
    endif()
endif()
# Run from the SOURCE dir: the tests load src/cards/data/cards.json, and ctest's default working
# directory is the build tree. It happened to work on Linux only because the loader walks up from
# /proc/self/exe -- a route Windows does not have -- so on MSVC every test threw "Cannot open card
# data file". Pinning the working directory makes it deterministic on both, independent of that walk.
add_test(NAME unit COMMAND mtg-test WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
