using System.Globalization;
using System.Text;
using UE5DumpUI.Core;
using UE5DumpUI.Models;

namespace UE5DumpUI.Helpers;

/// <summary>One row of the Script dialog: a statement, or the label that marks where an event starts.</summary>
public sealed class FunctionScriptRow
{
    public required int At { get; init; }

    /// <summary>The statement's own offset, which is the same whether temporaries are inlined or not.</summary>
    public required int Statement { get; init; }

    public required string Text { get; init; }

    /// <summary>The names of the events that reach this statement.</summary>
    public string Events { get; init; } = "";

    public bool IsLabel { get; init; }
    public int? Target { get; init; }
    public IReadOnlyList<FunctionScriptCall> Calls { get; init; } = Array.Empty<FunctionScriptCall>();

    public string AtText => FunctionScriptListing.Offset(At);

    /// <summary>The calls that name one function, which the dialog can open.</summary>
    public IEnumerable<FunctionScriptCall> OpenableCalls => Calls.Where(c => c.FuncAddress.Length > 0);
}

/// <summary>The Script dialog's content, without the dialog: the rows, the filter, the status line and the copied
/// text.</summary>
public static class FunctionScriptListing
{
    public static string Offset(int at) => at.ToString("X4", CultureInfo.InvariantCulture);

    /// <summary>The statements in their own order, with a label row in front of each event's first statement.</summary>
    public static List<FunctionScriptRow> Rows(FunctionScriptResult script)
    {
        var starts = new Queue<FunctionScriptEntry>(script.Entries.OrderBy(e => e.At));
        var rows = new List<FunctionScriptRow>(script.Lines.Count + starts.Count);
        // Neighbouring statements are reached from the same events, and a large graph has hundreds of them: one text each.
        IReadOnlyList<int> last = Array.Empty<int>();
        string reachedFrom = "";
        foreach (var line in script.Lines)
        {
            while (starts.TryPeek(out var start) && start.At <= line.At) rows.Add(Label(starts.Dequeue()));
            if (!line.Events.SequenceEqual(last))
            {
                last = line.Events;
                reachedFrom = string.Join(", ", last
                    .Where(i => i >= 0 && i < script.Entries.Count).Select(i => script.Entries[i].Name));
            }
            rows.Add(new FunctionScriptRow
            {
                At = line.At,
                Statement = line.Statement ?? line.At,
                Text = line.Text,
                Target = line.Target,
                Calls = line.Calls,
                Events = reachedFrom,
            });
        }
        // An event that starts past the last statement shown: the decoder stopped before it.
        while (starts.TryDequeue(out var late)) rows.Add(Label(late));
        return rows;
    }

    private static FunctionScriptRow Label(FunctionScriptEntry e) => new()
    {
        At = e.At, Statement = e.At, Text = Res.Format("str.Script.EventLabel", e.Name), Events = e.Name, IsLabel = true,
    };

    /// <summary>The rows that hold every keyword in their offset, statement or events: an event's name lists what that
    /// event runs.</summary>
    public static List<FunctionScriptRow> Filter(IReadOnlyList<FunctionScriptRow> rows, string? text)
    {
        var terms = ObjectTreeFilter.SplitTerms(text);
        return terms.Length == 0
            ? rows.ToList()
            : rows.Where(r => ObjectTreeFilter.MatchesAllTerms(terms, r.AtText, r.Text, r.Events)).ToList();
    }

    /// <summary>The filter that finds a field's statements. A field found inside a struct is named by its whole path
    /// ("Slots[].Stats.Health"), and a statement writes it after whatever holds the struct there.</summary>
    public static string FieldFilter(string fieldName) => fieldName[(fieldName.LastIndexOf('.') + 1)..];

    /// <summary>The statement at an offset; for an offset inside a statement, that statement.</summary>
    /// <param name="inlined">Some statements have no line. One is written into a line below it: the next one stands for
    /// it.</param>
    public static FunctionScriptRow? RowAt(IReadOnlyList<FunctionScriptRow> rows, int at, bool inlined = false)
        => rows.FirstOrDefault(r => !r.IsLabel && (r.At == at || r.Statement == at))
           ?? (inlined ? rows.FirstOrDefault(r => !r.IsLabel && r.At > at) : null)
           ?? rows.LastOrDefault(r => !r.IsLabel && r.At <= at);

    /// <summary>What the status line says, and whether it is a warning: the listing is then not the whole function, or
    /// not to be relied on.</summary>
    public static (string Text, bool Warning) Status(FunctionScriptResult script)
    {
        switch (script.Method)
        {
            case "bytecode": break;
            case "native": return (Res.Get("str.Script.Native"), false);
            case "blueprint_no_script": return (Res.Get("str.Script.NoBody"), false);
            case "bytecode_unreadable": return (Res.Get("str.Script.Unreadable"), true);
            default: return (Res.Get("str.Script.Unknown"), true);
        }
        string text = script.Entries.Count > 0
            ? Res.Format("str.Script.CountEvents", script.Total + script.Inlined, script.ScriptBytes, script.Entries.Count)
            : Res.Format("str.Script.Count", script.Total + script.Inlined, script.ScriptBytes);
        if (script.Inlined > 0) text += " " + Res.Format("str.Script.Inlined", script.Inlined);
        if (script.OddJumps > 0) text += " " + Res.Format("str.Script.OddJumps", script.OddJumps);
        if (!script.Complete)
        {
            text += " " + Res.Format("str.Script.Stopped", script.Stop);
            if (script.Entries.Count > 0) text += " " + Res.Get("str.Script.NoReach");
        }
        return (text, script.OddJumps > 0 || !script.Complete);
    }

    /// <summary>The rows as text, under the function's name and the status line, so that a listing that stopped says so
    /// wherever it is pasted.</summary>
    public static string ToText(string title, string status, IReadOnlyList<FunctionScriptRow> rows)
    {
        var sb = new StringBuilder().Append("// ").Append(title).Append('\n').Append("// ").Append(status).Append('\n');
        foreach (var r in rows) sb.Append(r.AtText).Append("  ").Append(r.Text).Append('\n');
        return sb.ToString();
    }
}
