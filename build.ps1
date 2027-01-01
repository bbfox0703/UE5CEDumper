<#
.SYNOPSIS
    UE5CEDumper unified build script — C++ DLL + C# Avalonia UI

.DESCRIPTION
    Builds both the C++ injected DLL and the C# Avalonia UI application.
    Supports three build modes:
      - Debug    : Unoptimized builds with debug symbols (fast iteration)
      - Release  : Optimized builds (normal development)
      - Publish  : C++ Release + C# optimized single-file exe (distribution)

.PARAMETER Mode
    Build mode: Debug, Release, or Publish (default: Release)

.PARAMETER Target
    Build target: All, DLL, UI, Test (default: All).
    DLL builds the main UE5Dumper.dll AND every proxy DLL — the proxies are what
    actually get injected. ProxyDLL / ProxyDinput8 / ProxyDxgi / ProxyWinmm build a
    single proxy in isolation. AsanConfigure configures build_asan\ (the C++ self-tests
    under AddressSanitizer) and stops; -Clean then removes build_asan\ only.

.PARAMETER Clean
    Remove all build artifacts before building

.PARAMETER SkipRestore
    Skip NuGet package restore (faster if already restored)

.EXAMPLE
    .\build.ps1                          # Release build, all targets
    .\build.ps1 -Mode Debug             # Debug build
    .\build.ps1 -Mode Publish           # Optimized single-file publish
    .\build.ps1 -Mode Publish -Clean    # Clean + publish
    .\build.ps1 -Target DLL             # Build the C++ DLL + every proxy DLL
    .\build.ps1 -Target UI -Mode Debug  # Debug build UI only
    .\build.ps1 -Target Test            # Build + run tests (also republishes UI to dist/)
    .\build.ps1 -Target AsanConfigure   # Configure build_asan\; then uv run python tools/verify/build_dll.py --asan --run
#>

[CmdletBinding()]
param(
    # Skip the identity guard (account / machine name in tracked files). For debugging the guard
    # itself; do NOT use it to push past a real finding.
    [switch]$NoIdentityCheck,
    [ValidateSet("Debug", "Release", "Publish")]
    [string]$Mode = "Release",

    # AsanConfigure: configure build_asan\ (the C++ self-tests under AddressSanitizer) and stop; nothing is built and
    # nothing reaches dist\. Build and run it with `uv run python tools/verify/build_dll.py --asan --run`.
    [ValidateSet("All", "DLL", "ProxyDLL", "ProxyDinput8", "ProxyDxgi", "ProxyWinmm", "UI", "Test", "AsanConfigure")]
    [string]$Target = "All",

    [switch]$Clean,
    [switch]$SkipRestore,

    # Skip the per-invocation build-number increment. Used by CI release builds
    # so the embedded build number stays pinned (e.g. to the release tag) instead
    # of drifting +1 on the runner. Local dev builds bump as usual.
    [switch]$NoBumpBuildNumber,

    [string]$LogFile = ""
)

# ============================================================
# Configuration
# ============================================================

$ErrorActionPreference = "Stop"
$sw = [System.Diagnostics.Stopwatch]::StartNew()

# Force UTF-8 for console output and .NET subprocess output (fixes CJK garbling).
# LOAD-BEARING, not cosmetic: on a localized MSVC, cl.exe /showIncludes is localized
# too, and CMake bakes the prefix it observes into build/CMakeFiles/rules.ninja as
# `msvc_deps_prefix`. Configure and build must observe the SAME code page or Ninja
# matches nothing and records ZERO header deps -- a .h edit then stops triggering a
# rebuild, silently. Pinning UTF-8 here, before any configure, is what keeps them
# equal. See Repair-NinjaHeaderDeps below, which heals a tree configured elsewhere.
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
[Console]::InputEncoding  = [System.Text.Encoding]::UTF8
$env:DOTNET_CLI_UI_LANGUAGE = "en"  # dotnet CLI in English to avoid codepage issues

# Start log transcript if a log file path was provided (from build.cmd).
# This replaces the old Tee-Object pipe which caused encoding issues when
# crossing the cmd.exe <-> PowerShell boundary on CJK Windows.
$script:transcriptActive = $false
if ($LogFile) {
    try {
        Start-Transcript -Path $LogFile -Force | Out-Null
        $script:transcriptActive = $true
    }
    catch {
        Write-Warning "Could not start transcript to $LogFile : $_"
    }
}

$ROOT_DIR   = $PSScriptRoot
$vsDevShellLoaded = $false
$DLL_DIR    = Join-Path $ROOT_DIR "dll"
$UI_DIR     = Join-Path $ROOT_DIR "ui"
$UI_PROJ    = Join-Path $UI_DIR  "UE5DumpUI\UE5DumpUI.csproj"
$TEST_PROJ  = Join-Path $UI_DIR  "UE5DumpUI.Tests\UE5DumpUI.Tests.csproj"
# Real Avalonia controls on the headless platform, in their OWN test process: a headless
# session replaces the global UI Dispatcher, which the view-model tests above must not share
# (the reason is spelled out in that csproj).
$HEADLESS_TEST_PROJ = Join-Path $UI_DIR "UE5DumpUI.HeadlessTests\UE5DumpUI.HeadlessTests.csproj"
$DIST_DIR   = Join-Path $ROOT_DIR "dist"
$BUILD_DIR  = Join-Path $ROOT_DIR "build"

# Map Mode to C++ config and C# config
$CppConfig    = if ($Mode -eq "Debug") { "Debug" } else { "Release" }
$CSharpConfig = if ($Mode -eq "Debug") { "Debug" } else { "Release" }

# ============================================================
# Helper functions
# ============================================================

function Write-Banner([string]$Text) {
    $line = "=" * 60
    Write-Host ""
    Write-Host $line -ForegroundColor Cyan
    Write-Host "  $Text" -ForegroundColor Cyan
    Write-Host $line -ForegroundColor Cyan
}

function Write-Step([string]$Text) {
    Write-Host ">> $Text" -ForegroundColor Yellow
}

function Write-Ok([string]$Text) {
    Write-Host "   [OK] $Text" -ForegroundColor Green
}

function Write-Fail([string]$Text) {
    Write-Host "   [FAIL] $Text" -ForegroundColor Red
}

function Write-Info([string]$Text) {
    Write-Host "   $Text" -ForegroundColor Gray
}

# Every vcvarsall prompt (x64, x86, arm64) sets Platform to its target architecture, some OEM Windows images set a
# machine-wide one, and MSBuild reads every environment variable as a property: the C# projects would build into bin\<platform>\ rather than bin\, one level
# deeper than the tests that find repository files by walking up from their output folder can reach. Nothing this
# script runs needs it, so it goes before anything does, -Clean's dotnet clean included. [MSVC-GUARD-2026-11-19]
if ($env:Platform) {
    Write-Info "Platform=$($env:Platform) cleared: MSBuild would read it and move the C# outputs out of bin\"
    Remove-Item Env:Platform
}

function Repair-NinjaHeaderDeps([string]$Dir = $BUILD_DIR) {
    <#
    .SYNOPSIS
        Drop the build dir if its msvc_deps_prefix cannot match what cl.exe prints,
        which silently disables Ninja's header dependency tracking.

    .DESCRIPTION
        Ninja learns which headers a .cpp includes by parsing cl.exe's /showIncludes
        output: a line naming an included file is recognised by the literal string in
        `msvc_deps_prefix` (build/CMakeFiles/rules.ninja). CMake detects that prefix
        once, at CONFIGURE time, by running the compiler and reading its output.

        On a localized MSVC the prefix is localized too -- on this project's zh-TW
        machines it is "注意: 包含檔案: ", never the English "Note: including file: "
        (VSLANG=1033 does NOT change it; only the installed language pack decides).
        Its BYTES therefore depend on the console code page CMake probed under. This
        script pins the console to UTF-8 before doing anything (see
        [Console]::OutputEncoding at the top), so configure and build always agree.

        A tree configured under a DIFFERENT code page does not agree. The bare
        `cmake -S . -B build -G Ninja` shown in CLAUDE.md's "manual commands" section,
        run from a stock cmd/Git Bash shell on CJK Windows, bakes a cp950 prefix; under
        this script cl.exe then prints UTF-8 and NO line ever matches. Ninja records
        ZERO header deps and reports nothing. The symptom is the dangerous one: editing
        a .h stops triggering a rebuild, so the test executables link stale objects and
        a header-pinned unit test goes green against code that was never compiled.

        Detect that state -- a prefix that is not valid UTF-8 -- and remove the build
        dir so the caller's configure runs fresh and every object recompiles with
        working deps. A pure-ASCII prefix (English MSVC) is valid UTF-8 and is left
        alone, so this is a no-op on non-localized toolchains.
    #>
    $rulesPath = Join-Path $Dir "CMakeFiles\rules.ninja"
    if (-not (Test-Path $rulesPath)) { return }   # nothing configured yet

    # latin-1 maps 0x00-0xFF one-to-one, so the raw prefix bytes survive the round trip.
    $latin1 = [System.Text.Encoding]::GetEncoding(28591)
    $text   = $latin1.GetString([System.IO.File]::ReadAllBytes($rulesPath))
    $match  = [regex]::Match($text, '(?m)^msvc_deps_prefix = (.*)$')
    if (-not $match.Success) { return }           # not an MSVC deps=msvc tree

    $prefixBytes = $latin1.GetBytes($match.Groups[1].Value.TrimEnd("`r"))
    if ($prefixBytes.Length -eq 0) { return }

    $strictUtf8 = [System.Text.UTF8Encoding]::new($false, $true)
    try {
        $null = $strictUtf8.GetString($prefixBytes)
        return                                    # healthy: prefix will match
    } catch {
        # not valid UTF-8 => configured under another code page => deps are dead
    }

    Write-Step "Stale msvc_deps_prefix in $rulesPath (configured under another code page)."
    Write-Info "Ninja cannot match cl.exe /showIncludes output, so it is recording NO header"
    Write-Info "dependencies: a .h edit would not trigger a rebuild and the tests would link"
    Write-Info "stale objects. Removing the build dir to force a clean re-configure."
    Remove-Item -Recurse -Force $Dir -ErrorAction SilentlyContinue
}

