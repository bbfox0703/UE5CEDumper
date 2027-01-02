# DumperTest — the UE sample UE5CEDumper is verified against

**What this is.** The C++ source for a stock **UE 5.4 Third Person** project carrying one actor
whose properties exist solely to be found by this dumper. It is not a game and not an AOB oracle —
[reference-builds.md](../../docs/reference-builds.md) covers those. This answers a third question:
*"does the dumper read this property type correctly?"*, with the answer written down in advance.

**Why it exists.** A large share of [the verification register](../../docs/verification-register.md)
is blocked not on effort but on **finding a game that happens to contain the right UPROPERTY**:

| item | ⬜ since | the blocker, verbatim |
|---|---|---|
| Value Search `TSet`/`TMap` (V1a) | build **927** | *"needs a live game with such UPROPERTYs"* |
| Value Search `TOptional` (V1c) | build **942** | *"the field walk needs a live game with optional UPROPERTYs"* |
| Value Search `NumericAll` bytes | build **796** | *"a value that genuinely lives in an Int8Property"* |
| B28 CJK FText mojibake | build **2599** | *"any game with Chinese/Japanese UI text"* |
| B8 Fly deferred restore | build **2596** | *"needs a game that actually goes quiet when backgrounded"* |

Every one of those is free here, on demand, with a known expected value. A commercial title can
never promise "an even-length FText containing U+4E00 is on screen right now".

-----

## ⛔ THIS DIRECTORY IS A MIRROR. RE-SYNC IT BEFORE YOU TRUST IT, AND AFTER YOU EDIT THE PROJECT

The project that actually gets built and packaged lives at **`D:\Unreal Projects\DumperTest`** on the
maintainer's machine. This directory is a copy, and on **2026-08-24 it was found to be four days
stale** — and the gap was not cosmetic.

**What the drift cost.** The 08-23 package added a whole spawner (`Spawn_Holders`, `Spawn_Decoys`,
`Spawn_DestroyHolders`, `Spawn_ManyComponents`, `Spawn_RecycleChurn`, `Spawn_LastRecycledAddr`,
`Spawn_LateInstance`, `Spawn_Generation`) plus `ADumperTestDerivedHolder` / `ADumperTestHolderDecoy`
— **36 declarations**, and the classes that make Solide L3 falsifiable. None of it was here.
**Two separate sessions grepped this directory, concluded the fixture did not exist, and planned a
C++ authoring task that was already done.** One of them then "corrected" an agent who had it right.

⚠ **And the real hazard was worse than a wasted plan: this copy was BUILDABLE.** The section below
invites a rebuild, and rebuilding from a stale mirror silently produces a package **without** the
spawner — destroying the fixture that five verification rows depend on.

### The rules that follow from that

1. **Never answer "does fixture X exist?" by grepping this directory.** Ask the running game:
   `list_all_functions` / `walk_class` over the pipe. That is the only source that describes the
   binary you are actually testing.
2. ⚠ **Probing the packaged `.exe` needs care too**: **UClass names are UTF-16LE in there, while
   UFunction names are ASCII.** Measured — `DumperTestHolder`: ascii **0**, utf16le 2;
   `Spawn_Holders`: ascii 1, utf16le 0. So `grep -a DumperTestHolder <exe>` finds nothing and reads
   as *"the class does not exist"*. Use `.encode('utf-16-le')`.
3. ⛔⛔ **CHECK THE DIRECTION BEFORE COPYING ANYTHING — as of 2026-09-03 IT IS INVERTED.**
   This rule used to read *"after editing the live project, copy the changed files back here"*.
   Following it today would **destroy the fixture**. Measured 2026-09-03:

   | | `DumperTestActor.cpp` | `DumperTestActor.h` | `Spawn_*` decls |
   |---|---|---|---|
   | live `D:\Unreal Projects\DumperTest\Source\DumperTest` | 12,112 B, **2026-08-05** | 12,882 B | **0** |
   | this mirror | 27,673 B, **2026-08-24** | 30,525 B | **13** |

   **The live project never received the spawner.** It is weeks BEHIND, not ahead, so this mirror
   is currently the ONLY copy — the exact hazard the section above warns about, with the arrow
   pointing the other way. `uv run python tools/ue-sample/capture_package_identity.py <pkg> --project <proj>
   --check` already says so and names the remedy: **copy `tools/ue-sample/DumperTest/Source/
   DumperTest/*` INTO the live project and re-package.**

   ⚠ So the durable rule is not a direction, it is a **comparison**: `ls -l` both trees and copy
   from the newer one, every time. A hardcoded direction is what made this stale twice.

   > ### ✅ RESOLVED 2026-09-06 — the two trees are IN SYNC, and the comparison is now automated
   >
   > The inversion above is fixed: the mirror was copied into the live project and
   > `package-identity.json` now records `source_sha256 == built_from.source_sha256`, so neither
   > tree is ahead. **The table above is history — do not act on its numbers.**
   >
   > `uv run python tools/ue-sample/repackage.py --engine 5.4 --project DumperTest` compares the two by
   > digest on every run and prints `IN SYNC` or `*** DRIFT ***` before it builds anything;
   > `--sync-mirror` copies repo → project. That is the comparison this rule asks for, done by a
   > tool instead of by remembering to.
   >
   > ⚠ And the digest now covers **8** files, not 5: `DumperTestHUD.h/.cpp` and
   > `DumperTest.Build.cs` were mirrored-but-unhashed, so their drift was invisible to both the
   > hash and the staleness check. `check_ue_sample_values.py` gates that list against this
   > directory's actual contents.

   ⚠ **What `--check` does and does not tell you — read its two lines separately.** Run
   2026-09-03 it printed:

   ```
   package matches the stored identity
     PROBLEM (identity still matches): STALE PACKAGE: the project this was built from does
     not match the repo sources (project 36801960f1e4 vs repo 65de9c3fb2ce).
   ```

   Line 1 says the package on disk is the one whose identity this repo recorded. Line 2 says
   the LIVE PROJECT and the REPO SOURCES disagree. **It does not tell you which of the two
   trees the package was actually built from**, and an earlier draft of this section claimed
   it did. Do not infer that. What is certain is the file-level measurement in the table
   above: the live project has none of the spawner, so re-packaging from it now cannot
   reproduce the documented values — which is what line 2 is warning about.
4. The stock Third-Person template files (`DumperTest.cpp/.h`, `DumperTestCharacter.*`,
   `DumperTestGameMode.*`) are deliberately **not** mirrored — they are whatever the template
   generates. Only the dumper-specific sources belong here.

-----

## Build it (one pass, ~20 minutes)

> **The project MUST be named `DumperTest`.** The sources use the `DUMPERTEST_API` export macro,
> which UHT derives from the module name. If you want another name, rename the macro in all four
> files to `<YOURNAME>_API` first.

1. **UE 5.4 Editor → New Project → Games → Third Person → C++** (not Blueprint) → name it
   `DumperTest` → Create. Let it compile and open once, then close the editor.
2. Copy `DumperTest/Source/DumperTest/*.h` and `*.cpp` from this folder into the generated
   `Source/DumperTest/`.
3. **Nothing to merge into `Config/`.** There is deliberately no ini change — an earlier draft put
   `t.IdleWhenNotForeground=1` in `DefaultEngine.ini` and it made the project **impossible to
   package**. See *The cook-breaking ini* below; the setting now lives in code behind a switch.
