# CE Bugs — Minesweeper

CE-specific quirks and undocumented behaviours hit while building against Cheat Engine.

> **Version coordinates (re-verified 2026-08-07 — every line number below was re-grepped, not trusted)**
>
> | What | Value |
> |------|-------|
> | CE **source tree** read | `D:\Github\cheat-engine`, tag **`7.5-195`**, HEAD `4178e037` |
> | Last **public** upstream commit | `upstream/master` `ec45d5f4` (2025-04-19) — the tree is level with it |
> | CE **binaries** installed | `C:\Program Files\Cheat Engine\`, **7.7.0.10568** (ProductVersion 7.7) |
> | Plugin SDK version | `CESDK_VERSION 6` (`cepluginsdk.h:16`) — unchanged in 7.7 |
>
> Two things this split means, and they are not the same claim:
> - **The public source is 7.5-era; the shipping binary is 7.7.** CE's GitHub repo lags its
>   releases, so "present in the source" does **not** prove "present in 7.7", and "absent from the
>   source" does not prove it was fixed. Each item below says which one it was checked against.
> - HEAD is **1 commit ahead of upstream** — the local `Assemblerunit.pas` fix in §4. It is not in
>   the public source. **Do not conclude from that it is missing from released CE**: §4 was then
>   measured in 7.7 and the shipping binary already behaves correctly. That inference was made in
>   an earlier revision of this file and the test disproved it, which is the cheapest possible
>   reminder that these two coordinates are separate evidence, not one fact stated twice.
>
> ⚠ Line numbers here are DERIVED from an external tree and `tools/check_derived_counts.py`
> cannot guard them (it only derives from this repo). Re-grep the identifier before trusting one.
> Deeper background on the plugin SDK: [ce-plugin-api-reference.md](ce-plugin-api-reference.md)
> and [ce-plugin-sdk-notes.md](ce-plugin-sdk-notes.md).

---

## 1. [Bug Report] CE Plugin SDK — Type 7 specialstringpointer is ignored

**Checked against:** source `7.5-195` — **all five line numbers below still land exactly.**
**Originally observed on:** CE 7.6 public.

Dev environment: making a Native C++ plugin using **Plugin SDK v6, Type 7 (Disassembler Line Renderer)**.

### The specialstringpointer is broken
Even change the `specialstringpointer` in Type 7 callback, CE never render comments in the Comment column.

**Root Cause:**
In `disassemblerviewlinesunit.pas`, the logic order is wrong:
1. Line 451: CE builds `specialstring` (Delphi string) with own comments.
2. **Line 496: CE copies `specialstring` to `specialstrings` (TStringList).** <-- PROBLEM!
3. Line 946–952: CE gives `pspecialstring` pointer to our Type 7 plugin.
4. Line 995–1001: CE draws the Comment column from the **TStringList** (already copied in Step 2).

So, when plugin modifies the string in Step 3, CE already finished the copy in Step 2. It just draws the old data. Other strings like `opcodestring` or `addressString` are OK because they are drawn directly from pointers.

> **Re-verified 2026-08-07 against `7.5-195`** — every step still holds at the stated line:
> `:451 specialstring:=d.DecodeLastParametersToString;` → `:496 specialstrings.text:=specialstring;`
> → `:946 pspecialstring:=@specialstring[1];` → `:952 handledisassemblerplugins(...)` (which forwards
> to the plugin handler via `:1266`/`:1270`) → `:995-1001` draws the Comment column from
> `specialstrings[i]`. The contrast is visible in the same procedure: the other three columns go
> through `DrawTextRectWithColor(..., paddressString / pbytestring / popcodestring)` at `:956`,
> `:960` and `:964` — straight from the pointers the plugin was handed, which is exactly why only
> the Comment column is dead. `specialstrings` is also what sizes the row (`:526-533`), so the
> height is fixed before the plugin runs too.

**Code Reference:**
```delphi
// disassemblerviewlinesunit.pas

// Step 2: TStringList is filled BEFORE plugins run
specialstrings.text := specialstring;  // line 496

// Step 3: Call plugin (Too late! Already copied)
pspecialstring := @specialstring[1];   // line 946
handledisassemblerplugins(..., @pspecialstring, ...); 

// Step 4: CE draws from TStringList, NOT from our modified pointer
for i := 0 to specialstrings.Count-1 do
  fcanvas.TextRect(..., specialstrings[i]); 
