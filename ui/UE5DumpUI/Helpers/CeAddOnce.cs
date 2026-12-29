using UE5DumpUI.Core;

namespace UE5DumpUI.Helpers;

/// <summary>
/// [AOBM-DEDUP-TABLE] Adds script records to Cheat Engine's table without making a second copy of one that is already
/// there, when the AOBMaker plugin can tell. One instance serves one button press.
///
/// <para>⚠ The plugin compares the DESCRIPTION and the folder, never the script. So use this only for a record whose
/// description says everything its script depends on: with a value the description leaves out, a press after that
/// value changed would keep the old record and report it as already there. A record whose content changes under one
/// name (the coordinate picker, the standalone trainer, the inject bootstrap) goes through the plain create.</para>
/// </summary>
internal sealed class CeAddOnce
{
    private readonly IAobMakerBridge _bridge;

    private CeAddOnce(IAobMakerBridge bridge, bool canSkip) { _bridge = bridge; CanSkip = canSkip; }

    /// <summary>The plugin can leave an existing record alone. False for an older one, which is then asked for a plain
    /// create: it would ignore the request to skip and answer success for the copy it made.</summary>
    public bool CanSkip { get; }

    public static async Task<CeAddOnce> StartAsync(IAobMakerBridge bridge)
        => new(bridge, await bridge.CanSkipExistingAsync());

    /// <summary>Add the record unticked. <see cref="SymbolScriptResult.Skipped"/> says it was there already.</summary>
    public Task<SymbolScriptResult> AddAsync(string description, string script, string group)
        => CanSkip
            ? _bridge.CreateAAScriptIfAbsentAsync(description, script, group)
            : _bridge.CreateAAScriptDetailedAsync(description, script, autoActivate: false, group: group);

    internal const string KeyOne = "str.AobMaker.There.One";
    internal const string KeyAll = "str.AobMaker.There.All";
    internal const string KeySome = "str.AobMaker.There.Some";

    /// <summary>One record was asked for, and it is there.</summary>
    internal static string OneText(string description)
        => AobMakerStatus.Say(KeyOne,
            "'{0}' is already in the Cheat Engine table: nothing was added. To get a fresh copy, delete it there first",
            description);

    /// <summary>Every record asked for is there.</summary>
    internal static string AllText(int count)
        => AobMakerStatus.Say(KeyAll,
            "All {0} records are already in the Cheat Engine table: nothing was added. To get a fresh copy of one, " +
            "delete it there first", count);

    /// <summary>What follows the count of added records when others were there.</summary>
    internal static string SomeText(int count)
        => AobMakerStatus.Say(KeySome, "{0} more were already in the table and were left as they are.", count);
}
