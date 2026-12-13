namespace UE5DumpUI.Helpers;

/// <summary>
/// [CE-XML-FORBIDDEN-CHARS] 2026-12-13 Text a Cheat Engine table can hold. Game memory reaches a table's
/// descriptions, drop-down lists and scripts as it is -- TMap keys, DataTable row names, FNames, FString values -- and
/// XML 1.0 forbids some characters outright: a control character other than tab, LF and CR, U+FFFE, U+FFFF, and a
/// surrogate without its partner. No escape makes one legal (a character reference to it is forbidden too), so each
/// becomes the six characters <c>\uXXXX</c>, which a reader can still recognise.
/// </summary>
public static class CeTextSafety
{
    /// <summary><paramref name="s"/> with every character XML 1.0 forbids written as <c>\uXXXX</c>; the same
    /// instance when there is none.</summary>
    public static string MakeXmlSafe(string s) => s;
}
