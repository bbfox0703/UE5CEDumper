using System.Net;
using UE5DumpUI.Core;
using UE5DumpUI.Helpers;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [AOBMAKER-EVAL-2026-09-29] Every status sentence the AOBMaker actions build has TWO copies: the en.axaml value the
/// app shows, and the literal fallback <see cref="AobMakerStatus.Say"/> keeps for when <c>Res</c> cannot resolve it
/// (always, headless). The VM tests read the fallback, so if the two drifted they would pin wording no user sees.
/// This formats each en.axaml value with the same arguments and demands the same sentence.
/// </summary>
public class AobMakerWordingTests
{
    private static readonly MockLoggingService Log = new();

    [Fact]
    public async Task Every_en_axaml_value_is_the_sentence_the_fallback_builds()
    {
        var axaml = ReadEnAxaml();
        var mismatches = new List<string>();
        int checkedCount = 0;

        void Same(string key, string headless, params object[] args)
        {
            checkedCount++;
            var open = $"x:Key=\"{key}\">";
            int start = axaml.IndexOf(open, StringComparison.Ordinal);
            if (start < 0) { mismatches.Add($"{key}: missing from en.axaml"); return; }
            start += open.Length;
            int end = axaml.IndexOf("</sys:String>", start, StringComparison.Ordinal);
            var shown = string.Format(WebUtility.HtmlDecode(axaml[start..end]), args);
            if (shown != headless) mismatches.Add($"{key}:\n  en.axaml: {shown}\n  fallback: {headless}");
        }

        // Row actions
        var ok = new AobMakerStatus(new ScriptedAobMakerBridge { Available = true });
        Same(AobMakerActions.KeyHexDone, await AobMakerActions.HexAsync(ok, "0x10", "L", Log), "L", "0x10");
        Same(AobMakerActions.KeyAsmDone, await AobMakerActions.AsmAsync(ok, "0x10", "L", Log), "L", "0x10");
        var refuses = new AobMakerStatus(new ScriptedAobMakerBridge
            { Available = true, NavigateResult = false, RecordResult = false });
        Same(AobMakerActions.KeyNavRefused, await AobMakerActions.HexAsync(refuses, "0x10", "L", Log), "L", "0x10");
        var type = CeXmlExportService.MapTypeNameToCeRecordType("IntProperty");
        Same(AobMakerActions.KeyRecordDone, await AobMakerActions.AddRecordAsync(ok, "N", "0x10", type, Log), "N");
        Same(AobMakerActions.KeyRecordRefused, await AobMakerActions.AddRecordAsync(refuses, "N", "0x10", type, Log), "N");
        Same(AobMakerActions.KeyNoOwnAddress, AobMakerActions.NoOwnAddressText("A[3]"), "A[3]");

        // Attach check
        Same(AobMakerStatus.KeyAttachNone,
             AobMakerStatus.DescribeAttach(new CeAttachedProcess(0, ""), 1, "G.exe"), "G.exe");
        Same(AobMakerStatus.KeyAttachOther,
             AobMakerStatus.DescribeAttach(new CeAttachedProcess(2, "O.exe"), 1, "G.exe"), "O.exe", 2, "G.exe", 1);

        // Disassemble in CE
        var dump = new CodeAddrDump("0x20");
        Same(AobMakerActions.KeyDisasmNoCode,
             await AobMakerActions.DisassembleFunctionAsync(ok.Bridge!, new CodeAddrDump(""), "0x1", "F", Log), "F");
        Same(AobMakerActions.KeyDisasmDone,
             await AobMakerActions.DisassembleFunctionAsync(ok.Bridge!, dump, "0x1", "F", Log), "F", "0x20");
        Same(AobMakerActions.KeyDisasmRecordOnly, await AobMakerActions.DisassembleFunctionAsync(
             new ScriptedAobMakerBridge { Available = true, NavigateResult = false }, dump, "0x1", "F", Log), "F", "0x20");
        Same(AobMakerActions.KeyDisasmRefused,
             await AobMakerActions.DisassembleFunctionAsync(refuses.Bridge!, dump, "0x1", "F", Log), "F");

        // GenerateAob
        Same(AobMakerActions.KeyGenAobPending, AobMakerActions.GenerateAobPendingText("s"), "s");
        Same(AobMakerActions.KeyGenAobNotRunning, AobMakerActions.GenerateAobFailureText(
             new GenerateAobResult(null, GenerateAobFailure.NotRunning, null), "s"), "s");
        Same(AobMakerActions.KeyGenAobBusy, AobMakerActions.GenerateAobFailureText(
             new GenerateAobResult(null, GenerateAobFailure.Busy, null), "s"), "s");
        Same(AobMakerActions.KeyGenAobRefused, AobMakerActions.GenerateAobFailureText(
             new GenerateAobResult(null, GenerateAobFailure.Refused, null), "s"));
        Same(AobMakerActions.KeyGenAobNoReply, AobMakerActions.GenerateAobFailureText(
             new GenerateAobResult(null, GenerateAobFailure.NoReply, null), "s"));
        Same(AobMakerActions.KeyGenAobFailed, AobMakerActions.GenerateAobFailureText(
             new GenerateAobResult(null, GenerateAobFailure.Failed, "why"), "s"), "s", "why");
        Same(AobMakerActions.KeyGenAobElsewhere, AobMakerActions.GenerateAobElsewhereText("s", 0xAB), "s", 0xABUL);
        Same(AobMakerActions.KeyGenAobWarned, AobMakerActions.GenerateAobWarnedText("s", "w"), "s", "w");
        Same(AobMakerActions.KeyGenAobNotRip, AobMakerActions.GenerateAobNotRipText("s", 0xAB), "s", 0xABUL);
        Same(AobMakerActions.KeyGenAobNoDirectRip, AobMakerActions.GenerateAobNoDirectRipText("s"), "s");
        Same(AobMakerActions.KeyGenAobUnreadable, AobMakerActions.GenerateAobUnreadableText("s", 0xAB), "s", 0xABUL);
        Same(AobMakerActions.KeyGenAobMismatch, AobMakerActions.GenerateAobMismatchText("s", 0xAB, "0xCD"),
             "s", 0xABUL, "0xCD");

        // AA script delivery
        var platform = new MockPlatformService(Path.GetTempPath());
        var up = new AobMakerStatus(new ScriptedAobMakerBridge { Available = true });
        up.Apply(true);
        Same(AobMakerActions.KeyAaPushed,
             (await AobMakerActions.PushAaScriptOrCopyAsync(up, platform, "D", RecordXml, Log)).Text, "D");
        Same(AobMakerActions.KeyAaCopied,
             (await AobMakerActions.PushAaScriptOrCopyAsync(new AobMakerStatus(null), platform, "D", RecordXml, Log)).Text,
             "D");
        var refusingUp = new AobMakerStatus(new ScriptedAobMakerBridge { Available = true, AaResult = false });
        refusingUp.Apply(true);
        Same(AobMakerActions.KeyAaCopiedAfterRefusal,
             (await AobMakerActions.PushAaScriptOrCopyAsync(refusingUp, platform, "D", RecordXml, Log)).Text, "D");

        // Auto Structure Dissect
        Same(AobMakerActions.KeyDissectInjecting, AobMakerActions.DissectInjectingText(),
             DissectLuaResource.DefaultFileName);
        Same(AobMakerActions.KeyDissectAdded, AobMakerActions.DissectAddedText(), DissectScriptGenerator.RecordDescription);
        Same(AobMakerActions.KeyDissectFileFailed, AobMakerActions.DissectFileFailedText("e"),
             DissectLuaResource.DefaultFileName, "e");
        Same(AobMakerActions.KeyDissectRecordFailed, AobMakerActions.DissectRecordFailedText(),
             DissectLuaResource.DefaultFileName);
        Same(AobMakerActions.KeyDissectUnavailable, AobMakerActions.DissectUnavailableText(null),
             AobMakerUnavailable.Text(null));
        Same(AobMakerActions.KeyDissectFailed, AobMakerActions.DissectFailedText("r"), "r");

        // [AOBM-UI-INDICATOR] The toolbar dots' tooltips
        var dllUp = new AobMakerStatus(new ScriptedAobMakerBridge { Available = true });
        dllUp.Apply(true);
        Same(AobMakerStatus.KeyDllOn, dllUp.DllTip);
        var uiUp = new AobMakerUiStatus(new ListedUiClient { Listed = true });
        await uiUp.PollAsync(TestContext.Current.CancellationToken);
        Same(AobMakerUiStatus.KeyTipOn, uiUp.Tip);
        Same(AobMakerUiStatus.KeyTipOff, new AobMakerUiStatus(null).Tip);

        // [AOBM-TRAINER-SETUP-MODAL] The standalone trainer's push
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyTrainerPushed,
             UE5DumpUI.ViewModels.TeleportViewModel.TrainerPushedText(12), 12);