4. **Build from the command line. Do not build the solution in Visual Studio** — see the trap below.

   ```bash
   "C:\Program Files\Epic Games\UE_5.4\Engine\Build\BatchFiles\Build.bat" DumperTestEditor Win64 Development -Project="D:\Unreal Projects\DumperTest\DumperTest.uproject" -WaitMutex
   ```

   *Verified 2026-08-05: 27 actions, **30 s**, zero errors.* Then double-click the `.uproject`.
   (Double-clicking it first also works — the editor offers to rebuild out-of-date modules and takes
   the same path.)

   > ### ⚠ `Build.bat … exit 6` and a wall of "找不到 …csproj 的專案資訊"
   >
   > **Symptom:** building the UE-generated `.sln` fails on `DotNetPerforceLib` /
   > `EventLoopUnitTests` with *"目標 Framework 'net6.0' 已不受支援"* and project-info-not-found for
   > every `EpicGames.*` shared library.
   >
   > **Cause:** those are the **engine's own C# Programs**, which the generated solution includes and
   > which target **net6.0**. A machine whose only SDK is .NET 8/9/10 has no net6.0 targeting pack, so
   > NuGet cannot restore them. Visual Studio **2026** makes it worse by running a one-way upgrade on
   > the solution first (`UpgradeLog.htm` + `Backup\` appear next to the `.uproject`).
   >
   > **None of it is needed to build a game module.** UBT ships **precompiled**
   > (`Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll`) and UE bundles its own .NET at
   > `Engine/Binaries/ThirdParty/DotNet/6.0.302/`. The command above touches neither the solution nor
   > the system SDK.
   >
   > **Do NOT install the .NET 6 SDK for this.** It is end-of-life, and it would only satisfy engine
   > programs you will never run.
   >
   > **The C++ toolchain was never the problem.** UBT reported *"Using Visual Studio 2022 14.38.33145
   > toolchain (…\Microsoft Visual Studio\18\Community\VC\Tools\MSVC\14.38.33130)"* — it found a
   > VS2022-era MSVC inside the VS 2026 install and was happy. UE 5.4's UBT knows compilers only up to
   > `VisualStudio2022` (`UEBuildWindows.cs:138`), so if you ever *do* need the IDE, open the solution
   > with **VS 2022** and build **only the `DumperTest` project** (right-click → Build), never
   > *Build Solution*. The `.sln` is disposable — regenerate it from the `.uproject` context menu.
5. Press Play. **Five lines appear top-left once a second:**

   ```
   [DumperTest] frames=1042   TickCount=17  (frames must ALWAYS climb; TickCount climbs only if the 1 Hz timer runs)
   [DumperTest] Health.CurrentValue=83  (must fall, wraps to 100)
   [DumperTest] Health.BaseValue=100  FrozenInt=424242  (both must NOT move)
   [DumperTest] F32_Ticking=826.500 (falls 10.25, wraps)  F64_Ticking=20004.250 (rises 0.25)
   [DumperTest] native (non-UPROPERTY): RawInt_Ticking=700119  RawFloat_Ticking=245.500  RawDouble_Ticking=50008.500
   ```

   **`frames` is on a different clock from everything else, deliberately.** It is driven by
   `Tick`; the values are driven by the 1 Hz timer. The first draft drew the heartbeat *from the
   timer* — so if the timer was dead the screen stayed blank, which looks exactly like the readout
   itself being broken. A diagnostic must not be driven by the thing it is diagnosing.

   | on screen | means |
   |---|---|
   | `frames` climbing, `TickCount` climbing | sample is fully alive — a `0 results` belongs to the scan |
   | `frames` climbing, `TickCount` **frozen** | the 1 Hz timer is dead — the sample's bug |
   | **nothing at all** | a genuine failure **in BOTH configurations** — wrong package, `-DumperTestNoHud` still on the command line, the actor never spawned, or the HUD never installed. (Before build 2719 a blank Shipping screen was *expected*; it no longer is — see below.) |

   > ### The heartbeat is drawn by `ADumperTestHUD`, because the obvious way does not work in Shipping
   >
   > It used to call `GEngine->AddOnScreenDebugMessage`. That prints in Development and is a
   > **no-op in a Shipping package** — verified 2026-08-05 against the installed 5.4 source:
   >
   > ```
   > Engine/Source/Runtime/Engine/Private/UnrealEngine.cpp:11397
   > void UEngine::AddOnScreenDebugMessage(uint64 Key, ...)
   > {
   > #if !(UE_BUILD_SHIPPING || UE_BUILD_TEST)
   > ```
   >
   > The whole body is compiled out, so the message never enters the list and
   > `bEnableOnScreenDebugMessages` / `GAreScreenMessagesEnabled` cannot bring it back. That
   > difference was misread twice — once as "Shipping strips the readout", once as "config" —
   > before anyone opened the function.
   >
   > **`AHUD` is the path that is not gated**, and every step was checked in the same source
   > before writing it: `AHUD::PostRender` (`HUD.cpp:149`) → `DrawHUD` (`:638`) → `DrawText`
   > (`:929`), none carrying a `UE_BUILD_*` gate, with `bShowHUD = true` from the ctor (`:75`).
   > **Development uses the same path on purpose** — a readout that works in one configuration
   > and not the other is what hid this for two rounds.
   >
   > The HUD is installed at runtime by `ADumperTestActor::EnsureHeartbeatHud()` via
   > `APlayerController::ClientSetHUD` (`PlayerController.h:1212`), re-asserted from **`Tick`** —
   > never from the 1 Hz timer, which is the thing the readout exists to measure; installing from
   > there would make a dead timer show as a blank screen again. **No `.uproject`, GameMode or
   > other binary asset is touched**, which is the same
   > reason the actor is spawned by a subsystem rather than placed in a level.
   >
   > ⚠ **`ClientSetHUD` destroys the current HUD** (documented on the declaration). The Third
   > Person template ships no custom HUD so nothing is lost; a project that has one would lose
   > it. `-DumperTestNoHud` opts out of the whole thing.
   >
   > Whatever the screen says, `TickCount` at `+0x6A8` in Live Walker is authoritative in both
   > configurations.

   **That readout IS the health check.** `ADumperTestActor` is invisible by design — no mesh, no
   HUD, no gameplay — so without it *"is the timer actually running?"* cannot be answered without
   attaching the dumper and walking the object, and **a scan that finds nothing changed looks
   exactly like a game that is not ticking**. That ambiguity cost several rounds of log forensics
   on 2026-08-05 before the readout existed. If the numbers move, the sample is alive and a
   `0 results` belongs to the scan; if they are frozen, the sample is the problem.
   `-DumperTestNoHud` suppresses it for a clean screenshot.

   > ⚠ **`[DumperTest] ADumperTestActor ready at 0x…` does NOT print in a Shipping package.**
   > `UE_LOG(..., Warning, ...)` is compiled to nothing there: the Shipping branch of `Build.h:328`
   > sets `NO_LOGGING = !USE_LOGGING_IN_SHIPPING` (0 by default), and `LogMacros.h:146-158` reduces
   > `UE_LOG` to Fatal-only under `NO_LOGGING`. This README claimed the opposite ("Warning level so
   > it survives a Shipping build's default log verbosity") until 2026-08-05 — the **third** wrong
   > assertion in this file about what a Shipping build keeps, all three made by inferring a gate
   > instead of opening it. The line is real and useful in Development/Test only. Set
   > `bUseLoggingInShipping = true` in the Target.cs if you want it in Shipping too.
6. **Package twice**: Platforms → Windows → Build Configuration → **Shipping**, Package Project;
   then again with **Development**.

> **Do NOT package into `D:\UE_Analyze_Data\Varies Version builds\`.** `inventory_builds.py`
> and `preflight.py` treat that tree as the AOB corpus and CI asserts its row counts; a new folder
> there would drift them. Use a sibling such as `D:\UE_Analyze_Data\DumperTest\5.4\Shipping\`.

**Launch it windowed** so alt-tab is one keystroke — several checks depend on backgrounding it:

```bash
DumperTest.exe -windowed -ResX=1280 -ResY=720
```

Add **`-DumperTestIdle`** *only* for the B8 / Grausam pair — it makes the game thread stall whenever
the window loses focus, which is also what makes every game-thread dispatch (Teleport, invoke, POV)
time out while you are working in the dumper UI. Leave it off for everything else. The startup log
says which mode you are in either way:

```bash
DumperTest.exe -windowed -ResX=1280 -ResY=720 -DumperTestIdle
```

> ### ⚠ The cook-breaking ini — do not put this back
>
> `t.IdleWhenNotForeground` is registered **`ECVF_Cheat`**, and `ConfigUtilities.cpp:245` refuses a
> cheat cvar from any ini except `consolevariables.ini` with an `ensureMsgf(false, …)`. In the
> editor that is a message you can ignore; **in a cook it is 22 errors and
> `Cook failed / ExitCode=25 (Error_UnknownCookFailure)`**. Measured 2026-08-05: it was the *only*
> distinct error in a 198 KB packaging log.
>
> `ConsoleVariables.ini` is not the escape hatch either — `ConfigCacheIni.cpp:4305` reads it from
> **`FPaths::EngineDir()`**, so it is a machine-wide developer file shared by every project and it
> is never packaged.
>
> Setting it **from C++** is a different path and is not blocked. `DISABLE_CHEAT_CVARS`
> (`Build.h:416`) hides cheat cvars from the **console** in Shipping — `IConsoleManager.h` says
> *"hidden in the console and cannot be changed by the user"* — and `ProcessUserConsoleInput` is the
> only place that refuses them. So `UDumperTestSubsystem` sets it with `ECVF_SetByCode`, gated on
> the switch.

**Why two configs.** Shipping vs Development on the *same source* is the config-only A/B that
[todo.md's self-built-samples section](../../docs/todo.md) calls the highest-value first cell: it
*measures* which reflected UFunctions the cooker hollows out (`UCheatManager::Fly/God/Slomo` invoke
successfully and do nothing in Shipping) instead of rediscovering it per game.

-----

## Where the packaged binary lives — NOT in git, and not in CI

**Decided 2026-08-05. Only the source is committed; the package is not.** Both halves have a number
behind them.

**Not in git.** A packaged 5.4 ThirdPerson set measures **583 MB** (the three configs of the existing
5.4 corpus row); one Shipping package alone is 100–200 MB. This repo's entire `.git` is **180 MB**, so
committing even one config would roughly double it — permanently, because history cannot be pruned
without a rewrite. And it would be committing a **build artifact whose source is already here**.

The repo already has the right pattern and it is worth copying exactly: the AOB corpus binaries live
**outside** the repo, and what is committed is the small thing that *verifies* them —
`tools/ghidra/identity/` + `memory-maps/`, **668 KB** total. See
[corpus-preservation.md](../../docs/corpus-preservation.md). So:

* **binary** → outside, e.g. `D:\UE_Analyze_Data\DumperTest\5.4\{Shipping,Development}\`
  (**not** in `Varies Version builds\` — `inventory_builds.py`/`preflight.py` treat that tree as the
  AOB corpus and CI asserts its row counts).
* **repo** → this source, plus **`package-identity.json`** — engine version, source commit, build
  command and both exes' SHA-256 — so *"is the package I am testing built from this source?"* has an
  answer. Without it a stale package silently tests yesterday's property zoo, and the failure does
  not look like staleness: it looks like the dumper reading the wrong value.

  ```bash
  uv run python tools/ue-sample/capture_package_identity.py "D:\UE_Analyze_Data\For Testing\DumperTest" --project "D:\Unreal Projects\DumperTest" --check
  ```

  `--check` compares instead of writing, so a rebuilt package is caught in one second **before** a
  test session rather than halfway through one. Drop `--check` to re-record after a deliberate
  rebuild.

  **Pass `--project`.** It is optional only in the sense that the script runs without it. It names
  the UE project the package was actually built from, and it is the only tree the freshness check
  may legitimately consult — the repo working tree cannot stand in, because `git checkout` stamps
  files with the checkout time and never preserves the author's mtime, so a fresh clone always looks
  "newer" than a correct older package. Without `--project` the script now says the check was
  **skipped** rather than inventing a verdict.

  The record also asserts the **absences**, which is the half worth having: `RawInt` / `RawFloat` /
  `RawDouble` must appear **zero** times in either binary. They are the non-UPROPERTY holes the
  Native-C scan exists to find, so if they ever start appearing someone has reflected them and that
  test is dead without anything failing.

  > **The absence question is asked of ASCII only, and whole-word.** A reflected property name
  > reaches the binary as a **narrow** string in `FPropertyParams`; a `TEXT()` literal reaches it as
  > **UTF-16**. `ADumperTestHUD` prints `RawInt_Ticking=%d …` on screen, so all three names *are* in
  > the binary as UTF-16 — and counting both encodings made the script declare
  > *"the Native-C test is dead"* on a **correct** package, on every build since `b3d8593`. The
  > narrow/wide split is the signal that separates *reflected* from *merely printed*; the word
  > boundary stops `RawInt` matching inside `RawInt_Ticking` if a future readout is ever ASCII.

  *Captured 2026-08-12 from commit `270ac0d`: Development 279,211,008 B · Shipping 132,310,016 B,
  every reflected name present in both, all three raw members absent in both, zero problems.*

  > **Trap:** class names are emitted as **UTF-16** (from `TEXT()` in the UHT registration) while
  > property names are narrow strings. An ASCII-only search therefore reports every class name as
  > missing from a Shipping build — the first grep run against this package did exactly that.

**Not in CI, and size is the lesser reason.** CI has no UE 5.4 install (tens of GB), no GPU and no
display — but the real blocker is that **what this sample tests is a live process being injected into
and walked**: a running game, a ticking game thread, the UI or CE attached. That is the same class of
thing [the verification register](../../docs/verification-register.md) exists for, and the existing
`check_live_verification.py` gate only checks that the register is *well-formed* — it does not run,
and cannot run, the verification itself. Nothing about packaging this sample changes that.

> **What CI could cheaply do, if it is ever wanted (not built):** a source-level drift gate asserting
> the expected-value table in this README still matches the literals in `DumperTestActor.cpp`. That is
> audit #4's 4a root cause — *the report and the reality are computed by different code paths* —
> applied here: change `I32 = 1234567` in the .cpp without changing the table and the next tester
> scans for a number that is not there. ~40 lines of Python, and it would be the seventh gate.

-----

## Reflection is confirmed complete (2026-08-05, build verified)

Read out of the generated `DumperTestActor.gen.cpp` — this is the evidence that the zoo actually
reaches UE reflection rather than merely compiling:

| emitted param type | count | covers |
|---|---|---|
| `FTextPropertyParams` | **9** | the 8 actor FTexts + `UDumperTestPayload::PayloadText` |
| `FStrPropertyParams` | 6 | 4 `Str_*` + `PayloadString` + `Opt_Str_Set`'s inner |
| **`FGenericPropertyParams`** | **4** | **the four `TOptional`s** — `FOptionalProperty` has no dedicated params type; each also emits an `_Inner` (`Opt_Int_Set_Inner` = `EPropertyGenFlags::Int`) |
| `FSet` / `FMap` / `FArray` | 1 / 2 / 2 | `Set_Int`, both maps, `Arr_Int` + `Arr_Struct` |
| `FInt8` / `FInt16` / `FUInt16` / `FInt64` | 1 each | the byte/width families |
| `FBoolPropertyParams` | 4 | 3 bitfields + `bPlainBool` |
| `FByte` / `FEnum` / `FFloat` / `FDouble` / `FStruct` / `FObject` / `FName` | 3 / 1 / 3 / 1 / 2 / 1 / 2 | |

> A grep for these must include digits — `F[A-Za-z]*PropertyParams` silently misses
> `FInt8`/`FInt16`/`FInt64` and makes the byte families look absent.

-----

## What to expect — these are the acceptance criteria

Find the actor with **Instances → `DumperTestActor`**, then open it in Live Walker.

### B28 — FText (the reason this project exists)

Trigger, restated: an FText whose character count is **EVEN** and which contains a character whose
**low byte is 0x00** (一 U+4E00, 最 U+6700, 言 U+8A00, 退 U+9000). In UTF-16LE such a character is
stored `00 4E` — a NUL at an even byte offset.

| field | value | why it is here |
|---|---|---|
| `Text_Even2_OneNull` | 統一 | 2 chars, one U+xx00 — **primary trigger** |
| `Text_Even2_TwoNull` | 一言 | 2 chars, bytes `00 4E 00 8A` — **strongest trigger** |
| `Text_Even4_TwoNull` | 統一言語 | 4 chars, two U+xx00 |
| `Text_Odd3_OneNull` | 走一步 | **CONTROL** — odd length. If only this renders, parity is still being used as an encoding signal |
| `Text_Even6_NoNull` | 日本語テスト | **CONTROL** — even, but no low byte is 00. Even length alone must trigger nothing |
| `Text_Ascii` | `DumperTest FText ASCII` | **CONTROL for the other direction** — a fix that swings to always-UTF-16 breaks this |
| `Text_Localized` | 統一言語 | Same glyphs, different `FTextHistory` (LOCTEXT). Disagreement with `Text_Even4_TwoNull` means the fault is history traversal, not decoding |
| `Text_Empty` | *(empty)* | the empty display-string path |
| `Name_Cjk` | 統一 | FName holding CJK — the FNamePool path (Serie), which is neither reader above |
| `Str_*` | same four strings | **CONTROL GROUP** — FString never had B28. If an `Str_` is wrong too, the fault is not B28 and the FText result means nothing . `Str_Even22_TwoNull` below is **not** part of this group |
| `Str_Even22_TwoNull` | 統一言語日本語テスト日本語テスト日本語テスト | **audit #5 U7** — 22 chars, **66 UTF-8 bytes**. Property Search cuts previews at **50 BYTES**, not chars (`Utf8Helpers::TruncateUtf8(s, 50)`, `Ubel.cpp:5950`), and 50 mod 3 == 2 so the cut lands on byte 3 of glyph 17. PASS = the first **16** glyphs then `…` **inside** the quotes. FAIL on a byte-naive build is not an ugly preview but **zero rows**: a split 3-byte sequence makes the whole `search_properties` reply `{"error":…}` |

**PASS** = every `Text_*` reads as CJK. **FAIL** = short ASCII punctuation soup (`,{1`, `-N?e`).

> **What this does NOT cover:** Star Trek Voyager stores its FText as **UTF-8**, which is a licensee
> deviation no stock UE build produces. That counter-check still needs STVoyager.

### Value Search / containers

| field | value | check |
|---|---|---|
| `Set_Int` | `{1337, 4242, 8888}` | scan **4242** → row renders as `Set[idx]` |
| `Map_NameToInt` | Alpha:111 Beta:222 Gamma:333 | scan **222** → `Map.Value[idx]` |
| `Map_IntToFloat` | 1:1.5 2:2.5 3:3.5 | non-FName key shape |
| `Arr_Int` | `{10,20,30,40,50}` | |
| `Arr_Struct` | 2 × `FDumperTestStat` — `StatName` Attack/Defence, `Value` 7777/6666, `Label` an FText | struct-element container — the deep-descent level, with an FText inside it |
| `Map_I64ToI32` | 600000000001:6001 600000000002:6002 600000000003:6003 | **audit #5 MG1.** pairAlign 8, unpadded pair 12 → stride 24. A build with the defect strides 20, so 6002 / 6003 read as garbage while 6001 looks fine |
| `Map_StrToInt` | StrAlpha:6101 StrBeta:6102 StrGamma:6103 | **MG1, second witness**, different arithmetic — unpadded pair 20 → stride 32 (defect: 28). Two witnesses so one wrong assumption cannot pass both |
| `Map_IntToVec3f` | 1:(6201 6202 6203) 2:(6211 6212 6213) 3:(6221 6222 6223) | **MG3.** `FDumperTestVec3f` is a 4-aligned POD (`X` `Y` `Z` floats, no FText/pointer/double), so its value sits at +4. The defect's size guess reads +8 — **the only container here that is wrong at element 0**, so scanning 6201 fails outright. Also **A4**'s target: a scalar leaf inside a map's struct side |
| `Set_Big` | 9000..9199 (200 entries) with 9005 removed | **A2 + MG2.** 200 entries push the `TBitArray` past its 128-bit inline buffer onto the heap; 9005 is a LOW index (5), so a build reading the frozen inline words still lists it. MG2: the rendered row count must equal the header count |
| `Set_Struct` | (6301 6302 6303) (6311 6312 6313) | **A4**, set side — a struct element whose scalar leaf the Deep pass must reach |
| `Map_IntToVecLwc` | 1:(6401000.1234 6402000.2345 6403000.3456) 2:(6411000.1234 6412000.2345 6413000.3456) | **U3/U17 step 3, map side** — a 24-byte 3×**double** LWC `FVector` as a container element; `Map_IntToVec3f` is three 4-byte floats and structurally cannot reach it. Width control on the same build: both render through the same decoder in the same reply. ⚠ Narrowing control: assert **`6403000.3456`**, never `6403000.5` — the tails were chosen because every one of them CHANGES through float32, so a silent narrow is visible |
| `Set_VecLwc` | (6501000.1234 6502000.2345 6503000.3456) (6511000.1234 6512000.2345 6513000.3456) | **U3/U17 step 3, set side** — its own stride/alignment path, and the first 24-byte **8-aligned** set element here. Magnitudes ~6.5e6 exceed UE4's `WORLD_MAX` (2,097,152), i.e. a coordinate a 12-byte `FVector3f` could not hold — which is why LWC exists |
| `Opt_Int_Set` | **24680** | V1c — appears under the optional's field name; Next Scan prunes |
| `Opt_Float_Set` | 99.5 | |
| `Opt_Str_Set` | `OptionalPresent` | |
| `Opt_Int_Unset` | *(unset)* | **NEGATIVE criterion** — a scan for **0** must NOT surface it (the `bIsSet` gate) |
| `Opt_Text_Set` | 選択言語最新 | **audit #5 U11** — the only `TOptional<FText>`. `Opt_Str_Set` takes the string-inner arm and the `Text_*` family the plain TextProperty arm, so neither exercises this one. A broken build renders an **empty** row |
| `Opt_Text_Unset` | *(unset)* | the FText sibling of `Opt_Int_Unset`. ⚠ **WEAK half, and labelled as such**: on zeroed UObject memory a sentinel and the true `bIsSet` byte agree, so it passes on a correct build AND on a sentinel-based one. `Opt_Text_Set` alone carries U11 |

### The C1 spawner — instances ON DEMAND, and the discriminating set

Added 2026-08-23, mirrored here 2026-08-24. Everything below is created by invoking a
`Spawn_*` UFunction on `ADumperTestActor`; nothing exists in bulk at BeginPlay. ⚠ Pass
`parms_size` on the invoke (read it from `walk_functions`) — see the mirror warning at the top.

| field | value | check |
|---|---|---|
| `SpawnedHolders` | `TArray<TObjectPtr<AActor>>` | the GC root for `Spawn_Holders`; without it the holders are collected mid-test |
| `LateSpawns` | `TArray<TObjectPtr<UObject>>` | the GC root for `Spawn_LateInstance` |
| `HolderValue` | seeded **1000 + global index** — DISTINCT per instance | **Solide L4.** One shared base restored to every instance is invisible if they all start equal; distinct values are the only way that defect shows |
| `HolderIndex` | the same index as an `int32` | a second, independently-typed witness of the same identity |
| `bHolderFlag` | `false` | a bool on a class that exists in bulk — the bitfield side of a Force |
| `LateValue` | `0` on `UDumperTestLateSpawn` | **AA12/AA13 step 3.** That class has **zero live instances until `Spawn_LateInstance` is called, and no subclasses** — a legitimately empty result that must NOT be reported as success. The previous attempt used `NiagaraComponent`, which had two live instances, so the empty case was never exercised |
| `BValue` / `BScalar` | `int32` / `float` on payload **B** | **U4 recycling.** `Spawn_RecycleChurn` alternates payload A and B so a freed GObjects slot is refilled by a **different class** — same-class respawn does not test the guard |

**The three Holder classes are a DISCRIMINATING SET, not three samples** — and this is the
fixture that makes Solide's derivation claim falsifiable at all:

| class | name contains `DumperTestHolder` | derives from `ADumperTestHolder` |
|---|---|---|
| `ADumperTestHolder` | yes | yes (itself) |
| `ADumperTestDerivedHolder` | **no** | **yes** — a substring test MISSES it |
| `ADumperTestHolderDecoy` | **yes** | **no** — a substring test CATCHES it |

⭐ A derivation walk holds `{Holder, Derived}` and skips `Decoy`; a substring match holds
`{Holder, Decoy}` and skips `Derived`. **No single result satisfies both**, so the wrong
implementation cannot pass. ⚠ Keep the spawn counts so the derived total stays **under the
1024/256 caps** — a truncated hold makes *"the decoys were untouched"* mean nothing, because the
walk may simply never have reached them.

### Churn + DataTable — the things that CHANGE between two scans

| field | value | check |
|---|---|---|
| `Set_Name` | `TSet<FName>` | **MG2 step 1, set flavour** — remove one element and the rendered row count must follow the header count |
| `Set_Object` | `TSet<TObjectPtr<UObject>>` | the object-pointer set shape |
| `Table_Small` / `Table_Big` | `UDataTable`, **8** and **100** rows | **V8 / MG2 step 2** — `V8_RebuildBigTable(Rows)` rebuilds `Table_Big`; 100 is the V8 default |
| `Map_Churn` / `Arr_Churn` | grow together, one entry per call | a container that changes **between** two scans, for Next-Scan pruning and Snapshot Mode B |
| `Index` (on `FDumperTestTableRow`) | `int32` row index | the scalar leaf inside a DataTable row |
| `Caption` (on `FDumperTestTableRow`) | 走一步 — **odd (3) chars, contains U+4E00** | the B28 FText trigger **inside a DataTable row**, i.e. reached through a container rather than off the actor directly |
| `RowLane` (on `FDumperTestTableRow`) | `TEnumAsByte<EDumperTestLane>`: `Lane_Left` · `Lane_Center` · `Lane_Right` (11 · 33 · 22) by row index mod 3 — `Row_000` is `Lane_Left` | **`[ENUMSLOT-ANY-NAME]`'s DataTable witness** — `walk_datatable_rows` must name each cell's enumerator. A TEnumAsByte column is a ByteProperty, whose UEnum sits one pointer before where an EnumProperty keeps its own; before build 3596 the row reader looked in the EnumProperty slot |

### Numerics, flags, layout

| field | value | check |
|---|---|---|
| `I8_Neg` | **-5** | the unit-tested boundary: Int8 yes / UInt8 no |
| `U8_Small` / `U8_Max` | 1 / **255** | NumericAll byte family; also the "is the result volume usable or does it drown the panel" UX judgement no test can make |
| `I16` / `U16` | -12345 / 54321 | |
| `I32` / `I64` | 1234567 / 8899001122334455 | |
| `F32` | **513.36** | the Round/Trunc/Ceil worked example |
| `F64` | 2718.281828 | |
| `bFlagA` / `bFlagB` / `bFlagC` | 1 / 0 / 1 | three bitfields in one byte — bool masks |
| `Grade` | `Elite` (=2) | enum with a **hole** at 3..6 (`Legend`=7), so index≠value cannot pass by accident |
| `WideGrade` | `Wide_Base` (=24000) | **Y15 step 6** — a **4-byte** EnumProperty (`enum class : int32`); `Grade` is `: uint8`, i.e. ONE byte, and cannot stand in. ⭐ A freeze targets `Wide_Target` (=16064), which **shares its low byte `0xC0`** with 24000 — so a 1-byte write leaves the field **bit-identical** and FAIL cannot be confused with "the write never landed". Byte 1 of 24000 is `0x5D`, non-zero, so a short write is not hidden by zero neighbours |
| `WideGuard` | `0x7F7F7F7F` | the **over**-wide-write guard ONLY. ⚠ It cannot detect a SHORT write — a 1-byte write leaves bytes +1..+3 of `WideGrade` itself stale and never reaches this field |
| `Probe_WideEnum` | `Wide_High` (`0x007F0000`) | ⭐ **L30's cooked witness, and it lives on the ASSET, not here.** The constructor leaves it `Wide_Zero`; `Content/UsmapProbe/BP_UsmapProbe`'s CDO sets it. That split is forced — unversioned serialization omits any property equal to its archetype, so a probe seeded in C++ writes NOTHING into the cook and two mappings then agree on an empty stream. `Wide_High` has **byte 2** set, so a 1-byte *and* a 2-byte misread both lose it |
| `Probe_AfterWideEnum` | `0x11223344` | L30's **alignment** witness. Declared immediately after the enum, so a consumer that reads a 4-byte enum as 1 byte starts here 3 bytes early and cannot return this. Without it the row is vacuous: a lone property proves a value, never an alignment |
| `Probe_Lanes` | `Lane_Left` · `Lane_Center` · `Lane_Right` (11 · 33 · 22) | ⭐ **L39's cooked witness** — the `TArray<TEnumAsByte<E>>` this zoo had nowhere. Also set on the BP CDO. Unsorted and non-contiguous so a wrong-stride read cannot reproduce the sequence. `EDumperTestLane` is UNSCOPED, so its members are stored bare (`Lane_Left`) — the control arm for `[USMAP-ENUM-NAME-QUALIFIED]`, whose fix strips the prefix a scoped enum carries |
| `Probe_AfterLanes` | `0x44556677` | L39's **alignment** witness, for `Probe_AfterWideEnum`'s reason. A different constant, so a shift from one guard onto the other cannot hide |
| `Probe_RawBytes` | 11 · 33 · 22 | ⭐ **L39 step 3's CONTROL, and the same three bytes as `Probe_Lanes` on purpose.** Identical values, different declared inner type, one object — so a consumer rendering one as enumerator names and the other as numbers is reading the descriptor, not guessing from the bytes. ⚠ They are not the same LENGTH in the cook and must not be expected to be: a ByteProperty with an Enum is not bulk-serializable, so the lanes are written one FName each |
| `Probe_AfterRawBytes` | `0x778899AA` | the control's own alignment witness — three distinct guards, so a shift from any one onto another cannot look like a correct read |
| `FixedArr` (8 elements) | 100..800 | `ArrayDim > 1` — a different property shape from TArray |
| `Health` — `BaseValue` / `CurrentValue` | Base 100, Current ticking | nested StructProperty in GAS-attribute shape → also the "Flatten GAS attributes" CE-export toggle |
| `EmptyBasePayload` → `Description` | A7EmptyBase | ⭐ **audit A7's only vehicle.** `FDumperTestBracketPayload : FDumperTestEmptyBase` — an empty native USTRUCT whose `PropertiesSize` UE reports as **1**, so the child's offset-0 field falls below the SDK emitter's `Offset >= superPropsSize` floor and used to be replaced by `Pad_0000`. Measured 2026-09-05: **no** installed title supplies this shape (EVERSPACE 2, 3,808 loaded classes → zero structs with `PropertiesSize == 1`). Expect base `props_size 1` / `own_props_start -1`, child `super_props_size 1` / `own_props_start 0`, and **no leading pad** in the exported header |
| `Payload` → `PayloadText` / `PayloadString` / `PayloadValue` | 統一言語, same as FString, 909090 | Related Objects edge · Locate-in-GWorld through a pointer · Solide force-to-null (strong ptr, so allowed) |
| `RawInt` / `RawFloat` / `RawDouble` | 0x5A5A5A5A / 777.75 / 31415.926535 | **not** UPROPERTY — the interior holes "Guess What" and the Native-C scan must find |
| `F32_Ticking` / `F64_Ticking` | start 1000.5 / 20000.125 | the only float and double that **move** — see the temporal table below |
| `RawInt_Ticking` / `RawFloat_Ticking` / `RawDouble_Ticking` | start 700000 / 300.25 / 50000.5 | **not** UPROPERTY *and* they move — a Native-C scan that can be refined, which the static three above cannot support |

### Batch 2 additions (2026-09-06) — soft/lazy pointers, deep containers, Linie, dinput8

Ten fixtures added in one packaging cycle, each closing a register row that had no host.

| field | value | check |
|---|---|---|
| `Soft_Mesh` | `/Engine/BasicShapes/Cube.Cube` | **A1, UI leg.** A `TSoftObjectPtr`. Its value must render as a PATH starting with `/`. ⚠ A ctor/BeginPlay soft reference is **not** a cook dependency — the acceptance is that the path reads back, never that the asset was cooked in |
| `Arr_SoftMesh` | Cube · Sphere · Cone, then **one default** | ⭐ **The CE leg lives HERE, not on the single pointer.** `soft_path_offset` is only emitted by the array block on the wire, and the CE XML exporter only recognises `ArrayInnerType == SoftObjectProperty` — so Copy CE XML must come from an **instance walk** of this field, PackageName leaf at `<Address>+8</Address>`. Element [3] is the `(none)` control |
| `Arr_LazyPtr` | three spawned holders | **A1, lazy stride.** ⛔ Do **not** check the log line — it is circular (the ElementSize it prints is re-derived from the version guess under test). Check the **element values**: three DIFFERENT valid GUIDs. The old-stride failure fingerprint is a repeated `{C0000001-D0000001-FFFFFFFF-FFFFFFFF}` |
| `Arr_MulticastDelegates` | **2 elements; [0] EMPTY, [1] BOUND** to `D4b_OnPingProbe` | ⭐ **D3 / D3b — the only `TArray<multicast delegate>` here** (added 2026-09-08; [1] bound 2026-09-09). Two rows ride on it. **D3**: an element whose inner `TArray<FScriptDelegate>` header cannot be **read** must say `???`, not the affirmative `(0 bindings)` — three-state, rig `tools/verify/d3_delegate_array_unread.py`. **D3b**: the element STRIDE. `sizeof(FMulticastScriptDelegate)` is 16 in Shipping and **24** in a checked build, and the reader hardcoded 16. ⛔ Both elements were empty until 2026-09-09, which made that **unfalsifiable** — a right-stride and a wrong-stride read of zeros are the same string. With [0] empty and [1] bound, a 16-byte stride reads [1] from inside [0] and reports both empty. Rig: `tools/verify/d4b_delegate_pad.py` |
| `Arr_Delegates` | **2 elements; [0] EMPTY, [1] BOUND** to `D4b_OnPingProbe` | ⭐ **The SIXTH D4b site** (added 2026-09-09). The only `TArray<FScriptDelegate>` here — `Ubel::ReadDelegateArrayElements` had **no host at all**, and carried all three defects this file was swept for at once: an IGNORED `elemSize` parameter, a locally computed `8 + sizeof(FName)` stride, and both `Macht::ReadSafe` returns dropped. ⚠ An array's inner `FDelegateProperty` stores the STANDALONE `TScriptDelegate<FNotThreadSafeDelegateMode>`, which DOES carry the access detector — unlike a multicast's invocation-list elements. So the element stride is 24 on a checked build, not 16. `[0]` empty / `[1]` bound for the same reason as the row above |
| `OnActorHit` *(inherited)* | **BOUND** to `D4_OnActorHitProbe` in `BeginPlay` | ⭐ **D4 — the only BOUND `MulticastSparseDelegateProperty` here** (added 2026-09-08). All 16 sparse delegates on this actor previously read `(sparse, unbound)`, so `bIsBound == 0`, Ubel rejected before `Aura::WalkSparseDelegateBindings` was ever called, and the state the walker gets wrong — **located, but its InvocationList unreadable**, which used to render as the affirmative `(0 bindings, sparse)` — was unreachable on any host. The handler is deliberately EMPTY: an actor that reacted to being hit would change every other row that shares this fixture |
| `Multicast_Inline` | **BOUND** to `D4b_OnPingProbe` | ⭐ **D4b — the only non-array `MulticastInlineDelegateProperty` here** (added 2026-09-09). Ubel's single-field multicast reader had no host on this fixture at all, so it had never met a build where the `InvocationList` starts at +8 instead of +0. Bound deliberately: an unbound one reads `(0 bindings)` at either offset and proves nothing |
| `Del_Unicast` | **BOUND** to `D4b_OnPingProbe` | ⭐ **D4b — the only `DelegateProperty` here** (added 2026-09-09). ⚠ A standalone `FScriptDelegate` is `TScriptDelegate<FNotThreadSafeDelegateMode>` and **is** padded by the access detector, unlike a multicast's invocation-list elements, which are the `...NotChecked...` variant and never are. Our comments call both "FScriptDelegate"; this row is the host that tells them apart. Expect `DumperTestActor_*::D4b_OnPingProbe`, not `(unbound)` |
| `LazyAnchors` | the same three actors | GC roots. A `TLazyObjectPtr` does not keep its target alive, so without these the row would measure a dangling read |
| `Deep_Buckets` → `Subs` → `Leaves` | empty until `A9_BuildDeepContainers(300,300,300)` | **A9.** Three levels, because a flat 500×500 cannot work: every container is clamped at 256 *before* the budget is consulted, so 500×500 visits 65,792 elements. Three levels gives ≈16.8M against a 50,000 budget — a ~335× ratio, measurable on a wall clock. **Negative control `(30,30,30)`** = 27,930 visits, under budget, so every leaf must be reached. ⚠ Compare deep-on vs deep-off TIME; `scanned_objects` has no discriminating power on a one-object fixture |
| `Arr_TuneBlocks` → `BlockName` · `Tunes` | 3 blocks × 5 ints | **Multi-`[N]` drill.** `Arr_TuneBlocks[2].Tunes[4]` must read **7204**; a parser that resolves only the last `[N]` lands on 7104 and is visibly wrong. ⚠ The outer container must stay a `TArray` — a top-level `TSet`/`TMap` of structs has its element direct-fields collected by neither capture path |
| `FrameCountReflected` | mirrors `FrameCount` each Tick | **Linie's denominator.** `GetFrameCount()` is not a UFUNCTION and `FrameCount` is deliberately not a UPROPERTY, so neither is reachable over the pipe — which left the cadence rows with nothing to divide by ⛔ **It was DEAD until 2026-09-16** (`[FIXTURE-FRAMECOUNT-DEAD]`): `Tick` incremented the private `FrameCount` and never wrote this one, so the denominator read **0** forever while this row and the header both claimed the mirror. Measured before the fix: `TickCount` 97 → 100 over 3 s with this stuck at 0; the 5.8 fixture's own copy ticked, which is the control |
| `HolderHealth` (on `ADumperTestHolder`) | `BaseValue` 100, `CurrentValue` in **five buckets** | ⭐ **Class Pivot grouping / Suggest Targets.** Deliberately NOT distinct per instance: `HolderValue` already is, and a unique key gives 300 groups of 1, which proves a key is applied but not that grouping is useful. `Spawn_Holders(300)` then gives many instances in few groups — the shape a real game's HP/team/state field has |
| `Arr_Name` | `NameA` · `NameBB` · `NameCCC` | Three FNames of deliberately different lengths, so any future FName-stride question has a subject whose entries cannot be confused by size |

**And two that are not fields at all:**

* **`dinput8` import.** `DumperTest.Build.cs` links `dinput8.lib` **and `dxguid.lib`** (the latter is
  not optional — `IID_IDirectInput8W` lives there), and `UDumperTestSubsystem::Initialize` makes one
  real `DirectInput8Create` call so the optimizer cannot drop the import. Reading the import table of
  all 16 installed UE shipping exes had found **not one** importer of `dinput8.dll`.
  ⚠ **Verify offline before packaging**: `uv run python tools/pe/pe_imports_exports.py <exe>` must list
  `DINPUT8.dll`. Expected in `init-0.log` once the proxy is deployed:
  `Loaded real dinput8.dll: …` — ⛔ **not** `lazily forwarded N/N exports`, which only the dxgi and
  winmm flavours print.
* **`-DumperTestStarveVM`** reserves a ±2 GB window around the module. MinHook itself searches only
  **±1 GB** for a trampoline (`MAX_MEMORY_RANGE 0x40000000`, `vendor/minhook/src/buffer.c:36`), so the
  reservation over-covers it `[VND583-DOC MH-6]`, and `MH_CreateHook` fails with
  `MH_ERROR_MEMORY_ALLOC`. (MinHook's other install-failure code is `MH_ERROR_UNSUPPORTED_FUNCTION`,
  `hook.c:643`: a prologue its trampoline cannot relocate. Starving memory does not reach it.) This is the intermittent failure four shipped behaviours depend on and none has
  ever been observed. ⛔ It is a **switch, not a UFUNCTION**: an invoke is drained from inside the
  already-installed detour, so by the time a UFUNCTION could run the hook has already succeeded.
  `Hook_ReleaseTrampolineVM()` is the recovery half. ⚠ Call it within **~40 s** (8 attempts × 5 s
  cooldown) or the retry ladder is spent and `hook RECOVERED on attempt N` can never appear.

### InvokeGate (2026-09-15) — hosts for the invoke paths' unwritable-param gate

Added for FIX PASS live check **L10** (`[P3-INVOKE-Y11-CEFORM]`, `[P3-INVOKE-STRUCT-FSTRING]`). No
UFUNCTION on this fixture took a `TArray`, a delegate, an `FText`, or a struct with an `FString`
member, so the gate had no host short of borrowing an engine library function whose effect cannot be
read back. Six `InvokeGate_Take*` UFUNCTIONs now take exactly those (a seventh, `InvokeGate_TakeMulticast`,
was added on 2026-10-27 for a multicast delegate), and **record what they
received two independent ways**: the reflected fields below (read them over the pipe), and one line
per call appended to the file named by `InvokeGate_LogPath`.

| field | value | check |
|---|---|---|
| `InvokeGate_LogPath` | absolute path, set in BeginPlay | ⭐ **Read it, never guess it.** A Shipping package may resolve `Saved\` under `%LOCALAPPDATA%` rather than beside the exe. Written with `FFileHelper`, **not `UE_LOG`**, which compiles to nothing in Shipping. Every line carries `pid=` and `frame=`; the file is appended across sessions, so filter by pid. BeginPlay writes a `session start` line |
| `InvokeGate_ArrayCalls` · `InvokeGate_DelegateCalls` · `InvokeGate_TextCalls` · `InvokeGate_StructCalls` | 0 | Bumped **first**, before the argument is read, by `InvokeGate_TakeIntArray` / `…Ref`, `InvokeGate_TakeDelegate`, `InvokeGate_TakeText`, `InvokeGate_TakeStruct` / `…Ref`. Each function also **returns** its counter. ⭐ An absence claim ("the refused FIRE sent nothing") is only valid beside an accepted FIRE in the same session that DID move the same counter |
| `InvokeGate_LastArrayNum` · `InvokeGate_LastArrayData` | -1 until called | `Num()` and the raw `Data` pointer as numbers, never dereferenced. The empty array reads `0` / `0` |
| `InvokeGate_LastDelegateBound` | -1 until called | `IsBound()` as 0/1. Safe on a zeroed `FScriptDelegate`: serial 0 resolves to null without a dereference |
| `InvokeGate_MulticastCalls` · `InvokeGate_LastMulticastBound` | 0 · -1 until called | Added 2026-10-27 for `[CT-MULTICAST-PARAM-PAD]`. `InvokeGate_TakeMulticast` bumps the counter first and returns it, then records `IsBound()` as 0/1. It is a plain `UFUNCTION()`, not BlueprintCallable: UHT drops Blueprint support for a multicast parameter, so a native function is the only host. `tools/verify/ct_delegate_param_live.py --case multicast` passes it the actor's own bound `Multicast_Inline` |
| `InvokeGate_LastHead` · `InvokeGate_LastTail` · `InvokeGate_LastLabelNum` · `InvokeGate_LastLabelData` | -1 until called | The struct host's receipt. `Head` and `Tail` (on `FDumperTestInvokeProbe`) are the **control**: they must arrive exactly as typed while `Label` between them arrives as the all-zero empty FString — `Num` 0, `Data` 0. A zeroed buffer would pass the string half by accident; a Head/Tail that also read 0 would mean nothing was written at all |

⚠ **By-value and const-ref both exist for the array and the struct, deliberately.** Through
ProcessEvent a by-value param is **copied** out of the params buffer (`P_GET_TARRAY` / `P_GET_STRUCT`),
and copying a `TArray` or `FString` whose `Num` is 0 never reads `Data` — so the by-value callee sees a
clean null even if the buffer held garbage. The const-ref variant (`P_GET_*_REF`) aliases the buffer, so
**its** recorded `Data` is what the dumper actually wrote. Check whether the running game flags a
const-ref param as `out` before choosing one: UHT may set `CPF_OutParm` on a const reference, and the
invoke dialog treats `out` params differently.

⛔ **`InvokeGate_TakeText` never reads its argument.** A zeroed `FText` has no `TextData`, and every
accessor dereferences it. It only counts.

### L12 / L29 / L44 hosts (2026-09-16) — a non-intrusive optional, a string array, two container inners

| field | value | check |
|---|---|---|
| `Opt_Str_Unset` | never assigned | **L12 step 3, the 5.4 half.** On 5.3/5.4 a string optional is **non-intrusive** (a trailing `bIsSet`), so a reader that trusts the build-530 sentinel arms reports this as a SET empty string. It must read `(unset)`, never `""` |
| `Opt_Obj` | seeded to `LazyAnchors[0]` in BeginPlay | ⭐ **L12 step 1.** `TOptional<TObjectPtr<AActor>>`, non-intrusive unless `CPF_NonNullable`. Three states, and the two that discriminate are only reachable through the mutators: `Opt_ResetObject()` writes **no value bytes**, so a value-derived reader still publishes the old actor and a drillable stale pointer (it must read `(unset)` with no →), and `Opt_SetObjectNull()` is SET-and-null, which the same reader calls `(unset)` (it must read `(set: null)`). `Opt_SetObject()` returns to the start. **Step 4:** while reset, Find Refs to that actor must NOT hit this field; once set, the hit is back |
| *(no container optional)* | — | ⛔ **L12 step 2 has no 5.4 host at all, measured 2026-09-16:** UE 5.4's UHT REFUSES `TOptional<TArray<int32>>` as a UPROPERTY — *"The type 'TArray<int32>' can not be used as a value in a TOptional"*. The row's container half is therefore undeclarable here, not just behaviourally 5.5+; it waits for the 5.8 port |
| `Arr_Str` | `StrElemAlpha` · `StrElemBetaBeta` · `StrElemGammaGammaGamma` · one EMPTY element | **L29** (`[W5-STRARRAY-ELEMENTS]`). Deliberately different lengths so an element read at the wrong stride cannot look plausible; the empty fourth element is the `""`-is-not-missing control. Live Walker must show each element's text (before B23b the drill showed the 16-byte header's hex with an empty value), and Export CSX must give each a Unicode String child |
| `Arr_StrRows` → `Text` · `Num` · `Note` | `RowStrAlpha` / `5101` / `RowNoteAlpha`, then `RowStrBetaBeta` / `5102` / `RowNoteBeta` | **L28**, `[W5-CEXML-FSTRING]`'s fourth entrance: a struct-ARRAY element with a string MEMBER, which the broken exporter wrote as an empty placeholder folder. ⚠ A NEW struct type on purpose — widening `FDumperTestStat` would have moved every offset the `Arr_Struct` rows quote. `Note` exercises the FText arm folded into the same fix; `Num` is the control, a plain scalar beside the string members. Two elements, so a wrong stride shows the wrong text instead of the right one twice |
| `Arr_SoftClass` | `DumperTestHolder` · `DumperTestDerivedHolder` · default | **L44 step 2**, the `TSoftClassPtr` inner. The SDK header must spell the element type, not `uint8_t`. Element [2] is the `(none)` control |
| `Arr_FieldPath` | paths to `TickCount` and `FrozenInt` | **L44 step 2**, the `TFieldPath` inner — two DIFFERENT properties, because one repeated name reads the same at a right and a wrong stride. `Arr_LazyPtr` and `Arr_Delegates` already cover the other two inner types the header declared as `uint8_t` |

### L58 / L48 hosts (2026-09-22) — a stealth meter on the pawn, and a cross-object sparse binding

Added because the 2026-09-22 LOW-row survey found both rows unreachable on this fixture
(`docs/fixpass-low-live-plan.md`).

| field | value | check |
|---|---|---|
| `StealthDetection` (on `UDumperTestStealthComponent`, attached to the player pawn) | climbs `0` → `1` over ten seconds, then wraps | ⭐ **L58 step 1** (`[A4-STEALTH-PRIME]`). Teleport → Stealth → **Detect** must now find it (the pawn's related objects; name scores on *stealth* and *detect*). Then Hold @0, restart the UI with the game running, reconnect: the card reads *Holding @0*, and Reset releases it. The game rewrites the meter every frame, so the hold is a real contest |
| `StealthWrites` | counts the frames the game wrote the meter | The writer's liveness while a Hold runs — a frozen count would mean the hold wins only because nothing else writes |
| `StealthComp` (on `ADumperTestActor`) | null until the first frame with a player pawn | A handle to the component above. The pawn's `InstanceComponents` is what keeps it alive and what the related-object walk follows |
| *(no field)* `DumperTestSparseListener` | a rooted transient `UDumperTestSparseListener`, bound to `OnActorBeginOverlap` | ⭐ **L48 step 1's listed half** (`[P1-SPARSEDELEGATE-REFS]`). Find References on the listener must list `DumperTestActor_0`'s `OnActorBeginOverlap` binding. It is referenced by NOTHING else — not an actor (no level array holds it), not a UPROPERTY (rooted instead). D4's `OnActorHit` self-binding is untouched and still reads *(1 sparse binding)* |

### VND583-06 host (2026-09-24) — a weak pointer to a GARBAGE actor, opt-in

Added because no title here holds a weak reference to a destroyed-but-not-yet-collected object
long enough to walk it, and VND583-06 is exactly that state.

| field | value | check |
|---|---|---|
| `WeakToGarbage` (TWeakObjectPtr<AActor>, on `ADumperTestActor`) | with **`-DumperTestWeakGarbage`**: every 5 s, a fresh `AActor` that Tick spawns and at once `Destroy()`s; null without the switch | ⭐ **VND583-06**. `UWorld::DestroyActor` → `MarkAsGarbage` sets `RF_MirroredGarbage` (0x40000000) in `UObject+0x08` and the item's Garbage bit at once, and the object stays until the next GC purge (~61 s). So it RESOLVES (index, slot and serial match) to an object UE's `Get()` refuses: `walk_instance` must show `Actor_N (Actor) [garbage]` (a build before the fix shows the plain `Actor_N (Actor)`). For up to 5 s per GC cycle it reads `null (stale)` instead |
| `WeakToGarbageCount` | garbage targets given so far; 0 without the switch | the switch took, and the clock runs |

⚠ **Opt-in on purpose.** A spawn + destroy every 5 s churns GObjects slots and serial numbers under
the rows that measure exactly those (`Spawn_RecycleChurn`, `Spawn_LastRecycledAddr`). Launch with
`uv run python tools/verify/launch_dumpertest.py shipping --idle --extra=-DumperTestWeakGarbage`.

### Review 7 hosts (2026-09-25) — TOptional weak / soft / lazy, and a container nested in a struct

Appended to `ADumperTestActor` (after every existing member, so no earlier field moved) for the Review 7 live checks
(`docs/archive/review7-live-plan.md`). UHT accepted every `TOptional` below on 5.4 (the container optional stays refused).

| field | value | check |
|---|---|---|
| `Opt_Weak_Null` | set, `{0, 0}` (Emplace(nullptr)) | **R7-B-02**: reads `null` (a pre-fix build said `(stale)`) |
| `Opt_Weak_Live` | set, this actor | control: `DumperTestActor_… (DumperTestActor)`, untagged |
| `Opt_Weak_Garbage` | with **`-DumperTestWeakGarbage`**, re-pointed with `WeakToGarbage` every 5 s; unset without it | **R7-B-04**: `Actor_N (Actor) [garbage]`, the same N as `WeakToGarbage` |
| `Opt_Weak_Stale` | with the switch, set ONCE to the first garbage target | **R7-B-02**: `null (stale)` after the first GC purge (~61 s) |
| `Opt_Soft` | set, `/Game/R7S1/NotCooked.NotCooked` (never loaded, never `Get()`) | **R7-S1**: reads the path, never `null` |
| `Opt_SoftClass` | set, `/Script/Engine.Pawn` | **R7-S1**: reads the path |
| `Opt_Lazy` | set, GUID `{11111111-22222222-33333333-44444444}` | **R7-S1**: reads the GUID |
| `Opt_Soft_Unset` | unset | control: `(unset)` |
| `NestedBag` → `PairsA` / `PairsB` (`TMap<int32,int32>` in `FDumperTestNestedBag`) | empty until **`S11_SetNestedBag(Count)`** (SET semantics, unclamped; 0 empties) | **R7-S11**: an Instance Finder CE XML export resolves them through the struct at the Array Limit (300 pairs at 256 → `PairsA (256 of 300), PairsB (256 of 300)` disclosed); 20000 pairs at 16384 push the export past its 60,000-entry cap -- ⚠ only since **R7-X6**: before it the map emitter never checked the cap and copied 98,890 entries unflagged |

Package identity recaptured the same day (`package-identity.json`); the PE hash changed, so snapshot, bookmark and
teleport-coordinate data keyed by the old hash is orphaned, as after every repackage.

### VND584-01 hosts (2026-10-26) — an invoke's weak parameter, and a struct parameter holding a soft member

Two `UFUNCTION()`s appended to `ADumperTestActor`, and the struct the second takes. No engine library takes a weak
parameter or a struct holding a soft one (`KismetSystemLibrary::Conv_SoftObjectReferenceToObject` covers a plain soft
one), so these exist only to be invoked. UHT 5.4 accepts the `TWeakObjectPtr` parameter. All three configs were
repackaged; their PE hashes changed. The rig is `tools/verify/vnd584_invoke_object_params.py`.

| function | parameter | check |
|---|---|---|
| `Vnd584_EchoWeak(TWeakObjectPtr<AActor> Target)` → `AActor*` | `Target` = a picked actor | **VND584-01**: returns that actor. A pre-fix DLL wrote the address into the weak pair, so it returned null while ProcessEvent said OK |
| `Vnd584_EchoSoftSpec(const FDumperTestSoftSpec& Spec)` → `UObject*` | `Spec` → `Count` (`int32`) = 3, `Icon` (`TSoftObjectPtr<UObject>`) = a picked actor | **VND584-01**: returns that actor -- a soft MEMBER of a struct parameter is converted too |
| `Vnd584_EchoWeakRef(const TWeakObjectPtr<AActor>& Target)` → `AActor*` | `Target` = a picked actor | **VND584-01**: returns that actor. A const reference is CPF_OutParm, so its thunk reads the caller's block -- the shape that shows on 5.4 (before UE 5.8 the by-value form above loses the pointer in the engine itself) |
| `Vnd584_CallIface(const TScriptInterface<IDumperTestIface>& Target)` → `int32` | `Target` = `Vnd584_IfaceActor` (an `ADumperTestIfaceActor`, spawned in BeginPlay, implementing the native `IDumperTestIface` in C++) | **VND584-04**: returns 584 -- the interface half is the object + its PointerOffset. A pre-fix DLL sent the object half only, so `Target` read as null and it returned -1 |
| `IDumperTestIface::Vnd584_IfaceMagic()` → `int32`, invoked by NAME on `Vnd584_IfaceActor` | -- | **VND584-04**: found through the class's implemented interfaces (it lives only on `UDumperTestIface`) and returns 584; a pre-fix DLL answered "Function not found" |

### Blueprint-made fields, a composite table and a signed byte in a struct (2026-12-30)

Appended to `ADumperTestActor`; all three configs repackaged. The Blueprint half is assets, written by
`make_blueprint_fields.py` (run it once the editor target is compiled, then repackage): UHT takes ASCII names only, and
the bool a Blueprint class declares is a whole byte.

| field | value | check |
|---|---|---|
| `Text_Table` · `Text_Plain` (Shipping only, 2027-01-01) | `From the table 54` (string table `DT54Table`, key `Line`), `Not from a table 54` | `[FTEXT-DISPLAYED-2026-12-23]`: a string-table text on UE 5.4 |
| `Int8Box` · `Arr_Int8Box` (`FDumperTestInt8Box`: `Low`, `High`, `After`) | `-7` `250` `4177`; `[0]` the same, `[1]` `-128` `128` `4177` | `INT8-PREVIEW`: the one-line preview shows `Low` negative and `High` not |
| `Table_Composite` | a `UCompositeDataTable` whose parent is `Table_Small`: the same 8 rows | A UDataTable subclass is walked as a table |
| `BpFieldActors` | one `BP_FieldsA_C`, one `BP_FieldsB_C` | Two sibling classes under AActor with a variable of one name |
| `Shared` on each | `11.0` on A, `22.0` on B | A field search or a Force for one class leaves the other alone |
| `BP_FieldsA.bBpFlag` · `BP_FieldsB.bBpFlag` | true | `[SOLIDE-NATIVE-BOOL]`: a whole-byte bool of a Blueprint; reads 01 or 00, never FF |
| `生命值` on each; `能力` (struct `屬性`) on A | `4177` / `4178` | `[UBEL-ASCII-FIRSTCHAR]`: property and struct names that start with a Chinese character are listed |
| `BP_ThirdPersonCharacter.bInvincible` | false | `[SOLIDE-NATIVE-BOOL]`: God Mode takes it for a protection flag |

### DumperTest58 (2026-09-16) — the 5.5+ half of the optional family, and ONLY that

⛔ **`DumperTest58` is NOT a copy of this zoo, deliberately.** Two copies of every acceptance value
is two places for them to drift. It carries only what 5.4 **cannot host**, measured rather than
assumed: UE 5.4's UHT refuses `TOptional<TArray<int32>>` outright (*"The type 'TArray&lt;int32&gt;' can
not be used as a value in a TOptional"*), and string / name optionals are **non-intrusive** before 5.5.
Sources: `tools/ue-sample/DumperTest58/Source/DumperTest58/` (mirrored from `D:\Unreal Projects\DumperTest58`).

**DumperTest59** (UE 5.9.0-preview-2, 2026-12-01) is this project under another name, with no mirror of its own:
`uv run python tools/ue-sample/clone_project.py --from DumperTest58 --to DumperTest59 --engine 5.9` makes it, then
`repackage.py --engine 5.9 --project DumperTest59 --configs Shipping,Development`. To change it, change this one and
clone again. Every value below holds there with `58` read as `59` in the type names only.

⚠ The class is `ADumperTest58Actor`, spawned by `UDumperTest58Subsystem` into every game world, and it
is **named differently from the 5.4 actor on purpose** — a session points the dumper at a class by
name, and two `DumperTestActor`s on two engines is how a run reports the wrong fixture's values.

| field | value | check |
|---|---|---|
| `Opt_Arr_Set` · `Opt_Arr_Unset` | `5801` · `5802` · `5803`, and never assigned | ⭐ **L12 step 2**, the case 5.4 cannot declare. Intrusive from 5.5: **no trailing flag**, so a walker reading `field + innerSize` reads the next property instead. Mutators `Opt_SetArray(N)` / `Opt_ResetArray()` move it at runtime |
| `Opt_Arr_Neighbour` | `0x7F` | ⭐ **The neighbour that makes step 2 falsifiable.** A wrong walker reads this field's first byte as the optional's `bIsSet`; seeded non-zero, because with a zero neighbour a right and a wrong read of an unset optional agree |
| `Opt_Str_Set` · `Opt_Str_Unset` | `Opt58StringPresent`, and never assigned | **L12 step 3 on 5.8** — the intrusive sentinel, where 5.4's copy is non-intrusive |
| `Opt_Name_Set` · `Opt_Name_Unset` | `Opt58NamePresent`, and never assigned | Hosts for `[A2-TOPTIONAL-VALUESCAN]` and `[A2-SENTINEL-OVERREAD]`, both 5.5+: an intrusive optional whose value is **8 bytes** (12 under case-preserving names), not 16 |
| `Opt_Struct_Set` · `Opt_Struct_Unset` | `Tag` `58001` with the actor in `Obj` and in `Objs`, and never assigned | `[A2-TOPTIONAL-STRUCT-DESCENT]` — a reset struct optional must report neither the pointer nor the array |
| `Opt_Two_Both` · `Opt_Two_InnerReset` · `Opt_Two_OuterReset` · `Opt_Two_Unset` (`TOptional<FDumperTest58OptOuter>`: `In`, an optional `FDumperTest58OptInner`; `Near`, an optional pointer; `Tag`) | outer / inner `Tag` `58010`/`58011`, `58020`/`58021`, `58030`/`58031`, none; every pointer is `Anchor` | `[REFS-OPTIONAL-IN-OPTIONAL-2026-12-23]` (added 2026-12-23, after every other member) — Find Refs to `Anchor` and a Value Search must take `Both` only, plus the outer `Tag` of `InnerReset`. `s6_optionals.py two` |
| `Opt_Places` (`TArray<FDumperTest58OptPlace>`: `Number`, its own index; `Out`, an optional `FDumperTest58OptOuter`) | `[0]` nothing, `[1]` `58040`/`58041`, `[2]` `58050`/`58051` with `In` and `Near` reset | The same inside an array's element, for a Deep search and Find Path. `Opt_MovePlaces()` grows it until its buffer moves; `[0]` to `[2]` stay |
| `Str8_Plain` · `StrA_Plain` | `Utf8Plain58` · `AnsiPlain58` | `[VND9-02]` `[VND9-04]` (added 2026-12-30, after every other member): `FUtf8String` / `FAnsiString`, one byte a character |
| `Opt_Str8_Set` · `Opt_Str8_Unset` · `Opt_StrA_Set` | `Utf8Optional58`, never assigned, `AnsiOptional58` | `[VND9-04]`: decoded inside an optional |
| `Arr_Str8` · `Arr_Narrow` (`FDumperTest58NarrowRow`: `Number`, `Text8`, `TextA`) | `Utf8Elem0` `Utf8Elem1`; row i is `i`, `Utf8Row<i>`, `AnsiRow<i>` | `[VND9-04]`: an array element and a struct array's member, in the preview and in a value search |
| `Soft_Anchor` (`TSoftObjectPtr<AActor>`) | `Anchor` | `[VND9-01]`: reads `<map>.<map>:PersistentLevel.<the anchor's name>` |
| `Opt_Kind` · `Map_NameToKind` | `Beta`; `KindA` = `Alpha`, `KindG` = `Gamma` | `[A4-USMAP-CONTAINER-ENUM]` (added 2026-12-31, after every other member): an `enum class` inside an optional and as a map's value |
| `Opt_ByteKind` · `Map_NameToByteKind` (`TEnumAsByte<EDumperTest58ByteKind>`) | `DT58BK_Two`; `ByteO` = `DT58BK_One`, `ByteT` = `DT58BK_Three` | The same with an old-style enum, which the property holds as a byte with the enum beside it: a USMAP export must name the enum |
| `Map_StrToRecord` (`TMap<FString, FDumperTest58SnapStruct>`) | `Rec One` with `A` `58101`, `Rec Two` with `A` `58102` | `[W5-CEXML-FSTRING]`: a string key inside a record Copy CE XML flattens |
| `Text_Table` · `Text_Plain` | `From the table 58` (string table `DT58Table`, key `Line`), `Not from a table 58` | `[FTEXT-DISPLAYED-2026-12-23]`: a string-table text shows as displayed |
| `Opt_Obj` + `Anchor` | seeded to `ADumperTest58Anchor` (`AnchorIndex` `58000`) | **L12 steps 1 and 4** on 5.8. Non-intrusive on every version. `Opt_SetObject()` / `Opt_ResetObject()` / `Opt_SetObjectNull()` reach the three states; `Reset()` writes no value bytes, and set-to-null is still *set* |
| `FrameCountReflected` | counts Ticks | Liveness, as on 5.4: a frozen count separates "the fixture never spawned" from "the engine is not ticking" |
| `Opt_Tail` (on `UDumperTest58OptTail`) | `Opt58TailName`, on every instance `OptTail_Spawn` creates | ⭐ **L86** (`[A2-SENTINEL-OVERREAD]`, added 2026-09-22). An intrusive `TOptional<FName>` as the object's LAST eight bytes. Value Search → FName → Exact `Opt58TailName` must hit EVERY instance; pre-fix, the gate's 16-byte read ran past the object and missed exactly the instances that end at an unreadable page |
| `Pad_A` · `Pad_B` | layout filler, never written | Put the optional at the end of a 64-byte object, a size that divides the allocator's blocks so the last slot of each block ends on the block edge |
| `OptTails` · `OptTail_EdgeObjs` | every spawned instance · those at an unreadable page edge when spawned | Created ON DEMAND by `OptTail_Spawn(MaxObjects, WantEdges)`, never in BeginPlay. ⚠ Edge status is measured at spawn and can change as the process allocates, so the rig re-measures before it scans |
| `OptTail_Total` · `OptTail_Edges` | counts | How many were made, and how many ended at an unreadable page. Zero edges after the cap means the row is still unreachable on this run — say so, do not close it |
| `OptTail_ObjectSize` · `OptTail_FieldOffset` | the compiled layout, measured from the first instance | The host is valid only while `OptTail_FieldOffset` + 8 == `OptTail_ObjectSize` |

#### The call-trace chain (2026-10-07) — `[LIVEFUNCS-TIMELINE-2026-10-04]`

⚠ **Not a 5.5+ property, the one exception to "only what 5.4 cannot host".** It is here because 5.8 is the last
engine version, so its share of games will grow, and the maintainer asked for the trace's scenarios on 5.8
(2026-10-07). The stock templates' ProcessEvent traffic is flat — every call a root — so a ticked scope had
nothing under it to show.

| field | value | check |
|---|---|---|
| `TraceNest_Outer` → `TraceNest_Inner` → `OnTraceNestLeaf` → `TraceNest_Leaf` | one round every `TraceNest_PeriodSeconds` (`0.5` s), from a timer | Three **nested** ProcessEvent calls per round on the game thread: Outer and Inner are dispatched by name through ProcessEvent, and a dynamic broadcast reaches each binding through ProcessEvent. ⚠ Not BlueprintNativeEvents: UHT's thunk calls `_Implementation` directly when the owning class is native, so the first package's chain reached the hook only at Leaf (measured 2026-10-07). Live Funcs with Trace on and `TraceNest_Outer` ticked: every root of the trace is `TraceNest_Outer` (flagged the scope root), with `TraceNest_Inner` under it and `TraceNest_Leaf` under that, about two rounds per second of recording. `tools/verify/livefuncs_trace_live.py` ticks the function with the most nested calls, which is one of these |
| `TraceNest_Rounds` · `TraceNest_Leaves` | counts | Equal unless a link of the chain is broken; a trace's round count can be checked against them |

**Parameter snapshots** (`[LIVEFUNCS-STEP2]`, 2026-10-07). On their own timer, so `TraceNest_*` keeps step 1's
counts. Every argument of `SnapProbe_Call` is a fixed function of the round `R`, so a decoded snapshot is checked from
its `Round` alone. The parameter block is built the engine's way, from the function's own properties, so the layout
under test is UHT's. `tools/verify/livefuncs_snap_live.py` is the rig; `--fixture-check` says whether a package carries
the probes at all.

| field | value | check |
|---|---|---|
| `SnapNest_Outer` → `SnapProbe_Call`, then `SnapProbe_Call` alone | one round every `SnapNest_PeriodSeconds` (`0.5` s), from a timer, both with the same `R` | Tick `SnapNest_Outer` and choose `SnapProbe_Call`: per round one call **in scope** (under Outer) and one **lone** |
| `SnapProbe_Call` inputs | `Round = R`, `F = R + 0.5`, `D = R × 0.25`, `bFlag = R odd`, `Kind = R % 3` (`EDumperTest58SnapKind` Alpha/Beta/Gamma), `Tag = SnapTag_<R % 3>` (Number `R % 3 + 1`), `Label = "Label<R>"`, `Values = {R, R+1, R+2}`, `Who` = `Soft` = the Anchor, `V = (R, -R, 0.5)`, `S = {A = R, bP = R odd, bQ = R even, W = V}` | Each entry copy decodes to these. `Label` is a `const FString&` (kind `const_ref`); `Label` / `Values` decode as headers with the right Num |
| `SnapProbe_Call` outs | going in `OutTwice = -1`, `InOut = 100`; the body sets `OutTwice = 2R`, adds `R` to `InOut` and returns `3R` | The after copy reads `OutTwice = 2R`, `InOut = 100 + R`, `ReturnValue = 3R`; the entry copy reads `ReturnValue` as missing |
| `SnapProbe_LastOutTwice` · `SnapProbe_LastInOut` · `SnapProbe_LastReturn` | the outs of the last `SnapProbe_Call`, read back from its block | Agree with the last after copy |
| `SnapProbe_Calls` · `SnapNest_Rounds` | counts | `SnapProbe_Calls = 2 × SnapNest_Rounds` |
| `SnapProbe_RetOnly()` | returns `7 × SnapNest_Rounds`, once a round | A return value alone: whether `FUNC_HasOutParms` covers it (it takes an after copy if so) |
| `SnapProbe_ConstRefOnly(const FString&)` | `"Const<R>"`, once a round | Whether a const-ref-only function takes an after copy |
| `SnapProbe_PerFrame(float Delta)` · `SnapProbe_PerFrameCalls` | every frame from `Tick`, through ProcessEvent | The only probe with `per_frame` in `pe_profile_get`; the budget's subject |
| `SnapLate_Begin(int32)` → `SnapLate_Call(int32)` · `SnapLate_Calls` · `SnapLate_LastValue` | only when called (the rig's `invoke_function`) | A function first called after the Start: its arm's layout is read late, by Stop's final pass when Stop follows at once |

The struct's members `A`, `bP`, `bQ` and `W` belong to `FDumperTest58SnapStruct`, the type of `S`.

### DumperTest51 (2026-09-24) — the first UE 5.0-5.2 sample, stock template

The maintainer's **stock UE 5.1.1 Third Person template** (`D:\Unreal Projects\DumperTest51`, packaged
to `D:\UE_Analyze_data\For Testing\DumperTest51`: DebugGame, Development, Shipping). It carries no
fixture actor yet — customize its source when a row needs a 5.1-specific field. ⚠ The UE 5.1 editor
may be uninstalled later (SSD space): the packages are the durable part, a rebuild is not guaranteed.
Launch with `uv run python tools/verify/launch_dumpertest.py shipping51` (also `dev51`, `debug51`), smoke with
`uv run python tools/verify/fixture_smoke.py shipping51 --out <dir>`.

Measured on the first run (DLL build 3547; `out\dt51\` on the verification PC):

| | Shipping | Development |
|---|---|---|
| detected version | `501` | `501` |
| objects | 19,144 | 19,707 |
| FUObjectItem | 24 bytes, classic, detected | 32 bytes, classic, detected |
| FField::Next / FFieldVariant | +0x20, untagged (5.1 keeps the 16-byte variant) | same |
| `Offset_Internal` | +0x4C (the 5.00-5.02 value, `[A6]`) | same |
| AOB winners | GOBJ_ES53_1, GNAM_V8, GWLD_TQ_1, SPARSE_ES2_1, GENG_X1 | GNames: GNAM_ES53_1 |
| ProcessEvent | **vtable+0x260 by pattern**, Add_IntInt(3,4) == 7, 0 fallback lines | — |

The ProcessEvent line is the table's 501 row (`Grimoire.h` `ProcessEventVTableSlotFor`) corroborated
live for the first time (`tools/verify/a2_es2_pehook.py DumperTest51-Win64-Shipping`).

### Group Scan / Snapshot Mode B (temporal)

A 1 Hz timer drives exactly the documented hard case — *groups need `Unchanged`*:

| field | behaviour |
|---|---|
| `Health.CurrentValue` | falls 1/sec, wraps 1 → 100 (so both **Decreased** and **Increased** occur) |
| `Health.BaseValue` | **never moves** — the `Unchanged` slot a group match needs |
| `TickCount` | rises monotonically |
| `FrozenInt` | 424242, never written again |
| `F32_Ticking` | falls 10.25/sec from 1000.5, wraps after ~96 s — **Decreased** every second, **Increased** on the wrap |
| `F64_Ticking` | rises 0.25/sec from 20000.125 — **Increased**, never wraps |
| `RawInt_Ticking` | rises 7/sec from 700000 — **native, non-UPROPERTY** |
| `RawFloat_Ticking` | falls 3.25/sec from 300.25, wraps after ~91 s — **native, non-UPROPERTY** |
| `RawDouble_Ticking` | rises 0.5/sec from 50000.5 — **native, non-UPROPERTY** |

**Why the ticking numerics exist.** `F32` / `F64` and `RawInt` / `RawFloat` / `RawDouble` are
STATIC by design — `F32 = 513.36` is the Round/Trunc/Ceil worked example and the raw three are the
documented interior holes — so before build 2721 the sample had **no float, double or native-C
target that a `Changed` / `Increased` / `Decreased` refine could survive**. A Native-C first scan
could be run and then had nothing to converge on. These five move on the same 1 Hz clock and are
all **on the HUD**, which for the raw three is the only way to learn their value at all: there is
no reflection to ask, so you need the number off the screen before you can search for it.

They are appended at the END of the class so every offset quoted elsewhere still points at the same
field.

> ⚠ **The rule is right; the four numbers this sentence used to quote were STALE, and had been for
> some time.** It read *"`TickCount` +0x518, `FrozenInt` +0x51C, `Opt_Int_Set` +0x468, `Set_Int`
> +0x358"*. Measured 2026-08-24 against **both** the pre-change and post-change packages, which agree
> with each other and disagree with all four:
>
> | field | doc said | actually (both packages) |
> |---|---|---|
> | `TickCount` | +0x518 | **+0x6A8** |
> | `FrozenInt` | +0x51C | **+0x6AC** |
> | `Opt_Int_Set` | +0x468 | **+0x608** |
> | `Set_Int` | +0x358 | **+0x368** |
>
> ⭐ **That old == new is the useful half**: appending seven UPROPERTYs moved **zero** existing
> fields (136 → 143, `PropertiesSize` 2096 → 2328, all growth at the tail), so the rule works. The
> numbers had simply rotted against an older build. `docs/todo.md:9972` attributes `0x518` to
> `Map_IntToVec3f` rather than `TickCount`, which is the same rot seen from another angle.
>
> ▶ **Do not re-quote an offset here.** Nothing in `tools/verify/` hardcodes one — they resolve by
> NAME at run time (`mutate_guard_selftest.py:58` calls `field_offset(c, inst, "TickCount")`), which
> is why the rot cost nothing. Keep it that way: an offset in prose has no owner and no gate. That
makes the raw three a **trailing** hole rather than an interior one — the easier case for hole
detection, but still inside `PropertiesSize`, and the interior case is already covered by the
static `RawInt` / `RawFloat` / `RawDouble`.

### B8 / Grausam — the backgrounding pair

Launch with **`-DumperTestIdle`** (see above) and alt-tabbing away **guarantees** the game thread
stops ticking: `ShouldUseIdleMode()` needs only `IsGame() && SupportsWindowedMode() && cvar &&
!HasFocus()`, and the first two are automatic for a packaged build. Without the switch the cvar
stays 0 and neither check below can be staged — the startup log line tells you which you have.

* **B8** — Teleport → Fly ON + Noclip → fly through a wall → alt-tab to the UI, wait >500 ms →
  Disable. **PASS** = `Fly: DISABLED but the pawn's collision is still OFF (game thread
  unresponsive)`, then on refocus `Fly: game thread resumed after N ms — pawn collision restored`.
* **Grausam** — with the foreground lock ON, idle mode must **never** engage while backgrounded.
  The lock's whole job is keeping `FApp::HasFocus()` true through the `WM_ACTIVATEAPP` rewrite, so
  this is a positive test rather than "it seemed to keep working".

### Free, no code needed

* **B29 manual half** — this is a UE game folder. Drop a third-party `dxgi.dll` (ReShade) in and
  click *Inject && Connect*. No commercial game required.
* **B5 active half** — launch through the deployed `version.dll` proxy, connect the UI, click Scan,
  and fire a CE mailbox command while the scan runs.
* **Audit #3 M1/M2/M3** — See-Through needs visible geometry and a pawn; the Third Person template
  has both, and unlike a game the wall is always in the same place.

### The subsystem-chain fixture (2026-12-12) -- `[FIXTURE-SUBSYSTEM-CHAIN]`

A portable pair, `tools/ue-sample/subsystem-chain-fixture/SubsystemChainFixture.{h,cpp}`, installed by its
`install.py` into **`UE427_3rdPerson`, `DumperTest` (`--module DumperTest`: its Source also holds a backup folder) and
`DumperTest58`**, and packaged into each one's Shipping build. It is NOT in the DumperTest mirror and not in
`package-identity.json`'s digest: the installer is its only source, and `install.py --verify` says whether a project
holds the current copy.

It rebuilds a commercial game's state hung off its own subsystems: a world subsystem and a game-instance subsystem,
each owning a ledger object, a holder actor (Owner = the GameState) with a status component, and delegate bindings
that give a handle path back to the subsystem and a shorter handle path to a deeper ledger. The header's diagram is
the reference; every object carries a fixed marker and two values.

| Object | Marker | Current / Max | Path with `[LW-SUBSYSTEM-COLLECTION]` |
|---|---|---|---|
| `SCFWorldLedger` | `0x5CF10001` | 6 / 72 | `(SubsystemCollection)[n] > Ledger` |
| `SCFStatus` (component) | `0x5CF10004` | 5 / 50 | `... > Holder > Status` |
| `SCFDeepLedger` | `0x5CF10002` | 11 / 99 | `... > OnPing{handle}` today; raw after `[LOCATE-PREFER-RAW-PATH]` |
| `SCFGameInstanceLedger` | `0x5CF10003` | 2 / 31 | `OwningGameInstance > (SubsystemCollection)[n] > Ledger` |

Run `uv run python tools/verify/subsystem_chain_fixture.py --exe <the -Win64-Shipping.exe>` (two game starts) or
`--pid <pid>`; `--self-test` pins the rig's copy of the constants to the fixture source. ⚠ A field name compares
without case: UE 5.8 lists `Max` as `max`, because the FName pool keeps the spelling registered first.

-----

## What this sample can NOT settle

Stating these so nobody spends a packaging cycle on them:

* **B4** (CE mailbox after the UI dies), **B26**, **B16**, the `.CT` `reg.exe` fallback — nothing
  UE-specific; any process will do.
* **B13/B41** (Recycle Bin) — not UE at all.
* **B2** (symbol-export GWorld) — *possibly*: check whether the **Development** package exports
  `GWorld`. If it does, this replaces the dependency on owning Satisfactory. Unverified.
* **B18** (Extra Scan cancel) — needs GObjects to miss by AOB. Pick a corpus row already known to
  fail rather than trying to engineer it here.
* **Anything about licensee forks** (MindsEye, Avowed) — a stock sample is by definition not a fork.
* **STVoyager's UTF-8 FText** — a licensee deviation; no stock build reproduces it.

-----

## Traps

* **Encoding.** Every CJK literal is a `\uXXXX` escape and the files carry a UTF-8 BOM. Both, on
  purpose: a BOM-less file is re-read through the system code page (on a zh-TW machine CP950, whose
  lead bytes can swallow the following character), which would corrupt exactly the strings B28 is
  about — and the test would then be measuring MSVC, not the dumper. **If you edit a literal, keep
  it escaped.**
* **The actor is spawned by a `UWorldSubsystem`, not placed in the level.** A level is a binary
  asset: not diffable, not reviewable, and "remember to drag the actor in" fails silently in a way
  that looks like a dumper bug. Nothing here requires an asset edit.
* **`Opt_Int_Unset` must stay unset.** It is the only negative criterion in the file; initialising
  it "for tidiness" deletes the test.
* **If UHT rejects a `TOptional`** on a different engine version, comment out those four fields and
  their initialisers — everything else is independent. On 5.4 they are confirmed fine:
  `FOptionalProperty` exists (`PropertyOptional.h`), UHT resolves it (`UhtOptionalProperty.cs`), the
  only inner-type rule is `CanBeContainerValue`, and the engine itself ships `TOptional<FBox>` and
  `TOptional<uint32>` UPROPERTYs.
* ⛔ **UE 5.8 packaging needs `bUseZenStore=False`, or `BuildCookRun` fails AFTER a successful
  cook.** 5.8 flipped an engine-wide default; measured across the installed engines 2026-09-07:

  | engine | `Engine/Config/BaseGame.ini` |
  |---|---|
  | UE 5.4 | key **absent** → Zen off |
  | UE 5.7 | `bUseZenStore=False` |
  | UE 5.8 | **`bUseZenStore=True`** |

  With it on, the cook writes a **Zen oplog** and staging reads it back over
  `http://[::1]:8558`. On this machine ZenServer exits mid-run — its own log says
  `exiting since sponsor processes are all gone` — while AutomationTool is still polling it, so
  the run dies in `ReadZenCookedFilesFromZenServer` with `ZenServer is not running`. ⚠ **The cook
  itself SUCCEEDED** (`UnrealEditor-Cmd ExitCode=0`, `UnrealPak ExitCode=0` ×3); only staging
  failed, so the error reads like a broken cook when nothing about the cook was wrong.
  `DumperTest58/Config/DefaultGame.ini` sets it under
  `[/Script/UnrealEd.ProjectPackagingSettings]` and carries the reason inline. Loose cooked files
  need no server; with the override, both configs package in ~40–60 s.
  ⛔ **Do NOT "fix" this by starting a sponsor-less ZenServer** — tried, and it fails *differently*
  and more confusingly: `LogIoStore: Error: Failed to add sponsor process IDs to launched
  ZenServer`, because a server started without `--owner-pid` has no sponsor plumbing to register
  against. ⛔ And do not install the Windows service (`zen.exe service install`) — that is a
  machine-wide change for a per-project packaging quirk.
* ⛔ **`<Staged>\Windows\DumperTest.exe` IS NOT THE GAME — inject into the CHILD.** The exe at the
  root of a staged/archived build is UE's **bootstrap stub**: 153 KB, and measured 2026-09-07 it
  imports `CreateProcessW` and carries the literal string
  `DumperTest\Binaries\Win64\DumperTest-Win64-Shipping.exe`. It launches the real 132 MB exe as a
  **separate process** and is not the engine at all. This is not cosmetic for the G2 row: the stub
  still carries the engine's own `Default.rc2` version block, so
  `pe_version_probe.py` reports **`prod=5.4.4.0 → Tier0 ProductVersion -> 504`** for it while the
  real child reports `1.2.0.0 → FALLS THROUGH`. **A rig that attaches to the first `DumperTest*.exe`
  it finds by name will silently measure the wrong binary and report 504** — which looks exactly
  like "the `.rc` fixture did not work" rather than "you injected into the launcher". Always target
  `DumperTest\Binaries\Win64\DumperTest*.exe`. (The same shape applies to every packaged UE title,
  so it is worth knowing beyond this fixture.)

-----

## The fixture's design, migrated out of `docs/todo.md` (2026-09-03)

These five subsections were written on 2026-08-23 in `todo.md`'s Audit-#3 block and were the ONLY
copy — `nine mutators`, `Two engine facts` and `Decisions worth knowing` each greps to 0 anywhere
else in the tree. They describe what the fixture IS, so they belong beside the sources rather than
in a todo list; everything else in that block was closure bookkeeping and went to the archive.
Moved verbatim.

### The three classes are a DISCRIMINATING SET, not three samples

```
ADumperTestHolder        : AActor              base
ADumperTestDerivedHolder : ADumperTestHolder   DERIVES; name does NOT contain "Holder" first
ADumperTestHolderDecoy   : AActor              does NOT derive; name CONTAINS "DumperTestHolder"
```

⭐ A feature claiming to act on *"a class **and its subclasses**"* must hold **Derived** and must
**not** hold **Decoy**. A substring match on the class name gets that exactly backwards. **Nothing
in the tree today can tell those two apart**, which is why Solide's derivation test has never been
falsifiable here — `[A6-DERIVE-2026-08-22]` had to borrow `StaticMeshActor` and a same-prefix
stranger from a commercial title to approximate it.

The decoy also carries a field with the **same name** (`HolderValue`), so a match on the *field*
rather than the class cannot pass by accident either.


### The rest

| class | for |
|---|---|
| `UDumperTestLateSpawn` | **zero live instances and no subclasses** until `Spawn_LateInstance()`. AA12/AA13 step 3 needs "a legitimately empty result must not be reported as success"; the previous attempt picked `NiagaraComponent`, which had two live instances, so the empty case was never exercised |
| `UDumperTestPayloadB` | a second shape, alternated with `UDumperTestPayload` so a freed GObjects slot is refilled by a **different** class. ⚠ Same-class reuse tests nothing — the stale pointer still resolves to the same class and reads plausibly |


### The nine mutators (all declared ON `ADumperTestActor`)

```cpp
void  Spawn_Holders(int32 Count = 300, bool bDerived = false);
void  Spawn_Decoys(int32 Count = 8);
void  Spawn_DestroyHolders();          // Destroy() + Empty() + ForceGarbageCollection(true)
int32 Spawn_CountHolders() const;
int32 Spawn_Generation() const;        // proves churn HAPPENED rather than assuming the invoke landed
void  Spawn_LateInstance();
void  Spawn_RecycleChurn(int32 Rounds = 32);
int64 Spawn_LastRecycledAddr() const;
void  Spawn_ManyComponents(int32 Count = 1500);
```

⚠ **Declared on `ADumperTestActor`, none inherited** — `invoke_function` could not reach them
otherwise, and two prior attempts at rows like these died at `0 functions walked` for exactly that
(`[INVOKEINHERIT-2026-08-20]`).


### Decisions worth knowing before reading the code

* **`HolderValue = 1000 + GLOBAL index`, distinct per instance and not restarted by a second call.**
  A force-a-field-across-all-instances feature must restore each instance's **own** prior value; if
  they all started equal, restoring the wrong one to all of them is invisible. That is Solide L4.
* **`AlwaysSpawn` collision handling.** The default silently refuses an overlapping spawn, so a
  request for 300 would quietly deliver fewer and every count downstream would be measuring the
  collision solver.
* **`ForceGarbageCollection(true)` in the destroy path.** `Destroy()` only marks pending-kill; the
  UObject keeps its GObjects slot until a GC runs. Every row here cares about the **slot** being
  freed and reused, so leaving that to the engine's schedule makes the test a race.
* **Default `Count = 300`** is above Solide's 256 cap on purpose, so the `⚠ capped` badge gets a
  local deterministic trigger instead of a hunt through a commercial title's class pools.


### ⚠ Two engine facts checked in the UE 5.4 source, one of which was a live bug

* **`UActorComponent` is `abstract`** — `UCLASS(DefaultToInstanced, BlueprintType, **abstract**, …)`,
  `ActorComponent.h:131`. The first draft of `Spawn_ManyComponents` called
  `NewObject<UActorComponent>` and would have returned null every iteration: **the pool would never
  grow and the row would have read as "the cap never fires" rather than as a broken fixture.**
  Switched to `USceneComponent`, which is concrete (`SceneComponent.h:87-88`) and still derives from
  `UActorComponent`, which is what a derived-pool count counts.
* `UEngine::ForceGarbageCollection(bool bFullPurge)` exists at `Engine.h:2615`.