```

**Suggested Fix:**
Move the `specialstrings.text` assignment to after the plugin callback:

handledisassemblerplugins(@paddressString, @pbytestring, @popcodestring, @pspecialstring, @textcolor);

// Re-read specialstring from modified pointer
if pspecialstring <> nil then
  specialstrings.text := pspecialstring
else
  specialstrings.text := '';

---

## 2. `{` Character in DrawTextRectWithColor

**Checked against:** source `7.5-195`. **Corrected:** the brace handling is not at 1075.

`DrawTextRectWithColor` treats `{` as a colour-control escape. If plugin output contains a `{` in
opcode/address/bytes, the rendering becomes very messy with random colour blocks. This is not in
the SDK doc.

`:1075` is only where the function is *declared* — the `'{':` case is at **`:1177`**, and the
control letters it accepts are wider than the three originally listed:

| After `{` | Effect | Line |
|-----------|--------|------|
| `N` | reset both foreground and background to normal | `:1200-1204` |
| `H` | hex colour (`colorcode:=1`) | `:1205` |
| `R` | register colour (`colorcode:=2`) | `:1206` |
| `S` | symbol colour (`colorcode:=3`) | `:1207` |
| `B` + `RRGGBB` | **background** RGB — consumes 6 chars | `:1208-1213` |
| `C` + `RRGGBB` | **foreground** RGB — consumes 6 chars | `:1214-1219` |
| `}` | end of the escape | `:1220-1224` |

Two details that make this worse than "one reserved character", both visible in that block:

- **An unknown letter is swallowed, not rejected.** The `else raise exception.create(rsInvalidDisassembly)`
  is **commented out** at `:1226`, so the parser simply keeps consuming until it finds a `}`.
  A stray `{` therefore eats the rest of your string looking for a terminator.
- **`B` and `C` blindly consume 6 characters** (`inc(i,6)` at `:1212`/`:1218`) whether or not they
  are valid hex — `trystrtoint` failing only means the colour is not applied, not that the six
  characters come back.

**Workaround:** append Type 7 output to `opcodestringpointer` and do not emit `{`. If you cannot
guarantee that, escaping is not available — strip or replace the character.

---

## 3. Value-type numbering: the SDK header comment is wrong (and 7.7 fixed it)

**Checked against:** source `7.5-195` **and** the installed 7.7 header — the two differ, which is
the whole point of this entry.
**Originally observed on:** CE 7.6 public.

> **Reframed 2026-08-07 — the original entry named an artifact that does not exist.** It said the
> "SDK Header order" was wrong, which reads as though `cepluginsdk.h` declares a value-type enum.
> **It does not.** `grep -n "enum" cepluginsdk.h` returns exactly two: `PluginType` (`:18`) and
> `AutoAssemblerPhase` (`:19`). The wrong numbering was a **`//` comment** on one struct field,
> and CE has since corrected it.

CE's internal `TVariableType` (`commontypedefs.pas:15`) is the real numbering. The SDK header never
declares it in C at all — a plugin author has to write that enum themselves, which is exactly how
the wrong numbers got copied around.

The artifact that carried the bad numbering is `PLUGINTYPE0_RECORD.valuetype`, and it changed
between the version this repo reads and the version installed here:

```diff
  // cepluginsdk.h:35
- // 7.5 source tree  — WRONG from index 3 onward
- char valuetype; //0=byte, 1=word, 2=dword, 3=float, 4=double, 5=bit, 6=int64, 7=string
+ // 7.7 installed   — corrected, and now agrees with TVariableType for 0-9
+ char valuetype; //0=byte, 1=word, 2=dword, 3=int64, 4=float, 5=double, 6=string, 7=widestring, 8=bytearray, 9=binary
```

That one line is the **only** difference between the two headers; `cepluginsdk.pas` is
byte-identical, so the plugin C ABI itself is unchanged between 7.5 and 7.7.

**The authoritative list** (`commontypedefs.pas:15`) has **17** members, not the 8 the old comment
implied:

```
vtByte=0, vtWord=1, vtDword=2, vtQword=3, vtSingle=4, vtDouble=5, vtString=6,
vtUnicodeString=7, vtByteArray=8, vtBinary=9, vtAll=10, vtAutoAssembler=11,
vtPointer=12, vtCustom=13, vtGrouped=14, vtByteArrays=15, vtCodePageString=16
```

**Why it bites.** `MainUnit.pas:9743` fills `valuetype` straight from the record's `VarType`, and
`:9767-9768` writes whatever you leave there **back into the cheat-table entry** when your Type 0
callback returns TRUE. Writing `3` meaning "float" silently retypes the row as an 8-byte **Qword**;
writing `5` meaning "bit" gives **Double**.

**Workaround:** ignore the header comment in either version and use `TVariableType`. In CE Lua the
same ordering applies — `mr.Type == 11` is an AA-script row, and 7.7's shipped `defines.lua`
confirms `vtQword=3` / `vtAutoAssembler=11` independently.

See [ce-plugin-sdk-notes.md](ce-plugin-sdk-notes.md) §10 and
[ce-plugin-api-reference.md](ce-plugin-api-reference.md) §11 for the full treatment.

---

## 4. r/m16, imm8 sign-extension bug for value 0x80–0xFF

> **Status (2026-08-07): FIXED in the shipping 7.7 binary. Still present in the last public source.**
>
> **Measured, not inferred.** `cmp bx, AA` typed into CE **7.7.0.10568**'s Auto Assemble produces:
> ```
> 7FF6F29B0000 - 66 81 FB AA00         - cmp bx,00AA
> ```
> That is the "Expected (Correct)" row of the verification table below — `81` opcode, 16-bit
> immediate, no sign extension. A released 7.7 does **not** have this bug.
>
> **The source says the opposite, and that is the whole reason this file now carries two version
> coordinates.** `upstream/master` (`ec45d5f4`, 2025-04-19) still reads `if vtype=16 then` at
> `Assemblerunit.pas:6845`, and local commit `4178e037` — the single commit our checkout is ahead
> by — is what patches it. CE's public repo lags its releases, so reading the source alone would
> have left this entry asserting a defect that the CE you actually run does not have. This is the
> first item where the two coordinates genuinely disagreed, and the binary won.
>
> Everything below is kept as the analysis of a **real defect in the last public source**. It still
> applies if you build CE from GitHub — which is why the fork carries the patch — and it is a
> worked example of how to find this class of bug. It does **not** describe a released 7.7.

### Problem
When we use instructions like `cmp bx, AA`, the assembler is wrong. It use `r/m16, imm8` (opcode `83`) encoding. The CPU will do sign-extend for `0xAA` and it become `0xFFAA` (-86), but user actually want `0x00AA` (170).

#### Reproduction
```asm
cmp bx, AA    ; user want: compare BX with 170 (0x00AA)
```

#### Actual (Wrong)

```
66 83 FB AA        cmp bx, FFAA    ; sign-extended 0xAA -> 0xFFAA = -86
```

#### Expected (Correct)

```
66 81 FB AA 00     cmp bx, 00AA    ; use 16-bit immediate = 170
```

Now, if we write `cmp bx, 00AA` (add zero in front), it is OK because `StringValueToType` will see length and use `vtype=16`. But we think just `AA` should also work correctly.

---

### Root Cause

In `Assemblerunit.pas` line 6845, the `r/m16, par_imm8` handler only check `vtype` to decide upgrade to `imm16` or not:

```pascal
if vtype=16 then    // <- only check string length type
```

For the value `AA`:
* `ConvertHexStrToRealStr("AA")` -> `"$AA"`
* `StringValueToType("$AA")` -> length is 3 -> **vtype=8**
* `SignedValueToType(170)` -> 170 > 127 -> **signedvtype=16**

Because `vtype=8` (not 16), the assembler skip the upgrade. Then it send `byte(0xAA)` as `imm8`, so CPU do sign-extend to `0xFFAA`.

I check 32-bit code (`r/m32, par_imm8` at line 6982), it is already correct:

```pascal
if (vtype>8) or (opcodes[j].signed and (signedvtype>8)) then    // <- this is correct
```

So 16-bit path just forgot to check the `signed` flag.

---

### Fix

**Change line 6845**. Just add the `signed` and `signedvtype` check like 32-bit path:

```pascal
// Old code:
if vtype=16 then

// New code:
if (vtype=16) or (opcodes[j].signed and (signedvtype>8)) then
```

This means we will upgrade `imm8` to `imm16` when:

1. User write 16-bit string (like `00AA`).
2. **OR** Opcode has `signed: true` AND the value is bigger than signed-byte range (> 127 or < -128).

---

### Affected Instructions

All `r/m16, imm8` with `signed: true` have this problem (the ALU group):

| Mnemonic | Opcode Line | Encoding |
| --- | --- | --- |
| ADD | 182 | 66 83 /0 |
| ADC | 166 | 66 83 /2 |
| AND | 213 | 66 83 /4 |
| CMP | 351 | 66 83 /7 |
| OR | 1027 | 66 83 /1 |
| SBB | 1576 | 66 83 /3 |
| SUB | 1703 | 66 83 /5 |
| XOR | 2658 | 66 83 /6 |

These all have same bug: if immediate value is 0x80–0xFF, it will become 0xFF80–0xFFFF in 16-bit register.

---

### Verification

I tested these cases, now they are all correct:

| Input | Before (Wrong) | After (Correct) |
| --- | --- | --- |
| `cmp bx, AA` | `66 83 FB AA` (FFAA) | `66 81 FB AA 00` (00AA) |
| `cmp bx, 80` | `66 83 FB 80` (FF80) | `66 81 FB 80 00` (0080) |
| `cmp bx, FF` | `66 83 FB FF` (FFFF) | `66 81 FB FF 00` (00FF) |
| `cmp bx, 7F` | `66 83 FB 7F` (007F) | `66 83 FB 7F` (No change, safe) |
| `cmp bx, 05` | `66 83 FB 05` (0005) | `66 83 FB 05` (No change, safe) |
| `add bx, C0` | `66 83 C3 C0` (FFC0) | `66 81 C3 C0 00` (00C0) |

---

## 5. Embedded table Lua file stays cached after re-embed (no reload until CE restart)
**Tested CE Version:** 7.6, 7.7

When a table Lua file (e.g. `ue5_invoke_helper.lua`, added via **Table → Add File…**) has already been `load()`-ed in the current session, **swapping it for an updated copy does NOT take effect** — even if you remove the old file and re-add the new one. CE keeps the previously-loaded globals in the main Lua engine for the rest of the session.

> **Mechanism, corrected 2026-08-07 (source `7.5-195`): nothing caches the FILE.** The title says
> "cached" and that is the wrong mental model, which matters because it sends you looking for a
> cache to invalidate. `findTableFile` (`LuaTableFile.pas:115`, registered at `:189`) really does
> hand back the new blob and `load()` really does compile it. What persists is the **Lua state**:
> CE has exactly one, and it never rebuilds it when a table file is added, removed or the table is
> closed — the only thing that makes a new state is the Lua-callable `resetLuaState`
> (`LuaHandler.pas:5108`, whose own comment reads *"this creates a NEW lua state (cut doesn't
> destroy the current one)"*). So the globals from the first `load()` simply stay, and point 1
> below is what stops the fresh source from overwriting them. **The file is not cached; your
> globals are still alive and your own guard is refusing to replace them.**

Two things compound this:
1. **Helpers use a re-declaration guard.** Our `ue5_invoke_helper.lua` wraps its functions in `if not setDebugCamera then … end` so multiple AA Scripts loading the helper don't redefine it. Once the function exists as a global, a later `load()` of the file's source runs the guard, sees the global, and **skips the redefinition** — so the stale function persists.
2. **`findTableFile` returns the embedded blob**, and `load()` compiles fresh source, but (1) means the fresh source's definitions are never installed over the already-present globals.

**Symptom we hit:** after fixing `setDebugCamera` (executeCodeEx → mailbox) and re-exporting + re-embedding the helper, the generated record still ran the OLD function and returned `state=nil`. Deleting and re-adding the file did nothing.

**Workarounds:**
- **`resetLuaState()` from the Lua console** — cheapest fix, and it was missed originally. It is a
  registered CE Lua function (`LuaHandler.pas:16613`; documented in 7.7's `celua.txt:138`) that
  installs a brand-new Lua state, so every stale global disappears and the next `load()` takes.
  **Caveat, and CE says it out loud:** it does not destroy the old state — `celua.txt` calls it a
  memory leak. Fine for an iteration loop, not something to wire into a script.
- **Fully restart Cheat Engine** (closing just the table or the Lua engine window is not always enough — a full CE restart reliably clears the cached globals).
- **Or** make the generated script self-contained so it doesn't depend on the embedded helper at all (what we did for "Copy CE Script": inline the mailbox round-trip, no `findTableFile`). This sidesteps the cache entirely.
- A helper could also force-reload by clearing its own globals before redefining (e.g. drop the `if not …` guard, or set the functions to `nil` first), but that defeats the multi-load guard, so the self-contained route is preferred.

---

## 6. `errorOnLookupFailure` — `celua.txt` says the default is TRUE, the source sets it FALSE

**Checked against:** the 7.5-195 **source** (both branches read); the 7.7 **binary** was NOT run, so
the source's behaviour is proven for 7.5 and *inferred* for 7.7. That gap is the whole reason the fix
described below covers both possibilities instead of picking one.

CE's own Lua documentation states:

> `errorOnLookupFailure(state)`: If set to true (default) address lookups in stringform will raise an error…

— `celua.txt:229` in the installed 7.7, byte-identical at `Cheat Engine/bin/celua.txt:196` in the
7.5 clone. **The source does the opposite.** `TSymhandler.create` ends with

```pascal
  ExceptionOnLuaLookup:=FALSE;          // symbolhandler.pas:6688
```

and that flag is what gates the raise:

```pascal
function TSymhandler.getAddressFromNameL(name: string; ...):ptrUint;  //Lua
begin
  result:=getAddressFromName(name, waitforsymbols, e);
  if e then
  begin
    if ExceptionOnLuaLookup then                          // symbolhandler.pas:5082
      raise symexception.Create(...)
    else
      result:=0;                                          // <- the DEFAULT
  end;
end;
```

An exhaustive search of the clone (`grep -rn -i exceptiononlualookup`) returns four hits — the field
declaration at `symbolhandler.pas:300`, that use at `:5082`, the constructor at `:6688`, and nothing
else. The **only** writer is the Lua-facing setter `errorOnLookupFailure`
(`LuaHandler.pas:9093-9111`, registered at `:16813`). Nothing in CE's Pascal ever sets it true.

**So by default `getAddress("NoSuchSymbol")` returns the integer `0`.** It raises only if a script
somewhere in the session called `errorOnLookupFailure(true)` — and *then* the exception is converted
to a real Lua error by the wrapper's `except` arm (`LuaHandler.pas:4374-4391`,
`lua_pushstring` + `lua_error` on Windows/x64).

### Why this cost us something

Audit #5's finding AA4 asserted, as "CE source-verified", that a bare `getAddress` **raises** on a
missing symbol and that `scripts/ue5_dissect.lua`'s `if fn == nil or fn == 0 then error(…)` was
therefore dead code. Acting on that would have **deleted a live guard** — the only thing that turns
"the DLL was never injected" into a message naming the export, rather than an `executeCodeEx` call
to address 0 reporting `Failure launching thread`. The premise came from reading the wrapper's
`except` block (which does raise) without checking whether the resolver beneath it ever throws.

### What to do about it

**Handle both.** A script cannot know which state CE is in — any table or AA script the user loaded
can have flipped the flag, and it is global and never reset. The correct shape is the one
`ue5_dissect.lua` now uses:

```lua
local fn = getAddress(name)                    -- 0 by default, raises if the flag is on
if fn == nil or fn == 0 then error("… not found: " .. name) end
```

`getAddressSafe` is **not** a drop-in replacement: it returns **nil**, not 0
(`LuaHandler.pas:4329-4332` sets the C-function's *result count* to 0, so Lua receives no value),
which is why the `fn == nil` half of that test is doing real work too.

---

## Appendix: other CE defects, and who owns them

The six entries above are **bugs we hit** — each has a symptom we saw and a workaround we used.
A 2026-08-07 re-audit of the CE 7.5-195 source turned up roughly eighteen more genuine CE-side
defects. **None is listed here as an entry**, for two reasons: we have not hit any of them, and
each already has an owner in a reference doc that explains it at the point of use. Duplicating
them into a second file is how two copies of a fact start disagreeing.

This index exists only so they are *findable* from the file you actually open when CE misbehaves.
One line each; the detail stays with the owner.

**CCODE / AutoAssembler** — owner: [ce-ccode-reference.md](ce-ccode-reference.md) §3, §12, §13.
Note this repo emits `{$lua}` blocks, **not** `{$CCODE}`/`{$LUACODE}`, so none of these bites us
today; they matter only if that changes.

| Defect | Where |
|--------|-------|
| Comma-separated params (`{$CCODE a=RAX,b=RBX}`) are **silently dropped** — the parser splits on space only | `autoassemblercode.pas:194` |
| A **mistyped register name** does not error: it binds to RAX and is written back to RAX on exit | `:197`, `:245`, `:285-286` |
| `RBPF` lands on `0x228` — the stub's saved-RSP pointer → **crash**; `RSPF` lands on `0x230` → **RBP corruption** | `:808` / `:866` vs the stub stores `:313-327` |
| `PREFIX=` written on a `{$CCODE}` line injects a **phantom `PREFIX` variable** bound to RAX | `:769-770`, `:1289-1290` |
| With `PREFIX` set, half the **unprefixed AA labels are never created** — `symbols[i shr 1]` where `i` was meant | `:1455` |
| An out-of-range `XMMn` does not error; it **re-emits the previous parameter's declaration** (the read loop never clears `s`) | `:801-817` |
| **64-bit LUACODE reading `RSP` returns R9** — `+24` is inside `readPointer()` instead of after the deref | `:1003` (cf. correct C side `:806`) |
| **32-bit LUACODE reading `ESP`** uses a `*8` stride where the slot needs `*4` | `:1023` |

**Plugin exports** — owner: [ce-plugin-api-reference.md](ce-plugin-api-reference.md) and
[ce-plugin-sdk-notes.md](ce-plugin-sdk-notes.md).

| Defect | Where |
|--------|-------|
| `ce_assembler` **discards** `Assemble()`'s boolean and hardcodes `result:=true` — check `*returnedsize`, not the return value | `pluginexports.pas:774`, `:790` |
| …and has **no `try..except`**, so `EAssemblerException` unwinds out of a `__stdcall` export into your frames | `Assemblerunit.pas:3647` and five more raise sites |
| `ce_disassembler` does a **1-byte `StrCopy` overflow** when `length(s) == maxsize` — pass `sizeof(buf)-1` | `pluginexports.pas:793-809` |
| Type 0 **leaks the record on every click** (`getmem`, never freed), and leaks `offsets` too if you return FALSE (the free sits inside the TRUE branch) | `MainUnit.pas:9724`, `:9735`, `:9771` |
| `timer_onTimer` **silently starts the timer** (`enabled:=true`), and the SDK exports no way to stop one — only `object_destroy` | `pluginexports.pas:291` |
| `previousOpcode` has **no failure return** — on total failure it falls back to `address-1`, so the usual `== 0` guard is dead code | `disassembler.pas:15823` |
| `previousOpcode` also **mutates CE's shared `defaultDisassembler`** (`aggressivealignment`) while `TDisassembler`'s critical section is commented out → data race from a worker thread | `disassembler.pas:15802-15803`, `:16555` |
| Eleven `ExportedFunctions` slots are **permanently `nil`**, driver or no driver | `plugin.pas:1872`–`:1915` |
| `ce_messageDialog`'s **button mapping is unguarded** — an out-of-range value hands a garbage set to `MessageDlg` (the align mapping next door *does* have an `else`) | `pluginexports.pas:2218-2222` |
| CE **loads your DLL twice**: a throwaway probe (LoadLibrary → `GetVersion` → FreeLibrary) runs before the real load, so never init global state in `GetVersion` | `plugin.pas:1497`, `:1522`, `:1525` |

**Scanning** — owner: [ce-memory-scanning-internals.md](ce-memory-scanning-internals.md).

| Defect | Where |
|--------|-------|
| `AsyncAOBScan` **silently discards its alignment arguments** (hardcoded `fsmNotAligned`), which makes the 4th/5th arguments of Lua `AOBScanUnique` / `AOBScanModuleUnique` **dead** | `simpleaobscanner.pas:120` |
| `VirtualQueryEx_StartCache` is a **no-op stub on native Windows** — CE's own comment is `//don't use it in windows`; only the ceserver path implements it | `NewKernelHandler.pas:1515-1518`, installed `:2406` |
| `TVirtualAllocEx` / `TVirtualProtectEx` / `TVirtualQueryEx` publish `dwSize` as **`DWORD`**, so a 64-bit size passed through the plugin table is truncated to its low 32 bits | `NewKernelHandler.pas:589`, `:590`, `:592` |

> **Why the AOB row does not affect us.** Our emitted `AOBScanModuleUE` helper
> (`Services/CeXmlExportService.cs`) drives `createMemScan()` + `ms.firstScan(...)` directly instead
> of going through `simpleaobscanner.pas`, which happens to make it immune. Its 14 arguments were
> re-checked against the Lua binding's parameter order (`LuaMemscan.pas:54-77`) and all land in the
> right slots, including `'+X-C-W'` in `protectionflags` (`:70` → `parseProtectionflags` `:81`).

**CE Lua `executeCodeEx`** — owner: [ce-plugin-sdk-notes.md](ce-plugin-sdk-notes.md) §13.
Unlike the groups above, this one **does** run on every path we emit: `scripts/ue5_dissect.lua`'s
`callDLL` and `Services/CeLuaHygiene.cs`'s `AppendCallDllHelper` both go through it.

| Defect | Where |
|--------|-------|
| **SUSPECTED, NOT VERIFIED —** `closehandle(thread)` looks **unreachable**: all four branches `exit()` before it and the `finally` does not close it either, so every call would leak one thread handle in cheatengine.exe. Read only in the 7.5 source; **the 7.7 binary was not probed** — §4 above is the standing reminder that those are different facts. Probe: `(Get-Process cheatengine).HandleCount` before/after N calls | `LuaHandler.pas:11893`, `finally` at `:11901-11917` |
| `WAIT_TIMEOUT` sets `dontfree := true`, so the `finally` skips `VirtualFreeEx` on the stub, the result address, **and every string allocation** — a timeout permanently leaks *target-process* memory, and repeats accumulate. Deliberate (the remote thread may still be running), but documented nowhere; `freeExecuteCodeExStub` is the reclaim path | `LuaHandler.pas:11880` vs `:11907`, `:11412` |

> **Not a CE defect, but the trap next door:** a `nil` timeout means **INFINITE**, not "use a
> default" (`:11504-11505`), and the wait pumps no messages — so `executeCodeEx(1, nil, fn, ...)`
> can freeze CE's GUI permanently with no UI-level recovery. That one is ours to fix at the call
> site, not CE's; see ce-plugin-sdk-notes.md §13.3 and [todo.md](todo.md).

### Measured in CE 7.7 by the AOBMaker project (added 2026-11-19; two groups added 2026-12-09)

These six groups come from outside this repo. AOBMaker, a Cheat Engine plugin project, measured
them in CE **7.7.0.10568**, driven headless through real enables and real `reassemble()` output
(x64 and x86 unless a row says otherwise), and read the causes in the 7.5 source. They differ from
the groups above in two ways. **No reference doc here owns them**, so these rows are the only copy.
And the first five sit on paths **UE5CEDumper does not use**: every AA script we emit is `{$lua}`
blocks plus, in one register-symbol script, `define` / `registersymbol`, so CE's assembler never
assembles an instruction of ours, directly or through AOBMaker. Each group says whether it can
still reach us.

**Seen** column: **7.7** = measured in 7.7; **7.6** = measured in 7.6; **7.5 src** = read in the
7.5-195 source only, never measured. A 7.5 line beside a 7.7 measurement is where the source
*explains* it; by the box at the top of this file it does not prove the 7.7 binary. Every CE line
below was re-read at 7.5-195 on 2026-11-19, and those of the two groups added 2026-12-09 on that day.

**AutoAssembler `reassemble()`** — owner: none here. **Bites us: no.** No generator
(`Services/*ScriptGenerator.cs`, `CeXmlExportService.cs`, `CeLuaHygiene.cs`) and nothing in
`scripts/*.lua` or `scripts/UE5CEDumper.CT` emits `reassemble(` or a copied original instruction.
`reassemble(addr)` copies no bytes: its handler (`autoassembler.pas:2502-2559`) calls
`GetOriginalInstruction` (`frmautoinjectunit.pas:1117-1277`), which disassembles the instruction and
hands the **text** back to the assembler. An instruction whose text does not survive that round trip
is rejected, silently changed, or stripped of its prefix.

*Rejected with "Failure assembling ..."*

| Defect | Seen | Where |
|--------|------|-------|
| `popcnt`, every form | 7.7 | `Assemblerunit.pas:1268-1269` (the only `POPCNT` entries) |
| `andn` with a register third operand | 7.7 | `Assemblerunit.pas:222` (third operand `par_m32` only) |
| VEX `vcvtsi2sd`, every form (printed `vcvtsi2sd xmm0,eax,[rbx+10]`); VEX `vcvtsi2ss` with W1 (r/m64) | 7.7 | `Assemblerunit.pas:1829-1830` (`par_rm32` only) |
| `vdivsd`, register and memory: printed as `divsd x,y,z` | 7.7 | — |
| `vpermilps` / `vpermilpd`, every form | 7.7 | `Assemblerunit.pas:2290-2297` (first operand `par_m128` / `par_m256`) |
| `pextrw` to a register (`66 0F C5`, MMX `0F C5`, the `66 0F 3A 15` register form) prints `pextrw ecxxmm6,04`; VEX `vpextrw` (C5) fails "Invalid register". The `66 0F 3A 15` store to memory is byte-identical | 7.7 | — |
| VEX `vcmpss` with a memory operand: the m32 operand prints as `dqword ptr` | 7.7 | `Assemblerunit.pas:1796` (`par_xmm_m64`) |
| Reserved NOPs `0F 18 /4-7` and `0F 19`–`0F 1E` print no text, so the error names nothing (memory and register forms, with or without `67`). `0F 1F` nop is fine | 7.7 | `disassembler.pas:2892-2945` (cases only for `0F 18 /0-3` and `0F 1F /0`) |
| `shld` / `shrd` with the count in `cl` (16/32/64-bit, memory and register), and 16-bit `shrd` imm8 (`66 0F AC`). `shld` imm8 and 32/64-bit `shrd` imm8 are fine | 7.7 | — |
| `prefetcht0/t1/t2/nta` (`0F 18 /0-3`): `reassemble()` fails (t0 prints as `prefetchto`), and typed text rejects every Intel spelling tried (`prefetcht0/t1/t2/nta`, with or without `byte ptr`); CE's own table spellings `PREFETCH0/1/2/A` were not tried. The t1/t2 RIP-relative forms were inferred, not measured; `prefetchw` is fine | 7.7 | `disassembler.pas:2903` (`prefetchto`); the 7.5 table names them `PREFETCH0/1/2` and `PREFETCHA` (`Assemblerunit.pas:1279-1282`) |

*Silently assembles a different instruction* (x64 unless the row says otherwise)

| Defect | Seen | Where |
|--------|------|-------|
| `D3 /0-7` (rol ror rcl rcr shl shr sal sar) dword/qword `[m],cl` → byte `D2` (16 x64 rows, 8 x86 rows). Word and register forms are fine | 7.7 | — |
| `48 C1 /0-7` qword `[m],imm8` → dword | 7.7 | — |
| `48 F7 /2-7` (not neg mul imul div idiv) qword `[m]` → dword | 7.7 | — |
| `FE /1` `dec byte [m]` → dword: it prints `dec [rbx+20]` with no size. x64 and x86 | 7.7 | — |
| `C0 /6` (the SAL imm8 alias) prints as `rol` and assembles ROL (`D0`/`D1`/`D2`/`C1 /6` become SHL, the same operation) | 7.7 | — |
| `crc32 r,m16/m32/m64` → the m8 form (printed with no size). Register forms are fine | 7.7 | — |
| `cvtsi2sd xmm,qword [m]` → dword (printed with no size). `cvtsi2ss` prints the size and keeps REX.W | 7.7 | — |
| `andn r,r,[m]` → `F2 C4 E2 78 41 10`: the table's `F2` comes out as a prefix | 7.7 | `Assemblerunit.pas:222` (`bt1:$f2`) |
| x86 `retf` → `ret` | 7.7 | — |

*Prefixes dropped*

| Defect | Seen | Where |
|--------|------|-------|
| `lock`, `rep` and `repe`/`repne` vanish (`lock xadd`/`cmpxchg`/`add`/`inc`, also after a REX; `rep movsd`/`stosq`/`stosd`; `repne scasb`; `repe cmpsb`): the lock is gone and the rep form runs once | 7.7 | opcode + parameters only (`frmautoinjectunit.pas:1274`); the prefix sits in `LastDisassembleData.prefix` (`disassembler.pas:1902-1922`), which this path never reads; the version that carried it is commented out (`autoassembler.pas:2546-2556`) |
| String instructions print the mnemonic only, so `fs:`/`gs:` (the source becomes DS, base 0) and `67` (`[esi]`/`[edi]` → `[rsi]`/`[rdi]`) are lost | 7.5 src | `disassembler.pas:12576-12701` |
| The implicit `[edi]` of `maskmovq`/`maskmovdqu`/`vmaskmovdqu` loses its `67` the same way | 7.5 src | `disassembler.pas:10145-10167` |

Unaffected (7.7): mandatory `F2`/`F3`/`66` on `0F`-map opcodes; `pause` (prints `nop 2`, reassembles
to `66 90`, still a NOP hint); `rep ret`, `bnd`, branch hints; ModRM and moffs `fs:`/`gs:` (printed
and kept).

*x64 RIP-relative rewrite.* `reassemble()` never keeps a RIP-relative operand RIP-relative. The
handler passes `is64Bit` as `farjmp` (`autoassembler.pas:2523`), so every such instruction is
rewritten with an absolute address (`frmautoinjectunit.pas:1145-1272`). Plain moves and SSE loads
and stores come out right, near and far (measured):

- A load into a 32/64-bit GPR becomes `mov <dest64>,address / mov dest,[dest64]`.
- Everything else becomes `push R / mov R,address / op ...[R]... / pop R`. R is the first of rax,
  rbx, rcx, rdx and r8 whose name the instruction text does not contain, so an instruction that
  names `eax` gets `rbx`. Example: `vmovsd xmm3,[rip+X]` becomes
  `push rax / mov rax,address / vmovsd xmm3,[rax] / pop rax`.

The defects are only the forms below.

| Defect | Seen | Where |
|--------|------|-------|
| Instructions that READ their 32/64-bit GPR destination (add, cmp, adc, `imul r,m`, crc32) or write it conditionally (cmovcc, bsf, lar). CE puts the address into the destination itself, so the old value is lost: `add ecx,[rip+X]` becomes `mov rcx,address / add ecx,[rcx]` | 7.7 | `frmautoinjectunit.pas:1172-1176`, register test `:1015` |
| Instructions that use the borrowed register implicitly (`imul`/`mul`/`div m`, cmpxchg: the pop overwrites the result) or use the stack (`push`/`pop [rip]`). CE picks R from the names in the text only, so implicit uses are not seen | 7.7 | `frmautoinjectunit.pas:1181-1248` |
| In that fallback, text naming `rsp` emits only the original-code comment, so the instruction vanishes from the cave: the register picks are one if/else chain and `usedreg2` is never set | 7.5 src | comment `frmautoinjectunit.pas:1150`; picks `:1186-1239`; rsp branch `:1250-1270` |

On a real fixture (7.7, 3/3 runs each), add/cmp 32/64-bit, `cmovne r64`, `imul m32`,
`mul dword ptr [rip]` and `lock add [rip],eax` ran wrong or faulted. Correct: `lea` (rewritten to
`mov r,address`, `frmautoinjectunit.pas:1165-1169`), the other 81 read/write forms, and `jmp`/`call qword ptr [rip+X]`
near and far, which 7.7 routes through a slot of its own
(`push rax / mov rax,[slot] / mov [own slot],rax / pop rax / jmp qword ptr [own slot]`), not the way
the 7.5 source reads.

*x86 (32-bit code)*

| Defect | Seen | Where |
|--------|------|-------|
| 16-bit addressing (`67` in 32-bit code) prints an empty operand | 7.5 src | `disassembler.pas:840-845` |
| `jecxz` / `loop` lose their `67`: the `E0`–`E3` block never tests it (`E3` tests `66` only), and JECXZ assembles as bare `E3` | 7.5 src | `disassembler.pas:14858-14958` (the `66` test `:14929`); `Assemblerunit.pas:729` |

**AutoAssembler labels, x86** (added 2026-12-09) — owner: none here. **Bites us: no.** UE5CEDumper
emits no instruction text, so no `loop` / `jecxz` and no labels. These are typed AA lines, not
`reassemble()` output.

| Defect | Seen | Where |
|--------|------|-------|
| On a 32-bit target, `loop`, `loope`, `loopne` or `jecxz <label>` with the label defined AFTER the line (a forward reference) makes CE refuse the whole script at enable: `Failure assembling loop 00A70004 at 00A70001`. Measured with real enables against a fixture: 14 script rows over several AOB and copy styles, plus one mutant. The same lines on a 64-bit target, and a backward reference on x86, enable and run correctly. **Workaround** (measured in 7.7): write `loop short <label>` / `jecxz short <label>`; the same scripts with `short` added enable and run correctly, and the control without it still fails | 7.7 | When a label is defined, CE re-assembles every earlier line that named it: plain `assemble(...)` on a 64-bit target, `assemble(..., apLong)` on any other, and a failure raises `rsFailureAssembling` (`autoassembler.pas:3801-3812`). `apLong` sets `overrideLong` unless the text holds `SHORT `, `LONG ` or `FAR ` (`Assemblerunit.pas:5169-5182`). With `overrideLong`, the `par_rel8` direct-address path looks only for a `par_rel32` form of the mnemonic (`:8189-8226`), and LOOP, LOOPE, LOOPNE, LOOPNZ, LOOPZ and JECXZ have rel8 entries only (`:729`, `:826-830`) |
| With `SHORT` in the text CE does no range check on the rel8: it keeps the low 8 bits of the distance, so a target out of rel8 reach assembles silently to a wrong address instead of failing. Use `short` only when the distance is known to be under 128 | 7.5 src | the `overrideShort` arm, `Assemblerunit.pas:8216-8224` |

**AutoAssembler, BMI and EVEX (x64)** (added 2026-12-09) — owner: none here. **Bites us: no.**
UE5CEDumper emits no instruction text and no `reassemble()`. Measured in CE 7.7 64-bit through a harness on
2026-11-20, with three re-checks on 2026-12-09, in two ways:

- **(T)**: typed text through `autoAssemble`, then the written bytes read back. The control
  `vaddps ymm0,ymm1,[rcx]` wrote the expected `C5 F4 58 01`.
- **(R)**: bytes written into the target, CE's `disassemble` read back, then `alloc(x,$100,<near>)` +
  `reassemble(addr)`.

The expected bytes were worked out by hand from the Intel SDM, and every run's negative control reported FAIL, as it
must. `mulx rax,rbx,[rcx]` and `rorx rax,[rcx],5` are fine (T).

| Defect | Seen | Where |
|--------|------|-------|
| `blsr`, `blsi` and `blsmsk r,[m]`, and the 32-bit register forms of blsr/blsi, are mis-encoded with an `F3` in front of the VEX prefix, and raise #UD when run: `blsr rax,[rcx]` → `F3 C4 E2 F8 C8`, whose ModRM is a register form as well. The same fault as `andn r,r,[m]` → `F2 C4 ...` in the `reassemble()` tables above: the table's byte comes out as a legacy prefix. (T) | 7.7 (blsi, blsmsk re-checked 2026-12-09) | the table gives each `bt1:$f3` (`Assemblerunit.pas:238-240`), as `andn` has `bt1:$f2` (`:222`) |
| `pdep` / `pext r,r,[m]` silently put a register in place of the memory operand: `pdep rax,rbx,[rcx]` → `C4 E2 E3 F5 C3` = `pdep rax,rbx,rbx`; `pext rax,rbx,[rcx]` → `C4 E2 E2 F5 C3` = `pext rax,rbx,rbx`; `pdep eax,ebx,[rcx]` → `pdep eax,ebx,ebx`. (T) | 7.7 (the 32-bit pdep re-checked 2026-12-09) | the table has the r/m as the second operand and a register as the third (`Assemblerunit.pas:1151-1152`), where Intel's r/m is the third; read in the source, not proven to be the cause |
| Refused when typed ("This instruction can't be compiled"): the memory forms of `bextr`, `bzhi`, `shlx`, `sarx` and `shrx`. `andn` with a register third operand is the `reassemble()` row above. (T) | 7.7 (bzhi re-checked 2026-12-09) | — |
| **EVEX (AVX-512) text is refused**, every form tried ("This instruction can't be compiled"): zmm (`vmovdqu64 [rax],zmm0`, `vmovups [rax],zmm0`, `vaddps zmm0,zmm1,zmm2`, `vmovdqu8 zmm0,[rax]`), xmm16-31 (`vmovups xmm16,[rax]`), mask registers (`kmovw k1,eax`), and EVEX-only mnemonics on xmm (`vmovdqu32 xmm0,[rax]`). EVEX bytes written as `db` are accepted. (T) | 7.7 | the 7.5 source has no `zmm` or `evex` anywhere in `Assemblerunit.pas` or `disassembler.pas` |
| EVEX bytes print as other instructions, and `reassemble()` of them fails, which refuses the whole script: `62 F1 FE 48 7F 00` (`vmovdqu64 [rax],zmm0`) prints `movq [rax],mm15,mm0`; `62 F1 FE 28 6F 00` (`vmovdqu64 ymm0,[rax]`) prints `vmovdqu32 ymm0,ymm15,[rax]`. (R) | 7.7 | — |
| `reassemble()` **silently narrows** `62 F1 7C 48 10 05 disp32` (`vmovups zmm0,[rip+X]`, printed `vmovups xmm0,[abs]`) to `push rax / mov rax,abs / vmovups xmm0,[rax] / pop rax`, a VEX.128 load: it reads 16 bytes instead of 64 and zeroes zmm0[511:128]. The EVEX.128 form `62 F1 7C 08 10 05 disp32` comes out equivalent; a masked or broadcast form would lose those bits (not measured). (R) | 7.7 | — |

**Far caves and the syntax check** — owner: none here. **Bites us: no.** Nothing we emit has an
`alloc(`, with or without a near address, a `readmem(`, or any instruction text.

| Defect | Seen | Where |
|--------|------|-------|
| RIP-relative text in a far cave (`alloc(newmem,$1000)`, no near address), e.g. `mov ecx,[game.exe+X]`, is refused at enable: `Failure assembling mov ecx,[...] at <far cave>`. No automatic absolute rewrite; only the accumulator moffs form `mov [addr],eax` enables (24 + 16 fixture rows) | 7.7 | — |
| The syntax check (`autoAssembleCheck`) cannot see copy lines: it accepted RIP text in a cave with no near address, which a real enable rejects ("Failure assembling ... at <far cave>"), and `readmem(...)`. It also accepted `reassemble(INJECT)` (and `INJECT+5`, and `reassemble(game.exe+1000)`) with `INJECT` from `aobscanmodule` while attached to the target -- which did not separate "the scan ran" from "the address-0 check is gone". Only a real enable tests copy lines | 7.7 | 7.5 source: a syntax-check aobscan becomes `DEFINE(x, 00000000)` (`autoassembler.pas:1070`, `:1135`, `:1209`, `:1263`) and the `reassemble()` handler then raises on address 0 (`:2517-2518`), so the `reassemble()` part is 7.7 only; `readmem` reads nothing (`:2448-2451`, `:2466-2470`); the check returns before allocating (`:3297-3298`) |

**Disassembler text** — owner: none here. **Bites us: no.** Nothing we emit calls CE's disassembler
or parses its text; the DLL's own disassembly is Zydis (`Denken`).

| Defect | Seen | Where |
|--------|------|-------|
| x86: a redundant `36` on an ebp/esp operand prints `ss:`; a `3E` on an ebp base (not redundant there: ebp defaults to SS) prints nothing | 7.7 | `getsegmentoverride`, `disassembler.pas:718-727` |
| `cs:`/`es:`/`ss:` overrides print in 64-bit code, where they do nothing and a 64-bit formatter prints none | 7.7 | the same function: no 64-bit test |
| The m32 operand of `vcmpss`/`vcmpnless` prints as `dqword ptr` (why its memory form fails to reassemble, above) | 7.7 | — |
| `prefetcht0` prints as `prefetchto` | 7.7 | `disassembler.pas:2903` |
| `pext` prints as `bzhi` (R, and the (T) read-back, in the BMI and EVEX group above) | 7.7 | the `F5` case tests `F2` (pdep) only and prints everything else as `bzhi` (`disassembler.pas:5279-5294`) |
| No EVEX. In 7.7, EVEX bytes print as other MMX or VEX instructions, or as the narrow xmm form (the BMI and EVEX group above), not as `bound`; the 7.5 source prints `62` as `bound` | 7.7; `bound` is 7.5 src | `disassembler.pas:10933-10940` (the 7.5 `bound` case) |
| No `endbr64`: there is no `0F 1E` case | 7.5 src; not re-measured in 7.7 | `disassembler.pas:2892-2945` |

**CE Lua** — owner: none here. **Bites us: four rows can, conditionally** (listed after the table).

| Defect | Seen | Where |
|--------|------|-------|
| `tonumber` follows the C runtime's numeric locale: after `os.setlocale` sets a comma decimal, `tonumber("3.14")` is nil and `tonumber("1,000")` is 1. Later Lua 5.3 releases retry with the locale's decimal point; CE's copy does not | 7.7 | `lobject.c:239-250` in the 7.5 tree's `lua53` copy (Lua 5.3.0), whose `l_str2d` has no retry |
| `memrec.Value = s` with `s` longer than the field writes all of `s` plus a NUL past it | 7.7 | `MemoryRecordUnit.pas:3537-3543` |
| …and it grows `String.Size` even when the write fits, because the test compares a length in characters with a UTF-8 byte count: a 3-character CJK string (9 bytes) into a Unicode `String[4]` leaves Size 9, and the next write overruns | 7.7 | `MemoryRecordUnit.pas:3537` |
| An Array of Byte record can write up to 4 bytes past the field without growing | 7.7 | — |
| `(X)` in a non-string value is replaced by record X's value before conversion | 7.7 | `MemoryRecordUnit.pas:3255-3361` (numeric types anywhere in the text, `:3275-3324`; the others as the whole value, `:3348-3358`) |
| A UTF-8 BOM on a `.CT` makes `loadTable` fail with "data error" | 7.7 | — |
| Registering a custom type clobbers the `process` global (it becomes `cheatengine-x86_64.exe`) | 7.6; 7.7 is fine | — |

Not a defect, recorded with them: `processMessagesPaintOnly` already exists in 7.6 (it is absent
from the 7.5 source), so `CeLuaHygiene.cs`'s fallback to `processMessages` serves only older builds.

Where the Lua group can reach us:
- **`tonumber`**: handled (`[CE-LUA-FLOAT-LOCALE]`). The Invoke form (`InvokeScriptGenerator.cs`) reads a
  typed float or integer through its `_readNumber`. Text `tonumber` cannot read is read again with each dot
  swapped for the locale's decimal point (taken from `tostring(0.5)`). When that decimal point is not a dot, text
  holding it is not read at all. FIRE refuses a box it cannot read instead of sending 0. We never call
  `os.setlocale`; our other `tonumber` calls take base-16 or integer text, which does not consult the locale,
  and the number literals our scripts carry are read by the lexer, which does retry with the locale's decimal
  point (`llex.c` `trydecpoint`).
- **`process`**: only through a fallback. The AOB-scan scripts (`CeXmlExportService.cs`,
  `StandaloneTrainerScriptGenerator.cs`) name the module they scan from the opened process's first
  `enumModules()` entry, the module CE names `process` after (`CeLuaHygiene.MainModuleNameLua`,
  `[CE76-PROCESS-GLOBAL]`), and read `process` only when that list comes back empty. On 7.6, a table
  that registers a custom type can affect those scans only when the module snapshot fails as well.
- **String records**: the two String-write rows (the overrun, and the Size growth behind it) are
  in CE's own value write, the one a String record's value editor calls. By default every String
  record a CE XML export writes carries a drop-down list that disallows user input and whose one
  entry is CE's `*` wildcard, which CE's value dialog never offers (`CeXmlExportService`,
  `[CEXML-STRING-CAPACITY]`), so CE's value editor has nothing to write. The Options switch
  "Editable string records" leaves the list out, and a typed value then reaches that write. With
  the list, a multi-record edit begun on another record, a parent record set to pass its value to
  its children, a hotkey, a freeze after the game moves the string to a smaller buffer, or a user
  who empties the list still reaches it, and a String record pushed by +CE or +CE Field (flat)
  through the AOBMaker plugin carries no such list.
- Not reached: no emitted Lua writes `memrec.Value`. We never call `loadTable`, both `.CT`
  writers save UTF-8 without a BOM, and `scripts/UE5CEDumper.CT` has none.
