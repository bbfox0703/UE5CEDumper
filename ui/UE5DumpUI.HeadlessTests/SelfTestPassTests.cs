using System.Reflection;
using UE5DumpUI.Core;
using UE5DumpUI.Models;
using UE5DumpUI.ViewModels;
using Xunit;
using static UE5DumpUI.HeadlessTests.LiveFuncsLayout;

namespace UE5DumpUI.HeadlessTests;

/// <summary>What a passed Self-Test says it showed. The call goes past the game-thread hook, so a pass is no word on
/// the hook.</summary>
public class SelfTestPassTests
{
    internal class AddsDump : Canned
    {
        public static bool? Direct;

        protected override object? Invoke(MethodInfo? method, object?[]? args)
        {
            if (method!.Name != nameof(IDumpService.InvokeFunctionAsync)) return base.Invoke(method, args);
            Direct = args![Array.FindIndex(method.GetParameters(), p => p.Name == "directCall")] as bool?;
            return Task.FromResult(new InvokeFunctionResult { Result = 0, ResultHex = "030000000400000007000000" });
        }
    }

    [Fact]
    public Task A_pass_does_not_claim_the_hook() => Headless.Run(() =>
    {
        LoadAppResources();
        var vm = new PointerPanelViewModel(DispatchProxy.Create<IPlatformService, Memory>(),
                                           dump: DispatchProxy.Create<IDumpService, AddsDump>());
        vm.SelfTestCommand.Execute(null);
        Assert.True(vm.SelfTestPassed, vm.SelfTestResultText);
        Assert.True(AddsDump.Direct);
        Assert.Contains("= 7", vm.SelfTestResultText);
        Assert.DoesNotContain("hook", vm.SelfTestResultText, StringComparison.OrdinalIgnoreCase);
    });
}
