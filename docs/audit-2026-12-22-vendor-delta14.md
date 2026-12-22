# Vendor audit #14 — RE-UE4SS, UEPseudo, CUE4Parse and zydis deltas; nothing new in the engine · 2026-12-22 `[VENDOR-AUDIT14-2026-12-22]`

> **Provenance.** `vendor/` reference clones are gitignored and **unpinned**. State audited here:
>
> | clone / submodule | before (audit #13) | after |
> |---|---|---|
> | `vendor/UnrealEngine` | `5.8.4-release` checked out; newest tag `5.9.0-release` | **unchanged, no new tag**. Branch `5.9` is 3 commits past the tag (`7db6902d`), branch `5.8` is at `f97cae4a` |
> | `vendor/RE-UE4SS` | `69732ea2` | **`b35c8f21`** (9 commits, 2026-12-18) |
> | `…/deps/first/Unreal` (UEPseudo) | `d4c0e0b2` | **`4efbf901`** (1 commit; RE-UE4SS now pins it) |
> | `…/deps/first/patternsleuth` | pin `1d90b02c`, upstream `8e0c071` | unchanged, nothing past `8e0c071`: no AOB re-scan |
> | `vendor/Dumper-7` | `a028f65` | unchanged |
> | `vendor/CUE4Parse` | `1f1b7ae6` | **`87b2e36a`** (28 commits, 2026-12-21) |
> | `vendor/minhook` (submodule, compiled in) | pin `1e2fe86`, upstream `6c159f4` | unchanged |
> | `vendor/zydis` (submodule, compiled in) | pin `a95bb71`, reviewed to `4b31c34` | upstream `4dccded`: 12 commits, **not taken** |

**Method.** Three analysts read RE-UE4SS's code with UEPseudo, RE-UE4SS's game configs, and CUE4Parse; the one claimed
impact went to a verifier prompted to refute it, and was then checked again by hand in our source and in the engine's.
zydis went through its differential rig. No game was run, so a verdict on a game is a prediction from its config.
Apart from zydis, which the rig compiles, no vendor code was built or run.

## BOTTOM LINE

- **Nothing upstream breaks us, and no pin needs to move.**
- **One small gap of our own turned up** (`VND14-A1`, LOW, fixed in build 3808): a vector or rotator Value Search skipped
  six engine struct types.
- **The engine has no news.** Branch `5.9` adds a localization run, a licence file and readme edits to the release.
- **Existing `.usmap` files stay valid.** CUE4Parse's mappings reader did not change.
- **zydis `4dccded` and minhook `6c159f4`: HOLD.** Records: [vendor-pin-reviews.md](vendor-pin-reviews.md).

## ACTION REGISTER

### VND14-A1 · ✅ **FIXED (build 3808)** · LOW · S — a vector / rotator Value Search skipped six struct types

`Radar::VectorStructNames` listed the struct names a scan accepts by exact match: `Vector`, `Vector3f`,
`Vector_NetQuantize`, `Vector_NetQuantizeNormal`, and `Rotator`, `Rotator3f`. Six more engine structs hold the same
three numbers and were not in it:

| struct | evidence (5.9.0-release) |
|---|---|
| `Vector_NetQuantize10`, `Vector_NetQuantize100` | `NetSerialization.h`: subclasses of `FVector` beside the two we accept |
| `Vector3d`, `Rotator3d` | `NoExportTypes.h`: three doubles each, also in 5.0.3; `Property.cpp` registers each as its own struct |
| `NiagaraPosition` | `NiagaraTypes.h`, UE5: a subclass of `FVector3f`; `UNiagaraDataInterfaceArrayPosition` holds an array of them |
| `DoubleVector` | `LidarPointCloudShared.h`, late UE4: three doubles, held directly by the point cloud asset |

**Outcome:** a search of type FVector or FRotator returned nothing, with no message, for a property declared with one
of them, or for an array, set, map or optional of them. The walker shows such a field correctly, and a Double or
Numeric search found the components of a direct field either way.

**Why only LOW:** most engine uses sit inside another struct, and a vector search does not descend into structs by
design. The gain is fields a game class declares directly.

**What shipped.** The names are in the list: the first four with red `8879b1c5` and green `be3ddffd`, and the last two,
which an independent review of that fix found, with red `7e724ac2` and green `3d0abe6d`. Every reader of the list also checks
the reflected size, so a struct that is not 12 or 24 bytes is still refused.

**Measured live** on DumperTest58 Shipping (UE 5.8) with `tools/verify/vector_struct_names_live.py`, which takes the
declared fields from the game's own reflection:

| struct | fields declared | reached, build 3806 | reached, build 3808 |
|---|---|---|---|
| `Vector3d` (`Vector3dCameraVariable.DefaultValue`) | 1 | 0 | 1 |
| `Rotator3d` (`Rotator3dCameraVariable.DefaultValue`) | 1 | 0 | 1 |
| `Vector` / `Vector3f` / `Vector_NetQuantizeNormal` | 299 / 5 / 1 | all | all |
| `Rotator` / `Rotator3f` | 38 / 1 | all | all |

No class of that fixture declares one of the other four directly, so those rest on the unit test and on the shared path.
The check also lists every other struct of 12 or 24 bytes the game declares; by their names, none is another triple.

## Reviewed, no action

- **RE-UE4SS templates (`6f8b8c7b`) and UEPseudo `4efbf90`:** every version's layout file gains an `FHashBucket` size
  block and loses nothing, so no offset we share moved. The bucket sizes matter to a reader of the engine's object hash
  tables; we read none, and that stays "do not adopt".
- **RE-UE4SS `41266aba` (a missed wake-up between two threads):** our game-thread queue does not share the fault. Each
  request has its own promise, and the game thread never waits for the pipe thread.
- **RE-UE4SS's other code commits:** a live-view menu, a directory watcher fix, exports for its mods.
- **CUE4Parse `2bb26bb3` "5.9":** ControlRig and RigVM package versions, nothing in memory. `b08c8cc0` (`Transform3d`)
  led to `VND14-A1`. The rest is archive formats, encryption keys, meshes and materials.
- **CUE4Parse `a7e32148`** moves a submodule that is not checked out here; it was not read. It is a separate generator,
  not the reader our files go through.

### The three game configs

| game | engine | what differs from stock | verdict |
|---|---|---|---|
| Dune Awakening | 5.2.1 | `UClass`, `AActor`, `UWorld`, `UDataTable` and others are longer; ProcessEvent at `+0x2A8` (stock `+0x268`), as before | works: we find the members we use by name, and the slot is inside the pattern scan's range |
| Star Wars Jedi: Fallen Order | 4.21 | `UClass` members from `ClassFlags` on; `Interfaces` at `+0x1B8` | works: `Interfaces` is measured, ProcessEvent is stock |
| Serpent's Gaze | 5.8 | only a signature for a function we do not use | nothing to check |

Audit #13's table says only `UClass` differs in Dune Awakening. That matched the config of that day; this one corrects
it. No Steam library on this PC lists any of the three games.