        // [AOBM-SYSTAB-ASM-SILENT] The System tab's ASM label
        Same(UE5DumpUI.ViewModels.PointerPanelViewModel.KeyScanHitLabel,
             UE5DumpUI.ViewModels.PointerPanelViewModel.ScanHitLabel("P"), "P");

        // [AOBM-ACTIVATE-RESULT] SYM beyond "created"
        Same(AobMakerActions.KeySymbolNotActivated, AobMakerActions.SymbolNotActivatedText("s", "r"), "s", "r");
        Same(AobMakerActions.KeySymbolNotRegistered, AobMakerActions.SymbolNotRegisteredText("s", "r"), "s", "r");
        Same(AobMakerActions.KeySymbolActivationUnknown, AobMakerActions.SymbolActivationUnknownText("s"), "s");
        Same(AobMakerActions.KeySymbolTimedOut, AobMakerActions.SymbolTimedOutText("s"), "s");
        Same(AobMakerActions.KeySymbolNoReason, AobMakerActions.SymbolNoReasonText());
        Same(AobMakerActions.KeySymbolFromExport,   // [AOBM-EXPORT-SYM-REST]
             AobMakerActions.SymbolRegisteredFromExportText("s", "GWorld"), "s", "GWorld");

        // [AOBM-PLUSCE-FIDELITY] +CE in the CreateMemoryRecord form when the plugin cannot build the record as it is
        Same(AobMakerActions.KeyRecordAsByte, AobMakerActions.AsByteText());
        Same(AobMakerActions.KeyRecordAsPointer, AobMakerActions.AsPointerText());
        Same(AobMakerActions.KeyRecordAsNumber, AobMakerActions.AsNumberText());   // [AOBM-PLUSCE-DROPDOWN]
        Same(AobMakerActions.KeyRecordsDegraded, AobMakerActions.DegradedCountText(2), 2);

        // [AOBM-DISSECT-INJECT] the CSX half's status line
        var push = new CsxPushScript("x", "N", 2, 7);
        Same(AobMakerActions.KeyStructPushed,
             AobMakerActions.StructPushText(new SymbolScriptResult(true, true, null, null), push).Text, "N", 2, 7);
        Same(AobMakerActions.KeyStructNotBuilt,
             AobMakerActions.StructPushText(new SymbolScriptResult(true, false, null, "r"), push).Text, "N", "r");
        Same(AobMakerActions.KeyStructUnknown,
             AobMakerActions.StructPushText(new SymbolScriptResult(true, null, null, null), push).Text, "N");
        Same(AobMakerActions.KeyStructTimedOut, AobMakerActions.StructPushText(
             new SymbolScriptResult(false, null, null, null, TimedOut: true), push).Text, "N");
        Same(AobMakerActions.KeyStructRefused,
             AobMakerActions.StructPushText(new SymbolScriptResult(false, null, null, "r"), push).Text, "N", "r");

