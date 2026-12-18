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
    public static string MakeXmlSafe(string s)
    {
        if (string.IsNullOrEmpty(s)) return s;
        int i = 0, first = -1;
        while (i < s.Length)
        {
            int at = i;
            if (IsForbiddenAt(s, ref i)) { first = at; break; }
        }
        if (first < 0) return s;
        var sb = new System.Text.StringBuilder(s.Length + 12);
        sb.Append(s, 0, first);
        i = first;
        while (i < s.Length)
        {
            int at = i;
            if (IsForbiddenAt(s, ref i))
                sb.Append("\\u").Append(((int)s[at]).ToString("X4", System.Globalization.CultureInfo.InvariantCulture));
            else
                sb.Append(s, at, i - at);
        }
        return sb.ToString();
    }

    /// <summary>Whether the character at <paramref name="i"/> is one XML 1.0 forbids. Advances <paramref name="i"/>
    /// past it, or past both halves of a surrogate pair, which is one legal character.</summary>
    private static bool IsForbiddenAt(string s, ref int i)
    {
        char c = s[i++];
        if (char.IsHighSurrogate(c) && i < s.Length && char.IsLowSurrogate(s[i])) { i++; return false; }
        return IsForbiddenUnit(c);
    }

    /// <summary>A UTF-16 unit XML 1.0 forbids on its own: a C0 control other than tab, LF and CR, U+FFFE, U+FFFF,
    /// or a surrogate (legal only as half of a pair, which the caller checks first).</summary>
    public static bool IsForbiddenUnit(char c) =>
        (c < 0x20 && c is not ('\t' or '\n' or '\r')) || c is '\uFFFE' or '\uFFFF' || char.IsSurrogate(c);
}
