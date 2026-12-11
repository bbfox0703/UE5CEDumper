# Vendor audit #12 — RE-UE4SS / Dumper-7 / CUE4Parse deltas, UE 5.9 branch · 2026-12-09 `[VENDOR-AUDIT12-2026-12-09]`

> **Provenance.** `vendor/` reference clones are gitignored and **unpinned**. This audit fetched each clone with git
> directly, doing what `sync_tools.ps1` does: fetch, fast-forward a clone that is on a branch, and leave
> `vendor/UnrealEngine`'s checkout alone. `vendor/CUE4Parse` was moved by hand, as in audit #11. State audited here:
>
> | clone / submodule | before (audit #11) | after |
> |---|---|---|
> | `vendor/UnrealEngine` | `5.8.4-release`; newest tag `5.9.0-preview-2` | **checkout unchanged**; no new tag. `origin/5.9`: 8 commits past audit #11's `7d3720ca` (now `60fc3e4e`, 2026-12-03). `origin/5.8`: unchanged |
> | `vendor/RE-UE4SS` | `f277aab8` | **`02d1208f`** (12 commits, 2026-12-08) |
> | `…/deps/first/Unreal` (UEPseudo) | `eb5386d8` | unchanged: RE-UE4SS still pins it, and upstream has nothing newer |
> | `…/deps/first/patternsleuth` | pin `1d90b02c`, upstream `8e0c071` | unchanged, nothing past `8e0c071` |
> | `vendor/Dumper-7` | `2c1eae3` | **`f5292d3`** (2 commits + 2 merges, 2026-12-06) |
> | `vendor/CUE4Parse` | `f2add656` | **`db6929e2`** (11 commits, moved by hand, detached) |
> | `vendor/minhook` (submodule, compiled in) | pin `1e2fe86`, reviewed to `1e2fe86` | 0 commits after the review |
> | `vendor/zydis` (submodule, compiled in) | pin `a95bb71`, reviewed to `4b31c34` | 0 commits after the review: HOLD stands |
> | `vendor/nlohmann/json.hpp` (committed) | 3.12.0 | unchanged |

**Method.** The deltas are small and one reader read them in full. There were two exceptions. For the engine, the diff
covered only the public headers of `Core`, `CoreUObject` and `Engine`. For CUE4Parse, only its usmap, property-type and
version files were read, plus the commit list. No agent was used, and no vendor code was built or run.

## BOTTOM LINE

- **No upstream commit forces code, a rebuild or a rescan.** There is no action register.
- **Dumper-7 9376404** ("fix FFieldClass layout on UE5.8.1") detects the vtable that `virtual ~FFieldClass()` puts in front
  of `FFieldClass::Name`. Our DLL has handled that since UE 5.8 support: `DynOff` probes `FFieldClass::Name` at 0x00 and at
  0x08 (`kFFieldClassNameProbes`, `IsVirtualDtorFFieldClass58`). The engine source puts the virtual destructor at
  `5.8.0-release`: it is absent at 5.7.0 and present at 5.8.0, 5.8.1, 5.8.4 and 5.9.0-preview-2. "5.8.1" in their title is
  where they met it, not where it started.
- **UE 5.9**: no new tag. The 8 commits on `origin/5.9` touch none of the layout headers.

## Recorded, no action (read)

- **RE-UE4SS 5f5e8b78**: their `ASMHelper` resolves the target of a `jmp`/`call` through Zydis. For a memory operand
  (`FF 25` / `FF 15`, `[rip+disp]`) it now reads the pointer stored at the address, where before it returned the address.
  This fixes their ProcessEvent lookup on some games. We have no such resolver:
  - We read ProcessEvent's address from UObject's vtable slot, not from a call site.
  - `Denken`'s thunk-follow takes immediate (relative) targets only, and leaves an indirect one unfollowed by design.
  - The `FF 15` / `FF 25` bytes in `Himmel.h` are context in a pattern; no resolver decodes them.
- **RE-UE4SS, the other 11 commits**: Lua bindings only. They cover the container fields of a struct written from a
  table, the `LocalObject` types' functions, a temporary type check in the UObject `__eq` metamethod, a compiler error, a
  stray debug log and documentation. No UE layout fact.
- **Dumper-7 d5ab285**: the SDK generator's XOR-string `FindFunctionChecked` now passes the function name instead of the
  outer name. It is code generation only.
- **CUE4Parse**: pak / IoStore reading (encrypted TOC chunk IDs, the Zen bulk-data header), asset-registry pre-versioning,
  `FObjectImport`'s package name, texture decoders, `UFastGeoContainer` for 5.8+, a new key and name map for an existing
  game, and two new games (`EGame` entries on UE 4.27 and UE 5.8). No change to its usmap reader or property types. We write usmaps and read no package.
- **minhook, zydis, UEPseudo, patternsleuth**: nothing new since their last review, so no rig run was due
  ([vendor-pin-reviews.md](vendor-pin-reviews.md) step 2).

## WHAT WAS NOT COVERED

- `origin/ue5-main`, `origin/ue6-main` and `origin/dev-5.9` moved too; as in earlier audits, only release tags and the
  release branches were read.
- 5.9.0 itself, and a shipped 5.9 game, are still to be seen (audit #11).
- The rest of CUE4Parse's 77 changed files: asset reading we do not do.
