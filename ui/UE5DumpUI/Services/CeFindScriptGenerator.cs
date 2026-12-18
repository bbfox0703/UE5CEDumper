using System.Text;

namespace UE5DumpUI.Services;

/// <summary>[CEXML-FIND-ENTRY] 2026-12-18 The Find entry a CE XML export puts in an array, map or set group.</summary>
public static class CeFindScriptGenerator
{
    /// <summary>The entry's Description in CE's address list.</summary>
    public const string Description = "Find (tick, then type part of a name or value)";

    /// <summary>The whole Auto Assembler script, LF line endings, not XML-escaped.</summary>
    public static string Build() => "[ENABLE]\n{$lua}\nif syntaxcheck then return end\n\n[DISABLE]\n{$lua}\n";
}