function Repair-StaleToolchainCache([string]$Dir = $BUILD_DIR) {
    <#
    .SYNOPSIS
        Drop the build dir if CMakeCache.txt names a compiler, linker or SDK tool that no longer exists,
        or a compiler that is not MSVC's cl.exe.

    .DESCRIPTION
        CMake records the full path of every tool it found at configure time
        (CMAKE_CXX_COMPILER = ...\VC\Tools\MSVC\<version>\bin\Hostx64\x64\cl.exe, and the
        C compiler, linker, mt and rc beside it) and never re-checks it. A Visual Studio
        update installs the toolset under a new <version> folder and removes the old one,
        so a kept build dir then fails every configure and every build step with "is not
        a full path to an existing compiler tool" -- the C++ DLLs and the C++ tests do not
        build at all, while the C# side carries on. A tree configured from another shell
        can name another compiler (MSYS2's g++), which CMake keeps using as well -- and,
        once the root CMakeLists refuses it, refuses on every run. The entry's type does
        not matter: FILEPATH when CMake found the tool, STRING or UNINITIALIZED when a -D
        named it. A fresh configure picks MSVC (Invoke-CMakeConfigure sets CC / CXX), so
        remove the dir and let the caller's configure run. No-op when every recorded tool
        exists and both compilers are cl.exe, or when nothing is configured yet.
        [MSVC-GUARD-2026-11-19]
    #>
    $cache = Join-Path $Dir "CMakeCache.txt"
    if (-not (Test-Path $cache)) { return }
    $missing = @()
    $foreign = @()
    foreach ($line in [System.IO.File]::ReadAllLines($cache)) {
        $m = [regex]::Match($line,
            '^(CMAKE_(?:CXX_COMPILER|C_COMPILER|LINKER|MT|RC_COMPILER)):(?:FILEPATH|STRING|UNINITIALIZED)=(.+)$')
        if (-not $m.Success) { continue }
        $toolPath = $m.Groups[2].Value.Trim()
        if ([System.IO.Path]::IsPathRooted($toolPath) -and -not (Test-Path -LiteralPath $toolPath)) {
            $missing += "$($m.Groups[1].Value) = $toolPath"
        }
        elseif ($m.Groups[1].Value -in 'CMAKE_CXX_COMPILER', 'CMAKE_C_COMPILER' -and
                (Split-Path $toolPath -Leaf) -ne 'cl.exe') {
            $foreign += "$($m.Groups[1].Value) = $toolPath"
        }
    }
    if ($missing.Count -eq 0 -and $foreign.Count -eq 0) { return }

    if ($missing.Count -gt 0) {
        Write-Step "Stale toolchain paths in $cache (the toolset they name is gone, e.g. after a Visual Studio update):"
        foreach ($entry in $missing) { Write-Info $entry }
    }
    if ($foreign.Count -gt 0) {
        Write-Step "Non-MSVC compiler in $cache (configured from another shell?):"
        foreach ($entry in $foreign) { Write-Info $entry }
    }
    Write-Info "Removing the build dir to force a clean re-configure with the installed MSVC toolset."
    Remove-Item -Recurse -Force $Dir -ErrorAction SilentlyContinue
}

function Get-MsvcBinDir() {
    <#
    .SYNOPSIS
        The folder of the loaded toolset's cl.exe and link.exe (VCToolsInstallDir, bin\Host<host>\<target>),
        or $null when the developer environment names none that holds both.
    #>
    if (-not $env:VCToolsInstallDir -or -not $env:VSCMD_ARG_HOST_ARCH -or -not $env:VSCMD_ARG_TGT_ARCH) { return $null }
    $bin = (Join-Path $env:VCToolsInstallDir "bin\Host$($env:VSCMD_ARG_HOST_ARCH)\$($env:VSCMD_ARG_TGT_ARCH)").TrimEnd('\')
    if ((Test-Path (Join-Path $bin 'cl.exe')) -and (Test-Path (Join-Path $bin 'link.exe'))) { return $bin }
    return $null
}

function Test-OnPath([string]$Dir) {
    # Whether PATH lists $Dir (case-insensitive, trailing backslash ignored).
    return [bool]($env:PATH -split ';' | Where-Object { $_.TrimEnd('\') -eq $Dir } | Select-Object -First 1)
}

function Repair-MsvcToolOrder([string]$Bin) {
    <#
    .SYNOPSIS
        Put the loaded toolset's folder first on PATH when another cl.exe or link.exe comes before it.

    .DESCRIPTION
        A shell started from a developer environment (Git Bash, MSYS2) may put its own folders in front of PATH,
        and build.ps1 reuses such an environment as it is: Git's and MSYS2's usr\bin hold a coreutils link.exe.
        Only cl and link are checked. CMake and Ninja are left where they are: the DevShell appends Visual
        Studio's, so a standalone CMake earlier on PATH is the one every run uses, and moving it would change
        which cmake owns build\. [MSVC-GUARD-2026-11-19]
    #>
    $moved = $false
    foreach ($tool in 'cl.exe', 'link.exe') {
        $first = Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
        if (-not $first -or (Split-Path $first.Source -Parent).TrimEnd('\') -ne $Bin) {
            $found = if ($first) { $first.Source } else { 'nothing' }
            Write-Info "$tool resolved to $found; putting $Bin first on PATH"
            $moved = $true
        }
    }
    if ($moved) { $env:PATH = "$Bin;$env:PATH" }
}

function Set-MsvcToolPaths([string]$Bin) {
    # The loaded toolset's cl.exe and link.exe, by full path: Invoke-CMakeConfigure hands cl.exe to every configure,
    # and the AOT publish names link.exe.
    $script:msvcCl = Join-Path $Bin 'cl.exe'
    $script:msvcLink = Join-Path $Bin 'link.exe'
}

function Enter-VsDevEnvironment() {
    <#
    .SYNOPSIS
        Load MSVC x64 developer environment into the current PowerShell session.
        Only loads once per session.
    #>
    if ($script:vsDevShellLoaded) { return $true }

    # If this shell already has an x64 MSVC dev environment (e.g. inherited from a
    # parent "Developer PowerShell", or a sibling repo's publish script ran vcvars in
    # this same session), DON'T enter it again. Enter-VsDevShell PREPENDS the VC paths
    # to PATH/LIB/INCLUDE every time, so re-entering stacks them until the linker's
    # command line blows past the 8191-char Windows limit (-> AOT link exits 123).
    # What a later shell put in front of PATH is repaired instead. A PATH that no longer lists the toolset at all
    # (MSYS2's minimal PATH keeps the variables and replaces PATH) is entered afresh: PATH does not stack then, and
    # INCLUDE / LIB grow once, which stays far below the limit.
    if ($env:VSCMD_ARG_TGT_ARCH -eq 'x64') {
        $bin = Get-MsvcBinDir
        if ($bin -and (Test-OnPath $bin)) {
            Repair-MsvcToolOrder $bin
            Set-MsvcToolPaths $bin
            $script:vsDevShellLoaded = $true
            Write-Ok "MSVC x64 environment already loaded (reusing inherited env)"
            return $true
        }
        if ($env:VCToolsInstallDir -and -not (Test-Path -LiteralPath $env:VCToolsInstallDir)) {
            Write-Info "The inherited x64 environment names a toolset that is no longer installed; entering the DevShell"
        }
        else {
            Write-Info "The inherited x64 environment's PATH lists no MSVC toolset folder; entering the DevShell"
        }
    }

    # A prompt left open across a Visual Studio update still names the toolset version the update removed, and
    # VsDevCmd honours an inherited VCToolsVersion: it would refuse to load ("Version ... is not valid"). Without
    # it, VsDevCmd picks the installed toolset. [MSVC-GUARD-2026-11-19]
    if ($env:VCToolsVersion -and -not ($env:VCToolsInstallDir -and (Test-Path -LiteralPath $env:VCToolsInstallDir))) {
        Write-Info "VCToolsVersion=$($env:VCToolsVersion) is not installed; the DevShell picks the installed toolset"
        Remove-Item Env:VCToolsVersion
    }

    $devShellDll = Join-Path $script:vsPath "Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
    if (-not (Test-Path $devShellDll)) {
        Write-Fail "DevShell.dll not found: $devShellDll"
        return $false
    }

    try {
        Import-Module $devShellDll
        Enter-VsDevShell -VsInstallPath $script:vsPath -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64" | Out-Null
        $bin = Get-MsvcBinDir
        if (-not $bin) {
            Write-Fail "The DevShell named no MSVC toolset folder holding cl.exe and link.exe"
            return $false
        }
        Repair-MsvcToolOrder $bin
        Set-MsvcToolPaths $bin
        $script:vsDevShellLoaded = $true
        Write-Ok "MSVC x64 environment loaded"
        return $true
    }
    catch {
        Write-Fail "Failed to load VS DevShell: $_"
        return $false
    }
}

function Invoke-CmdInVsEnv([string]$Commands) {
    <#
    .SYNOPSIS
        Execute commands inside the MSVC x64 developer environment.
        Uses Enter-VsDevShell (in-process) — works from any shell.
        Returns $true on success.
    #>

    if (-not (Enter-VsDevEnvironment)) { return $false }

    # Split commands by newline and execute each
    $lines = $Commands -split "`n" | Where-Object { $_.Trim() }
    foreach ($line in $lines) {
        $line = $line.Trim()
        if (-not $line) { continue }

        Write-Info "  > $line"
        # Temporarily relax error preference to prevent native command stderr
        # (e.g., git warnings) from becoming terminating PowerShell errors.
        $prevEAP = $ErrorActionPreference
        $ErrorActionPreference = "Continue"
        try { Invoke-Expression $line 2>&1 | Write-Host }
        finally { $ErrorActionPreference = $prevEAP }
        if ($LASTEXITCODE -ne 0) { return $false }
    }
    return $true
}

function Invoke-CMakeConfigure([string]$Command) {
    <#
    .SYNOPSIS
        Run one CMake configure with CC and CXX naming the loaded toolset's cl.exe.

    .DESCRIPTION
        A fresh configure takes CC / CXX before any PATH search, so a user's CXX naming another compiler, or
        MSYS2's mingw64\bin with its c++.exe ahead on PATH, would otherwise decide which compiler the tree gets.
        They name cl.exe for this call only and get their old values back after, so the calling session keeps its
        own. Kept caches are Repair-StaleToolchainCache's concern: CMake never re-reads CC / CXX for them.
        [MSVC-GUARD-2026-11-19]
    #>
    if (-not (Enter-VsDevEnvironment)) { return $false }
    $saved = @{}
    foreach ($name in 'CC', 'CXX') {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name)
        if ($saved[$name] -and $saved[$name] -ne $script:msvcCl) {
            Write-Info "$name named $($saved[$name]); this configure uses $script:msvcCl"
        }
        [Environment]::SetEnvironmentVariable($name, $script:msvcCl)
    }
    try { return (Invoke-CmdInVsEnv $Command) }
    finally { foreach ($name in $saved.Keys) { [Environment]::SetEnvironmentVariable($name, $saved[$name]) } }
}

function Invoke-CppSelfTest {
    <#
    .SYNOPSIS
        Build and run one C++ self-test target. Returns $true only when the
        target compiled, produced an .exe, ran, and passed.

    .DESCRIPTION
        A C++ test target that FAILS TO COMPILE used to be reported as a skip
        and left the exit code at 0, so the entire C++ suite could go silent —
        in CI too, because ci.yml / release.yml assert nothing beyond
        build.ps1's exit code. Three different outcomes collapsed into one
        "not available (skip)" line: the target failed to compile, the build
        succeeded but no .exe was found, and the build dir was never
        configured. None of them is a skip; under -Target Test / All the C++
        suite is expected to build and run, so all three are failures now.
        (Audit #5 AD1/AD2 — docs/audit-2026-08-13-early-code-findings.md §3c.)

        This lives in ONE function on purpose. It was two hand-copied blocks,
        which is the exact shape of that audit's root cause #4 — a fix applied
        at only some of its sites. Adding a third test target must not add a
        third copy of this logic.

        PowerShell note: the test's own stdout is piped to Out-Host rather than
        left on the pipeline, or it would be captured into this function's
        return value. $LASTEXITCODE is still set.
    #>
    param(
        [Parameter(Mandatory)][string]$TargetName,
        [Parameter(Mandatory)][string]$BuildDir,
        [Parameter(Mandatory)][string]$Config
    )

    if (-not (Test-Path $BuildDir)) {
        Write-Fail "$TargetName did NOT run - no C++ build dir ($BuildDir); the CMake configure above must have failed"
        return $false
    }

    Write-Step "Building $TargetName (C++ self-test)..."
    if (-not (Invoke-CmdInVsEnv "cmake --build `"$BuildDir`" --config $Config --target $TargetName")) {
        Write-Fail "$TargetName FAILED TO COMPILE - the C++ suite did not run (this is a build failure, not a skip)"
        return $false
    }

    $exe = Get-ChildItem -Path $BuildDir -Filter "$TargetName.exe" -Recurse -ErrorAction SilentlyContinue |
           Select-Object -First 1
    if (-not $exe) {
        Write-Fail "$TargetName.exe not found after a successful build - check the CMake target name / output dir"
        return $false
    }

    Write-Step "Running $TargetName..."
    # Under CI, ask the harness to name each test as it starts. This exists because a
    # CI-only crash (0xC0000409 in dll_helpers_test) produced ZERO output — the exe
    # passed locally, and the log had nothing to locate it with. Local runs stay quiet.
    if ($env:CI) { $env:DLL_TEST_TRACE = "1" }
    & $exe.FullName | Out-Host
    if ($env:CI) { Remove-Item Env:\DLL_TEST_TRACE -ErrorAction SilentlyContinue }
    if ($LASTEXITCODE -ne 0) {
        Write-Fail "$TargetName failed ($LASTEXITCODE assertion(s))"
        return $false
    }

    Write-Ok "$TargetName passed"
    return $true
}

# SHA-256 without Get-FileHash. NOT a style preference — Get-FileHash is the ONE
# fragile command this whole script uses, and it broke a Publish run on 2026-08-24
# with "無法辨識 'Get-FileHash' 詞彙" (CommandNotFoundException), four times in a row,
# right after the AOT publish wrote a 54 MB native binary.
#
# MEASURED, not guessed. Of the 26 commands build.ps1 calls, under **Windows
# PowerShell 5.1** — which is what build.cmd launches — exactly one is not a
# compiled cmdlet:
#
#     Name          Type      Source
#     Get-FileHash  Function  Microsoft.PowerShell.Utility
#
# It is a PowerShell FUNCTION living in Microsoft.PowerShell.Utility.psm1, so
# resolving it forces PowerShell to auto-load that module FROM DISK at the moment
# of first call. Every other command here (Write-Host, Get-ChildItem, Copy-Item, …)
# is a binary cmdlet present in the initial session state and never touches the
# module file. So anything that blocks that one on-disk load — an AV real-time
# scan (this machine runs Bitdefender), AMSI, a transient lock, module-path
# shadowing — produces a CommandNotFoundException for `Get-FileHash` **and for
# nothing else in the script**. That is exactly the observed failure.
#
# ⚠ The classification is VERSION-DEPENDENT and that nearly hid it: under
# PowerShell 7 `Get-FileHash` is a compiled Cmdlet and the fragility does not
# exist. Probing from `pwsh` reports "0 functions" and looks like an all-clear.
# build.cmd invokes `powershell`, not `pwsh`.
#
# System.Security.Cryptography is in the always-loaded CLR, so this has no module
# dependency at all. Output is byte-for-byte the same shape as Get-FileHash's
# .Hash — UPPERCASE hex, no separators — which the callers rely on for both the
# -ne comparison and Substring(0,12).
function Get-Sha256Hex([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $fs = [System.IO.File]::Open($Path, [System.IO.FileMode]::Open,
                                     [System.IO.FileAccess]::Read,
                                     [System.IO.FileShare]::ReadWrite)
        try { return ([System.BitConverter]::ToString($sha.ComputeHash($fs)) -replace '-', '') }
        finally { $fs.Dispose() }
    }
    finally { $sha.Dispose() }
}

# The command that runs one of the repo's Python tools, as an array: the executable, then its leading arguments.
# uv when the machine has it, because the project's Python is uv's and a machine can hold no other
# (docs/toolchain.md section 3). --project: this repository's .python-version and .venv, whatever folder the build
# is started from and whatever environment the shell has activated -- with --no-project a dead activated one stops uv.
# --no-sync: the tools this script runs import the standard library only, so a build never waits for a package sync.
# A CI runner has no uv and an interpreter on PATH instead. Empty = neither.
function Get-RepoPython() {
    if (Get-Command uv -ErrorAction SilentlyContinue) { return ,@('uv', 'run', '--project', $ROOT_DIR, '--no-sync', 'python') }
    $exe = @('py','python','python3') | Where-Object { Get-Command $_ -ErrorAction SilentlyContinue } | Select-Object -First 1
    if ($exe) { return ,@($exe) }
    return ,@()
}

function Get-FileSize([string]$Path) {
    if (Test-Path $Path) {
        $size = (Get-Item $Path).Length
        if ($size -gt 1MB) { return "{0:N1} MB" -f ($size / 1MB) }
        if ($size -gt 1KB) { return "{0:N1} KB" -f ($size / 1KB) }
        return "$size B"
    }
    return "N/A"
}

# ============================================================
# Preamble
# ============================================================

Write-Banner "UE5CEDumper Build  |  Mode: $Mode  |  Target: $Target"

# ============================================================
# Identity guard — runs FIRST, before the DevShell and before anything compiles.
#
# ⭐ WHY AT BUILD TIME. A commit always precedes a push, so the tree is already staged by the time
# anyone builds — and the build is the last moment a leaked account or machine name is still cheap
# to remove. Once pushed it is public; with forks in existence it is unrecallable. Measured
# 2026-09-06: the machine name sat in 13 tracked files, six of them in docs/archive/, and TWO RIGS
# HARD-CODED IT — which also silently broke them on the second PC.
#
# The check derives the names from %USERNAME% / %COMPUTERNAME% at run time and stores nothing, so
# this repo never contains the strings it is protecting. It redacts them in its own output too,
# because build logs get pasted into issues.
#
# ~4 s over ~1,100 tracked files. Skipped only by -NoIdentityCheck, which exists for the case where
# the checker itself is what you are debugging.
if (-not $NoIdentityCheck) {
    Write-Step "Identity guard (account / machine name in tracked files)"
    $py = Get-RepoPython
    if ($py.Count -eq 0) {
        Write-Fail "neither uv nor a Python interpreter is on PATH — cannot run the identity guard"
        throw "Identity guard could not run (no uv, no Python). Re-run with -NoIdentityCheck to skip deliberately."
    }
    $pyArgs = @($py | Select-Object -Skip 1) + @(Join-Path $ROOT_DIR "tools/check_no_local_paths.py")
    & $py[0] @pyArgs
    $identityExit = $LASTEXITCODE
    # 1 is the checker's EXIT_FINDING and the only code that means a name leaked. Any other non-zero
    # code is a tree that was never checked: its EXIT_CANNOT_RUN, or a launcher that never started it.
    if ($identityExit -eq 1) {
        Write-Fail "a tracked file carries a machine-local path or this machine's account/computer name"
        throw "Identity guard FAILED. The names are REDACTED above on purpose. Fix the files it lists, or re-run with -NoIdentityCheck if you are deliberately committing a placeholder."
    }
    if ($identityExit -ne 0) {
        Write-Fail "the identity guard could not check the tree (exit $identityExit) — nothing was found and nothing was checked; the reason is printed above"
        throw "Identity guard could not run (exit $identityExit). Fix the cause it printed, or re-run with -NoIdentityCheck to skip deliberately."
    }
    Write-Ok "no machine-local paths or identifiers in tracked files"
}


Write-Info "Root:   $ROOT_DIR"
Write-Info "C++:    $CppConfig"
Write-Info "C#:     $CSharpConfig"
Write-Info "Clean:  $Clean"

# Locate vswhere.exe — search multiple known locations
$vswhere = $null
$vswhereCandidates = [System.Collections.Generic.List[string]]::new()

# 1. Already in PATH?
$inPath = Get-Command vswhere -ErrorAction SilentlyContinue
if ($inPath) { $vswhereCandidates.Add($inPath.Source) }

# 2. Standard VS Installer location (x86 Program Files)
$pf86 = ${env:ProgramFiles(x86)}
if ($pf86) { $vswhereCandidates.Add((Join-Path $pf86 "Microsoft Visual Studio\Installer\vswhere.exe")) }

# 3. Program Files (non-x86)
if ($env:ProgramFiles) { $vswhereCandidates.Add((Join-Path $env:ProgramFiles "Microsoft Visual Studio\Installer\vswhere.exe")) }

# 4. Chocolatey
if ($env:ChocolateyInstall) { $vswhereCandidates.Add((Join-Path $env:ChocolateyInstall "bin\vswhere.exe")) }

# 5. User-level
if ($env:LOCALAPPDATA) { $vswhereCandidates.Add((Join-Path $env:LOCALAPPDATA "Microsoft\VisualStudio\Installer\vswhere.exe")) }

foreach ($candidate in $vswhereCandidates) {
    if ($candidate -and (Test-Path $candidate -ErrorAction SilentlyContinue)) {
        $vswhere = $candidate
        break
    }
}

if (-not $vswhere) {
    Write-Fail "vswhere.exe not found. Searched:"
    foreach ($c in $vswhereCandidates) {
        if ($c) { Write-Info "  - $c" }
    }
    Write-Info ""
    Write-Info "Install Visual Studio or run: winget install Microsoft.VisualStudio.Locator"
    exit 1
}

Write-Info "vswhere: $vswhere"

# Find Visual Studio installation path.
#
# ASK FOR WHAT WE ACTUALLY NEED FIRST. This used to run `-latest` with no filters and
# only fall back to `-requires VC.Tools` when that returned NOTHING -- which it never
# does once ANY Visual Studio is installed, so the fallback was unreachable in exactly
# the case it existed for (a VS that is newest but has no C++ toolset).
#
# `-products *` and `-prerelease` matter for a second reason: vswhere's DEFAULT product
# filter is Community/Professional/Enterprise, so a VS BUILD TOOLS or Insiders install
# was INVISIBLE here -- a complete toolchain that died below claiming the C++ workload
# was missing. BuildTools does ship Common7\Tools\Microsoft.VisualStudio.DevShell.dll,
# so the product filter was the only blocker.
#
# ⚠ These flags must stay IDENTICAL to tools/verify/build_dll.py's, because both drive
# the same build\ directory. Two vswhere calls that disagree pick two toolsets, and
# 14.51 objects linked against 14.44 libs fail with unresolved STL symbols that read as
# "the STL is broken" (working-lessons.md §3.8).
$vsWhereFilter = @('-latest', '-products', '*', '-prerelease')
$vsPath = & $vswhere @vsWhereFilter -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vsPath) {
    # Distinguish "no VS at all" from "VS present, C++ toolset absent" -- the second is
    # a one-click fix in the installer and used to be reported as the first.
    $anyVs = & $vswhere @vsWhereFilter -property installationPath
    if ($anyVs) {
        Write-Fail "Visual Studio found at '$($anyVs -split "`n" | Select-Object -First 1)' but it has NO C++ toolset."
        Write-Info "  Add it:  Microsoft.VisualStudio.Component.VC.Tools.x86.x64"
        Write-Info "  The repo's component list is in .vsconfig - see docs/toolchain.md"
    } else {
        Write-Fail "No Visual Studio installation found (need the Desktop C++ workload)"
        Write-Info "  See docs/toolchain.md, or run: bootstrap.cmd --tiers build"
    }
    exit 1
}
Write-Info "VS:     $vsPath"

# Verify dotnet SDK is available (cmake/ninja are bundled with VS, accessed via vcvars)
if (-not (Get-Command dotnet -ErrorAction SilentlyContinue)) {
    Write-Fail "dotnet SDK not found in PATH"
    exit 1
}
Write-Info "dotnet: $(dotnet --version)"

# ============================================================
# A private %TEMP% for the dotnet processes this script starts
# ============================================================
# [TEST-TEMP-HYGIENE-2026-11-11] Every dotnet build / test / publish leaves an empty random-named folder, a
# Microsoft.NET.Workload_*.log and a second folder in %TEMP%, and nothing in the SDK removes them (read in dotnet/sdk
# v10.0.403; docs/working-lessons.md 3.xe). The dotnet processes this script starts get TMP and TEMP in a folder of
# this run's, deleted at the end, so a build leaves none of that in %TEMP%. The folder sits where the test runs keep
# theirs (%TEMP%\UE5CEDumper.Tests) and holds an owner file open for the life of this script, as a test run's folder
# does: their sweep never takes it while the build runs, and removes it if the build dies part-way. Only dotnet's
# environment changes, and only for its call: the C++ steps and the calling shell keep their own TEMP.
$script:dotnetTemp = $null
$script:dotnetTempOwner = $null
# AsanConfigure starts no dotnet process and exits before the cleanup at the end of this script, so it takes no folder.
if ($Target -ne "AsanConfigure") {
    try {
        $dotnetTempRoot = Join-Path ([System.IO.Path]::GetTempPath()) "UE5CEDumper.Tests"
        $script:dotnetTemp = Join-Path $dotnetTempRoot ("b" + $PID)
        [System.IO.Directory]::CreateDirectory($script:dotnetTemp) | Out-Null
        $script:dotnetTempOwner = [System.IO.File]::Open((Join-Path $script:dotnetTemp ".owner"),
            [System.IO.FileMode]::OpenOrCreate, [System.IO.FileAccess]::ReadWrite, [System.IO.FileShare]::None)
    }
    catch {
        Write-Info "no private TEMP for dotnet ($($_.Exception.Message)) - dotnet uses %TEMP% as before"
        $script:dotnetTemp = $null
    }
}

function Use-DotnetTemp([scriptblock]$Body) {
    # Runs $Body (a dotnet call) with TMP / TEMP pointed at this run's private folder; $LASTEXITCODE stays dotnet's.
    # [BUILD-SERVERS-2026-12-11] With that TEMP, the call starts no process that outlives it: the compiler server
    # (VBCSCompiler) and reused MSBuild nodes would keep it as their TEMP after this script deletes the folder, hold
    # their analyzer shadow copies open in it so the delete fails, and serve the next build -- this script's or another
    # session's -- from a folder being deleted. MSBuild reads an environment variable as a property, so
    # UseSharedCompilation=false compiles inside the build's own process; MSBUILDDISABLENODEREUSE ends its nodes with it.
    $saved = @{}
    foreach ($name in 'TMP', 'TEMP', 'UseSharedCompilation', 'MSBUILDDISABLENODEREUSE') {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
    }
    if ($script:dotnetTemp) {
        $env:TMP = $script:dotnetTemp
        $env:TEMP = $script:dotnetTemp
        $env:UseSharedCompilation = 'false'
        $env:MSBUILDDISABLENODEREUSE = '1'
    }
    try { & $Body }
    finally {
        foreach ($name in $saved.Keys) { [Environment]::SetEnvironmentVariable($name, $saved[$name], 'Process') }
    }
}

# ============================================================
# Clean
# ============================================================

# AsanConfigure cleans only its own tree (below); build\ and dist\ are the shipping ones.
if ($Clean -and $Target -ne "AsanConfigure") {
    Write-Step "Cleaning build artifacts..."

    if (Test-Path $BUILD_DIR)  { Remove-Item $BUILD_DIR -Recurse -Force }
    if (Test-Path $DIST_DIR)   { Remove-Item $DIST_DIR  -Recurse -Force }

    # Clean dotnet outputs
    if ($Target -in "All", "UI", "Test") {
        Use-DotnetTemp { & dotnet clean $UI_PROJ -c $CSharpConfig --nologo -v q 2>$null }
        if (Test-Path $TEST_PROJ) {
            Use-DotnetTemp { & dotnet clean $TEST_PROJ -c $CSharpConfig --nologo -v q 2>$null }
        }
        if (Test-Path $HEADLESS_TEST_PROJ) {
            Use-DotnetTemp { & dotnet clean $HEADLESS_TEST_PROJ -c $CSharpConfig --nologo -v q 2>$null }
        }
    }

    Write-Ok "Clean complete"
}

# Create output directories
New-Item -ItemType Directory -Path $DIST_DIR  -Force | Out-Null
New-Item -ItemType Directory -Path $BUILD_DIR -Force | Out-Null

# Remove legacy per-proxy build directories from the old (pre-unified) layout.
# The proxy DLLs now build inside $BUILD_DIR alongside the main DLL, so these are
# dead weight — drop them once if a previous checkout left them behind.
foreach ($legacy in @("build_proxy", "build_proxy_dinput8", "build_proxy_dxgi")) {
    $legacyPath = Join-Path $ROOT_DIR $legacy
    if (Test-Path $legacyPath) {
        Remove-Item $legacyPath -Recurse -Force -ErrorAction SilentlyContinue
    }
}

# ============================================================
# Increment build number (once per build invocation)
# CMake and MSBuild both READ this file; only build.ps1 increments.
# ============================================================
$buildNumFile = Join-Path $ROOT_DIR "build_number.txt"
if (Test-Path $buildNumFile) {
    $buildNum = [int](Get-Content $buildNumFile -Raw).Trim()
}
else {
    $buildNum = 0
}
if (-not $NoBumpBuildNumber) {
    $buildNum++
    # Write with LF line ending to match CMake's original format (avoids git CRLF warning)
    [System.IO.File]::WriteAllText($buildNumFile, "$buildNum`n")
    Write-Info "Build#: $buildNum"
}
else {
    Write-Info "Build#: $buildNum (no bump)"
}

# ============================================================
# AddressSanitizer tree -- configure only. [CPP-HARDENING-2026-11-14]
# build_asan\ holds the C++ self-tests built with /fsanitize=address, never a DLL. It is configured HERE because this
# script is the one that configures trees (the localized /showIncludes prefix: Repair-NinjaHeaderDeps), and it sits
# beside build\, not under it: Invoke-CppSelfTest finds test exes by a recursive search of build\. The build number
# has already bumped above, as on every invocation.
# ============================================================
if ($Target -eq "AsanConfigure") {
    Write-Banner "AddressSanitizer tree (configure only)"
    $asanDir = Join-Path $ROOT_DIR "build_asan"
    if ($Clean -and (Test-Path $asanDir)) { Remove-Item $asanDir -Recurse -Force }
    Repair-StaleToolchainCache $asanDir
    Repair-NinjaHeaderDeps $asanDir
    $asanOk = Invoke-CMakeConfigure "cmake -S `"$ROOT_DIR`" -B `"$asanDir`" -G Ninja -DCMAKE_BUILD_TYPE=Release -DUE5DUMPER_ASAN=ON"
    if (-not $asanOk) {
        Write-Fail "CMake configure of build_asan failed"
        exit 1
    }
    Write-Ok "build_asan configured. Build and run all five self-tests: uv run python tools/verify/build_dll.py --asan --run"
    exit 0
}

$exitCode = 0

# ============================================================
# Build C++ DLLs (main + proxies) — single unified build dir
#
# All four DLLs share ONE CMake configure + ONE Ninja build so that:
#   - Zydis / minhook compile ONCE (not once per DLL)
#   - the proxy-agnostic sources compile ONCE (UE5DumperCommon object library)
#   - Ninja does true incremental rebuilds between runs (a source edit recompiles
#     only that TU, then relinks the affected DLLs)
#
# A full wipe of $BUILD_DIR happens ONLY with -Clean (done in the Clean phase
# above; CI always passes -Clean). Without -Clean we KEEP the build dir and let
# Ninja rebuild just what changed. We STILL re-run `cmake` configure on every
# build so BuildInfo.h (build number / git hash / timestamp) is regenerated —
# that keeps the embedded version fresh without forcing a full recompile (only
# the few TUs that include BuildInfo.h rebuild).
# ============================================================

# Map the requested -Target to the concrete Ninja targets to build. The configure
# always enables every proxy target, so any subset can be built without a
# reconfigure; we only compile the targets requested here.
# -Target DLL builds the main DLL AND every proxy DLL — the proxies are the
# actually-injected artifacts, so "the DLL" means all of them. The per-proxy
# targets remain for building a single proxy in isolation.
$cppTargets = @()
if ($Target -in "All", "DLL")               { $cppTargets += "UE5Dumper" }
if ($Target -in "All", "DLL", "ProxyDLL")     { $cppTargets += "UE5Dumper_Proxy" }
if ($Target -in "All", "DLL", "ProxyDinput8") { $cppTargets += "UE5Dumper_ProxyDinput8" }
if ($Target -in "All", "DLL", "ProxyDxgi")    { $cppTargets += "UE5Dumper_ProxyDxgi" }
if ($Target -in "All", "DLL", "ProxyWinmm")   { $cppTargets += "UE5Dumper_ProxyWinmm" }

if ($cppTargets.Count -gt 0) {
    Write-Banner "C++ DLLs  |  $CppConfig"

    # Submodules, checked HERE because this is where they are consumed.
    #
    # `git worktree add` does NOT populate submodules, and the task/chip runner creates
    # its worktrees with recursive submodule init DISABLED (turning it on makes the chip
    # fail to start). So a worktree-isolated task gets vendor/minhook and vendor/zydis as
    # EMPTY directories, and CMake then fails deep inside add_subdirectory with a message
    # that reads like a broken toolchain rather than "you have no submodules".
    #
    # Self-heal instead of documenting it: a note only works if every future task
    # remembers, and this repo already learned that a rule without a check is a rule that
    # breaks (tools/check_derived_counts.py exists for the same reason). C#-only work is
    # unaffected, which is precisely why this stayed invisible until a C++ task landed in
    # a worktree.
    foreach ($sm in @("vendor/minhook", "vendor/zydis")) {
        $smPath = Join-Path $ROOT_DIR $sm
        if (-not (Test-Path $smPath) -or -not (Get-ChildItem -Force $smPath -ErrorAction SilentlyContinue)) {
            Write-Step "Submodule '$sm' is empty (worktree?) — running git submodule update --init --recursive..."
            & git -C $ROOT_DIR submodule update --init --recursive
            if ($LASTEXITCODE -ne 0) {
                Write-Fail "git submodule update failed. Run it by hand in $ROOT_DIR, then rebuild."
                exit 1
            }
            break   # one call restores every submodule; no need to test the rest
        }
    }

    # NOTE: no clean here. -Clean already removed $BUILD_DIR in the Clean phase;
    # otherwise we keep it for an incremental Ninja build (the whole point).
    # A tree configured under a different console code page has dead header-dep
    # tracking, and one configured against a since-removed toolset cannot build at all;
    # drop either first so the configure below is fresh. No-op when healthy.
    Repair-StaleToolchainCache
    Repair-NinjaHeaderDeps

    Write-Step "Configuring CMake (Ninja + MSVC, all DLL targets)..."
    $configOk = Invoke-CMakeConfigure "cmake -S `"$ROOT_DIR`" -B `"$BUILD_DIR`" -G Ninja -DCMAKE_BUILD_TYPE=$CppConfig -DBUILD_PROXY_DLL=ON -DBUILD_PROXY_DINPUT8=ON -DBUILD_PROXY_DXGI=ON -DBUILD_PROXY_WINMM=ON"

    if (-not $configOk) {
        Write-Fail "CMake configure failed"
        $exitCode = 1
    }
    else {
        Write-Ok "CMake configured"

        $targetArgs = "--target " + ($cppTargets -join " ")
        Write-Step "Building $($cppTargets -join ', ') ($CppConfig)..."
        $buildOk = Invoke-CmdInVsEnv "cmake --build `"$BUILD_DIR`" --config $CppConfig $targetArgs"

        if (-not $buildOk) {
            Write-Fail "DLL build failed"
            $exitCode = 1
        }
        else {
            # ---- Copy the main DLL to dist\ ----
            if ($Target -in "All", "DLL") {
                $dllFile = Get-ChildItem -Path $BUILD_DIR -Filter "UE5Dumper.dll" -Recurse |
                           Select-Object -First 1
                if ($dllFile) {
                    Copy-Item $dllFile.FullName -Destination $DIST_DIR -Force

                    # Copy PDB for Debug only — Release/Publish dists ship without
                    # symbols (a final sweep also strips any stale *.pdb).
                    if ($Mode -eq "Debug") {
                        $pdbFile = Get-ChildItem -Path $BUILD_DIR -Filter "UE5Dumper.pdb" -Recurse |
                                   Select-Object -First 1
                        if ($pdbFile) { Copy-Item $pdbFile.FullName -Destination $DIST_DIR -Force }
                    }

                    $dllSize = Get-FileSize (Join-Path $DIST_DIR "UE5Dumper.dll")
                    Write-Ok "UE5Dumper.dll ($dllSize)"

                    # Verify exports with dumpbin (best-effort)
                    Write-Step "Verifying DLL exports..."
                    Invoke-CmdInVsEnv "dumpbin /exports `"$($dllFile.FullName)`" | findstr /C:`"UE5_`"" | Out-Null
                }
                else {
                    Write-Fail "UE5Dumper.dll not found in build output"
                    $exitCode = 1
                }
            }

            # ---- Copy proxy DLLs to dist\proxy\ ----
            # Each proxy goes in a subdirectory to prevent UE5DumpUI.exe from
            # accidentally loading it (Windows DLL search order).
            $proxyOutputs = @(
                @{ When = "ProxyDLL";     File = "version.dll"; Pdb = "version.pdb" },
                @{ When = "ProxyDinput8"; File = "dinput8.dll"; Pdb = "dinput8.pdb" },
                @{ When = "ProxyDxgi";    File = "dxgi.dll";    Pdb = "dxgi.pdb"    },
                @{ When = "ProxyWinmm";   File = "winmm.dll";   Pdb = "winmm.pdb"   }
            )
            $proxyOutDir = Join-Path $DIST_DIR "proxy"
            foreach ($p in $proxyOutputs) {
                # -Target DLL copies ALL proxies; a per-proxy target copies only its own.
                if ($Target -notin "All", "DLL", $p.When) { continue }

                # By name from the proxy folder CMake builds them into, never a recursive search: a proxy left
                # in dll\ by a tree configured before that folder existed would be found first and shipped stale.
                # Such a leftover is deleted -- beside the test executables it is loaded into every test that
                # imports version.dll.
                $staleProxy = Join-Path $BUILD_DIR "dll\$($p.File)"
                if (Test-Path $staleProxy) {
                    Remove-Item $staleProxy -Force
                    Write-Info "removed a proxy left in build\dll\ by an older tree: $($p.File)"
                }
                $proxyDll = Get-Item -Path (Join-Path $BUILD_DIR "dll\proxy\$($p.File)") -ErrorAction SilentlyContinue
                if ($proxyDll) {
                    if (-not (Test-Path $proxyOutDir)) { New-Item -Path $proxyOutDir -ItemType Directory | Out-Null }
                    Copy-Item $proxyDll.FullName -Destination $proxyOutDir -Force

                    if ($Mode -eq "Debug") {
                        $pdbFile = Get-Item -Path (Join-Path $BUILD_DIR "dll\proxy\$($p.Pdb)") -ErrorAction SilentlyContinue
                        if ($pdbFile) { Copy-Item $pdbFile.FullName -Destination $proxyOutDir -Force }
                    }

                    $dllSize = Get-FileSize (Join-Path $proxyOutDir $p.File)
                    Write-Ok "$($p.File) ($dllSize) -> dist\proxy\"
                }
                else {
                    Write-Fail "$($p.File) not found in build output"
                    $exitCode = 1
                }
            }
        }
    }
}

# ============================================================
# Build C# Avalonia UI
# ============================================================

if ($Target -in "All", "UI", "Test") {
    Write-Banner "C# Avalonia UI  |  $CSharpConfig ($Mode)"

    # Native AOT links with MSVC's link.exe, so a publish loads the developer
    # environment even when no C++ target ran; without it ILCompiler fails with
    # "exited with code 9009", which reads like a broken toolchain. Entering is
    # idempotent (Enter-VsDevEnvironment returns at once when loaded, and reuses an
    # inherited x64 environment), so it does not depend on which other targets ran.
    if ($Mode -eq "Publish") {
        if (-not (Enter-VsDevEnvironment)) {
            Write-Fail "Native AOT needs the MSVC linker; VS DevShell could not be loaded"
            $exitCode = 1
        }
    }

    # Always do a clean build — remove bin/obj to force full recompile
    $uiProjDir = Split-Path $UI_PROJ -Parent
    foreach ($subdir in @("bin", "obj")) {
        $p = Join-Path $uiProjDir $subdir
        if (Test-Path $p) {
            Write-Step "Removing $subdir for clean build..."
            Remove-Item $p -Recurse -Force
        }
    }

    # Restore packages
    if (-not $SkipRestore) {
        Write-Step "Restoring NuGet packages..."
        Use-DotnetTemp { & dotnet restore $UI_PROJ --nologo -v q }
        if ($LASTEXITCODE -ne 0) {
            Write-Fail "Package restore failed"
            $exitCode = 1
        }
        else {
            Write-Ok "Packages restored"
        }
    }

    # Guard: the native-renderer packages must stay on the versions Avalonia was
    # BUILT against. NuGet structurally cannot enforce this — Avalonia declares an
    # open-ended minimum ("SkiaSharp >= 3.119.4"), so a jump to a different MAJOR
    # *satisfies* the constraint and raises no NU1608/NU1605 for
    # TreatWarningsAsErrors to catch. Three routine "Update all packages" passes
    # duly walked SkiaSharp to 4.151.1 and HarfBuzzSharp to 14.2.1.2, and the UI
    # died with STATUS_HEAP_CORRUPTION inside libSkiaSharp (build 3122; see
    # docs/dev-log.md and docs/todo.md "SkiaSharp/HarfBuzzSharp ABI alignment").
    #
    # A comment saying "do not bump these" had already failed three times, which is
    # why this is a build step. Same reasoning as the Microsoft.Testing.* guard below.
    #
    # It compares what Avalonia ASKS FOR against what actually RESOLVED, read out of
    # the restore graph — deliberately NOT against a hardcoded constant, so upgrading
    # Avalonia itself moves the target automatically instead of tripping a stale check.
    if ($exitCode -eq 0) {
        $assetsPath = Join-Path (Split-Path $UI_PROJ -Parent) "obj\project.assets.json"
        if (Test-Path $assetsPath) {
            try {
                $assets = Get-Content $assetsPath -Raw | ConvertFrom-Json
                # One target framework in this project; take the first.
                # NOTE: PSObject.Properties is a PSMemberInfoCollection and indexes by
                # NAME, not position — `.Properties[0]` returns $null, and `foreach`
                # over $null iterates zero times, so the whole guard silently PASSED.
                # That is exactly how it was written first, and the negative control
                # is the only reason it was caught. Hence the $checked assertion below.
                $graph = ($assets.targets.PSObject.Properties | Select-Object -First 1).Value
                # Consumer package -> the dependency whose version it dictates.
                $watch = @{ 'Avalonia.Skia' = 'SkiaSharp'; 'Avalonia.HarfBuzz' = 'HarfBuzzSharp' }
                $drift = @()
                $checked = 0
                foreach ($entry in $graph.PSObject.Properties) {
                    $name = $entry.Name.Split('/')[0]
                    if (-not $watch.ContainsKey($name)) { continue }
                    $dep = $watch[$name]
                    $wantedProp = $entry.Value.dependencies.PSObject.Properties[$dep]
                    if (-not $wantedProp) { continue }
                    $wanted = $wantedProp.Value
                    # What actually resolved for that dependency.
                    $resolved = ($graph.PSObject.Properties |
                        Where-Object { $_.Name.Split('/')[0] -eq $dep } |
                        ForEach-Object { $_.Name.Split('/')[1] } | Select-Object -First 1)
                    $checked++
                    if ($resolved -and $wanted -and $resolved -ne $wanted) {
                        $drift += [pscustomobject]@{
                            Consumer = $entry.Name; Dep = $dep; Wanted = $wanted; Resolved = $resolved
                        }
                    }
                }
                if ($drift.Count -gt 0) {
                    Write-Fail "Native renderer package drift — this is what crashed the UI at build 3122:"
                    $drift | ForEach-Object {
                        Write-Host ("      {0} was built against {1} {2}, but {3} resolved" `
                            -f $_.Consumer, $_.Dep, $_.Wanted, $_.Resolved) -ForegroundColor Red
                    }
                    Write-Host "      => Set <SkiaSharpVersion> / <HarfBuzzSharpVersion> in" -ForegroundColor Yellow
                    Write-Host "         ui/UE5DumpUI/UE5DumpUI.csproj to the 'built against' version." -ForegroundColor Yellow
                    Write-Host "         NuGet cannot warn about this: Avalonia's constraint is an" -ForegroundColor Yellow
                    Write-Host "         open-ended minimum, so a different MAJOR satisfies it." -ForegroundColor Yellow
                    $exitCode = 1
                }
                elseif ($checked -lt $watch.Count) {
                    # A check that examined nothing must FAIL, not pass. The first
                    # version of this guard compared zero pairs and cheerfully
                    # reported success; only reverting the fix and watching it stay
                    # green exposed it. If Avalonia is ever split or renamed, this
                    # says so instead of quietly protecting nothing.
                    Write-Fail ("Renderer drift guard checked only $checked of $($watch.Count) " +
                                "package pairs — it is not actually guarding anything.")
                    Write-Host "      => The consumer package names in `$watch no longer match the" -ForegroundColor Yellow
                    Write-Host "         restore graph (Avalonia.Skia / Avalonia.HarfBuzz). Fix them." -ForegroundColor Yellow
                    $exitCode = 1
                }
                else {
                    Write-Ok "Native renderer packages match what Avalonia was built against ($checked pairs)"
                }
            }
            catch {
                # A parse failure must not silently pass the guard — an unchecked
                # invariant that reports success is worse than no invariant.
                Write-Fail "Could not read $assetsPath to check renderer package drift: $_"
                $exitCode = 1
            }
        }
    }

    if ($exitCode -eq 0) {
        $publishDir = Join-Path $DIST_DIR "publish"

        if ($Mode -eq "Publish") {
            # ===== Publish mode: Native AOT =====
            # Produces a lean native EXE + a few native DLLs (SkiaSharp, HarfBuzz, ANGLE).
            # No .NET runtime bundled — much smaller than self-contained single-file.
            Write-Step "Publishing UE5DumpUI (Native AOT, Release)..."

            # IlcUseEnvironmentalTools: ILCompiler takes LIB from the environment
            # Enter-VsDevEnvironment loaded instead of running its own findvcvarsall.bat
            # discovery, which captures cmd.exe output to locate link.exe: in a stacked
            # environment cmd.exe prints "The input line is too long." and that text
            # leaks into the linker path (link.exe exits 123). In this mode ILCompiler
            # runs a bare `link`, which a coreutils link.exe ahead on PATH (Git's or
            # MSYS2's usr\bin) would answer, so CppLinker names MSVC's by full path.
            # [MSVC-GUARD-2026-11-19]
            Use-DotnetTemp {
                & dotnet publish $UI_PROJ `
                    -c Release `
                    -r win-x64 `
                    -p:PublishAot=true `
                    -p:IlcUseEnvironmentalTools=true `
                    "-p:CppLinker=$script:msvcLink" `
                    -o $publishDir `
                    --nologo
            }

            if ($LASTEXITCODE -ne 0) {
                Write-Fail "UI AOT publish failed"
                $exitCode = 1
            }
            else {
                $exeFile = Get-ChildItem -Path $publishDir -Filter "UE5DumpUI.exe" -ErrorAction SilentlyContinue |
                           Select-Object -First 1

                if ($exeFile) {
                    # Copy EXE + native DLLs only — Publish dists ship without
                    # *.pdb symbols (keeps the distribution lean).
                    #
                    # ⚠ VERIFY THE COPY. Copy-Item is NON-TERMINATING, so a locked
                    # destination used to leave $exitCode at 0 while dist/ kept the
                    # PREVIOUS binary — and the success line below then printed the
                    # STALE file's size, which is identical to a good one (54.7 MB
                    # either way). Measured 2026-08-22: a still-running UE5DumpUI.exe
                    # held av_libglesv2.dll, the run "succeeded", and dist/ held
                    # sha 1b316b6a while the freshly published exe was 18e4112d.
                    # The hand-over rule at the top of CLAUDE.md rests entirely on
                    # this copy, so it is checked by CONTENT, not by exit code.
                    $copyErrs = New-Object System.Collections.Generic.List[string]
                    foreach ($f in (Get-ChildItem -Path $publishDir -File |
                                    Where-Object { $_.Extension -in ".exe", ".dll" })) {
                        try   { Copy-Item $f.FullName -Destination $DIST_DIR -Force -ErrorAction Stop }
                        catch { $copyErrs.Add("$($f.Name): $($_.Exception.Message)") }
                    }

                    $srcExe  = Join-Path $publishDir "UE5DumpUI.exe"
                    $dstExe  = Join-Path $DIST_DIR   "UE5DumpUI.exe"
                    # Get-Sha256Hex, not Get-FileHash — see its definition for why that one
                    # command is the only load-bearing fragility in this script.
                    $srcHash = Get-Sha256Hex $srcExe
                    $dstHash = if (Test-Path $dstExe) { Get-Sha256Hex $dstExe }
                               else { "<missing>" }

                    # NB: $dstHash can be the literal "<missing>" (9 chars), so it is
                    # NOT safe to Substring(0,12) -- that would throw inside the very
                    # branch whose job is to report the problem.
                    function Short-Hash([string]$h) {
                        if ($h.Length -ge 12) { $h.Substring(0,12) } else { $h }
                    }

                    if ($copyErrs.Count -gt 0) {
                        foreach ($e in $copyErrs) { Write-Fail "  copy failed — $e" }
                    }

                    if ($srcHash -ne $dstHash) {
                        Write-Fail ("dist\UE5DumpUI.exe is NOT the build that was just " +
                                    "published (dist $(Short-Hash $dstHash) vs published " +
                                    "$(Short-Hash $srcHash)). Something holds the file open " +
                                    "— usually a running UE5DumpUI.exe or an injected game holding " +
                                    "UE5Dumper.dll. The published output has been LEFT IN PLACE at " +
                                    "$publishDir; close the holder and re-run, or copy it by hand.")
                        $exitCode = 1
                    }
                    else {
                        # Only discard the published output once dist/ provably matches it.
                        Remove-Item $publishDir -Recurse -Force -ErrorAction SilentlyContinue
                        $exeSize = Get-FileSize $dstExe
                        Write-Ok "UE5DumpUI.exe ($exeSize, sha $(Short-Hash $srcHash))"
                    }
                }
                else {
                    Write-Fail "No build output found"
                    $exitCode = 1
                }
            }
        }
        else {
            # ===== Debug / Release mode: self-contained single-file =====
            # Bundles .NET runtime + all managed/native DLLs into one EXE (~96 MB).
            # Convenient for dev iteration — no AOT compile step.
            $publishConfig = if ($Mode -eq "Debug") { "Debug" } else { "Release" }
            Write-Step "Publishing UE5DumpUI ($publishConfig, self-contained single-file)..."

            Use-DotnetTemp {
                & dotnet publish $UI_PROJ `
                    -c $publishConfig `
                    -r win-x64 `
                    --self-contained `
                    -p:PublishSingleFile=true `
                    -p:PublishAot=false `
                    -p:IncludeNativeLibrariesForSelfExtract=true `
                    -p:IncludeAllContentForSelfExtract=true `
                    -o $publishDir `
                    --nologo
            }

            if ($LASTEXITCODE -ne 0) {
                Write-Fail "UI publish failed"
                $exitCode = 1
            }
            else {
                $exeFile = Get-ChildItem -Path $publishDir -Filter "UE5DumpUI.exe" -ErrorAction SilentlyContinue |
                           Select-Object -First 1

                if ($exeFile) {
                    Copy-Item $exeFile.FullName -Destination $DIST_DIR -Force

                    if ($Mode -eq "Debug") {
                        $pdb = Join-Path $exeFile.DirectoryName "UE5DumpUI.pdb"
                        if (Test-Path $pdb) { Copy-Item $pdb -Destination $DIST_DIR -Force }
                    }

                    Remove-Item $publishDir -Recurse -Force -ErrorAction SilentlyContinue

                    $exeSize = Get-FileSize (Join-Path $DIST_DIR "UE5DumpUI.exe")
                    Write-Ok "UE5DumpUI.exe ($exeSize)"
                }
                else {
                    Write-Fail "No build output found"
                    $exitCode = 1
                }
            }
        }
    }
}

# ============================================================
# Run Tests
# ============================================================

if ($Target -in "All", "Test") {
    Write-Banner "Unit Tests"

    # Ensure the C++ build dir is configured so the test targets exist. For
    # `build test` run on its own (no DLL build this invocation) the dir may be
    # empty/unconfigured — configure it now (cheap; only the requested test
    # targets are compiled below, not the DLLs).
    # Removes the build dir when its recorded toolset is gone or its header-dep tracking
    # is dead, which also clears CMakeCache.txt and so makes the configure below run.
    # No-op when healthy.
    Repair-StaleToolchainCache
    Repair-NinjaHeaderDeps

    if (-not (Test-Path (Join-Path $BUILD_DIR "CMakeCache.txt"))) {
        Write-Step "Configuring CMake for tests (Ninja + MSVC)..."
        $testCfgOk = Invoke-CMakeConfigure "cmake -S `"$ROOT_DIR`" -B `"$BUILD_DIR`" -G Ninja -DCMAKE_BUILD_TYPE=$CppConfig -DBUILD_PROXY_DLL=ON -DBUILD_PROXY_DINPUT8=ON -DBUILD_PROXY_DXGI=ON -DBUILD_PROXY_WINMM=ON"
        if (-not $testCfgOk) {
            Write-Fail "CMake configure (tests) failed"
            $exitCode = 1
        }
    }

    # ----- C++ self-tests -----
    # Build + run before the C# tests so a regression in the surrogate /
    # UTF-8 logic surfaces immediately rather than being masked by a
    # downstream pipe / serialization failure. Always trigger a cmake
    # build of the test target — Ninja is a no-op when the source is
    # unchanged, and re-runs the compilation when a header or the test
    # cpp is touched.
    #
    # Both targets go through the SAME Invoke-CppSelfTest helper on purpose;
    # see its comment for why this used to be two hand-copied blocks.
    if (-not (Invoke-CppSelfTest -TargetName "utf8_helpers_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # dll_helpers_test covers the pure helpers (Renge::TryStrToAddr, Scharf)
    # and compiles Radar.cpp / Denken.cpp as sources.
    if (-not (Invoke-CppSelfTest -TargetName "dll_helpers_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # grausam_window_test #includes Grausam.cpp to reach its anonymous namespace, CREATES
    # REAL WINDOWS, and drives the GetForegroundWindow hook DIRECTLY (no MinHook hook is
    # ever installed, so user32 is never patched in this process). It is the DLL LOW L10
    # window-re-subclass half, which was filed as needing a game with a fullscreen toggle.
    #
    # ⚠ It MUST be built from here and not by a bare `cmake --build` in a DevShell.
    # Measured 2026-08-24: built that way its object landed at `#deps 0` — Ninja recorded
    # ZERO header dependencies because the console codepage did not match the
    # `msvc_deps_prefix` CMake baked in — so editing Grausam.cpp did not rebuild it and a
    # negative control silently re-ran the OLD binary and "passed". Same trap CLAUDE.md
    # documents for header edits; it applies to an #included .cpp identically.
    if (-not (Invoke-CppSelfTest -TargetName "grausam_window_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # sein_retention_test #includes Sein.cpp and exercises the retention sweep AB9 moved
    # off the loader lock. It drives the DLL's only recursive delete, against a fixture
    # under %TEMP% guarded by a four-condition safety gate.
    if (-not (Invoke-CppSelfTest -TargetName "sein_retention_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # methode_plugin_test #includes Methode.cpp (the Cheat Engine plugin) and drives it through a fake Cheat Engine.
    # It builds UE5Dumper first: "our DLL is loaded" is staged with the built DLL, mapped without running DllMain.
    if (-not (Invoke-CppSelfTest -TargetName "methode_plugin_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # serie_names_test #includes Serie.cpp (the name pool) and reads names out of pools laid out in its own memory.
    if (-not (Invoke-CppSelfTest -TargetName "serie_names_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # genau_scan_test #includes Genau.cpp (how the global pointers are found) and scans instructions written into itself.
    if (-not (Invoke-CppSelfTest -TargetName "genau_scan_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # aura_search_test #includes Aura.cpp (the searches over the object pool) and compares what they find in the same
    # laid-out world with the rows in aura_search_rows.h.
    if (-not (Invoke-CppSelfTest -TargetName "aura_search_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # solitar_god_test drives God Mode (Solitar.cpp, from ue5_testcore) over a laid-out player and compares what it
    # answers and writes with the rows in solitar_god_rows.h.
    if (-not (Invoke-CppSelfTest -TargetName "solitar_god_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # ubel_walk_test #includes Ubel.cpp (the field walk) and compares what it reads out of laid-out objects with the
    # rows in ubel_walk_rows.h.
    if (-not (Invoke-CppSelfTest -TargetName "ubel_walk_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # dunste_fly_test compiles Dunste.cpp (Fly / Noclip) against ue5_testcore, the core files built as a library,
    # and drives it over a fake world and a fake game thread.
    if (-not (Invoke-CppSelfTest -TargetName "dunste_fly_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # hemmung_time_test compiles Hemmung.cpp (Time Dilation) against ue5_testcore and drives it over a fake world.
    if (-not (Invoke-CppSelfTest -TargetName "hemmung_time_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # laufen_movement_test compiles Laufen.cpp (Movement Tuning) against ue5_testcore and drives it over a fake world.
    if (-not (Invoke-CppSelfTest -TargetName "laufen_movement_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # solide_force_test compiles Solide.cpp (Force field) against ue5_testcore and drives it over a fake world.
    if (-not (Invoke-CppSelfTest -TargetName "solide_force_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # mimic_mailbox_test #includes Mimic.cpp (the CE Lua mailbox) and serves commands into a mailbox in its own
    # memory, with the C ABI and the gameplay modules it calls faked.
    if (-not (Invoke-CppSelfTest -TargetName "mimic_mailbox_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # stark_dispatch_test #includes Stark.cpp (GameThreadDispatch) and drives the invoke queue and the game thread's
    # side in this process: callers on threads of their own, a fake game thread entering the detour.
    if (-not (Invoke-CppSelfTest -TargetName "stark_dispatch_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # schlacht_seethrough_test #includes Schlacht.cpp (See-through) and drives it over a fake world, with a fake engine
    # answering every game-thread invoke; the worker and the deferred restore run their real threads.
    if (-not (Invoke-CppSelfTest -TargetName "schlacht_seethrough_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # wirbel_teleport_test #includes Wirbel.cpp (Teleport) and drives it over a fake world, with a fake engine
    # answering every game-thread invoke.
    if (-not (Invoke-CppSelfTest -TargetName "wirbel_teleport_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # edel_target_test #includes Edel.cpp (Current Target) and drives its detection over a fake world.
    if (-not (Invoke-CppSelfTest -TargetName "edel_target_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # land_handoff_test #includes Land.cpp and lets one copy of the dumper take over from others in this process: small
    # DLLs that stand in for them, loaded under several names.
    if (-not (Invoke-CppSelfTest -TargetName "land_handoff_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # proxy_forward_test calls every export of the four proxy DLLs (Lugner*.cpp, .asm, .def) and reads what arrives in a
    # stand-in for the System32 DLL, also before the proxy's C runtime is up and from inside the load of the real DLL.
    if (-not (Invoke-CppSelfTest -TargetName "proxy_forward_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # frieren_export_test drives the C ABI and the session's life (Frieren.cpp): the scan's ends, the start and the stop,
    # the pipe's start, the ProcessEvent search and its routes, the debug camera, and every export's forwarding.
    if (-not (Invoke-CppSelfTest -TargetName "frieren_export_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # fern_pipe_test drives the pipe server (Fern.cpp) over real pipes: its connections and their stop, who owns what a
    # client turned on, the watches, the scan jobs, and every command that passes a request on.
    if (-not (Invoke-CppSelfTest -TargetName "fern_pipe_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # sense_stats_test drives the numbers the UI's diagnostics show (Sense.cpp): the per-command table, the clock
    # conversion, the process sample; and reads what the DLL says it is (BuildStamp.cpp).
    if (-not (Invoke-CppSelfTest -TargetName "sense_stats_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # aura_script_test reads Blueprint functions of a laid-out class through Aura.cpp: their statements, the properties
    # they use, the functions that use one, and the events behind them.
    if (-not (Invoke-CppSelfTest -TargetName "aura_script_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # phrase_script_test reads Blueprint bytecode written into the test (Phrase.cpp): every opcode's operands per engine
    # version, the text, the properties a statement writes and reads, what runs after what, and where it stops.
    if (-not (Invoke-CppSelfTest -TargetName "phrase_script_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # heiter_entry_test loads a DLL whose DllMain is Heiter.cpp's, injected and proxy flavour, and reads what it starts:
    # the poller, the auto-start and its waits, the watch on a held pipe, the refusals in Cheat Engine and in the UI.
    if (-not (Invoke-CppSelfTest -TargetName "heiter_entry_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # dll_core_test is the heavyweight sibling of dll_helpers_test: it #includes Macht /
    # Serie / Ubel / Radar / Denken / Flamme / Aura / Genau -- ~23,000 lines that NO test
    # target compiled before -- and drives them against a fake FUObjectArray built in the
    # test process's own memory. Macht reads the current process, so no game is involved.
    if (-not (Invoke-CppSelfTest -TargetName "dll_core_test" -BuildDir $BUILD_DIR -Config $CppConfig)) {
        $exitCode = 1
    }

    # ----- C# tests -----
    # A missing test csproj is NOT a skip: it is checked into the repo, so its
    # absence means a broken tree or a wrong path, and reporting it as a skip
    # leaves a green exit code with zero C# tests run. Same defect class as
    # AD1/AD2 above, found by grepping this file for siblings at fix time.
    if (-not (Test-Path $TEST_PROJ)) {
        Write-Fail "C# test project not found at $TEST_PROJ - no C# tests ran (this is a failure, not a skip)"
        $exitCode = 1
    }
    else {
        # ----- CE Lua test host -----
        # The C# tests that call CeLua53Host run generated scripts on Cheat Engine's OWN Lua VM,
        # through out\ce_lua53\lua53ce.exe. That host is gitignored build output, one per machine, so
        # a machine that had never built it SKIPPED those tests -- with Cheat Engine installed,
        # and with nothing but "skipped" lines to say so (seen on the second PC, 2026-10-01).
        # So the build makes it: ce_lua53_host.py finds the install, and compiles only when the
        # host is missing, Cheat Engine's DLL changed, or the host's source changed.
        #   exit 0 = ready    3 = no Cheat Engine on this machine    anything else = failed
        # No Cheat Engine is a legitimate skip (CI has none). A FAILED build is not: Cheat
        # Engine is installed, so those tests were meant to run, and letting them skip quietly
        # is the AD1/AD2 defect this script's other steps already refuse.
        Write-Step "CE Lua test host (the tests that run on Cheat Engine's own Lua VM)..."
        $pyHost = Get-RepoPython
        if ($pyHost.Count -eq 0) {
            Write-Info "neither uv nor Python on PATH - the host was not checked; the tests that need it will SKIP"
        }
        else {
            $hostArgs = @($pyHost | Select-Object -Skip 1) + @((Join-Path $ROOT_DIR "tools/verify/ce_lua53_host.py"), '--build-only')
            & $pyHost[0] @hostArgs
            if ($LASTEXITCODE -eq 0) {
                Write-Ok "CE Lua test host ready"
            }
            elseif ($LASTEXITCODE -eq 3) {
                Write-Info "Cheat Engine is not installed here - the tests that run on its Lua VM will SKIP"
            }
            else {
                Write-Fail "the CE Lua test host did not build although Cheat Engine is installed (see above)"
                $exitCode = 1
            }
        }

        Write-Step "Building + running tests..."

        # Guard: a NuGet "Update all packages" pass keeps re-adding explicit
        # Microsoft.Testing.Platform / Microsoft.Testing.Extensions.* pins to the
        # test csproj. Those override xunit.v3's bundled MTP bridge (compiled
        # against a specific MTP API surface) and crash the runner at startup with
        # 'Zero tests ran', exit -532462766, MissingMethodException on
        # IOutputDevice.DisplayAsync. Catch it HERE — before dotnet test — so the
        # failure is a clear message instead of a cryptic exit code. xunit.v3
        # resolves the whole Microsoft.Testing.* stack transitively; it must NOT
        # be pinned (see the comment in UE5DumpUI.Tests.csproj).
        $forbiddenMtp = Select-String -Path $TEST_PROJ -Pattern 'PackageReference\s+Include="Microsoft\.Testing\.(Platform|Extensions)' -ErrorAction SilentlyContinue
        # Same sweep, same file, different casualty: it also re-adds SkiaSharp.* /
        # HarfBuzzSharp.* pins here. They are Linux/WASM native assets that never
        # load on Windows, so they break nothing TODAY — but they sat at 4.151.1 /
        # 14.2.1.2 while the app moved to 3.119.4 / 8.3.1.3, i.e. they are a second
        # copy of a version that is now wrong, in a file whose own comment says not
        # to pin them. The next person to read them as authoritative is the problem.
        $forbiddenNative = Select-String -Path $TEST_PROJ -Pattern 'PackageReference\s+Include="(SkiaSharp|HarfBuzzSharp)' -ErrorAction SilentlyContinue
        if ($forbiddenMtp -or $forbiddenNative) {
            if ($forbiddenMtp) {
                Write-Fail "Forbidden explicit Microsoft.Testing.* PackageReference(s) in the test csproj:"
                $forbiddenMtp | ForEach-Object { Write-Host "      line $($_.LineNumber): $($_.Line.Trim())" -ForegroundColor Red }
                Write-Host "      => Remove them. xunit.v3 resolves Microsoft.Testing.* transitively;" -ForegroundColor Yellow
                Write-Host "         explicit pins crash the runner (MissingMethodException" -ForegroundColor Yellow
                Write-Host "         IOutputDevice.DisplayAsync). See the comment in the csproj." -ForegroundColor Yellow
            }
            if ($forbiddenNative) {
                Write-Fail "Forbidden explicit SkiaSharp/HarfBuzzSharp PackageReference(s) in the test csproj:"
                $forbiddenNative | ForEach-Object { Write-Host "      line $($_.LineNumber): $($_.Line.Trim())" -ForegroundColor Red }
                Write-Host "      => Remove them. They flow in from the UE5DumpUI ProjectReference," -ForegroundColor Yellow
                Write-Host "         which owns the version via <SkiaSharpVersion>/<HarfBuzzSharpVersion>." -ForegroundColor Yellow
                Write-Host "         A second copy here silently disagrees with the app's." -ForegroundColor Yellow
            }
            $exitCode = 1
        }
        else {
            # .NET 10 SDK + Microsoft.Testing.Platform 2.x: global.json's
            # `test.runner = Microsoft.Testing.Platform` switches dotnet test
            # into MTP mode. Differences from the legacy VSTest mode:
            #   - Project passed via --project (positional no longer works).
            #   - `--nologo` / `-v` aren't in MTP's allowed flag list;
            #     unknown flags get forwarded to the test runner (xunit.v3),
            #     which doesn't recognize them and prints help + exits 5.
            #   - VSTest bridge target was dropped in MTP 2.x on .NET 10.
            # Build args via splatting so an absent --no-restore is OMITTED, not
            # passed as an empty string — MTP's CommandLineParser throws
            # IndexOutOfRangeException on a stray empty arg ("Zero tests ran").
            $testArgs = @('test', '--project', $TEST_PROJ, '-c', $CSharpConfig)
            if ($SkipRestore) { $testArgs += '--no-restore' }
            Use-DotnetTemp { & dotnet @testArgs }

            if ($LASTEXITCODE -ne 0) {
                Write-Fail "Tests failed"
                $exitCode = 1
            }
            else {
                Write-Ok "All tests passed"
            }
        }
    }

    # ----- C# headless UI tests -----
    # Same rules as the project above: missing is a failure, not a skip, and the same
    # forbidden transitive pins are refused before dotnet test runs.
    if (-not (Test-Path $HEADLESS_TEST_PROJ)) {
        Write-Fail "Headless UI test project not found at $HEADLESS_TEST_PROJ - no headless tests ran (this is a failure, not a skip)"
        $exitCode = 1
    }
    else {
        $forbiddenHeadless = Select-String -Path $HEADLESS_TEST_PROJ -Pattern 'PackageReference\s+Include="(Microsoft\.Testing\.(Platform|Extensions)|SkiaSharp|HarfBuzzSharp)' -ErrorAction SilentlyContinue
        if ($forbiddenHeadless) {
            Write-Fail "Forbidden explicit PackageReference(s) in the headless test csproj (see UE5DumpUI.Tests.csproj):"
            $forbiddenHeadless | ForEach-Object { Write-Host "      line $($_.LineNumber): $($_.Line.Trim())" -ForegroundColor Red }
            $exitCode = 1
        }
        else {
            Write-Step "Building + running headless UI tests..."
            $headlessArgs = @('test', '--project', $HEADLESS_TEST_PROJ, '-c', $CSharpConfig)
            if ($SkipRestore) { $headlessArgs += '--no-restore' }
            Use-DotnetTemp { & dotnet @headlessArgs }

            if ($LASTEXITCODE -ne 0) {
                Write-Fail "Headless UI tests failed"
                $exitCode = 1
            }
            else {
                Write-Ok "All headless UI tests passed"
            }
        }
    }
}

# ============================================================
# Copy CE Lua scripts
# ============================================================

if ($Target -in "All", "DLL") {
    Write-Step "Copying CE scripts to dist\..."
    # CT goes in the same folder as DLL + EXE so it can auto-detect the DLL path
    $src = Join-Path $ROOT_DIR "scripts\UE5CEDumper.CT"
    if (Test-Path $src) {
        Copy-Item $src -Destination $DIST_DIR -Force
        Write-Ok "UE5CEDumper.CT copied to dist\"
    }
    # ue5_dissect.lua — standalone CE Structure Dissect builder (optional, for advanced users)
    $dissectSrc = Join-Path $ROOT_DIR "scripts\ue5_dissect.lua"
    if (Test-Path $dissectSrc) {
        Copy-Item $dissectSrc -Destination $DIST_DIR -Force
        Write-Ok "ue5_dissect.lua copied to dist\"
    }
    # inject-ue.ps1 — standalone command-line injector. Goes next to UE5Dumper.dll
    # so its default DLL resolution ("<script dir>\UE5Dumper.dll") just works.
    $injectSrc = Join-Path $ROOT_DIR "scripts\inject-ue.ps1"
    if (Test-Path $injectSrc) {
        Copy-Item $injectSrc -Destination $DIST_DIR -Force
        Write-Ok "inject-ue.ps1 copied to dist\"
    }
    # README.html — deployment guide for end users (covers CE inject + Proxy DLL)
    $readmeSrc = Join-Path $ROOT_DIR "scripts\DEPLOY_README.html"
    if (Test-Path $readmeSrc) {
        Copy-Item $readmeSrc -Destination (Join-Path $DIST_DIR "README.html") -Force
        # Remove any stale markdown README from an earlier non-clean build.
        $staleMd = Join-Path $DIST_DIR "README.md"
        if (Test-Path $staleMd) { Remove-Item $staleMd -Force -ErrorAction SilentlyContinue }
        Write-Ok "deployment README.html copied to dist\"
    }
    # Feature-Guide.html — browsable stable-feature walkthrough (companion to
    # README.html's Quick Start; experimental tabs intentionally omitted).
    $guideSrc = Join-Path $ROOT_DIR "scripts\Feature-Guide.html"
    if (Test-Path $guideSrc) {
        Copy-Item $guideSrc -Destination (Join-Path $DIST_DIR "Feature-Guide.html") -Force
        Write-Ok "Feature-Guide.html copied to dist\"
    }
    # MCP-Setup.html — how to register `UE5DumpUI.exe --mcp` with an AI client ([PIPE-PER-PROCESS-2026-11-06]
    # Stage D). It ships beside the exe it describes, since a user sets the server up from the release folder.
    $mcpSrc = Join-Path $ROOT_DIR "scripts\MCP-Setup.html"
    if (Test-Path $mcpSrc) {
        Copy-Item $mcpSrc -Destination (Join-Path $DIST_DIR "MCP-Setup.html") -Force
        Write-Ok "MCP-Setup.html copied to dist\"
    }
    # Pipe-Commands.md -- the pipe command reference, written for an AI client or a program that drives the DLL
    # directly. Markdown, not HTML: its reader parses it. tools/check_pipe_reference.py holds it to the DLL's source.
    $pipeRefSrc = Join-Path $ROOT_DIR "docs\pipe-commands.md"
    if (Test-Path $pipeRefSrc) {
        Copy-Item $pipeRefSrc -Destination (Join-Path $DIST_DIR "Pipe-Commands.md") -Force
        Write-Ok "Pipe-Commands.md copied to dist\"
    }
    # build_number.txt — build version tracking
    $buildNumSrc = Join-Path $ROOT_DIR "build_number.txt"
    if (Test-Path $buildNumSrc) {
        Copy-Item $buildNumSrc -Destination $DIST_DIR -Force
        Write-Ok "build_number.txt copied to dist\"
    }
}

# ============================================================
# (removed 2026-08-20) The Startup-shortcut helpers are no longer published.
# ============================================================
# `scripts/startup-shortcut.ps1` and `scripts/startup_shortcut.py` used to be
# copied into dist\ beside UE5DumpUI.exe. They are no longer part of the
# distribution. Both still live in scripts\ and still work when run from there —
# only the publish step is gone, so nothing about the tool itself changed.

# ============================================================
# Strip debug symbols from distribution builds
# ============================================================
# Release/Publish dists ship WITHOUT *.pdb. Sweep the whole dist tree (incl.
# dist\proxy) so any stale symbols from a prior non-clean build are removed too.
# Debug keeps them for local crash diagnostics.
if ($Mode -ne "Debug" -and (Test-Path $DIST_DIR)) {
    $pdbs = @(Get-ChildItem -Path $DIST_DIR -Recurse -Filter "*.pdb" -File -ErrorAction SilentlyContinue)
    if ($pdbs.Count -gt 0) {
        $pdbs | Remove-Item -Force -ErrorAction SilentlyContinue
        Write-Ok "stripped $($pdbs.Count) *.pdb from dist\ (Release/Publish ship without symbols)"
    }
}

# ============================================================
# Remove this run's private TEMP for dotnet
# ============================================================
# The owner file closes first. [System.IO.Directory]::Delete does not follow a junction a test left behind; Windows
# PowerShell 5.1's Remove-Item -Recurse does, into the junction's target -- and VolumeRootTests makes one to another
# volume's root. Whatever is still held stays for the next test run's sweep.
if ($script:dotnetTempOwner) { $script:dotnetTempOwner.Dispose() }
if ($script:dotnetTemp -and (Test-Path -LiteralPath $script:dotnetTemp)) {
    try { [System.IO.Directory]::Delete($script:dotnetTemp, $true) }
    catch { Write-Info "private TEMP for dotnet not removed yet ($($_.Exception.Message)) - the next test run removes it" }
}

# ============================================================
# Summary
# ============================================================

$sw.Stop()

Write-Banner "Build Summary"

Write-Host ""
Write-Host "  Mode:     $Mode" -ForegroundColor White
Write-Host "  Target:   $Target" -ForegroundColor White
Write-Host "  Time:     $($sw.Elapsed.ToString('mm\:ss\.ff'))" -ForegroundColor White

$statusColor = if ($exitCode -eq 0) { "Green" } else { "Red" }
$statusText  = if ($exitCode -eq 0) { "SUCCESS" } else { "FAILED" }
Write-Host "  Status:   $statusText" -ForegroundColor $statusColor
Write-Host ""

if (Test-Path $DIST_DIR) {
    Write-Host "  Output: $DIST_DIR" -ForegroundColor White

    Get-ChildItem $DIST_DIR -File -ErrorAction SilentlyContinue | ForEach-Object {
        $sz = Get-FileSize $_.FullName
        Write-Host "    $($_.Name)  ($sz)" -ForegroundColor Gray
    }
}

Write-Host ""

if ($script:transcriptActive) {
    try { Stop-Transcript | Out-Null } catch { }
}
exit $exitCode
