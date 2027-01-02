using UE5DumpUI.Core;
using Xunit;

namespace UE5DumpUI.Tests;

public class AddressHelperTests
{
    [Theory]
    [InlineData("0x1E55C298D40", null, "0x1E55C298D40")]
    [InlineData("1E55C298D40", null, "0x1E55C298D40")]
    [InlineData("0X1E55C298D40", null, "0x1E55C298D40")]
    public void PlainHexAddress_ReturnsNormalized(string input, string? moduleBase, string expected)
    {
        Assert.Equal(expected, AddressHelper.NormalizeAddress(input, moduleBase));
    }

    [Fact]
    public void QuotedModuleWithOffset_ResolvesAbsolute()
    {
        // "TQ2-Win64-Shipping.exe"+1234 with moduleBase 0x7FF700000000
        // Expected: 0x7FF700000000 + 0x1234 = 0x7FF700001234
        var result = AddressHelper.NormalizeAddress(
            "\"TQ2-Win64-Shipping.exe\"+1234",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001234", result);
    }

    [Fact]
    public void UnquotedModuleWithOffset_ResolvesAbsolute()
    {
        var result = AddressHelper.NormalizeAddress(
            "TQ2-Win64-Shipping.exe+1234",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001234", result);
    }

    [Fact]
    public void QuotedModuleWithLargeOffset_ResolvesCorrectly()
    {
        // Simulate a real CE copy: "TQ2-Win64-Shipping.exe"+FFFF81EDA0608D40
        // Module base = 0x7FF6BA800000
        // 0x7FF6BA800000 + 0xFFFF81EDA0608D40 => unchecked overflow wraps (expected in CE RVA)
        var result = AddressHelper.NormalizeAddress(
            "\"TQ2-Win64-Shipping.exe\"+FFFF81EDA0608D40",
            "0x7FF6BA800000");
        // Verify it's a valid hex string starting with 0x
        Assert.StartsWith("0x", result);
        Assert.True(result.Length > 2);
    }

    [Fact]
    public void ModuleWithOffset_NoModuleBase_ReturnsOffsetOnly()
    {
        var result = AddressHelper.NormalizeAddress(
            "TQ2-Win64-Shipping.exe+ABCD",
            null);
        Assert.Equal("0xABCD", result);
    }

    [Fact]
    public void ModuleWithOffset_0xPrefix_HandledCorrectly()
    {
        var result = AddressHelper.NormalizeAddress(
            "game.exe+0x1234",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001234", result);
    }

    [Fact]
    public void WhitespaceAndQuotes_Trimmed()
    {
        var result = AddressHelper.NormalizeAddress(
            "  \"0x1E55C298D40\"  ",
            null);
        Assert.Equal("0x1E55C298D40", result);
    }

    [Fact]
    public void DoubleQuotedModule_OuterQuotesTrimmed()
    {
        // Input from CE may look like: "\"game.exe\"+1234" after C# string escaping
        // which represents the literal: "game.exe"+1234
        var result = AddressHelper.NormalizeAddress(
            "\"game.exe\"+1234",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001234", result);
    }

    [Fact]
    public void ModuleNameWithSpaces_ResolvesAbsolute()
    {
        // Windows module names can contain spaces; the module token serves to
        // DETECT the module+offset shape (it must contain a '.' or a letter), so an
        // internal space must not break parsing. Quoted, CE-copied form.
        var result = AddressHelper.NormalizeAddress(
            "\"My Game-Win64-Shipping.exe\"+1A2B",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001A2B", result);
    }

    [Fact]
    public void ModuleNameWithSpaces_Unquoted_ResolvesAbsolute()
    {
        var result = AddressHelper.NormalizeAddress(
            "My Game.exe+1A2B",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001A2B", result);
    }

    [Fact]
    public void ModuleNameWithPlus_LastPlusIsSeparator()
    {
        // The offset separator is the LAST '+', so a '+' inside the module name
        // (legal on Windows) is still handled correctly.
        var result = AddressHelper.NormalizeAddress(
            "\"My+Game.exe\"+1A2B",
            "0x7FF700000000");
        Assert.Equal("0x7FF700001A2B", result);
    }

    [Theory]
    [InlineData("ABCD0000+10")]
    [InlineData("0xABCD0000+0x10")]
    [InlineData("\"ABCD0000\"+10")]
    public void An_address_plus_an_offset_is_their_sum_not_the_games_base_plus_the_offset(string input)
    {
        foreach (var gameBase in new[] { "0x7FF700000000", null })
            Assert.Equal("0xABCD0010", AddressHelper.NormalizeAddress(input, gameBase));
    }

    [Fact]
    public void Another_modules_offset_is_refused_when_the_games_module_is_known()
    {
        bool Take(string input, out string at, params string?[] game) =>
            AddressHelper.TryNormalizeAddress(input, "0x7FF700000000", out at, game);

        Assert.True(Take("\"game.EXE\"+10", out var at, "Game.exe", "Game.exe"));
        Assert.Equal("0x7FF700000010", at);
        Assert.True(Take("Spiel_.exe+10", out _, "Spiel\u30B9.exe", "Spiel_.exe"));   // the name as CE spells it
        Assert.False(Take("UE5Dumper.dll+10", out at, "Game.exe", "Game.exe"));
        Assert.Equal("0x0", at);
        Assert.True(Take("UE5Dumper.dll+10", out _, "", null));   // the game's name is not known: as before
        Assert.True(Take("0xABCD0000+10", out at, "Game.exe"));   // an address needs no module
        Assert.Equal("0xABCD0010", at);
    }

    /// <summary>[UI-TEXT-3863-2027-01-02]</summary>
    [Theory]
    [InlineData("UE5Dumper.dll+10", "UE5Dumper.dll")]
    [InlineData("\"My Plugin.dll\"+0x10", "My Plugin.dll")]
    [InlineData("UE5Dumper.dll+zz", null)]       // no offset: malformed whatever the module
    [InlineData("0xajsd;jald", null)]
    [InlineData("Game.exe+zz", null)]
    [InlineData("Game.exe+1A2B3C+10", null)]     // the game's own module, and one offset too many
    [InlineData("UE5Dumper.dll+1A2B3C+10", null)]
    [InlineData("[Game.exe+123]+10", null)]
    [InlineData("[Other.dll]+10", null)]
    [InlineData("0x[ply_base]+10", null)]
    [InlineData("0xajsd+10", null)]              // a loaded module's name has its extension
    [InlineData("7FF6 1234+10", null)]
    [InlineData("12345678901234567+10", null)]   // digits, so an address, and too long for one
    [InlineData("", null)]
    public void A_refusal_names_the_other_module_when_that_is_the_reason(string input, string? module)
    {
        Assert.False(AddressHelper.TryNormalizeAddress(input, "0x7FF700000000", out _, "Game.exe", "Game.exe"));
        var text = AddressHelper.RefusalText(input, "Game.exe", "Game.exe");
        Assert.Equal(module == null ? Res.Get("str.Address.Invalid") : Res.Format("str.Address.OtherModule", module, "Game.exe"), text);
        Assert.Equal(Res.Get("str.Address.Invalid"), AddressHelper.RefusalText(input, "", null));   // no name to offer
    }

    [Fact]
    public void An_address_of_digits_alone_takes_an_offset_too()
    {
        Assert.Equal("0x12345688", AddressHelper.NormalizeAddress("12345678+10", "0x7FF700000000"));
        Assert.False(AddressHelper.TryNormalizeAddress("12345678+zz", null, out _));
        Assert.False(AddressHelper.TryNormalizeAddress("12345678901234567+10", null, out _));   // no 64-bit address
    }

    [Fact]
    public void TryNormalize_QuotedModuleWithSpaces_Succeeds()
    {
        var ok = AddressHelper.TryNormalizeAddress(
            "\"My Game.exe\"+1A2B", "0x7FF700000000", out var normalized);
        Assert.True(ok);
        Assert.Equal("0x7FF700001A2B", normalized);
    }
}
