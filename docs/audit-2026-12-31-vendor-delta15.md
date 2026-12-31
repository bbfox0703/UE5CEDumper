# Vendor audit #15 — RE-UE4SS's UE 5.9 layouts, two minhook fixes, CUE4Parse, Dumper-7's branch · 2026-12-31 `[VENDOR-AUDIT15-2026-12-31]`

> **Provenance.** `vendor/` reference clones are gitignored and **unpinned**. State audited here:
>
> | clone / submodule | before (audit #14) | after |
> |---|---|---|
> | `vendor/UnrealEngine` | `5.8.4-release` checked out; newest tag `5.9.0-release` | **unchanged, no new tag**. Branch `5.9` is still `7db6902d`, `5.8` still `f97cae4a` |
> | `vendor/RE-UE4SS` | `b35c8f21` | **`d3499a9e`** (47 commits with merges, 2026-12-30) |
> | `…/deps/first/Unreal` (UEPseudo) | `4efbf901` | **`fd3b4a8a`** (5 commits; RE-UE4SS pins it) |
> | `…/deps/first/patternsleuth` | pin `1d90b02c`, upstream `8e0c071` | unchanged, nothing past `8e0c071`: no AOB re-scan |
> | `vendor/Dumper-7` | `a028f65` | main unchanged. Branch `Decryption-Layer` moved `5aff819` → `8dd1be6` and was read, not checked out |
> | `vendor/CUE4Parse` | `87b2e36a` | **`2dcbe0b7`** (2026-12-30) |
> | `vendor/minhook` (submodule, compiled in) | pin `1e2fe86`, reviewed to `6c159f4` | upstream **`e1a9a8dc`**: 2 commits, **not taken** |
> | `vendor/zydis` (submodule, compiled in) | pin `a95bb71`, reviewed to `4dccded` | nothing new |
> | `vendor/nlohmann` | 3.12.0 | 3.12.0 is still the newest release |

**Method.** Each delta was read against our source by hand. minhook went through its differential rig on seven Shipping
fixtures. No game was run. Apart from minhook and zydis, which the rig compiles, no vendor code was built or run.

## BOTTOM LINE

- **Nothing in our DLL, UI or exports has to change.** No action item.
- **UE 5.9 is confirmed by a second source.** RE-UE4SS now ships 5.9 layouts read from a PDB of its own, and they agree
  with ours. Until now our 5.9 ProcessEvent slot rested on one fixture; the gate checks it against that template from now on.
- **minhook: HOLD.** Its two fixes are real, but neither reaches a crash we can have (below). They come with the next bump.
- **Existing `.usmap` files stay valid.** CUE4Parse's mappings reader did not change.

## What changed here

| what | why |
|---|---|
| `tools/verify/minhook_bump_diff/` | It refused to run, because the pin's headers carry a byte-order mark and the tip's do not. It also called every trampoline with the new second map entry corrupt. It now checks such an entry, counts it and leaves it out of the comparison; a wrong one is still reported |
| The comment on `ProcessEventVTableSlotFor` (`Grimoire.h`) | It said 5.9 has no template |

## minhook `6c159f4..e1a9a8dc`

| commit | what it fixes | do we reach it? |
|---|---|---|
| `3fc9809` | `MH_DisableHook` did not move a suspended thread out of the trampoline, so removing the hook next could pull the code from under it | We call it in one place: when the ProcessEvent hook moves to another address (`[HOOK-MOVED-ADDRESS-2026-12-30]`). We keep that trampoline, so such a thread finishes in valid code |
| `e1a9a8d` | The map used for those moves missed the second instruction of a rebuilt CALL or Jcc | Same path |

A hook that moves **back** to an address does free that trampoline. A thread could be caught only if it stayed inside
those few instructions through a whole second scan. The fix would not end that risk either: it moves threads that stand
in the trampoline or at the first instruction of our detour, not one further inside our detour that is about to enter
the trampoline.

**Measured**, pin against tip, on DumperTest (5.4), 51, 56, 58, 59, UE427_3rdPerson and UE423_Flying Shipping:
1,586,048 functions, 7 entry points, 8 section starts, 2,757 system exports and Grausam's three. Every trampoline is
byte-identical, none is newly refused, and Falsch agrees. The only difference is the extra map entry, on 33,771 functions.

## Reviewed, no action

- **RE-UE4SS / UEPseudo 5.9:** UObject, UStruct, UFunction, UClass, UEnum, FField and every property layout equal 5.8's,
  and UObject's vtable does too (ProcessEvent `+0x250`). `FUObjectItem` lost only its `RemoteId` entry, which named offset 0. `UWorld` moved;
  we find its members by name.
- **RE-UE4SS, the rest:** a native Linux build with 5.1 Linux layouts, `AGameMode` in 5.8, `FHashBucket` in 4.8, string
  helpers, C++ mod restarts, script-hook names. No game config changed. The Linux template sits beside the Windows ones;
  `check_processevent_slots` does not read it as 5.1.
- **CUE4Parse:** null checks through the whole mappings code, a renamed decompressor, speed work and game updates.
- **Engine heads:** `ue5-main` and `ue6-main` still leave compact sets off by default, so our guard (`VND583-13`) is enough.

### Dumper-7's `Decryption-Layer` branch

| commit | what it adds | ours |
|---|---|---|
| `a4e1a52` | Compact `TSet` / `TMap` | detected; counts shown, contents not decoded, by decision |
| `40ff0d0` | UE 4.9–4.14 enums keep a one-byte value with garbage above it | done: the value width is measured (`VND583-04`) |
| `b668b4b` | ProcessEvent whose flag tests are byte-wide | done, with the extended-register form too (`VND584-05`) |
| `3ed3027`, `55e3e25` | Fortnite 44.10's object array order; encrypted chunk pointers | not a target: an online game behind anti-cheat |
| `e60a7a1`, `181448d`, `cc77882` | Padding after an empty base, missing parameter structs, 32-bit | its generator's own bugs. We export no 32-bit game, and our header export already treats an empty base |