        // [AOBM-LIVEWALKER-HEX-SILENT] Live Walker's pointer-target HEX label
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyPtrTargetLabel,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.PtrTargetLabel("P"), "P");

        // [WALK-NULLCLASS-SILENT] Live Walker's warnings for a walk that found no object to read
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyUnreadable, UE5DumpUI.ViewModels.LiveWalkerViewModel
             .GoneObjectStatus(new UE5DumpUI.Models.InstanceWalkResult { IsUnreadable = true })!);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyNoHeader, UE5DumpUI.ViewModels.LiveWalkerViewModel
             .GoneObjectStatus(new UE5DumpUI.Models.InstanceWalkResult { IsNoHeader = true })!);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyStale, UE5DumpUI.ViewModels.LiveWalkerViewModel
             .GoneObjectStatus(new UE5DumpUI.Models.InstanceWalkResult { IsStale = true })!);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyContainerFieldGone,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.ContainerFieldGoneText("F", "O"), "F", "O");
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyContainerOwnerReplaced,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.ContainerOwnerReplacedText("N", "W", "F"), "N", "W", "F");

        // [CEXML-DEFINITION-VIEW-AS-DATA] the definition notice, the refusal, and the button labels it names
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyDefinitionView,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.DefinitionViewText);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyDefinitionNoData,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.DefinitionNoDataText("A"), "A");
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyFunctionsLoading,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.FunctionsLoadingText("A"), "A");
        // [LEAD-LW-NULLROW-HEX] [LEAD-BOOKMARK-DT-ROWVIEW-NOT-LAST] [CEXPORT-ENUMNAMES-NOTE] [LEAD-DT-EXPORT-64ROWS]
        // [CEXPORT-NESTED-TRUNC-NOTE] these tags' words
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyNoRowAddress,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.NoRowAddressText("A"), "A");
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyDataTableNotRestored,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.DataTableNotRestoredText);
        Same(CeXmlExportService.KeyEnumNamesUnavailable, CeXmlExportService.EnumNamesUnavailableNote);
        Same(UE5DumpUI.Helpers.FlyText.KeyNoclipNotApplied, UE5DumpUI.Helpers.FlyText.ModeWord(true, 1));
        Same(UE5DumpUI.Helpers.FlyText.KeyCollisionNotRestored, UE5DumpUI.Helpers.FlyText.ModeWord(false, 0));
        Same(UE5DumpUI.Helpers.FlyText.KeyCollisionOn, UE5DumpUI.Helpers.FlyText.CollisionClause(1));
        Same(UE5DumpUI.Helpers.FlyText.KeyCollisionOff, UE5DumpUI.Helpers.FlyText.CollisionClause(0));
        // [SOLIDE-RELATED-STOPS] Detect Stealth Meter whose search stopped short
        Same(UE5DumpUI.Helpers.StealthText.KeyStopsLead,
             UE5DumpUI.Helpers.StealthText.StopsClause(new UE5DumpUI.Models.RelatedObjectsStops { Cancelled = true }),
             UE5DumpUI.Core.PartialResultNotice.RelatedStopCauses(
                 new UE5DumpUI.Models.RelatedObjectsStops { Cancelled = true })[0]);
        Same(ValueTargetCheck.KeyNonFinite,
             ValueTargetCheck.NonFiniteError(UE5DumpUI.Models.ValueScanDataType.Float, "1e400")!, "1e400");
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyTablePageCut,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.TablePageCutText("E"), "E");
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyTableCutEntry,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.TableCutEntryText("R", 5000, 64), "R", 5000, 64);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyNestedOnce,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.NestedOnceText("E"), "E");
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyNestedMany,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.NestedManyText("E", 3), "E", 3);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyNestedMore,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.NestedMoreText(3), 3);
        // ...and the Functions row buttons that refusal names.
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyFuncGenScriptLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.FuncGenScriptLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyFuncPipeInvokeLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.FuncPipeInvokeLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyFuncCopyBakedLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.FuncCopyBakedLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyFuncAsmLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.FuncAsmLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyExportCeLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.ExportCeLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyAddrLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.AddrLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyHexLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.HexLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyAddToCeLabel, UE5DumpUI.ViewModels.LiveWalkerViewModel.AddToCeLabel);
        Same(UE5DumpUI.ViewModels.LiveWalkerViewModel.KeyPushCeFieldLabel,
             UE5DumpUI.ViewModels.LiveWalkerViewModel.PushCeFieldLabel);
        Same(UE5DumpUI.ViewModels.InstanceFinderViewModel.KeyAddrLabel, UE5DumpUI.ViewModels.InstanceFinderViewModel.AddrLabel);

        // A convenience copy the clipboard refused: the line that replaces "Copied ..."
        Same(ClipboardConvenience.KeyNotCopied, ClipboardConvenience.NotCopiedText("7FF6"), "7FF6");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyBugItNotCopied,
             UE5DumpUI.ViewModels.TeleportViewModel.BugItNotCopiedText("BugItGo 1 2 3"), "BugItGo 1 2 3");
        // [TELEPORT-BUGITGO-PARENTREL] Copy as BugItGo refusing a parent-relative read
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyBugItParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.BugItParentRelativeText);
        // [FINDINSTANCE-SUBSTRING-USERFACING] the object a Console run's class name resolved to
        Same(InvokePickText.KeyObject, InvokePickText.ObjectText("CheatManager_0", "CheatManager"),
             "CheatManager_0", "CheatManager");
        Same(InvokePickText.KeyClassDefault, InvokePickText.ClassDefaultText("Default__CheatManager", "CheatManager"),
             "Default__CheatManager", "CheatManager");
        Same(InvokePickText.KeyDebugCameraOwned, InvokePickText.DebugCameraOwnedText("CheatManager_0", "CheatManager"),
             "CheatManager_0", "CheatManager");
        // [INVOKE-NONSTATIC-ON-CDO] a function that is not static ran on a template
        Same(InvokePickText.KeyTemplateClassDefault, InvokePickText.TemplateClassDefaultText("Default__Actor", "Actor"),
             "Default__Actor", "Actor");
        Same(DebugCameraText.KeyOnTemplate, DebugCameraText.OnTemplateText);
        // [DEBUGCAM-FORCEON-CDO] a Force ON refused for no live CheatManager; -1 is a failure, not that case
        Same(DebugCameraText.KeyNoLiveCheatManager, DebugCameraText.NoLiveCheatManagerText);
        Same(DebugCameraText.KeyForceFailed, DebugCameraText.ForceFailed(wantOn: true), "ON");
        Same(DebugCameraText.KeyStateUnknown, DebugCameraText.StateUnknownText);
        // [PROPSEARCH-FREEZE-STALE-AOBMAKER] a Freeze whose push found the plugin unreachable
        Same(UE5DumpUI.ViewModels.PropertySearchViewModel.KeyFreezeNotReachable,
             UE5DumpUI.ViewModels.PropertySearchViewModel.FreezeNotReachableText(null),
             AobMakerUnavailable.Text(null));
        Same(UE5DumpUI.ViewModels.PropertySearchViewModel.KeyFreezeTimedOut,
             UE5DumpUI.ViewModels.PropertySearchViewModel.FreezeTimedOutText);
        Same(UE5DumpUI.ViewModels.PropertySearchViewModel.KeyFreezeNotAdded,
             UE5DumpUI.ViewModels.PropertySearchViewModel.FreezeNotAddedText("too large."), "too large");
        // [LISTINSTANCES-KEEPS-TEMPLATES] a Force armed on nothing because only templates of the class exist
        Same(ForceText.KeyTemplatesOnly, ForceText.TemplatesOnlyNote("CharacterMovementComponent", 3),
             "CharacterMovementComponent", 3);
        Same(InvokePickText.KeyTemplateSubobject,
             InvokePickText.TemplateSubobjectText("CharMoveComp", "CharacterMovementComponent", "Default__Character"),
             "CharMoveComp", "CharacterMovementComponent", "Default__Character");

        // [COORDPICK-TIMEDOUT-TEXT] The no-DLL coordinate picker's push with no reply in time
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyCoordNoDllTimedOut,
             UE5DumpUI.ViewModels.TeleportViewModel.CoordNoDllTimedOutText);
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyCoordNoDllNotReached,
             UE5DumpUI.ViewModels.TeleportViewModel.CoordNoDllNotReachedText("U"), "U");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyCoordNoDllRefusedNoReason,
             UE5DumpUI.ViewModels.TeleportViewModel.CoordNoDllRefusedNoReasonText);

        // [B21-CSV-QUOTE-HOLES] the coordinate editor's refusal of a typed double quote
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyCoordEditNoQuote,
             UE5DumpUI.ViewModels.TeleportViewModel.CoordEditNoQuoteText);

        // [STEALTH-RESET-STALE-HELD] Reset on a card that knows nothing is held
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyStealthNothingHeld,
             UE5DumpUI.ViewModels.TeleportViewModel.StealthNothingHeldText);

        // [TRAINER-PUSH-TIMEDOUT-TEXT] the Standalone Trainer push stopped at an entry
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyTrainerTimedOut,
             UE5DumpUI.ViewModels.TeleportViewModel.TrainerTimedOutText(1, 9, "E"), "1", "9", "E");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyTrainerNotAdded,
             UE5DumpUI.ViewModels.TeleportViewModel.TrainerNotAddedText(1, 9, "E", "W"), "1", "9", "E", "W");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyTrainerNotReached,
             UE5DumpUI.ViewModels.TeleportViewModel.TrainerNotReachedText(1, 9, "E", "U"), "1", "9", "E", "U");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyTrainerRefusedNoReason,
             UE5DumpUI.ViewModels.TeleportViewModel.TrainerRefusedNoReasonText(1, 9, "E"), "1", "9", "E");

        // [LEAD-PROPSEARCH-TOPTIONAL-LEAVES] Freeze / Force on a Property Search deep row
        Same(UE5DumpUI.Models.PropertySearchMatch.KeyNestedNoAction,
             new UE5DumpUI.Models.PropertySearchMatch { PropName = "A.B", IsNested = true }.NestedActionRefusedText,
             "A.B");

        // [FIXED-ARRAY-REST-2026-12-23] a Property Search row that is one value of an array
        Same(UE5DumpUI.Models.PropertySearchMatch.KeyArrayValue,
             new UE5DumpUI.Models.PropertySearchMatch { PropName = "A[1]", ArrayDim = 3 }.PropNameTooltip!, "A", "3");
        Same(UE5DumpUI.Models.PropertySearchMatch.KeyArrayValueOfMany,
             new UE5DumpUI.Models.PropertySearchMatch { PropName = "A[1]", ArrayDim = 99 }.PropNameTooltip!,
             "A", "99", Constants.MaxArrayValueRows.ToString(), "98");

        // [CONSOLE-ROWRUN-SELECTED] a Console run refused while another is in flight
        Same(ConsoleRunText.KeyStillRunning, ConsoleRunText.StillRunningText("Fly"), "Fly");

        // [TELEPORT-RECALL-PARENTREL] Recall / Force / TP facing / Fill / the library on a parent-relative pose
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyRecallParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.RecallParentRelativeText(false, 2), "2");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyForceParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.RecallParentRelativeText(true, 2), "2");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyMarkerSavedParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.MarkerSavedParentRelativeText(1), "1");
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyRelativeParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.RelativeParentRelativeText);
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyCoordFillParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.CoordFillParentRelativeText);
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyLibParentRelative,
             UE5DumpUI.ViewModels.TeleportViewModel.LibParentRelativeText);
        Same(UE5DumpUI.Models.TeleportCodes.KeyParentRelative, UE5DumpUI.Models.TeleportCodes.ParentRelativeText);
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyLastEmpty, UE5DumpUI.ViewModels.TeleportViewModel.LastEmptyText);
        Same(UE5DumpUI.ViewModels.TeleportViewModel.KeyLastEmptySummary,
             UE5DumpUI.ViewModels.TeleportViewModel.LastEmptySummaryText);

        // [MAINWINDOW-INVOKE-LIMIT1-CDO] the param dialog opened on a class, with no object
        Same(InvokePickText.KeyTargetByClass, InvokePickText.TargetByClassText("CheatManager"), "CheatManager");
        // [MAINWINDOW-NAVIGATE-EXACT-NAME] a Locate with nothing live to search from
        Same(UE5DumpUI.ViewModels.MainWindowViewModel.KeyNoLiveInstanceToLocate,
             UE5DumpUI.ViewModels.MainWindowViewModel.NoLiveInstanceToLocateText("PlayerController", "GWorld", new UE5DumpUI.Models.LiveInstanceResult()),
             "PlayerController", "GWorld");
        var subclassPick = new UE5DumpUI.Models.LiveInstanceResult
        {
            Address = "0x10", Name = "BP_PC_C_0", ClassName = "BP_PC_C", Pick = UE5DumpUI.Models.LiveInstanceResult.PickLive,
        };
        var legacyMiss = new UE5DumpUI.Models.LiveInstanceResult { Pick = UE5DumpUI.Models.LiveInstanceResult.PickLegacy };
        Same(UE5DumpUI.ViewModels.MainWindowViewModel.KeyNavigatedToSubclass,
             UE5DumpUI.ViewModels.MainWindowViewModel.FunctionNavigateText("PlayerController", "FOV", subclassPick,
                 picked: false, "function"),
             "BP_PC_C_0", "BP_PC_C", "PlayerController", "FOV");
        Same(UE5DumpUI.ViewModels.MainWindowViewModel.KeyLiveLookupLegacy,
             UE5DumpUI.ViewModels.MainWindowViewModel.PickNote(legacyMiss, "Character").TrimStart(), "Character");
        Same(UE5DumpUI.ViewModels.MainWindowViewModel.KeyNoLiveInstanceToLocateLegacy,
             UE5DumpUI.ViewModels.MainWindowViewModel.NoLiveInstanceToLocateText("Character", "GWorld", legacyMiss),
             "Character", "GWorld");
        Same(UE5DumpUI.ViewModels.MainWindowViewModel.KeyLocating,
             UE5DumpUI.ViewModels.MainWindowViewModel.LocateStatusText(subclassPick, "PlayerController", "GWorld"),
             "BP_PC_C_0", "BP_PC_C", "GWorld");

        Assert.True(mismatches.Count == 0, string.Join("\n", mismatches));
        Assert.Equal(130, checkedCount);   // guard the guard: a skipped block must not pass silently
    }

    [Fact]
    public void Inv_tooltip_promises_no_clipboard_route_the_greyed_button_cannot_reach()
    {
        // [INV-TOOLTIP-CLIPBOARD] The button stays AOBMaker-only, so its tooltip promises no clipboard route: the
        // button is IsEnabled only while AOBMaker is available, so with AOBMaker off it is greyed out and a clipboard
        // route cannot be reached from it. The two halves are pinned together: if the button ever gains a reachable
        // clipboard route, this is the test to change along with the tip.
        var axaml = ReadEnAxaml();
        const string open = "x:Key=\"str.Tip.LiveWalker.FuncGenScript\">";
        int start = axaml.IndexOf(open, StringComparison.Ordinal);
        Assert.True(start >= 0, "str.Tip.LiveWalker.FuncGenScript is missing from en.axaml");
        start += open.Length;
        var tip = WebUtility.HtmlDecode(axaml[start..axaml.IndexOf("</sys:String>", start, StringComparison.Ordinal)]);

        Assert.DoesNotContain("clipboard", tip, StringComparison.OrdinalIgnoreCase);
        Assert.Contains("AOBMaker", tip, StringComparison.Ordinal);
        Assert.Contains("greyed out", tip, StringComparison.Ordinal);

        var panel = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/LiveWalkerPanel.axaml"));
        int btn = panel.IndexOf("Content=\"{StaticResource str.LiveWalker.FuncGenScript}\"", StringComparison.Ordinal);
        Assert.True(btn >= 0, "the INV button is missing from LiveWalkerPanel.axaml");
        var element = panel[btn..panel.IndexOf("/>", btn, StringComparison.Ordinal)];
        Assert.Contains("IsEnabled=\"{Binding $parent[UserControl].((vm:LiveWalkerViewModel)DataContext).IsAobMakerAvailable}\"",
                        element, StringComparison.Ordinal);
        // [INV-TOOLTIP-DISABLED] Avalonia opens no tooltip on a disabled control unless told to, so without this the
        // tip that explains the grey button is never seen while AOBMaker is off -- the only time it says anything.
        Assert.Contains("ToolTip.ShowOnDisabled=\"True\"", element, StringComparison.Ordinal);
    }

    private const string RecordXml =
        "<CheatTable><CheatEntries><CheatEntry><Description>D</Description>" +
        "<AssemblerScript>[ENABLE]\n[DISABLE]\n</AssemblerScript></CheatEntry></CheatEntries></CheatTable>";

    private sealed class CodeAddrDump(string codeAddr) : StubDumpService
    {
        public override Task<string> GetFunctionCodeAddrAsync(string funcAddr, CancellationToken ct = default)
            => Task.FromResult(codeAddr);
    }

    private static string ReadEnAxaml()
        => File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Resources/Strings/en.axaml"));

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The property-xref / class-funcs dialog's Disassemble button stays off
    /// while its own push runs. SyncDisasmButton can run during a push, so the click handler raises an in-flight flag
    /// after its bridge-down guard and before its first await, lowers it in its finally before re-setting the button,
    /// and the button's enabling setter reads that flag. Pinned in source because no unit test here can open a
    /// Window.</summary>
    [Fact]
    public void Xref_disassemble_button_stays_off_while_its_own_push_runs()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/PropertyXrefDialog.cs"))
            .Replace("\r\n", "\n");

        string Body(string signature)
        {
            int at = src.IndexOf(signature, StringComparison.Ordinal);
            Assert.True(at >= 0, $"{signature} is missing from PropertyXrefDialog.cs");
            return src[at..src.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
        }

        var click = Body("private async void OnDisassembleClicked(");
        var raised = System.Text.RegularExpressions.Regex.Match(click, @"\n\s*(_\w+) = true;");
        Assert.True(raised.Success, "OnDisassembleClicked raises no in-flight flag");
        string flag = raised.Groups[1].Value;
        // After the bridge-down guard, whose return would otherwise leave the flag up and the button off until the
        // dialog closes.
        int guard = click.IndexOf("if (bridge == null || !bridge.IsAvailable)", StringComparison.Ordinal);
        Assert.True(guard >= 0, "OnDisassembleClicked has no guard for a bridge that is down");
        Assert.True(raised.Index > click.IndexOf("return;", guard, StringComparison.Ordinal),
                    $"OnDisassembleClicked raises {flag} before its bridge-down guard returns");
        Assert.True(click.IndexOf("await ", StringComparison.Ordinal) > raised.Index,
                    $"OnDisassembleClicked raises {flag} after its first await");
        Assert.Matches($@"finally\s*\{{\s*{flag} = false;\s*SyncDisasmButton\(\);\s*\}}", click);

        var setter = System.Text.RegularExpressions.Regex.Match(Body("private void SyncDisasmButton()"),
                                                                @"_btnDisasm\.IsEnabled = ([^;]*);");
        Assert.True(setter.Success, "SyncDisasmButton does not set _btnDisasm");
        Assert.Contains($"!{flag}", setter.Groups[1].Value, StringComparison.Ordinal);
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] Each of the Props dialog's Cheat Engine buttons builds its tooltip
    /// from its own two en.axaml keys, each named by one const: the action text while the bridge is up, otherwise its
    /// Off template formatted with the bridge's sentence, which says what the button needs the plugin for and that
    /// reopening the dialog checks again. A tooltip that dropped or swapped a template fails here. Pinned in source
    /// because no unit test here can open a Window.</summary>
    [Fact]
    public void Props_dialog_CE_button_tooltips_format_their_own_en_axaml_templates()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/FunctionPropsDialog.cs"))
            .Replace("\r\n", "\n");

        string ConstFor(string key)
        {
            Assert.False(string.IsNullOrEmpty(Res.Get(key)), $"en.axaml defines no {key}");
            var decls = System.Text.RegularExpressions.Regex.Matches(
                src, $@"const string (\w+) = ""{System.Text.RegularExpressions.Regex.Escape(key)}"";");
            Assert.True(decls.Count == 1, $"FunctionPropsDialog.cs names {key} by {decls.Count} consts, not one");
            return decls[0].Groups[1].Value;
        }

        foreach (var (button, onKey, offKey) in new[]
                 {
                     ("_btnAsm", "str.Tip.AobMaker.FuncAsm", "str.Tip.FunctionProps.AsmOff"),
                     ("_btnSiteInCe", "str.Tip.FunctionProps.WriteSiteInCe", "str.Tip.FunctionProps.WriteSiteInCeOff"),
                 })
        {
            string onConst = ConstFor(onKey), offConst = ConstFor(offKey);
            int tip = src.IndexOf($"ToolTip.SetTip({button},", StringComparison.Ordinal);
            Assert.True(tip >= 0, $"{button}'s tooltip is missing from FunctionPropsDialog.cs");
            var call = System.Text.RegularExpressions.Regex.Replace(
                src[tip..src.IndexOf(");", tip, StringComparison.Ordinal)], @"\s+", " ");
            var want = $" up ? Res.Get({onConst}) : Res.Format({offConst}, AobMakerUnavailable.Text(SharedAobMaker))";
            Assert.EndsWith(want, call, StringComparison.Ordinal);
        }
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The property-xref / class-funcs dialog's greyed Disassemble tooltip
    /// is the en.axaml template str.Tip.Xref.DisasmOff, formatted with the bridge's own sentence as {0}, as the Props
    /// dialog's greyed tooltips are: none of its English stays in a C# literal, so a translation reaches it. Pinned in
    /// source because no unit test here can open a Window.</summary>
    [Fact]
    public void Xref_greyed_disassemble_tooltip_is_an_en_axaml_template()
    {
        const string key = "str.Tip.Xref.DisasmOff";
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/PropertyXrefDialog.cs"))
            .Replace("\r\n", "\n");

        var decl = System.Text.RegularExpressions.Regex.Match(
            src, $@"const string (\w+) = ""{System.Text.RegularExpressions.Regex.Escape(key)}"";");
        Assert.True(decl.Success, $"PropertyXrefDialog.cs names no const for {key}");
        int tip = src.IndexOf("ToolTip.SetTip(_btnDisasm,", StringComparison.Ordinal);
        Assert.True(tip >= 0, "the Disassemble button's tooltip is missing from PropertyXrefDialog.cs");
        var call = src[tip..src.IndexOf(");", tip, StringComparison.Ordinal)];
        // The greyed branch is the template and nothing else.
        Assert.EndsWith($": Res.Format({decl.Groups[1].Value}, AobMakerUnavailable.Text(SharedAobMaker))", call,
                        StringComparison.Ordinal);
        Assert.DoesNotContain("through the plugin", call, StringComparison.Ordinal);

        // The bridge's sentence, then what the button needs the plugin for, then the remedy the modal dialog leaves.
        var template = Res.Get(key);
        Assert.StartsWith("{0} ", template, StringComparison.Ordinal);
        Assert.Contains(" Disassemble in CE pushes the function's code address to CE's disassembler through the plugin.",
                        template, StringComparison.Ordinal);
        Assert.EndsWith("reopen the dialog once the plugin is reachable.", template, StringComparison.Ordinal);
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The Props dialog's two Cheat Engine buttons stay off while their own
    /// push runs. UpdateSelectionButtons can run during a push, so each click handler raises an in-flight flag before
    /// its first await and lowers it in its finally before re-setting the buttons, and the button's enabling setter
    /// reads that flag. Pinned in source because no unit test here can open a Window.</summary>
    [Fact]
    public void Props_dialog_CE_buttons_stay_off_while_their_own_push_runs()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/FunctionPropsDialog.cs"))
            .Replace("\r\n", "\n");

        string Body(string signature)
        {
            int at = src.IndexOf(signature, StringComparison.Ordinal);
            Assert.True(at >= 0, $"{signature} is missing from FunctionPropsDialog.cs");
            return src[at..src.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
        }

        var sync = Body("private void UpdateSelectionButtons()");
        foreach (var (button, handler) in new[]
                 {
                     ("_btnAsm", "private async void OnAsmClicked("),
                     ("_btnSiteInCe", "private async void OnSiteInCeClicked("),
                 })
        {
            var click = Body(handler);
            var raised = System.Text.RegularExpressions.Regex.Match(click, @"\n\s*(_\w+) = true;");
            Assert.True(raised.Success, $"{handler} raises no in-flight flag");
            string flag = raised.Groups[1].Value;
            Assert.True(click.IndexOf("await ", StringComparison.Ordinal) > raised.Index,
                        $"{handler} raises {flag} after its first await");
            Assert.Matches($@"finally\s*\{{\s*{flag} = false;\s*UpdateSelectionButtons\(\);\s*\}}", click);

            var setter = System.Text.RegularExpressions.Regex.Match(sync, $@"{button}\.IsEnabled = ([^;]*);");
            Assert.True(setter.Success, $"UpdateSelectionButtons does not set {button}");
            Assert.Contains($"!{flag}", setter.Groups[1].Value, StringComparison.Ordinal);
        }
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The property-xref / class-funcs dialog re-sets its Disassemble button
    /// at construction, so the tooltip exists before the first scan ends; after a push, in its finally; and in the click
    /// guard that finds the bridge's flag false, so neither a push nor that guard leaves an enabled button or the action
    /// text over a bridge that is down. Pinned in source because no unit test here can open a Window.</summary>
    [Fact]
    public void Xref_disassemble_button_is_reset_at_construction_after_a_push_and_by_the_bridge_down_guard()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/PropertyXrefDialog.cs"))
            .Replace("\r\n", "\n");

        string Body(string signature)
        {
            int at = src.IndexOf(signature, StringComparison.Ordinal);
            Assert.True(at >= 0, $"{signature} is missing from PropertyXrefDialog.cs");
            return src[at..src.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
        }

        var ctor = Body("private PropertyXrefDialog(IDumpService dump, IPlatformService platform, bool classMode,");
        Assert.Contains("\n        SyncDisasmButton();\n", ctor, StringComparison.Ordinal);

        var click = Body("private async void OnDisassembleClicked(");
        Assert.Matches(@"finally\s*\{\s*(?:_\w+ = false;\s*)?SyncDisasmButton\(\);\s*\}", click);
        int guard = click.IndexOf("if (bridge == null || !bridge.IsAvailable)", StringComparison.Ordinal);
        Assert.True(guard >= 0, "OnDisassembleClicked has no guard for a bridge that is down");
        int bail = click.IndexOf("return;", guard, StringComparison.Ordinal);
        int resync = click.IndexOf("SyncDisasmButton();", guard, StringComparison.Ordinal);
        Assert.True(resync > guard && resync < bail, "the guard returns without re-setting the Disassemble button");
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The two AOBMaker dialogs probe the bridge once as they open and then
    /// re-set their Cheat Engine buttons, and each greyed tooltip says reopening the dialog checks again: the modal
    /// dialog keeps the main window's refresh out of reach. Pinned in source because no unit test here can open a
    /// Window.</summary>
    [Fact]
    public void AobMaker_dialogs_probe_the_bridge_as_they_open_and_their_greyed_tooltips_say_reopen()
    {
        const string reopen =
            "This dialog checks for the plugin when it opens: reopen the dialog once the plugin is reachable.";
        foreach (var (file, resync) in new[]
                 {
                     ("ui/UE5DumpUI/Views/PropertyXrefDialog.cs", "SyncDisasmButton();"),
                     ("ui/UE5DumpUI/Views/FunctionPropsDialog.cs", "UpdateSelectionButtons();"),
                 })
        {
            var src = File.ReadAllText(NumericInputCoercionTests.RepoFile(file)).Replace("\r\n", "\n");
            Assert.Contains("Opened += async (_, _) => await ProbeAobMakerAsync();", src, StringComparison.Ordinal);
            int at = src.IndexOf("private async Task ProbeAobMakerAsync()", StringComparison.Ordinal);
            Assert.True(at >= 0, $"{file} has no ProbeAobMakerAsync");
            var body = src[at..src.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
            int probe = body.IndexOf("await bridge.CheckAvailabilityAsync()", StringComparison.Ordinal);
            Assert.True(probe >= 0, $"{file}'s open probe does not ask the bridge");
            Assert.True(body.IndexOf(resync, probe, StringComparison.Ordinal) > probe,
                        $"{file} does not re-set its buttons after the open probe");
        }

        var xref = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/PropertyXrefDialog.cs"))
            .Replace("\r\n", "\n");
        int tip = xref.IndexOf("ToolTip.SetTip(_btnDisasm,", StringComparison.Ordinal);
        Assert.True(tip >= 0, "the Disassemble button's tooltip is missing from PropertyXrefDialog.cs");
        var call = xref[tip..xref.IndexOf(");", tip, StringComparison.Ordinal)];
        Assert.Contains("Res.Format(KeyDisasmOffTip, ", call, StringComparison.Ordinal);
        foreach (var key in new[] { "str.Tip.Xref.DisasmOff", "str.Tip.FunctionProps.AsmOff",
                                    "str.Tip.FunctionProps.WriteSiteInCeOff" })
            Assert.EndsWith(reopen, Res.Get(key), StringComparison.Ordinal);
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The Props dialog's two Cheat Engine buttons, Disassemble in CE and
    /// Write site in CE, open their tooltips while greyed out, and while the plugin is out of reach each tooltip gives
    /// the bridge's own reason. One method sets each button's state and tooltip, and it runs at construction and after
    /// each push. Pinned in source because no unit test here can open a Window.</summary>
    [Fact]
    public void Props_dialog_CE_buttons_say_why_the_plugin_is_unreachable_while_greyed_out()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/FunctionPropsDialog.cs"))
            .Replace("\r\n", "\n");

        string Body(string signature)
        {
            int at = src.IndexOf(signature, StringComparison.Ordinal);
            Assert.True(at >= 0, $"{signature} is missing from FunctionPropsDialog.cs");
            return src[at..src.IndexOf("\n    }\n", at, StringComparison.Ordinal)];
        }

        foreach (var (button, offKey, name) in new[]
                 {
                     ("_btnAsm", "str.Tip.FunctionProps.AsmOff", "Disassemble in CE"),
                     ("_btnSiteInCe", "str.Tip.FunctionProps.WriteSiteInCeOff", "Write site in CE"),
                 })
        {
            // [INV-TOOLTIP-DISABLED] Avalonia opens no tooltip on a disabled control unless told to.
            Assert.Contains($"ToolTip.SetShowOnDisabled({button}, true);", src, StringComparison.Ordinal);

            int tip = src.IndexOf($"ToolTip.SetTip({button},", StringComparison.Ordinal);
            Assert.True(tip >= 0, $"{button}'s tooltip is missing from FunctionPropsDialog.cs");
            Assert.True(src.IndexOf($"ToolTip.SetTip({button},", tip + 1, StringComparison.Ordinal) < 0,
                        $"{button}'s tooltip is set in more than one place");
            var call = src[tip..src.IndexOf(");", tip, StringComparison.Ordinal)];
            Assert.Contains("AobMakerUnavailable.Text(SharedAobMaker)", call, StringComparison.Ordinal);

            // The greyed tooltip is the bridge's sentence, then what the button needs the plugin for.
            Assert.Contains($"\"{offKey}\"", src, StringComparison.Ordinal);
            var off = Res.Get(offKey);
            Assert.StartsWith("{0} ", off, StringComparison.Ordinal);
            Assert.Contains(name, off, StringComparison.Ordinal);

            // State and tooltip are set in one method, so a push that drops the bridge's flag repaints both.
            var setters = System.Text.RegularExpressions.Regex.Matches(src, $@"{button}\.IsEnabled = (?!false;)");
            Assert.True(setters.Count == 1, $"{setters.Count} places enable {button}");
            int from = Math.Min(setters[0].Index, tip), to = Math.Max(setters[0].Index, tip);
            Assert.DoesNotContain("\n    }\n", src[from..to], StringComparison.Ordinal);
        }

        // At construction, so the tooltips exist before the first scan ends; and after each push.
        Assert.Contains("\n        UpdateSelectionButtons();\n", Body("public FunctionPropsDialog(string funcName"),
                        StringComparison.Ordinal);
        foreach (var handler in new[] { "private async void OnAsmClicked(", "private async void OnSiteInCeClicked(" })
            Assert.Matches(@"finally\s*\{\s*(?:_\w+ = false;\s*)?UpdateSelectionButtons\(\);\s*\}", Body(handler));
    }

    /// <summary>[UI-TEXT-AUDIT-2026-11-18] The "Disassemble in CE" button of the property-xref / class-funcs
    /// dialog opens its tooltip while greyed out, and the tooltip gives the bridge's own reason (a busy or refused pipe
    /// is not a missing plugin). Pinned in source because no unit test here can open a Window.</summary>
    [Fact]
    public void Xref_disassemble_button_says_why_the_plugin_is_unreachable_while_greyed_out()
    {
        var src = File.ReadAllText(NumericInputCoercionTests.RepoFile("ui/UE5DumpUI/Views/PropertyXrefDialog.cs"))
            .Replace("\r\n", "\n");

        // [INV-TOOLTIP-DISABLED] Avalonia opens no tooltip on a disabled control unless told to.
        Assert.Contains("ToolTip.SetShowOnDisabled(_btnDisasm, true);", src, StringComparison.Ordinal);

        int tip = src.IndexOf("ToolTip.SetTip(_btnDisasm,", StringComparison.Ordinal);
        Assert.True(tip >= 0, "the Disassemble button's tooltip is missing from PropertyXrefDialog.cs");
        Assert.True(src.IndexOf("ToolTip.SetTip(_btnDisasm,", tip + 1, StringComparison.Ordinal) < 0,
                    "the Disassemble button's tooltip is set in more than one place");
        var call = src[tip..src.IndexOf(");", tip, StringComparison.Ordinal)];
        Assert.Contains("AobMakerUnavailable.Text(SharedAobMaker)", call, StringComparison.Ordinal);
        Assert.DoesNotContain("not connected", call, StringComparison.Ordinal);

        // A push can drop the bridge's flag while the modal dialog is open, so the button's state and its tooltip are
        // set in one method: a button the push greys out does not keep the action text.
        var setters = System.Text.RegularExpressions.Regex.Matches(src, @"_btnDisasm\.IsEnabled = (?!false;)");
        Assert.True(setters.Count == 1, $"{setters.Count} places enable the Disassemble button");
        int from = Math.Min(setters[0].Index, tip), to = Math.Max(setters[0].Index, tip);
        Assert.DoesNotContain("\n    }\n", src[from..to], StringComparison.Ordinal);
    }
}
