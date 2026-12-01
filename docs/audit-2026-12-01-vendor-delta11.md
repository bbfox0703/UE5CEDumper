# Vendor audit #11 — RE-UE4SS / UEPseudo / minhook / CUE4Parse deltas + UE 5.9.0-preview-2, measured on a fixture · 2026-12-01

> **Provenance.** `vendor/` reference clones are gitignored and **unpinned**; every machine must re-sync with
> `sync_tools.ps1`, which never moves `vendor/UnrealEngine` and does not know `vendor/CUE4Parse`. State audited here:
>
> | clone / submodule | before (audit #10) | after |
> |---|---|---|
> | `vendor/UnrealEngine` | `5.8.4-release`; newest tag `5.9.0-preview-1` | **checkout unchanged**. New tag **`5.9.0-preview-2`** = `2f66b3f91297` (2026-11-16, 437 commits past preview-1); `origin/5.9` is 1,062 commits past it |
> | `vendor/RE-UE4SS` | `682a75f1` | **`f277aab8`** (9 commits) |
> | `…/deps/first/Unreal` (UEPseudo) | `029670f9` | **`eb5386d8`** (2 commits) |
> | `…/deps/first/patternsleuth` | pin `1d90b02c`, upstream `8e0c071` | unchanged, nothing past `8e0c071` |
> | `vendor/Dumper-7` | `2c1eae3` | unchanged |
> | `vendor/CUE4Parse` | `b4e95441` (2026-08-31) | **`f2add656`** (moved by hand, detached) |
> | `vendor/minhook` (submodule, compiled in) | `d94c64d`, reviewed to `8af6b4a` | 3 commits after the review; **bumped to `1e2fe86`** the same day (build 3782, the maintainer) |
> | `vendor/zydis` (submodule, compiled in) | `a95bb71`, reviewed to `4b31c34` | unchanged; 0 commits after the review: HOLD stands |
> | `vendor/nlohmann/json.hpp` (committed) | 3.12.0 | unchanged |

**Method.** The deltas are small and were read in full by one reader, except the engine (path-restricted diffs of
`Core`, `CoreUObject` and `Engine`'s public headers) and CUE4Parse (only its usmap reader and property-type files). No
agent was used. UE 5.9 was then **measured**: a fixture built with the 5.9.0-preview-2 editor, swept offline against its
own PDB, and read live by DLL 3780.

## BOTTOM LINE

- **UE 5.9 needs no new AOB.** On DumperTest59 Shipping and Development, all five globals resolve to the PDB's address,
  through the same winning pattern as on 5.8.4. No pattern that was right on 5.8 is wrong on 5.9.
- **UE 5.9 reads like 5.8.** Every offset the DLL detects is the same on both configurations, and the features tried live
  all work. Build 3772's `5.9.` needle is what recognises the fixture, whose own version resource says 1.8.
- **No upstream commit forces code.** One earlier deferral came due: the ProcessEvent slot of 5.9, now measured
  (`VND11-01`, build 3781).
- **minhook: bumped** to `1e2fe86` (build 3782): upstream has fixed both trampoline gaps we recorded, so the bump is no
  longer a trade (`VND11-02`).

## UE 5.9.0-preview-2

### Source delta, preview-1 to preview-2

Over `Core`, `CoreUObject` and `Engine/Classes|Public`: 16 files. `Object.h` gains a static `ActivePreviewPlatformName`
under `WITH_EDITOR`; `NameTypes.h` a friend declaration; the rest is wasm guards, warnings and editor code. No member, flag,
reflected name or virtual moved. Past the tag, `origin/5.9` changes one file of the layout set (`OverridableManager.h`,
which we do not read). Cascade, the audio device manager and the AudioMixer are unchanged.

### The fixture `[UE59-FIXTURE-2026-12-01]`

`DumperTest59` is DumperTest58's source, config and content, renamed by `tools/ue-sample/clone_project.py` and packaged
by `repackage.py --engine 5.9` (Shipping and Development, each with its PDB). Two things differ from an older engine:

- 5.9's newest build settings are `V8`, whose `IncludeTestsFolder = false` is shared with the installed engine. A target
  still on `V7` is refused ("modifies the values of properties"), so the clone asks for `BuildSettingsVersion.Latest`.
- The content still names the old module, so the clone writes `[CoreRedirects]` for the package and each renamed type.

### AOB sweep, against each binary's own PDB

`pdb_globals.py` for the truth, `pe_scan_patterns.py` for all 153 patterns, DumperTest58 (5.8.4) as the control:

| Target | Shipping: patterns right, 5.8.4 → 5.9 | first to resolve (both) | Development: patterns right | first to resolve (both) |
|---|---|---|---|---|
| GObjects | 7 → 7 | `GOBJ_ES53_1` | 5 → 5 | `GOBJ_ES53_1` |
| GNames | 12 → 12 | `GNAM_ES53_1` | 3 → 3 | `GNAM_LLM54_1` |
| GWorld | 12 → 13 | `GWLD_TQ_1` | 13 → 14 | `GWLD_TQ_1` |
| GEngine | 3 → 3 | `GENG_X1` | 4 → 4 | `GENG_X1` |
| SparseDelegates | 3 → 3 | `SPARSE_ES2_1` | 2 → 2 | `SPARSE_X1` |

Truth VAs (image base `0x140000000`): Shipping `GObjects=14a896340,GNames=14a7c7c40,GWorld=14a9161c8,SparseDelegates=14a53f7c0,GEngine=14a918b50`;
Development `GObjects=154bf0b00,GNames=154b06200,GWorld=154cd4df8,SparseDelegates=1547f73b0,GEngine=154cd8948`.

- The verdicts that changed at all: `GWLD_SAT52_1` (365) goes from no hit to right on its first hit on both;
  Development's `GWLD_SF_4` (310) gains a decoy behind its right hit, and `GOBJ_SAT52_2` (460) loses its 15 decoys. All sit
  behind the winner.
- **`GWLD_SF_2`** (audit #9's watch item): its verdict is unchanged from 5.8.4 on both, decoys only on Shipping (2 hits, 1 on
  5.8.4) and right on Development. `GWLD_TQ_1` (101) decides first.
- `GOBJ_ES53_1` (100) has 110 hits on Shipping (87 on 5.8.4), 1 of them right. The validator refuses the others, live as well
  as offline. Not new in 5.9.
- **Thin, unchanged from 5.8**: Development's GNames rests on three patterns and SparseDelegates on two.

### Live, DLL 3780, DumperTest59

| Check | Shipping | Development |
|---|---|---|
| UE version | 509, from the memory needle | 509 |
| Objects / item layout | 38,812 / 24 bytes, `unpacked57`, detected | 40,365 / 32 bytes, `unpacked57`, detected |
| Offset and scan verdicts against 5.8.4 (`fixture_smoke.py --baseline`) | equal but for the version and stride-probe counts | equal, same |
| Version ladder from a 504 seed (`a4_raise_ladder.py`) | 506, 507, 508 (as on 5.8) | not run |
| ProcessEvent | pattern scan: `vtable+0x250`, the PDB's address | PDB only: `0x250` |
| Soft pointer sub-path, FIRE `Conv_IntToString` (`vnd9_live.py`) | `Utf8StrProperty` at +0x10; returns "42" | not run |
| Queued invokes on the game thread (20 × CollectGarbage) | 20 of 20, gate kept | not run |
| Live Funcs snapshots; native stacks with the PDB | 34 of 34; 35 of 35 | not run |
| Optionals (`s6_optionals.py` l82, l84) | as on 5.8 | not run |
| Teleport pose / POV / relative, god mode, see-through, fly state | answered, god mode on and off, one actor hidden and restored | not run |
| World time x0.5, walk speed x2, each reset (build 3781) | 0.5 then 1.0; 1000 then 500 | not run |
| Cascade as engine: Property Search `Template` (build 3781) | `/Script/CascadeRuntime` `ParticleSystemComponent` found, and left out with game-only on | not run |
| Build 3781 against 3780 (`fixture_smoke.py --baseline`) | 0 verdict lines differ | not run |

The Live Funcs and optional rigs name `DumperTest58`; they were run with that name replaced, the rest unchanged.

## ACTION REGISTER

### VND11-01 · **FIX-low** · S — the ProcessEvent slot of 5.9 (audit #10's `VND10-02`, due) — ✅ done, build 3781

Audit #10 kept 509 unmeasured until RE-UE4SS ships `VTableLayout_5_09` or a 5.9 fixture's PDB measures it. RE-UE4SS has
not; the fixture has: the `UObject` vtable holds `UObject::ProcessEvent` at `0x250` on Shipping and Development (5.8.4
Shipping read the same way gives `0x250`, the table's value). The row is added, an engine past it extrapolates from it, and
the fallback's log says "measured" without naming the source, since this row is not a UVTD template.
`check_processevent_slots.py` prints a row no template covers. The pattern scan still comes first, and it finds the slot on
5.9, so no game behaves differently.

### VND11-02 · **BUMP** · M — minhook `d94c64d` → `1e2fe86` — ✅ done, build 3782 `[MH-BUMP-2026-12-01]`

`b428932` fixes exactly our `[MH-UPSTREAM-JCC-OPCODE2]` and `[MH-UPSTREAM-XBEGIN]`: an 8x `opcode2` is a Jcc only after a
`0F` escape, and any other relative instruction is refused. The other two commits raise CMake's minimum version. The audit
recommended to wait (no release tag, no other trigger); the maintainer chose the bump. Measured on 4,015,709 function
starts of 15 binaries: 1,903 refusals become right trampolines, none is lost and none is wrong. The record:
[vendor-pin-reviews.md](vendor-pin-reviews.md) § minhook.

## Recorded, no action (read)

- **RE-UE4SS**: Lua fixes (delegate and struct property writes, the StaticConstructObject hook's lock), CI, a keydown
  parameter rename. `UEPseudo`: the searcher-pool hook honours its config flag; the property cache is off below 4.17.
- **Phantom Blade Zero's config was rewritten** (`b5daa4cc`). Every offset build 3773 uses (`TUObjectArray`, `FField`,
  `FFieldClass::Name`, `UStruct`, `UFunction`) is the same. It corrects `sizeof(FFieldClass)` to 0x40 and adds shifted
  `AActor` bitfields and `UWorld` members; we read those through reflection, never by a fixed offset.
- **CUE4Parse**: usmap **version 5** (`EngineVersioning`) adds an engine version inside the optional version block. We write
  version 4 with no such block, which its reader still reads. It also gained a static usmap generator (UsmapGen).
- **patternsleuth**: nothing past the reviewed `8e0c071`, so no rescan.

## WHAT WAS NOT COVERED

- A preview, not a release: 5.9.0 itself, and a shipped 5.9 game, are still to be seen.
- `origin/5.9`'s 1,062 commits past the tag were diffed over the layout-critical headers only.
- A 5.9 target that opts in to reflection trimming (audit #10's `VND10-06`): the fixture does not.
- Cheat Engine, the Avalonia UI and the proxies were not driven on 5.9.
