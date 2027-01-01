cmake_minimum_required(VERSION 3.25)

# ============================================================
# Product version (major.minor.patch) — shared with UI project
# ============================================================
set(VER_MAJOR 1)
set(VER_MINOR 0)
set(VER_PATCH 0)

# ============================================================
# Build number (4th digit) — read from shared file
# Incremented by build.ps1 once per build, NOT by CMake.
# Both DLL and ProxyDLL configure share this file, so incrementing
# here would cause the DLL to get N and ProxyDLL to get N+1.
# ============================================================
set(BUILD_NUMBER_FILE "${CMAKE_SOURCE_DIR}/build_number.txt")
if(EXISTS "${BUILD_NUMBER_FILE}")
    file(READ "${BUILD_NUMBER_FILE}" VER_BUILD)
    string(STRIP "${VER_BUILD}" VER_BUILD)
else()
    set(VER_BUILD 0)
endif()
message(STATUS "Version: ${VER_MAJOR}.${VER_MINOR}.${VER_PATCH}.${VER_BUILD}")

# ============================================================
# Git commit hash extraction — embedded into DLL at build time
# ============================================================
execute_process(
    COMMAND git rev-parse HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_HASH
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE GIT_COMMIT_SHORT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
execute_process(
    COMMAND git diff --quiet HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    RESULT_VARIABLE GIT_DIRTY_RESULT
    ERROR_QUIET
)
if(GIT_DIRTY_RESULT EQUAL 0)
    set(GIT_IS_DIRTY 0)
else()
    set(GIT_IS_DIRTY 1)
    string(APPEND GIT_COMMIT_SHORT "-dirty")
endif()

# Build timestamp (ISO 8601)
string(TIMESTAMP BUILD_TIMESTAMP "%Y-%m-%dT%H:%M:%S" UTC)

message(STATUS "Git: ${GIT_COMMIT_SHORT} (${GIT_COMMIT_HASH})")
message(STATUS "Build: ${CMAKE_BUILD_TYPE} @ ${BUILD_TIMESTAMP}")

# Generate BuildInfo.h from template
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/src/BuildInfo.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.h
    @ONLY
)

# ------------------------------------------------------------
# Keep the PE VERSIONINFO in sync with build_number.txt on incremental builds.
#
# version.rc embeds FileVersion / ProductVersion / GitCommit via
# #include "BuildInfo.h" (regenerated above on every configure — build number,
# git hash, timestamp). But Ninja does NOT scan .rc files for their #include
# dependencies the way it does .cpp (the RC compile rule emits no depfile), so a
# changed BuildInfo.h never retriggers the resource compile. With the build dir
# kept across runs (incremental Ninja), the DLL kept relinking the STALE
# version.res — its embedded version froze at the first kept-build (the .cpp TUs
# that include BuildInfo.h recompiled fine, so logs were current, but the PE
# version info lagged). OBJECT_DEPENDS adds the missing edge: the resource object
# explicitly depends on the generated header, so each build recompiles version.rc
# and the embedded version/git info stays in lockstep with the UI. Directory-
# scoped → applies to the main DLL and every proxy target listing src/version.rc.
# ------------------------------------------------------------
set_source_files_properties(src/version.rc PROPERTIES
    OBJECT_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildInfo.h")

# ============================================================
# MinHook — inline hooking library (MIT, vendor submodule)
# Built as a separate static C library to avoid C/C++ linkage
# issues (MSVC /TP forces C++ on .c files in C++ targets).
# ============================================================
enable_language(C)

add_library(minhook STATIC
    ${CMAKE_SOURCE_DIR}/vendor/minhook/src/buffer.c
    ${CMAKE_SOURCE_DIR}/vendor/minhook/src/hook.c
    ${CMAKE_SOURCE_DIR}/vendor/minhook/src/trampoline.c
    ${CMAKE_SOURCE_DIR}/vendor/minhook/src/hde/hde64.c
)

target_include_directories(minhook PUBLIC
    ${CMAKE_SOURCE_DIR}/vendor/minhook/include
)

if(MSVC)
    set_property(TARGET minhook PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    target_compile_options(minhook PRIVATE /W3 /utf-8)
endif()

# ============================================================
# Zydis — x64 instruction decoder (MIT, vendor submodule + nested zycore)
# Used by the Denken module to disassemble native UFunction machine code
# (Path 2 property xref). Built STATIC, decoder-only (no encoder/formatter)
# to keep the footprint small (~250KB). All variants (UE5Dumper + the two
# proxy DLLs + dll_helpers_test) link the same static lib.
#
# Cache vars must be FORCEd before add_subdirectory so Zydis's option()
# calls pick them up. Static CRT is forced on the Zydis/Zycore targets to
# match our /MT linkage (mismatched CRT = link error).
# ============================================================
set(ZYDIS_BUILD_SHARED_LIB  OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_TOOLS       OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_EXAMPLES    OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_TESTS       OFF CACHE BOOL "" FORCE)
set(ZYDIS_BUILD_DOXYGEN     OFF CACHE BOOL "" FORCE)
set(ZYDIS_FEATURE_DECODER   ON  CACHE BOOL "" FORCE)
set(ZYDIS_FEATURE_ENCODER   OFF CACHE BOOL "" FORCE)
set(ZYDIS_FEATURE_FORMATTER OFF CACHE BOOL "" FORCE)
set(ZYDIS_MINIMAL_MODE      OFF CACHE BOOL "" FORCE)
set(ZYAN_NO_LIBC            OFF CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_SOURCE_DIR}/vendor/zydis ${CMAKE_CURRENT_BINARY_DIR}/zydis_build EXCLUDE_FROM_ALL)

# Force static CRT + suppress third-party warnings on the Zydis/Zycore targets.
foreach(_zt Zydis Zycore)
    if(TARGET ${_zt})
        if(MSVC)
            set_property(TARGET ${_zt} PROPERTY
                MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
            )
            target_compile_options(${_zt} PRIVATE /wd4100 /wd4101 /wd4244 /wd4245 /wd4267)
        endif()
    endif()
endforeach()

# ============================================================
# Common build settings shared by every DLL-side C++ target
# (the shared object library, the main DLL, all three proxy DLLs).
# Defined ONCE so the four DLLs can never drift apart in flags or
# defines — that is precisely what makes their object code identical
# and therefore safe to compile once and share (see UE5DumperCommon).
# ============================================================
if(MSVC)
    # Drop the default /EHsc globally; we use /EHa for SEH (__try/__except).
    # Hoisted above all targets so every one of them inherits the cleaned flags.
    string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()

set(UE5_COMMON_DEFS
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _CRT_SECURE_NO_WARNINGS
)

set(UE5_COMMON_INCLUDE_DIRS
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_BINARY_DIR}/generated   # BuildInfo.h
    ${CMAKE_SOURCE_DIR}/vendor/nlohmann
)

# Apply the identical MSVC compile flags every DLL-side C++ target uses. Keeping
# this in one function guarantees the shared object library and the four DLLs are
# compiled with byte-for-byte identical flags (a prerequisite for sharing objects).
# [CPP-HARDENING-2026-11-14] A discarded [[nodiscard]] status is a build error, not a warning: no build output here
# is read line by line, and build_dll.py printed only a tail until 2026-11-15. C4834 is a discarded value, C4858 the
# same for [[nodiscard("reason")]], C5240 an attribute in a position MSVC ignores (`static [[nodiscard]] bool f()`
# would silently protect nothing). The dxgi and winmm proxies list their flags by hand below, and the test targets
# that compile production sources take them too; tools/verify/nodiscard_probe.py checks every one.
set(UE5_NODISCARD_ERROR_FLAGS /we4834 /we4858 /we5240)

