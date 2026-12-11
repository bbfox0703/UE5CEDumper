# Vendor audit #13 — UE 5.9.0-release, RE-UE4SS's new game configs, the new Epic launcher · 2026-12-11 `[VENDOR-AUDIT13-2026-12-11]`

> **Provenance.** `vendor/` reference clones are gitignored and **unpinned**. This audit fetched each clone with git
> directly, as audit #12 did. State audited here:
>
> | clone / submodule | before (audit #12) | after |
> |---|---|---|
> | `vendor/UnrealEngine` | `5.8.4-release`; newest tag `5.9.0-preview-2` | **checkout unchanged**; new tag **`5.9.0-release`** = `3eff6772` (2026-12-10), 13,435 commits past preview-2 |
> | `vendor/RE-UE4SS` | `02d1208f` | **`69732ea2`** (5 commits, 2026-12-10) |
> | `…/deps/first/Unreal` (UEPseudo) | `eb5386d8` | **`d4c0e0b2`** (4 commits; RE-UE4SS now pins it) |
> | `…/deps/first/patternsleuth` | pin `1d90b02c`, upstream `8e0c071` | unchanged, nothing past `8e0c071` |
> | `vendor/Dumper-7` | `f5292d3` | **`a028f65`** (1 commit + merge) |
> | `vendor/CUE4Parse` | `db6929e2` | **`1f1b7ae6`** (1 commit, moved by hand, detached) |
> | `vendor/minhook` (submodule, compiled in) | pin `1e2fe86` | upstream `6c159f4`: 3 commits, **not taken** (see below) |
> | `vendor/zydis` (submodule, compiled in) | pin `a95bb71`, reviewed to `4b31c34` | 0 commits after the review: HOLD stands |

**Method.**
- **UE 5.9.0:** the source delta from preview-2 covers the public headers of `Core`, `CoreUObject` and `Engine`.
  The DumperTest59 fixture was then repackaged on the installed 5.9.0 engine and measured live (below).
- **Small deltas:** RE-UE4SS's code, UEPseudo, Dumper-7, CUE4Parse and minhook were small enough to read in full.
- **RE-UE4SS custom game configs:** these were read by a 7-agent workflow (4 analysts, 3 verifiers). Each analyst
  compared one pair of games' `MemberVariableLayout.ini` / `VTableLayout.ini` / signatures with UEPseudo's stock
  defaults for that engine version, then traced every differing member we read into our DLL. Each claimed impact got
  one skeptic, prompted to refute it.
- **Offline only:** of those games, Avowed and The Outer Worlds 2 are installed here. The first pass matched folder
  names with a space and missed `TheOuterWorlds2`; Steam's manifest and `docs/test-games.md` have it, at the title
  screen in build 3642. Neither was run for this audit, so every row is a prediction from the configs, not a
  measurement.

No vendor code was built or run.

## BOTTOM LINE

- **UE 5.9.0-release needs no new AOB and no code change.** Every live check that passed on 5.9 preview-2 passes on
  5.9.0 in both Shipping and Development, including the CE path.
- **The new Epic Games Launcher needs no change to the local-LLM game guard.** It needed one picker row: the Epic
  Online Services overlay is a `*-Shipping.exe`, so the UI offered it as a game. Fixed (`UeProcessDetector`, build 3783).
- **RE-UE4SS's 8 new or changed game configs:** a dump works as-is on all of them, by prediction. Two items were
  recorded, and both are done in build 3784:
  - `VND13-A1`: ProcessEvent's version-table fallback trusted any readable slot. It now refuses an empty virtual.
  - `VND13-A2`: a struct head with no `FStructBaseChain` was untested, and two comments called the stock head
    universal. It is tested now, and the comments say "stock".
- **minhook `6c159f4`: HOLD.** Its three commits strip a UTF-8 BOM from 14 files and change nothing else.

## ACTION REGISTER

### VND13-A1 · ✅ **FIXED (build 3784)** · S — ProcessEvent's version-table fallback accepted a readable slot without checking its body

`Frieren.cpp` `DetectProcessEventVTableOffsetByVersion` takes the table's primary slot as soon as its pointer and one
byte of its target are readable. The ±8 / ±16 neighbours only matter when the primary is unreadable. It is reached
only when all three pattern passes miss (MSVC flag test, clang byte test, wide flag test), and those normally measure
the slot.

Two licensee vtables in the new configs show what the fallback would pick:

| game (engine) | real ProcessEvent | table guess | what the guess is | outcome if reached |
|---|---|---|---|---|
| The Outer Worlds 2 (5.4, MSVC) | `+0x278` (two inserted virtuals) | `+0x268` | `UObject::OverrideConfigSection`, declared `{}` | the same stub as below once folded; unfolded, it is rarely called, so validation usually distrusts it |
| Borderlands 4 (5.5, clang) | `+0x248` (six editor-only virtuals absent) | `+0x278` | `UObject::SetNetPushIdDynamic` | an empty body in Shipping, probably ICF-folded into the shared `ret` stub; the hook fires constantly, **validation passes**, and invokes "succeed" through a `ret` while doing nothing |

The Borderlands 4 row comes from the verifier. It refuted the analyst's "the validator disables it" outcome:
- `SetNetPushIdDynamic`'s only statement is a `checkf`, which compiles out in Shipping.
- UBT links Shipping with `/OPT:ICF`, which folds identical functions even when a vtable holds their address.

That part is inferred from UBT's defaults, not from the binary, which is not on this machine. Reading the engine
source for the Outer Worlds 2 row showed the same shape there: `OverrideConfigSection` is declared with an empty body.

**Proposed fix:** reject a target that is a bare `ret`, and require the pattern passes' fingerprint. Widening the
probe does not help: the readable primary is taken first.

**What shipped (build 3784).**
- **The stub check.** `Stark::CheckedVersionTableSlot` refuses the table's slot when its body is only a return.
  `Stark::IsStubFunctionBody` covers `ret`, `ret imm16`, `rep ret`, one register load / xor / or before a `ret`,
  int3 and ud2, and it follows one `jmp rel32` thunk first.
- **No neighbour after a stub.** It guesses no neighbour in a stub's place, because a neighbour is a blind guess too.
  An unreadable primary still falls to a non-stub neighbour, as before.
- **Result.** A refused slot makes detection fail terminally for the process, and invokes are refused instead of
  "succeeding" through a `ret`.
- **Not taken: "require the fingerprint".** The fallback runs only after every pattern pass missed the fingerprint,
  so requiring it would remove the fallback altogether.

**Tests.**
- `dll_helpers_test` `Test_Stark_IsStubFunctionBody` and `Test_Stark_CheckedVersionTableSlot` went red first:
  synthetic vtables in the Borderlands 4 and The Outer Worlds 2 shapes, thunks, and one-byte reads.
- An adversarial review (3 reviewers, one skeptic per finding) found no correctness bug. It found five decisions that
  no test pinned, and those tests were added.
- Six mutations of the implementation each turn a test red.

**Measured live on The Outer Worlds 2 (2026-12-11, game build 26780545, DLL 3776 proxy, read-only).** The premise
holds on the real binary:
- The pattern pass found ProcessEvent at `vtable+0x278`, and validation passed (20,349 fires in 1,500 ms).
- The UE 5.4 table's slot, `+0x268`, holds `C2 00 00` (`ret 0`), and `+0x270` points at the same address: one
  ICF-folded empty body. `Stark::IsStubFunctionBody` refuses it; the 16 bytes read from the game are now a row in
  `Test_Stark_IsStubFunctionBody`.
- The only write was one invoke of `KismetSystemLibrary::IsPackagedForDistribution` to arm detection. The proxy
  was refreshed to 3784 afterwards; the game was closed with WM_CLOSE.

**What the other licensee vtables put at the table's slot.** `tools/verify/ue4ss_config_layout_diff.py` lists it
for every RE-UE4SS config whose ProcessEvent moved. All but one are empty bodies by their UE declaration, which the
stub check refuses:

| Game | At the table's slot | Declared as |
|---|---|---|
| Borderlands 4 | `SetNetPushIdDynamic` | its checkf compiles out in Shipping |
| The Outer Worlds 2 | `OverrideConfigSection` | `{}`; measured `ret 0` |
| Conan Exiles Enhanced, FF7 Remake, FF7 Rebirth, The Outer Worlds Spacer's Choice | `GetConfigOverridePlatform` | `return nullptr;` |
| Crash Bandicoot 4, Satisfactory | `OverridePerObjectConfigSection` | `{}` |
| Dune Awakening | `PreDestroyFromReplication` | `{}` |
| Kingdom Hearts 3 | `RegenerateClass` | `return nullptr;` |
| Star Wars Jedi Survivor | `BuildSubobjectMapping` | a real body: rarely called, so the fire-count validator distrusts it |

**Recorded, not done.** The stub check reads the first candidate vtable, usually `UPackage`; the hook goes in through
another object's vtable. They could disagree only if `UPackage` overrode the guessed virtual with a real body while
the hooked class kept the empty one. Stock UE has no such override: `UPackage`'s nearby override,
`IsNameStableForNetworking`, is itself a stub. The verifier refuted it as a defect, so it is left as a possible
hardening: judge the slot on every candidate vtable.

### VND13-A2 · ✅ **DONE (build 3784)** · S — the struct head without `FStructBaseChain`

Silent Hill f (UE 5.4) is built without `FStructBaseChain`. That moves `UStruct`, `UScriptStruct`, `UFunction` and
`UClass` by −0x10:

| member | stock | Silent Hill f |
|---|---|---|
| `UStruct::SuperStruct` | `0x40` | `0x30` |
| `UStruct::ChildProperties` | `0x50` | `0x40` |
| `UStruct::PropertiesSize` | `0x58` | `0x48` |
| `UFunction::FunctionFlags` | `0xB0` | `0xA0` |
| `UClass::Interfaces` | `0x1D8` | `0x1C8` |

**The DLL adapts.**
- `Genau`'s Guid probe walks 0x38..0x80 and latches `ChildProperties` at 0x40.
- `Children` and `Super` are derived from it.
- `PickPropertiesSizeOffset` tries CP+8 first.
- `FunctionFlags` follows `PropertiesSize`.

**What is missing.**
- **Tests:** no `ValidateAndFixOffsets` FProperty case pins that head. Every case asserts `ChildProperties == 0x50` or
  uses the Phantom Blade Zero shape.
- **Comments:** two `Grimoire.h` comments call 0x40/0x48/0x50 "stable" from UE 4.25 to 5.8, which is true of stock
  templates only.

**Fix:** add the Silent Hill f head as a `dll_core_test` case, and say "stock" in the two comments.

**What shipped (build 3784).**
- **The test.** `dll_core_test`'s VND10-A1 block builds that head: ChildProperties at +0x40, PropertiesSize at +0x48
  with an int32 MinAlignment, and FunctionFlags at +0xA0. It checks ChildProperties, Super, Children,
  PropertiesSize and Script, a walk of four fields, and the FunctionFlags vote. It was green on arrival, as
  predicted.
- **The mutation check.** Starting Genau's probe at +0x48 turns all four checks red. In the first version the walk
  survived, because the fixture's PropertyLink headed the same chain; the review caught that.
- **The comments.** Both `Grimoire.h` comments now say "stock".

## UE 5.9.0-release

**Engine.** The installed `UE_5.9` is 5.9.0, CL 61469031 (`++UE5+Release-5.9`). Our `kVersionNeedles` already reads
it as 509; ProcessEvent was measured at `+0x250`, the same slot as preview-2.

**Header delta, preview-2 → 5.9.0** (`Core`, `CoreUObject`, `Engine`, Public + Classes):
- **3,916 files** only gained an EULA comment line.
- **44 files** have real changes. None of them is a layout file we read: `UObjectBase`, `UObjectArray`, `Class`,
  `Field`, `UnrealType`, `NameTypes`, `Object`, `World` and `Actor` are all unchanged.
- Of the 44, two touch code we depend on indirectly:
  - `FAudioDeviceManager` gains a `TArray` and methods. We meet it only as context bytes in `GWLD_SF_2` /
    `GWLD_SAT52_1`, and both still resolve.
  - `UGameInstance` gains an `FString`. We read `UGameInstance` through reflection.
- The rest are animation, audio, world partition and `UCheatManager` (not read).

**AOB sweep** (`pdb_globals` truth against `pe_scan_patterns`, DumperTest58 5.8.4 and DumperTest59 5.9.0, Shipping and
Development):
- Every target resolves to its PDB address, with the same winners as preview-2:
  - GObjects: `GOBJ_ES53_1`
  - GNames: `GNAM_ES53_1` (Shipping) / `GNAM_LLM54_1` (Development)
  - GWorld: `GWLD_TQ_1`
  - SparseDelegates: `SPARSE_ES2_1` / `SPARSE_X1`
  - GEngine: `GENG_X1`
- The count of patterns resolving correctly is identical to preview-2 for every target.
- The one verdict change: `GOBJ_SAT52_2` goes from a miss to one decoy hit, ranked below the winner.

**Live, DumperTest59 on 5.9.0 (DLL build 3782).** Both Shipping and Development passed every check below.

| check | result |
|---|---|
| `fixture_smoke` against the preview-2 baseline | OK. Shipping 39,227 objects (only an object-array sampling count moved by 1); Development 40,793, 0 diffs |
| gameplay over the pipe | all OK: pose, POV, relative teleport, god mode on/off, time dilation (world and pawn), walk / gravity / jump multipliers, fly, see-through, current target, cursor |
| `falsch_live` | all pass: a ProcessEvent call fired through the hook; the foreground lock held |
| `vnd9_live --expect-sub Utf8StrProperty` | all pass |
| `s6_optionals` (5.8.2 and 5.8.4 recipes) | no failure |
| `livefuncs_snap_live` | 34 of 34 checks hold; with `--stacks --pdb`, 35 of 35 |
| `stark_game_thread_drain --gc 20` | 20 of 20 invokes answered, 0 SEH |
| **CE 7.7**: the shipped `UE5CEDumper.CT` | attach, init and inject records activate. Through `ue5_callDLL`: version 509, 39,228 objects, GObjects/GNames at the PDB addresses. `UE5_EnsureGameThreadHook` installed the hook at `+0x250`, which fired 3,075 times in 1.5 s. Unticking inject runs `UE5_Shutdown` and stops the pipe; the game kept running |

Two rigs hard-coded DumperTest58's class names and now take the fixture's project name (`s6_optionals`,
`livefuncs_snap_live --project`).

**Not covered:** the UI on 5.9 (driven through the pipe and CE only) and any commercial 5.9 game (none exists yet).

## The new Epic Games Launcher

**What changed.** The launcher moved to `%LOCALAPPDATA%\Epic Games\Launcher\EpicGamesLauncher.exe` and is no longer a
UE application:
- It has no `Portal\Binaries`.
- `C:\ProgramData\Epic\UnrealEngineLauncher\LauncherInstalled.dat` is gone.
- Idle, it runs `EpicGamesLauncher.exe` alone. `UnrealCEFSubProcess`, `EpicWebHelper` and the overlay renderer do not run.
- It still ships `Overlay\EOSOverlayRenderer-Win64-Shipping.exe` and `Engine\Binaries\Win64\UnrealVersionSelector.exe`.

**The local-LLM game guard** (`tools/llm/ollama_local.py`) already lists `eosoverlayrenderer` in `NON_GAME_STEMS`.
`status` with the new launcher open reports no commercial game. The machine copy matches the repo copy. No change.

**The UI picker** (`UeProcessDetector`) counts any `*-Shipping.exe` as a UE game. It did not skip
`EOSOverlayRenderer-Win64-Shipping.exe`, which runs beside every game that uses the EOS overlay. Now skipped, with test
rows for the old and new launcher paths.

**Left alone.** These hold Epic helper names with nothing to fix:
- `scripts/inject-ue.ps1`
- `scripts/analysis/scan_proxy_imports.py`
- `tools/verify/linker_survey.py`
- `tools/verify/tier1_host_survey.py`
- `docs/corpus-preservation.md` (it mentions `LauncherInstalled.dat` as history)

**Still open:** engine tools running from an engine install (`ShaderCompileWorker`, `UnrealVersionSelector`,
`zenserver`, under `UE_x\Engine\Binaries\Win64`) match the picker's `\Binaries\Win64\` fallback. They are not
games, but they run only while the editor or a build does.

## RE-UE4SS's custom game configs

`assets/CustomGameConfigs/`, new or changed between `02d1208f` and `69732ea2`:

| game | engine | what our DLL meets | verdict |
|---|---|---|---|
| Avowed (installed) | 5.3.2, clang | 20-byte `FUObjectItem` (stride measured); `AActor` bitfields +1/+2 bits (read through reflection); ProcessEvent stock `+0x268` | works; already live-verified here |
| The Outer Worlds 2 (installed) | 5.4.4 licensee, MSVC | `AActor` +0x60 and `UWorld` shifts (reflection); ProcessEvent `+0x278` | dump works; `VND13-A1` |
| Borderlands 4 | 5.5 licensee, clang | ProcessEvent `+0x248` (six editor virtuals absent); core layouts stock | dump works; `VND13-A1` |
| S.T.A.L.K.E.R. 2 (Steam and Game Pass) | 5.5.4, clang | `RootComponent` +8 (reflection); ProcessEvent stock `+0x278` | works |
| Cronos: The New Dawn | 5.5.4 licensee | `AActor` / `UWorld` / `AGameModeBase` shifts (reflection or unread) | works |
| Silent Hill f | 5.4 | struct head −0x10 (measured) | works; `VND13-A2` |
| Silent Hill Townfall | — | only two new signatures (`GUObjectHashTables`, `ProcessLocalScriptFunction`) | nothing we use |
| The Alters | 5.5 | a viewport vtable list only | works |
| The Blood of Dawnwalker | 5.5.4 licensee | `AActor`, `UWorld` and `AGameMode` shifts (reflection or unread) | works |

The new signature files mostly name globals our DLL does not use: `GNatives`, `GUObjectHashTables`,
`ProcessLocalScriptFunction`, `StaticConstructObject` and Borderlands 4's `FName` constructor. Avowed's
`GUObjectArray` signature only changed `?` to `??`. It resolves the same static our `GOBJ_AV1` / `GOBJ_AV2` rows
already find.

## Recorded, no action (read)

- **RE-UE4SS code:** a precompiled-header note and the custom configs above. Nothing outside the configs.
- **UEPseudo `886e3e4` / `cedadd6` / `466ce19`:** a memory leak and an ownership fix in `Conv_StringToText`.
  We never construct an `FText`.
- **UEPseudo `d4c0e0b`:** `QuantizeSize` exists from 4.12, not 4.11. That is an allocator helper we do not call.
- **Dumper-7 `5d647d7`:** looks for `Dumper-7.ini` beside its own DLL first. That is a settings path only.
- **CUE4Parse `1f1b7ae6`:** new encryption keys for one mobile title.
- **minhook `ca0e6b6` / `62f87f4`:** removes the UTF-8 BOM from 14 source files and `.editorconfig`. There is no code
  change, so the pin stays at `1e2fe86`.
