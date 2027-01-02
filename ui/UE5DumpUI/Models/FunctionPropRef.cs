namespace UE5DumpUI.Models;

/// <summary>
/// One FProperty referenced by a UFunction, with read/write tally. Result of the
/// reverse edge (function -> properties it reads/writes). Two recovery methods:
/// Path 1 walks Blueprint/script bytecode (exact); Path 2 disassembles native
/// (C++) functions (heuristic — see <see cref="Confidence"/>).
/// </summary>
public sealed class FunctionPropRef
{
    public string PropAddress { get; init; } = "";
    public string Name { get; init; } = "";
    public string Type { get; init; } = "";       // "FloatProperty" / "StructProperty" / ...
    public int Occurrences { get; init; }
    public int WriteCount { get; init; }           // reads = Occurrences - WriteCount

    /// <summary>
    /// "instance" (class member — the RE target), "local" (function local/param,
    /// e.g. BP compiler CallFunc_* temporaries), "default", "sparse", "struct",
    /// "frame". The dialog defaults to instance-only.
    /// </summary>
    public string Scope { get; init; } = "";

    /// <summary>
    /// Path 2 only: the class-member offset the <c>[this+off]</c> access mapped to
    /// (-1 = not applicable / bytecode path).
    /// </summary>
    public int Offset { get; init; } = -1;

    /// <summary>
    /// Path 2 only: "high" (base register proven to be <c>this</c>) or "low"
    /// (<c>[reg+off]</c> matched a property offset but the base isn't provably
    /// <c>this</c>). Empty for the exact bytecode path.
    /// </summary>
    public string Confidence { get; init; } = "";

    /// <summary>
    /// [DENKEN-WRITE-SITES] Path 2 only: the addresses of the native instructions that write this field, each once, in
    /// decode order -- a write site found with no debugger, for an AOB or a code injection there. Empty for a read-only
    /// field and for the bytecode path.
    /// </summary>
    public IReadOnlyList<string> WriteSites { get; init; } = Array.Empty<string>();

    /// <summary>Path 2: the field has more write sites than the DLL keeps (Denken::kMaxWriteSites).</summary>
    public bool WriteSitesTruncated { get; init; }

    /// <summary>Path 2: the first this-many <see cref="WriteSites"/> write through a register proven to hold
    /// <c>this</c>; the rest write through another base -- another object's field at the same offset, or not this
    /// field at all. 0 from a DLL that does not say.</summary>
    public int WriteSitesViaThis { get; init; }

    /// <summary>Path 2: how many properties share this offset when more than one -- bitfield bools packed into one
    /// byte -- so a write there may be to any of them. 0 when the property is alone.</summary>
    public int SharedOffset { get; init; }

    /// <summary>The first write site, "+N" for the others, "…" when the DLL kept only some, and " ?" when not even the
    /// first is proven to write through <c>this</c>; empty for none.</summary>
    public string WriteSitesText =>
        WriteSites.Count == 0 ? ""
        : WriteSites[0] + (WriteSites.Count > 1 ? $" +{WriteSites.Count - 1}" : "") + (WriteSitesTruncated ? "…" : "")
          + (WriteSitesViaThis == 0 ? " ?" : "");

    /// <summary>True for a low-confidence heuristic (native disasm) row.</summary>
    public bool IsLowConfidence => Confidence == "low";

    /// <summary>True when this is a class member field (vs a local/temporary).</summary>
    public bool IsClassField => Scope == "instance";

    /// <summary>Compact access summary: "3W / 4R", "write", or "read".</summary>
    public string AccessSummary =>
        WriteCount <= 0 ? "read"
        : WriteCount >= Occurrences ? "write"
        : $"{WriteCount}W / {Occurrences - WriteCount}R";
}

/// <summary>Result of a walk_function_props scan.</summary>
public sealed class FunctionPropRefsResult
{
    public string QueryAddress { get; init; } = "";
    public int ScriptBytes { get; init; }          // 0 = native / empty bytecode

    /// <summary>
    /// How the props were recovered: "bytecode" (Path 1 Kismet scan, exact),
    /// "disasm" (Path 2 native x64 disassembly, heuristic), "none" (native
    /// but analysis unavailable — Func offset unresolved on this build),
    /// "blueprint_no_script", or "bytecode_unreadable" (the Script header looked plausible but its
    /// buffer did not read — nothing was scanned).
    ///
    /// <para>⚠ The last TWO are refusals, and the caller must not render either as an empty result.
    /// "blueprint_no_script": a script/Blueprint UFunction with no usable Script buffer points
    /// <c>Func</c> at the shared interpreter (<c>UObject::ProcessInternal</c>), so Path 2
    /// would disassemble the INTERPRETER and attribute its field accesses to this
    /// function. "bytecode_unreadable": the Script buffer's read failed, so nothing was scanned.
    /// Either way zero props means "not looked at", not "touches nothing" — which is
    /// the opposite of what this dialog is read for.</para>
    /// </summary>
    public string Method { get; init; } = "bytecode";

    /// <summary>Path 2: [reg+off] accesses with no matching class property.</summary>
    public int Unmapped { get; init; }

    /// <summary>
    /// Path 2: the disassembler stopped at its instruction budget, so
    /// <see cref="Props"/> is a PREFIX of the fields this function touches — a field
    /// missing from the list is "not seen YET", not "not used".
    ///
    /// <para>Matters most for the read the dialog is used for: "nothing writes this
    /// field, so freezing it is safe". Denken computes the flag; it crosses the wire
    /// so the dialog, not only Aura's log, can qualify that read.
    /// Always false for the exact bytecode path.</para>
    /// </summary>
    public bool BudgetHit { get; init; }

    /// <summary>Path 1: the bytecode was decoded to its end, so reads and writes are exact, except that a
    /// field passed to a function the DLL cannot look into counts as a read. False for a script the DLL
    /// could only search, where a write through another object, a struct or an array, or by a called function, may count as a read, and for every
    /// reply from a DLL that does not say.</summary>
    public bool Decoded { get; init; }

    /// <summary>True when results came from native x64 disassembly (heuristic).</summary>
    public bool IsDisasm => Method == "disasm";

    /// <summary>[W3-BATCH-METHOD] Nothing was analysed: "none" (the Func offset is unresolved on this build),
    /// "blueprint_no_script" (refused, see <see cref="Method"/>), or "bytecode_unreadable" (the Script buffer
    /// did not read). Zero <see cref="Props"/> then means "not looked at", never
    /// "touches nothing". An unrecognised future tag is NOT treated as this.</summary>
    public bool NotAnalysed => Method is "none" or "blueprint_no_script" or "bytecode_unreadable";

    public List<FunctionPropRef> Props { get; init; } = new();
}