function(ue5_apply_common_msvc_flags _tgt)
    if(MSVC)
        set_property(TARGET ${_tgt} PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(${_tgt} PRIVATE
            /utf-8
            /W4
            /permissive-
            /EHa            # SEH exceptions for __try/__except
            /arch:AVX2      # enable AVX2 instruction-set optimization
            /favor:blend    # tune for modern hybrid-core CPUs
            ${UE5_NODISCARD_ERROR_FLAGS}
        )
    endif()
endfunction()

# ============================================================
# Shared object library — proxy-agnostic sources compiled ONCE
#
# These translation units never reference UE5_PROXY_BUILD or any of the per-proxy
# sub-defines, so the compiler emits identical object code for the main DLL and
# all three proxy DLLs. A CMake OBJECT library compiles them a SINGLE time; every
# DLL then links the same objects. This is the correct, incremental-safe form of
# "compile once, reuse the .obj in the other DLLs" — CMake owns the sharing and
# dependency tracking, so a source edit recompiles that one TU once and relinks
# the four DLLs (no manual .obj copying, which would silently desync on a flag
# change). OBJECT (not STATIC) is deliberate: every object is force-linked into
# each DLL, so dllexported C-ABI symbols (Frieren) are never dropped.
#
# INVARIANT: a file may live here ONLY if it never tests a UE5_PROXY_* macro.
# If you add such a test to one of these files, move it into the per-target
# source lists below (Heiter / Lugner*) instead, or the proxy DLLs will silently
# get the main-DLL behaviour.
# ============================================================
set(UE5_COMMON_SOURCES
    src/BuildStamp.cpp
    src/Macht.cpp
    src/Sein.cpp
    src/Genau.cpp
    src/Aura.cpp
    src/Serie.cpp
    src/Ubel.cpp
    src/Radar.cpp
    src/Frieren.cpp
    src/Fern.cpp
    src/Stark.cpp
    src/Mimic.cpp
    src/Flamme.cpp
    src/Denken.cpp
    src/Phrase.cpp
    src/Wirbel.cpp
    src/Solitar.cpp
    src/Laufen.cpp
    src/Hemmung.cpp
    src/Solide.cpp
    src/Dunste.cpp
    src/Edel.cpp
    src/Grausam.cpp
    src/Schlacht.cpp
    src/Linie.cpp
    src/Sense.cpp
    src/Falsch.cpp
    src/Land.cpp
)

add_library(UE5DumperCommon OBJECT ${UE5_COMMON_SOURCES})
target_include_directories(UE5DumperCommon PUBLIC ${UE5_COMMON_INCLUDE_DIRS})
target_compile_definitions(UE5DumperCommon PUBLIC ${UE5_COMMON_DEFS})
ue5_apply_common_msvc_flags(UE5DumperCommon)
# Zydis (Denken.cpp) + MinHook (Stark.cpp) are needed at COMPILE time for their
# headers. PRIVATE = the headers reach this lib's TUs without propagating the
# linked statics to consumers; each DLL links the actual Zydis/minhook statics
# itself (below) so the common objects' references resolve at the final link.
target_link_libraries(UE5DumperCommon PRIVATE minhook Zydis)
# Falsch.cpp calls MinHook's own length decoder (hde64), whose header minhook does not export: it replays the
# trampoline builder with exactly the decoder the builder uses ([MH-TRAMPOLINE-PREFLIGHT]).
target_include_directories(UE5DumperCommon PRIVATE ${CMAKE_SOURCE_DIR}/vendor/minhook/src)

# ============================================================
# Main DLL: UE5Dumper.dll (Cheat-Engine-injected build)
#   Own sources: Heiter (no UE5_PROXY_BUILD) + Methode (CE exports, main-only)
#   Shared code: the UE5DumperCommon objects
# ============================================================
add_library(UE5Dumper SHARED
    src/Heiter.cpp
    src/Methode.cpp
    src/version.rc
    $<TARGET_OBJECTS:UE5DumperCommon>
)

target_include_directories(UE5Dumper PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
target_compile_definitions(UE5Dumper PRIVATE ${UE5_COMMON_DEFS})
ue5_apply_common_msvc_flags(UE5Dumper)

target_link_libraries(UE5Dumper PRIVATE
    ws2_32
    Shlwapi
    Psapi
    Version   # GetFileVersionInfoW / VerQueryValueW for PE VERSIONINFO
    # NOTE: Winmm is deliberately NOT linked. Mimic resolves timeBeginPeriod /
    # timeEndPeriod from the System32 copy at run time instead, so that a future
    # winmm.dll PROXY build cannot have our own call resolve back into its own
    # forwarding stub (whose pre-resolution return of 0 == TIMERR_NOERROR would
    # silently no-op the 1ms tick). See the comment in Mimic.cpp.
    minhook
    Zydis     # native UFunction disassembly (Denken / Path 2)
)

# Output name without lib prefix
set_target_properties(UE5Dumper PROPERTIES
    PREFIX ""
    OUTPUT_NAME "UE5Dumper"
)

# The proxies build into their own folder, never beside the test executables: a test that imports
# version.dll would load our proxy from its own folder first (the DLL search order a proxy exists to use),
# and its DllMain would start a pipe server and log inside the test. dist\ keeps them in proxy\ for the
# same reason. build.ps1 takes each one from here.
set(UE5_PROXY_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/proxy)

# ============================================================
# Proxy DLL targets — version.dll / dinput8.dll / dxgi.dll
#
# Each proxy shares the UE5DumperCommon objects and adds only its proxy-specific
# TUs: Heiter (compiled WITH UE5_PROXY_BUILD) + the Lugner forwarder shims (each
# gated by its own UE5_PROXY_*_BUILD sub-define, so they must be compiled per
# target). Excludes Methode.cpp (no CE SDK dependency). Output renamed to the
# hijack target.
#
# Why version.dll? Almost every Windows process loads it (GetFileVersionInfo).
# dinput8.dll only works for games that use DirectInput8 (most modern UE5 games
# do not). dxgi.dll is statically imported by every D3D11/D3D12 UE game and is
# the reliable hijack for EXEs that import neither of the other two.
#
# Only one proxy DLL should be active per game folder; if the user deploys more
# than one, the runtime mutex in Heiter.cpp ensures only the first to load runs
# full init.
# ============================================================

# Proxy-specific sources (everything proxy-flavoured that is NOT in the shared
# object library). Both Lugner.cpp (version forwarders) and Lugner_Dinput8.cpp
# (dinput8 forwarders) are listed for every proxy; each is gated by its own
# #ifdef so only the active target's forwarders produce code.
set(PROXY_SPECIFIC_SOURCES
    src/Heiter.cpp
    src/Lugner.cpp
    src/Lugner_Dinput8.cpp
    src/version.rc
)

# Winmm is deliberately absent — see the note on UE5Dumper's link list above.
# It matters most HERE: one of these targets will eventually BE winmm.dll.
set(PROXY_LINK_LIBS
    ws2_32 Shlwapi Psapi Version delayimp minhook Zydis
)

option(BUILD_PROXY_DLL "Build the proxy DLL (version.dll) target" OFF)
if(BUILD_PROXY_DLL)
    add_library(UE5Dumper_Proxy SHARED
        ${PROXY_SPECIFIC_SOURCES}
        $<TARGET_OBJECTS:UE5DumperCommon>
    )

    target_include_directories(UE5Dumper_Proxy PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    target_compile_definitions(UE5Dumper_Proxy PRIVATE
        ${UE5_COMMON_DEFS}
        UE5_PROXY_BUILD
        UE5_PROXY_VERSION_BUILD
    )
    ue5_apply_common_msvc_flags(UE5Dumper_Proxy)
    target_link_libraries(UE5Dumper_Proxy PRIVATE ${PROXY_LINK_LIBS})

    # Delay-load version.dll to break the circular dependency: the proxy DLL IS
    # version.dll, so it can't be in the import table at load time. MSVC delay-load
    # resolves it at first call → goes through our proxy exports.
    target_link_options(UE5Dumper_Proxy PRIVATE
        /DELAYLOAD:version.dll
        /DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/ProxyVersion.def
    )

    set_target_properties(UE5Dumper_Proxy PROPERTIES
        PREFIX ""
        OUTPUT_NAME "version"
        RUNTIME_OUTPUT_DIRECTORY ${UE5_PROXY_OUTPUT_DIR}
    )
endif()

option(BUILD_PROXY_DINPUT8 "Build the dinput8.dll proxy DLL target" OFF)
if(BUILD_PROXY_DINPUT8)
    add_library(UE5Dumper_ProxyDinput8 SHARED
        ${PROXY_SPECIFIC_SOURCES}
        $<TARGET_OBJECTS:UE5DumperCommon>
    )

    target_include_directories(UE5Dumper_ProxyDinput8 PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    target_compile_definitions(UE5Dumper_ProxyDinput8 PRIVATE
        ${UE5_COMMON_DEFS}
        UE5_PROXY_BUILD
        UE5_PROXY_DINPUT8_BUILD
    )
    ue5_apply_common_msvc_flags(UE5Dumper_ProxyDinput8)
    target_link_libraries(UE5Dumper_ProxyDinput8 PRIVATE ${PROXY_LINK_LIBS})

    # Delay-load dinput8.dll for the same reason as the version.dll proxy:
    # we ARE dinput8.dll, so it can't be in the import table at load time.
    target_link_options(UE5Dumper_ProxyDinput8 PRIVATE
        /DELAYLOAD:dinput8.dll
        /DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/ProxyDinput8.def
    )

    set_target_properties(UE5Dumper_ProxyDinput8 PROPERTIES
        PREFIX ""
        OUTPUT_NAME "dinput8"
        RUNTIME_OUTPUT_DIRECTORY ${UE5_PROXY_OUTPUT_DIR}
    )
endif()

option(BUILD_PROXY_DXGI "Build the dxgi.dll proxy DLL target" OFF)
if(BUILD_PROXY_DXGI)
    # MASM is only needed for this target's jmp-thunks; enable it lazily so the
    # version/dinput8 proxy configures don't pay for it.
    enable_language(ASM_MASM)

    # Assemble the jmp-thunks in an ISOLATED object library that links nothing.
    # The main proxy target links Zydis, which exports a PUBLIC /wd4201 compile
    # option; target compile options apply to ALL languages, so that CL-only flag
    # would reach ml64 and trigger "MASM warning A4018: invalid command-line
    # option". Keeping the .asm in a dependency-free object lib (then folding its
    # objects in via $<TARGET_OBJECTS>) keeps ml64's command line clean. f0..f19
    # resolve against mProcs (in Lugner_Dxgi.cpp) at the final shared-lib link.
    add_library(UE5Dumper_ProxyDxgi_Thunks OBJECT src/Lugner_Dxgi.asm)

    add_library(UE5Dumper_ProxyDxgi SHARED
        ${PROXY_SPECIFIC_SOURCES}
        src/Lugner_Dxgi.cpp
        $<TARGET_OBJECTS:UE5DumperCommon>
        $<TARGET_OBJECTS:UE5Dumper_ProxyDxgi_Thunks>
    )

    target_include_directories(UE5Dumper_ProxyDxgi PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    target_compile_definitions(UE5Dumper_ProxyDxgi PRIVATE
        ${UE5_COMMON_DEFS}
        UE5_PROXY_BUILD
        UE5_PROXY_DXGI_BUILD
    )

    if(MSVC)
        set_property(TARGET UE5Dumper_ProxyDxgi PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        # /utf-8 /W4 etc. apply to C/C++ only; MASM (.asm) ignores them. The
        # COMPILE_LANGUAGE guard keeps these CL-only flags off ml64's command line.
        target_compile_options(UE5Dumper_ProxyDxgi PRIVATE
            $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
            $<$<COMPILE_LANGUAGE:CXX>:/W4>
            $<$<COMPILE_LANGUAGE:CXX>:/permissive->
            $<$<COMPILE_LANGUAGE:CXX>:/EHa>
            $<$<COMPILE_LANGUAGE:CXX>:/arch:AVX2>
            $<$<COMPILE_LANGUAGE:CXX>:/favor:blend>
            $<$<COMPILE_LANGUAGE:CXX>:/we4834>   # UE5_NODISCARD_ERROR_FLAGS, one by one inside the guard
            $<$<COMPILE_LANGUAGE:CXX>:/we4858>
            $<$<COMPILE_LANGUAGE:CXX>:/we5240>
        )
    endif()

    target_link_libraries(UE5Dumper_ProxyDxgi PRIVATE ${PROXY_LINK_LIBS})

    # No /DELAYLOAD here: unlike the version/dinput8 proxies, this DLL does NOT
    # import dxgi.dll (PROXY_LINK_LIBS has no dxgi), so there is no circular
    # import to break — we load the real dxgi manually by full path.
    target_link_options(UE5Dumper_ProxyDxgi PRIVATE
        /DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/ProxyDxgi.def
    )

    set_target_properties(UE5Dumper_ProxyDxgi PROPERTIES
        PREFIX ""
        OUTPUT_NAME "dxgi"
        RUNTIME_OUTPUT_DIRECTORY ${UE5_PROXY_OUTPUT_DIR}
    )
endif()

option(BUILD_PROXY_WINMM "Build the winmm.dll proxy DLL target" OFF)
if(BUILD_PROXY_WINMM)
    # Structurally identical to the dxgi target above — see its comments for why
    # the thunks live in an isolated object library and why there is no
    # /DELAYLOAD. The three winmm artefacts (.cpp/.asm/.def) are GENERATED by
    # scripts/gen_proxy_forwarders.py from the real System32 winmm.dll; with 180
    # exports they must never be hand-edited. Re-run the generator instead
    # (`--check` verifies they are current).
    enable_language(ASM_MASM)

    add_library(UE5Dumper_ProxyWinmm_Thunks OBJECT src/Lugner_Winmm.asm)

    add_library(UE5Dumper_ProxyWinmm SHARED
        ${PROXY_SPECIFIC_SOURCES}
        src/Lugner_Winmm.cpp
        $<TARGET_OBJECTS:UE5DumperCommon>
        $<TARGET_OBJECTS:UE5Dumper_ProxyWinmm_Thunks>
    )

    target_include_directories(UE5Dumper_ProxyWinmm PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    target_compile_definitions(UE5Dumper_ProxyWinmm PRIVATE
        ${UE5_COMMON_DEFS}
        UE5_PROXY_BUILD
        UE5_PROXY_WINMM_BUILD
    )

    if(MSVC)
        set_property(TARGET UE5Dumper_ProxyWinmm PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(UE5Dumper_ProxyWinmm PRIVATE
            $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
            $<$<COMPILE_LANGUAGE:CXX>:/W4>
            $<$<COMPILE_LANGUAGE:CXX>:/permissive->
            $<$<COMPILE_LANGUAGE:CXX>:/EHa>
            $<$<COMPILE_LANGUAGE:CXX>:/arch:AVX2>
            $<$<COMPILE_LANGUAGE:CXX>:/favor:blend>
            $<$<COMPILE_LANGUAGE:CXX>:/we4834>   # UE5_NODISCARD_ERROR_FLAGS, one by one inside the guard
            $<$<COMPILE_LANGUAGE:CXX>:/we4858>
            $<$<COMPILE_LANGUAGE:CXX>:/we5240>
        )
    endif()

    # PROXY_LINK_LIBS deliberately has no Winmm — this DLL IS winmm.dll. Mimic
    # resolves timeBeginPeriod/timeEndPeriod from System32 by explicit path for
    # exactly this reason (build 2301); a static import would resolve back into
    # our own forwarding stub, whose pre-resolution return of 0 == TIMERR_NOERROR
    # would silently no-op the 1 ms tick.
    target_link_libraries(UE5Dumper_ProxyWinmm PRIVATE ${PROXY_LINK_LIBS})

    target_link_options(UE5Dumper_ProxyWinmm PRIVATE
        /DEF:${CMAKE_CURRENT_SOURCE_DIR}/src/ProxyWinmm.def
    )

    set_target_properties(UE5Dumper_ProxyWinmm PROPERTIES
        PREFIX ""
        OUTPUT_NAME "winmm"
        RUNTIME_OUTPUT_DIRECTORY ${UE5_PROXY_OUTPUT_DIR}
    )
endif()

# ============================================================
# Unit test targets — Utf8Helpers + pure-helper self-tests
#
# Stand-alone executables, no GoogleTest dependency. Built in the SAME (unified)
# binary directory as the DLLs. Gated by an explicit option (default ON) instead
# of the old "proxy targets are off" heuristic, because the unified configure now
# enables the proxy targets too. build.ps1 -Target Test runs the executables
# before the C# tests; a non-zero exit fails the test phase.
#
# Why separate targets instead of folding into UE5Dumper? The DLL requires Win32 /
# MinHook / nlohmann linkage that the test logic doesn't need. Keeping the tests
# minimal means a regression in the DLL build doesn't block the tests from running.
# They compile their own copies of Radar.cpp / Denken.cpp (a couple of extra TUs)
# rather than linking the object library, to keep the leaf test self-contained.
# ============================================================
option(BUILD_DLL_TESTS "Build the C++ self-test executables" ON)

# [CPP-HARDENING-2026-11-14] AddressSanitizer on the C++ self-test executables -- never on a DLL. It lives in a tree of
# its own, build_asan\, configured by `build.ps1 -Target AsanConfigure` and built and run by
# `uv run python tools/verify/build_dll.py --asan --run`, so the default tree never builds an instrumented test without saying so.
option(UE5DUMPER_ASAN "Instrument the C++ self-test executables with AddressSanitizer; never the DLLs" OFF)
if(UE5DUMPER_ASAN)
    if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
        # CMake's stock Debug flags carry /RTC1 and RelWithDebInfo's link flags /INCREMENTAL; MSVC's ASan takes neither.
        message(FATAL_ERROR "UE5DUMPER_ASAN needs CMAKE_BUILD_TYPE=Release (got '${CMAKE_BUILD_TYPE}')")
    endif()
    if(BUILD_PROXY_DLL OR BUILD_PROXY_DINPUT8 OR BUILD_PROXY_DXGI OR BUILD_PROXY_WINMM)
        # build.ps1 configures the shipping tree (build\) with every proxy ON; refusing the pair keeps ASan out of it.
        message(FATAL_ERROR "UE5DUMPER_ASAN is for its own tree (build_asan), not the one that builds the proxies")
    endif()
endif()
function(ue5_apply_asan _tgt)
    if(UE5DUMPER_ASAN AND MSVC)
        # /bigobj: the instrumentation multiplies sections; dll_helpers_test passed the object-format limit (C1128).
        target_compile_options(${_tgt} PRIVATE /fsanitize=address /bigobj)
        # /Z7 (embedded) keeps parallel Ninja compiles off a shared PDB; /DEBUG gives ASan's reports symbols.
        set_property(TARGET ${_tgt} PROPERTY MSVC_DEBUG_INFORMATION_FORMAT Embedded)
        target_link_options(${_tgt} PRIVATE /DEBUG /INCREMENTAL:NO)
    endif()
endfunction()

if(BUILD_DLL_TESTS)
    add_executable(utf8_helpers_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/utf8_helpers_test.cpp
    )

    target_include_directories(utf8_helpers_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    if(MSVC)
        set_property(TARGET utf8_helpers_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(utf8_helpers_test PRIVATE
            /utf-8 /W4 /permissive- /EHa
        )
    endif()
    ue5_apply_asan(utf8_helpers_test)

    # Pure-helper tests (Renge::TryStrToAddr, Scharf::IsAlignmentSuspicious,
    # Radar typed-read + predicates + session lifecycle).
    # Same harness style as utf8_helpers_test — exit code = failure count.
    # Pulls in nlohmann/json since Renge.h needs it (header-only, no link).
    # Radar.cpp is std-only so it compiles cleanly into the leaf test.
    # Denken.cpp is a pure Zydis-only decoder core (memory access goes through
    # a reader callback supplied by the caller), so it links into the leaf test
    # without pulling in Macht / Win32 / the rest of the DLL.
    add_executable(dll_helpers_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/dll_helpers_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Radar.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Denken.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Falsch.cpp
    )

    target_include_directories(dll_helpers_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/vendor/nlohmann
        ${CMAKE_SOURCE_DIR}/vendor/minhook/src   # Falsch.cpp: hde64.h
    )

    if(MSVC)
        set_property(TARGET dll_helpers_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(dll_helpers_test PRIVATE
            /utf-8 /W4 /permissive- /EHa ${UE5_NODISCARD_ERROR_FLAGS}
        )
    endif()
    ue5_apply_asan(dll_helpers_test)

    # Winmm deliberately absent: nothing in this target needs it. Mimic resolves
    # timeBeginPeriod / timeEndPeriod from the System32 copy by explicit path so a
    # future winmm.dll PROXY build cannot have the call resolve into its own
    # forwarding stub, and nothing in the tree statically imports winmm.
    #
    # This comment used to claim the test target "covers the real mechanism" of
    # that resolution. It never did (audit #5 AD6): the test re-implemented the
    # resolution inside itself and measured the host's timer tick, which is
    # invariant to every line in dll/src. Mimic.cpp is still not compiled here —
    # what the target now covers is Mimic.h's DATA surface, the mailbox layout and
    # command numbering that CE Lua bakes as literals.
    # minhook: Falsch.cpp's replay calls the linked hde64, so the tests run it against the decoder the DLL ships.
    target_link_libraries(dll_helpers_test PRIVATE Zydis minhook)

    # ---- grausam_window_test: DLL LOW L10, the window re-subclass half -----------------
    #
    # A SEPARATE target, not another source on dll_helpers_test, and deliberately so: this
    # one #includes Grausam.cpp to reach its anonymous namespace, and it CREATES REAL
    # WINDOWS. Folding it in would give the leaf helper test a user32 message queue and a
    # MinHook dependency it has no business carrying.
    #
    # minhook is MANDATORY, not incidental: Grausam.cpp's SetForegroundLock has external
    # linkage and references MH_*, and the test installs its hooks for real, on stand-ins for
    # the user32 exports. Sein is satisfied by stub definitions inside the test
    # TU rather than by compiling Sein.cpp, which would drag in the whole logging stack.
    add_executable(grausam_window_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/grausam_window_test.cpp
    )

    target_include_directories(grausam_window_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    if(MSVC)
        set_property(TARGET grausam_window_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        # /W4 without /permissive- : Grausam.cpp is compiled here as an INCLUDED source and
        # its warning posture is the DLL's, not this target's, to argue with.
        target_compile_options(grausam_window_test PRIVATE /utf-8 /W4 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(grausam_window_test)

    # Grausam.cpp vets every hook through Falsch ([MH-TRAMPOLINE-PREFLIGHT]), so the TU needs Falsch.cpp, its
    # Zydis and MinHook's hde64 header -- the real pre-flight, not a stub.
    target_sources(grausam_window_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src/Falsch.cpp)
    target_include_directories(grausam_window_test PRIVATE ${CMAKE_SOURCE_DIR}/vendor/minhook/src)
    target_link_libraries(grausam_window_test PRIVATE minhook Zydis user32)

    # ---- sein_retention_test: AB9, the log retention sweep -----------------------------
    #
    # #includes Sein.cpp to reach its file statics (s_logDir / s_processDir /
    # s_processDirReady / s_sweepDone), which is the only way to point the sweep at a
    # fixture without adding a test-only hook to shipping code.
    #
    # WARNING: this target drives the DLL's only recursive delete. The test carries a
    # safety gate that refuses to run unless its root is under %TEMP%, pid-named, and
    # carrying a sentinel it wrote -- a fixture bug aimed at the real log tree under
    # LOCALAPPDATA would destroy the log corpus. Do not weaken it.
    #
    # shell32/ole32 (SHGetKnownFolderPath) come from MSVC's default
    # CMAKE_CXX_STANDARD_LIBRARIES, so no extra link config is needed.
    add_executable(sein_retention_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/sein_retention_test.cpp
    )

    target_include_directories(sein_retention_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    if(MSVC)
        set_property(TARGET sein_retention_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(sein_retention_test PRIVATE /utf-8 /W4 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(sein_retention_test)

    # ---- methode_plugin_test: the Cheat Engine plugin, driven through a fake Cheat Engine ----------------------
    # It #includes Methode.cpp and hands it a fake ExportedFunctions table. "Our DLL is loaded" is staged with the
    # built UE5Dumper.dll, mapped without running its DllMain, because the plugin decides by the file's own PE
    # ProductName: so the test depends on that target and is told where it lands.
    add_executable(methode_plugin_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/methode_plugin_test.cpp
    )
    target_include_directories(methode_plugin_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_dependencies(methode_plugin_test UE5Dumper)
    target_compile_definitions(methode_plugin_test PRIVATE "METHODE_TEST_DUMPER_DLL=\"$<TARGET_FILE:UE5Dumper>\"")
    if(MSVC)
        set_property(TARGET methode_plugin_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(methode_plugin_test PRIVATE /utf-8 /W4 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(methode_plugin_test)
    target_link_libraries(methode_plugin_test PRIVATE version)

    # ---- ue5_testcore: the DLL's core as a library, for a module that needs a test executable of its own ---------
    # dll_core_test #includes these files as ONE translation unit to reach their file statics. A module whose own
    # file-local helpers share names with one of them (Dunste and Solitar each keep a copy of the pawn chain) cannot
    # join that unit, so it is linked against the same files compiled separately here. The externals are each test's
    # to define: Sein's log functions, Stark::SetInvokeTimeoutMs, and Frieren's g_cachedUEVersion / g_cachedGWorld /
    # g_initInProgress -- the surface dll_core_test's comment below lists.
    add_library(ue5_testcore STATIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Macht.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Serie.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Ubel.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Radar.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Denken.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Phrase.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Flamme.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Aura.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Genau.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Linie.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Solitar.cpp
    )
    target_include_directories(ue5_testcore PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/vendor/nlohmann
    )
    target_compile_definitions(ue5_testcore PUBLIC ${UE5_COMMON_DEFS})
    if(MSVC)
        set_property(TARGET ue5_testcore PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(ue5_testcore PRIVATE /utf-8 /W3 /EHsc /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(ue5_testcore)
    target_link_libraries(ue5_testcore PUBLIC Zydis version)

    # ---- serie_names_test: the name pool (Serie.cpp) over pools laid out in the test's own memory --------------------
    # #includes Serie.cpp, for the layout it finds.
    add_executable(serie_names_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/serie_names_test.cpp
    )
    if(MSVC)
        set_property(TARGET serie_names_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(serie_names_test PRIVATE /utf-8 /W4 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(serie_names_test)
    target_link_libraries(serie_names_test PRIVATE ue5_testcore)

    # ---- genau_scan_test: how the global pointers are found (Genau.cpp), over instructions written into the test ----
    # #includes Genau.cpp, for the scan and its reports. The fixture DLL is an engine module of a modular build: it
    # exports the engine's names as the compiler writes them, and is built with the CRT it needs none of (/NOENTRY).
    add_executable(genau_scan_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/genau_scan_test.cpp
    )
    if(MSVC)
        set_property(TARGET genau_scan_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(genau_scan_test PRIVATE /utf-8 /W3 /EHsc /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(genau_scan_test)
    target_link_libraries(genau_scan_test PRIVATE ue5_testcore)
    add_library(genau_module_fixture MODULE ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/genau_module_fixture.cpp)
    if(MSVC)
        target_compile_options(genau_module_fixture PRIVATE /utf-8 /O2 /GS- /Zl)
        target_link_options(genau_module_fixture PRIVATE /NOENTRY)
    endif()
    add_dependencies(genau_scan_test genau_module_fixture)

    # ---- ubel_walk_test: what an object's fields are shown as (Ubel.cpp), over reflection data the test lays out ----
    # #includes Ubel.cpp, for its file-local readers. ubel_walk_rows.h holds the texts, written by the test itself.
    add_executable(ubel_walk_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ubel_walk_test.cpp
    )
    if(MSVC)
        set_property(TARGET ubel_walk_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(ubel_walk_test PRIVATE /utf-8 /W3 /EHsc /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(ubel_walk_test)
    target_link_libraries(ubel_walk_test PRIVATE ue5_testcore)

    # ---- aura_search_test: what the searches over the object pool find (Aura.cpp), in the same laid-out world ----------
    # #includes Aura.cpp, for its file-local parts. aura_search_rows.h holds the texts, written by the test itself.
    add_executable(aura_search_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/aura_search_test.cpp
    )
    if(MSVC)
        set_property(TARGET aura_search_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(aura_search_test PRIVATE /utf-8 /W3 /EHsc /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(aura_search_test)
    target_link_libraries(aura_search_test PRIVATE ue5_testcore)

    # ---- solitar_god_test: God Mode (Solitar.cpp) in the same laid-out world -----------------------------------------
    # solitar_god_rows.h holds the texts, written by the test itself.
    add_executable(solitar_god_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/solitar_god_test.cpp
    )
    if(MSVC)
        set_property(TARGET solitar_god_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(solitar_god_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(solitar_god_test)
    target_link_libraries(solitar_god_test PRIVATE ue5_testcore)

    # ---- dunste_fly_test: Fly / Noclip (Dunste.cpp) over a fake world, with a fake game-thread dispatcher --------
    # #includes Dunste.cpp, for the keyboard and the window it asks.
    add_executable(dunste_fly_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/dunste_fly_test.cpp
    )
    if(MSVC)
        set_property(TARGET dunste_fly_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(dunste_fly_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(dunste_fly_test)
    target_link_libraries(dunste_fly_test PRIVATE ue5_testcore)

    # ---- hemmung_time_test: Time Dilation (Hemmung.cpp) over a fake world --------------------------------------------
    add_executable(hemmung_time_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/hemmung_time_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Hemmung.cpp
    )
    if(MSVC)
        set_property(TARGET hemmung_time_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(hemmung_time_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(hemmung_time_test)
    target_link_libraries(hemmung_time_test PRIVATE ue5_testcore)

    # ---- laufen_movement_test: Movement Tuning (Laufen.cpp) over a fake world -----------------------------------------
    add_executable(laufen_movement_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/laufen_movement_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Laufen.cpp
    )
    if(MSVC)
        set_property(TARGET laufen_movement_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(laufen_movement_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(laufen_movement_test)
    target_link_libraries(laufen_movement_test PRIVATE ue5_testcore)

    # ---- solide_force_test: Force field and the stealth-meter finder (Solide.cpp) over a fake world ------------------
    add_executable(solide_force_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/solide_force_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Solide.cpp
    )
    if(MSVC)
        set_property(TARGET solide_force_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(solide_force_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(solide_force_test)
    target_link_libraries(solide_force_test PRIVATE ue5_testcore)

    # ---- mimic_mailbox_test: the Cheat Engine mailbox (Mimic.cpp), one command at a time against fake modules ------
    # It #includes Mimic.cpp to reach ServeOne and the handlers, and fakes what Mimic dispatches to (the Frieren C ABI,
    # Wirbel, Grausam, Schlacht, ...); the core it reaches is ue5_testcore.
    add_executable(mimic_mailbox_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/mimic_mailbox_test.cpp
    )
    if(MSVC)
        set_property(TARGET mimic_mailbox_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(mimic_mailbox_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(mimic_mailbox_test)
    target_link_libraries(mimic_mailbox_test PRIVATE ue5_testcore)

    # ---- stark_dispatch_test: GameThreadDispatch (Stark.cpp), the invoke queue and the hook, in this process --------
    # /EHa as the DLL compiles Stark.cpp: the detour's guard must see a structured exception as one. Falsch.cpp is the
    # hook's trampoline pre-flight, and it reads hde64's header from MinHook's sources.
    add_executable(stark_dispatch_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/stark_dispatch_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Falsch.cpp
    )
    target_include_directories(stark_dispatch_test PRIVATE ${CMAKE_SOURCE_DIR}/vendor/minhook/src)
    if(MSVC)
        set_property(TARGET stark_dispatch_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(stark_dispatch_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(stark_dispatch_test)
    target_link_libraries(stark_dispatch_test PRIVATE ue5_testcore minhook Zydis)

    # ---- schlacht_seethrough_test: See-through (Schlacht.cpp) over a fake world and a fake engine ------------------
    # The test #includes Schlacht.cpp; both game-thread invoke entry points are faked in it, so neither Stark.cpp nor
    # MinHook is linked. /EHa as the DLL compiles Schlacht.cpp: the worker's catch(...) must see a structured exception.
    add_executable(schlacht_seethrough_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/schlacht_seethrough_test.cpp
    )
    if(MSVC)
        set_property(TARGET schlacht_seethrough_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(schlacht_seethrough_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(schlacht_seethrough_test)
    target_link_libraries(schlacht_seethrough_test PRIVATE ue5_testcore)

    # ---- wirbel_teleport_test: Teleport (Wirbel.cpp) over a fake world and a fake engine ---------------------------
    # The test #includes Wirbel.cpp: the marker, undo and BugIt slots and the op lock are file statics. The game-thread
    # invoke is faked in it, so neither Stark.cpp nor MinHook is linked. Its own executable, because
    # mimic_mailbox_test fakes namespace Wirbel. /EHa as the DLL compiles Wirbel.cpp.
    add_executable(wirbel_teleport_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/wirbel_teleport_test.cpp
    )
    if(MSVC)
        set_property(TARGET wirbel_teleport_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(wirbel_teleport_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(wirbel_teleport_test)
    target_link_libraries(wirbel_teleport_test PRIVATE ue5_testcore)

    # ---- edel_target_test: Current Target (Edel.cpp) over a fake world ---------------------------------------------
    # The test #includes Edel.cpp: its classifier, outer-chain walk and keyword tables have internal linkage. Edel
    # makes no invoke and takes no liveness gate, so neither is defined: an edit that adds one fails the link. Its own
    # executable, because its file-local resolver helpers share names with Solitar's and Wirbel's. /EHa as the DLL
    # compiles Edel.cpp.
    add_executable(edel_target_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/edel_target_test.cpp
    )
    if(MSVC)
        set_property(TARGET edel_target_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(edel_target_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(edel_target_test)
    target_link_libraries(edel_target_test PRIVATE ue5_testcore)

    # ---- land_handoff_test: one copy of the dumper taking over from another (Land.cpp) -----------------------------
    # The test #includes Land.cpp: the hand-off state, the copies taken over and the start lock are file statics. The
    # other copies are landcopy_fixture.dll loaded under several names; it stays uninstrumented under ASan. /EHa as the
    # DLL compiles Land.cpp.
    add_executable(land_handoff_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/land_handoff_test.cpp
    )
    if(MSVC)
        set_property(TARGET land_handoff_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(land_handoff_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(land_handoff_test)
    target_link_libraries(land_handoff_test PRIVATE ue5_testcore)
    add_library(landcopy_fixture MODULE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/landcopy_fixture.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/landcopy_fixture.rc)
    if(MSVC)
        target_compile_options(landcopy_fixture PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8 /GS->)
        target_link_options(landcopy_fixture PRIVATE /NOENTRY)
    endif()
    add_dependencies(land_handoff_test landcopy_fixture)

    # ---- proxy_forward_test: the four proxy DLLs' forwarding (Lugner*.cpp / .asm / Proxy*.def) -----------------------
    # Each proxy is built as a DLL of its own from the product's forwarder source, thunks and export map (less the
    # dumper's exports), under the name it ships with, and forwards to a stand-in for the System32 DLL built from the same
    # map. Both sit in folders of their own: a version.dll beside a test would be loaded by it.
    if(MSVC)
        enable_language(ASM_MASM)
        set(_pfx ${CMAKE_CURRENT_BINARY_DIR}/proxyfx)
        add_library(proxyfx_asm OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/proxyfx.asm)
        add_library(proxyfx_trash_asm OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/proxyfx_trash.asm)
        add_library(proxyfx_real_asm OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/proxyfx_real.asm)
        add_library(proxyfx_dxgi_thunks OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/src/Lugner_Dxgi.asm)
        add_library(proxyfx_winmm_thunks OBJECT ${CMAKE_CURRENT_SOURCE_DIR}/src/Lugner_Winmm.asm)
        add_executable(proxy_forward_test
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/proxy_forward_test.cpp $<TARGET_OBJECTS:proxyfx_asm>)
        set_property(TARGET proxy_forward_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_compile_options(proxy_forward_test PRIVATE
            $<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/W3> $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
        foreach(_p version dinput8 dxgi winmm)
            string(TOUPPER ${_p} _P)
            string(SUBSTRING ${_P} 0 1 _first)
            string(SUBSTRING ${_p} 1 -1 _rest)
            set(_def ${CMAKE_CURRENT_SOURCE_DIR}/src/Proxy${_first}${_rest}.def)
            set(_strip ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/strip_ue5_exports.cmake)
            add_custom_command(OUTPUT ${_pfx}/${_p}.def
                COMMAND ${CMAKE_COMMAND} -DIN=${_def} -DOUT=${_pfx}/${_p}.def -P ${_strip}
                DEPENDS ${_def} ${_strip} VERBATIM)
            add_library(proxyfx_${_p} MODULE ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/proxy_fixture.cpp
                ${_pfx}/${_p}.def $<TARGET_OBJECTS:proxyfx_trash_asm>)
            if(TARGET proxyfx_${_p}_thunks)
                target_sources(proxyfx_${_p} PRIVATE $<TARGET_OBJECTS:proxyfx_${_p}_thunks>)
            endif()
            target_compile_definitions(proxyfx_${_p} PRIVATE UE5_PROXY_BUILD UE5_PROXY_${_P}_BUILD)
            add_library(proxyfx_real_${_p} MODULE ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/proxy_real_fixture.cpp
                ${_pfx}/${_p}.def $<TARGET_OBJECTS:proxyfx_real_asm>)
            foreach(_t proxyfx_${_p} proxyfx_real_${_p})
                set_target_properties(${_t} PROPERTIES PREFIX "" OUTPUT_NAME ${_p}
                    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
                target_compile_options(${_t} PRIVATE
                    $<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/W4> $<$<COMPILE_LANGUAGE:CXX>:/EHa>)
                target_link_options(${_t} PRIVATE /INCREMENTAL:NO)
            endforeach()
            # An import library folder each: the fixtures and the real proxy share a name, and two links that run at once
            # would write the same .lib and .exp.
            foreach(_t proxyfx_${_p} proxyfx_real_${_p})
                set_target_properties(${_t} PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${_pfx}/lib/${_t})
            endforeach()
            set_target_properties(proxyfx_${_p} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${_pfx}/ours)
            set_target_properties(proxyfx_real_${_p} PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${_pfx}/system32)
            target_compile_options(proxyfx_real_${_p} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/GS->)
            target_link_options(proxyfx_real_${_p} PRIVATE /NOENTRY)
            add_dependencies(proxy_forward_test proxyfx_${_p} proxyfx_real_${_p})
        endforeach()
        ue5_apply_asan(proxy_forward_test)
    endif()

    # ---- frieren_export_test: the C ABI, the session's start and stop, and the ProcessEvent search (Frieren.cpp) ----
    # The test #includes Frieren.cpp and fakes the scan, the hook, the pipe server and the feature modules. /EHa as the DLL
    # compiles it: the direct ProcessEvent call's __except must see the fault.
    add_executable(frieren_export_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/frieren_export_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/BuildStamp.cpp
    )
    target_include_directories(frieren_export_test PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    if(MSVC)
        set_property(TARGET frieren_export_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(frieren_export_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(frieren_export_test)
    target_link_libraries(frieren_export_test PRIVATE ue5_testcore)

    # ---- fern_pipe_test: the pipe server (Fern.cpp) over real pipes ---------------------------------------------------
    # The test #includes Fern.cpp and fakes the scan, the hook and the feature modules; the pipes, the threads and the
    # hold ledger are real. /EHa as the DLL compiles it.
    add_executable(fern_pipe_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fern_pipe_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/BuildStamp.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Sense.cpp
    )
    target_include_directories(fern_pipe_test PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    if(MSVC)
        set_property(TARGET fern_pipe_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        target_compile_options(fern_pipe_test PRIVATE /utf-8 /W3 /EHa /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(fern_pipe_test)
    target_link_libraries(fern_pipe_test PRIVATE ue5_testcore Psapi)

    # ---- sense_stats_test: the diagnostics numbers (Sense.cpp) and the build's identity (BuildStamp.cpp) -------------
    add_executable(sense_stats_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/sense_stats_test.cpp)
    if(MSVC)
        set_property(TARGET sense_stats_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_compile_options(sense_stats_test PRIVATE /utf-8 /W4 /EHsc)
    endif()
    target_include_directories(sense_stats_test PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
    ue5_apply_asan(sense_stats_test)
    target_link_libraries(sense_stats_test PRIVATE Psapi)

    # ---- aura_script_test: what the DLL says of a Blueprint function (Aura.cpp over Phrase.cpp), in the laid-out world
    add_executable(aura_script_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/aura_script_test.cpp)
    if(MSVC)
        set_property(TARGET aura_script_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_compile_options(aura_script_test PRIVATE /utf-8 /W3 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(aura_script_test)
    target_link_libraries(aura_script_test PRIVATE ue5_testcore)

    # ---- phrase_script_test: Blueprint bytecode into statements (Phrase.cpp), over scripts written into the test -----
    add_executable(phrase_script_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/phrase_script_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Phrase.cpp
    )
    if(MSVC)
        set_property(TARGET phrase_script_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_compile_options(phrase_script_test PRIVATE /utf-8 /W4 /EHsc ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    ue5_apply_asan(phrase_script_test)

    # ---- heiter_entry_test: the DLL's entry point and auto-start (Heiter.cpp), injected and proxy flavour -------------
    # Each flavour is a DLL whose DllMain is Heiter's own, so the loader runs it, under its lock, as in a game. What it
    # starts is faked in the fixture and recorded by the test. /EHa as the DLL compiles Heiter.cpp.
    if(MSVC)
        add_executable(heiter_entry_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/heiter_entry_test.cpp)
        set_property(TARGET heiter_entry_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
        target_include_directories(heiter_entry_test PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
        target_compile_options(heiter_entry_test PRIVATE /utf-8 /W3 /EHsc)
        ue5_apply_asan(heiter_entry_test)
        foreach(_f inject proxy)
            add_library(heiter_fixture_${_f} MODULE ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/heiter_fixture.cpp)
            set_property(TARGET heiter_fixture_${_f} PROPERTY
                MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
            target_include_directories(heiter_fixture_${_f} PRIVATE ${UE5_COMMON_INCLUDE_DIRS})
            target_compile_options(heiter_fixture_${_f} PRIVATE /utf-8 /W4 /EHa ${UE5_NODISCARD_ERROR_FLAGS})
            add_dependencies(heiter_entry_test heiter_fixture_${_f})
        endforeach()
        target_compile_definitions(heiter_fixture_proxy PRIVATE UE5_PROXY_BUILD)
    endif()

    # ---- dll_core_test: the FIRST test target that compiles the DLL's core --------------
    #
    # ⭐ WHY THIS EXISTS. Until now NO test target compiled Aura.cpp, Ubel.cpp, Genau.cpp,
    # Macht.cpp or Serie.cpp -- 23,000 lines including every GObjects walk, the class
    # walker and the offset finder. Several audit findings were shipped unverifiable for
    # exactly that reason, and A10 was declined partly on it.
    #
    # It builds by INCLUDING the .cpp files into one TU, so a test can reach file statics
    # and drive them against a fake object pool built in the TEST PROCESS's own memory --
    # Macht reads the current process, so no game is needed.
    #
    # THE EXTERNAL SURFACE, measured rather than guessed (an incremental link probe):
    #   * Sein  -- 5 varargs log functions, stubbed in the test TU. Compiling Sein.cpp
    #              would drag in the log tree and fight sein_retention_test over it.
    #   * Stark::SetInvokeTimeoutMs -- one setter, stubbed; Stark.cpp is the MinHook
    #              ProcessEvent hook and has no place in a headless test.
    #   * g_cachedUEVersion -- defined in Frieren.cpp (the C ABI layer). Defined in the
    #              test instead, which is a FEATURE: the test picks the UE version.
    #   * g_cachedGWorld / g_initInProgress -- also Frieren.cpp's, read by Solitar and its
    #              re-assert loop; the test points the first at a fake world.
    #   * Zydis (Denken) and version.lib (Genau's PE version-info reads).
    add_executable(dll_core_test
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/dll_core_test.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Phrase.cpp   # Aura.cpp reads a script through it
    )

    target_include_directories(dll_core_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/vendor/nlohmann
    )

    target_compile_definitions(dll_core_test PRIVATE ${UE5_COMMON_DEFS})

    if(MSVC)
        set_property(TARGET dll_core_test PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
        # /W3, not /W4: these are PRODUCTION sources compiled as an included TU, and their
        # warning posture is the DLL's to argue with, not this target's.
        target_compile_options(dll_core_test PRIVATE /utf-8 /W3 /EHsc /bigobj ${UE5_NODISCARD_ERROR_FLAGS})
    endif()
    # Only the test exe: its verres_* and owncopy_* fixture DLLs below stay uninstrumented (a partly sanitized process
    # is supported, with less detection in the parts left out).
    ue5_apply_asan(dll_core_test)

    target_link_libraries(dll_core_test PRIVATE Zydis version)

    # ---- dll_core_test's VERSIONINFO fixtures: resource-only DLLs ([VER-410-GATE] review) ----------
    #
    # Genau reads a UE version out of a FILE (GetFileVersionInfoW), and one file carries one
    # VERSIONINFO, so every resource shape the version gate must judge is a file of its own: a DLL
    # holding nothing but that resource, linked /NOENTRY. dll_core_test finds them beside itself.
    # Some of these scripts are the very resources tools/verify/b25_marker_exes.py stamps into its
    # live marker exes -- it reads them from tests/res, and says which -- so the offline test and the
    # live one judge the same bytes. tools/verify/pe_version_probe.py --selftest reads every script there
    # as well and fails on one it holds no expected reading for: the offline port answers each shape too.
    foreach(_vr b25c_corroborated b25d_bare game_buildstring_410 game_buildstring_411 game_only
                game_product_fixedfile_410 game_fixed405_buildstring_415 game_fixed501_buildstring_415
                game_fixed420_buildstring_410 game_filefixed405_buildstring_415 game_fixed410_two_buildstrings
                publisher_in_copyright publisher_in_company
                copyright_2014 copyright_no_year copyright_2012_other)
        add_library(verres_${_vr} MODULE ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/${_vr}.rc)
        set_target_properties(verres_${_vr} PROPERTIES LINKER_LANGUAGE CXX)
        if(MSVC)
            target_link_options(verres_${_vr} PRIVATE /NOENTRY)
        endif()
        add_dependencies(dll_core_test verres_${_vr})
        add_dependencies(genau_scan_test verres_${_vr})
    endforeach()

    # ---- ...laid out as a UE install ([VER-410-GATE] second review) --------------------------------
    #
    # Production never names a CrashReportClient: it passes nullptr and Genau looks for one above the
    # exe (Grimoire::CrashReportCandidates), so a test that hands the path in skips the lookup the DLL
    # actually runs. Two trees from the fixtures above, rebuilt whenever either DLL is:
    #   verres_tree/Game/Binaries/Win64/Game.exe                 the game-versioned exe with a 4.10 build string
    #   verres_tree/Engine/Binaries/Win64/CrashReportClient.exe  a 4.10.2 CrashReportClient (b25c's resource)
    #   verres_tree_nocrc/Game/Binaries/Win64/Game.exe           the same exe with nothing above it
    set(_vtree ${CMAKE_CURRENT_BINARY_DIR}/verres_tree)
    set(_vtree_outputs
        ${_vtree}/Game/Binaries/Win64/Game.exe
        ${_vtree}/Engine/Binaries/Win64/CrashReportClient.exe
        ${_vtree}_nocrc/Game/Binaries/Win64/Game.exe)
    add_custom_command(
        OUTPUT ${_vtree_outputs}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${_vtree}/Game/Binaries/Win64
        COMMAND ${CMAKE_COMMAND} -E make_directory ${_vtree}/Engine/Binaries/Win64
        COMMAND ${CMAKE_COMMAND} -E make_directory ${_vtree}_nocrc/Game/Binaries/Win64
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:verres_game_buildstring_410> ${_vtree}/Game/Binaries/Win64/Game.exe
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:verres_b25c_corroborated>
                ${_vtree}/Engine/Binaries/Win64/CrashReportClient.exe
        COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:verres_game_buildstring_410>
                ${_vtree}_nocrc/Game/Binaries/Win64/Game.exe
        DEPENDS verres_game_buildstring_410 verres_b25c_corroborated
                $<TARGET_FILE:verres_game_buildstring_410> $<TARGET_FILE:verres_b25c_corroborated>
        VERBATIM)
    add_custom_target(verres_tree DEPENDS ${_vtree_outputs})
    add_dependencies(dll_core_test verres_tree)

    # ---- dll_core_test's other-dumper fixtures ([AOB-SKIP-OWN-DLL]) --------------------------------
    #
    # Macht's multi-module walk skips any module that is a build of the dumper, and in the test process the dumper's
    # own image IS the main exe, so the walk can only be shown a second copy as a DLL of its own. One source, three
    # DLLs, no CRT (/NOENTRY): the contract export with the real magic, the same name with a wrong one, and a build
    # from before the contract, which exports UE5_Init alone.
    foreach(_oc dumper impostor legacy)
        add_library(owncopy_${_oc} MODULE ${CMAKE_CURRENT_SOURCE_DIR}/tests/res/owncopy_fixture.cpp)
        if(_oc STREQUAL "impostor")
            target_compile_definitions(owncopy_${_oc} PRIVATE OWNCOPY_FIXTURE_IMPOSTOR)
        elseif(_oc STREQUAL "legacy")
            target_compile_definitions(owncopy_${_oc} PRIVATE OWNCOPY_FIXTURE_LEGACY)
        endif()
        if(MSVC)
            # /utf-8 as every other target: the fixture includes Mimic.h, whose comments are UTF-8, and without it cl
            # reads them in the system code page -- C4819 on a zh-TW (950) machine.
            target_compile_options(owncopy_${_oc} PRIVATE /utf-8)
            target_link_options(owncopy_${_oc} PRIVATE /NOENTRY)
        endif()
        add_dependencies(dll_core_test owncopy_${_oc})
    endforeach()
endif()
