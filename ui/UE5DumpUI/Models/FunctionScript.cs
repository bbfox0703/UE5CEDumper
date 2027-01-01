namespace UE5DumpUI.Models;

/// <summary>A function a statement calls.</summary>
public sealed class FunctionScriptCall
{
    public string Name { get; init; } = "";

    /// <summary>The called UFunction, or "" for a call by name on another object, which then decides what runs.</summary>
    public string FuncAddress { get; init; } = "";

    /// <summary>The call's first argument when it is an integer constant: for a call into the event graph, the offset the
    /// event starts at.</summary>
    public int? Entry { get; init; }
}

/// <summary>One statement of a Blueprint function.</summary>
public sealed class FunctionScriptLine
{
    /// <summary>Where the line starts: the statement's offset, or that of a statement right before it that has no line of
    /// its own and that a jump or an event leads to.</summary>
    public int At { get; init; }

    /// <summary>The statement's own offset when it is not <see cref="At"/>.</summary>
    public int? Statement { get; init; }
    public string Op { get; init; } = "";
    public string Text { get; init; } = "";

    /// <summary>The offset a jump or a push names.</summary>
    public int? Target { get; init; }

    public IReadOnlyList<FunctionScriptCall> Calls { get; init; } = Array.Empty<FunctionScriptCall>();

    /// <summary>The events this statement can be reached from, as indices into <see cref="FunctionScriptResult.Entries"/>.</summary>
    public IReadOnlyList<int> Events { get; init; } = Array.Empty<int>();
}

/// <summary>Where one event starts inside an event graph (ExecuteUbergraph_*).</summary>
public sealed class FunctionScriptEntry
{
    public int At { get; init; }
    public string Name { get; init; } = "";
}

/// <summary>Result of walk_function_script: a Blueprint function's bytecode, one statement a line.</summary>
public sealed class FunctionScriptResult
{
    public string FuncName { get; init; } = "";
    public string OwnerClass { get; init; } = "";

    /// <summary>"bytecode", or why there is none: "native", "blueprint_no_script", "bytecode_unreadable" or "none" (the
    /// function's flags did not read). Only the first two say something about the function itself.</summary>
    public string Method { get; init; } = "";

    public int ScriptBytes { get; init; }

    /// <summary>Decoded to its end. When false, <see cref="Stop"/> says what it stopped on, and the lines are the
    /// statements before that.</summary>
    public bool Complete { get; init; }

    public string Stop { get; init; } = "";

    /// <summary>Jumps that lead to no statement. Not 0 means that the bytecode was misread.</summary>
    public int OddJumps { get; init; }

    /// <summary>Lines: one a statement, less <see cref="Inlined"/>.</summary>
    public int Total { get; init; }

    /// <summary>Statements without a line: each only filled a temporary, which is written where it is read.</summary>
    public int Inlined { get; init; }

    public int First { get; init; }
    public bool Truncated { get; init; }
    public List<FunctionScriptEntry> Entries { get; init; } = new();
    public List<FunctionScriptLine> Lines { get; init; } = new();
}
