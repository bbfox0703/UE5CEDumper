using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>
/// [BUILD-CMD-RUNS-CWD-2026-12-23] build.cmd runs the build.ps1 beside itself, wherever it is called from. A plain
/// <c>shift</c> moves <c>%0</c> along with the arguments, and <c>%~dp0</c> is then the folder of the caller.
///
/// <para>What runs is a copy whose last step is <c>echo</c>: nothing is built.</para>
/// </summary>
public class BuildWrapperTests
{
    [Theory]
    [InlineData("", "-Mode Release -Target All")]
    [InlineData("dll", "-Mode Release -Target DLL")]
    [InlineData("Debug ui", "-Mode Debug -Target UI")]
    [InlineData("release test", "-Mode Release -Target Test")]
    [InlineData("publish clean", "-Mode Publish -Target All -Clean")]
    [InlineData("all publish", "-Mode Publish -Target All")]
    public void RunsTheScriptBesideIt_FromAnotherFolder(string args, string expected)
    {
        if (!OperatingSystem.IsWindows()) return;   // cmd.exe is what is tested
        const string call = "\r\npowershell ";
        string text = File.ReadAllText(Path.Combine(RepoRoot(), "build.cmd"));
        Assert.Equal(2, text.Split(call).Length);

        string root = Path.Combine(Path.GetTempPath(), "ue5ced_buildcmd_" + Guid.NewGuid().ToString("N"));
        string here = Path.Combine(root, "the repo"), elsewhere = Path.Combine(root, "elsewhere");
        Directory.CreateDirectory(here);
        Directory.CreateDirectory(elsewhere);
        try
        {
            File.WriteAllText(Path.Combine(here, "build.cmd"), text.Replace(call, "\r\necho RUN "));
            var start = new ProcessStartInfo("cmd.exe", $"/d /c \"\"{Path.Combine(here, "build.cmd")}\" {args}\"")
            {
                WorkingDirectory = elsewhere,
                RedirectStandardOutput = true,
                UseShellExecute = false,
                CreateNoWindow = true,
            };
            using Process p = Process.Start(start)!;
            string output = p.StandardOutput.ReadToEnd();
            p.WaitForExit();
            string run = Assert.Single(output.Split('\n').Select(l => l.Trim()), l => l.StartsWith("RUN ", StringComparison.Ordinal));
            Assert.Contains($"-File \"{Path.Combine(here, "build.ps1")}\"", run);
            Assert.Contains($"-LogFile \"{Path.Combine(here, "build_log.txt")}\"", run);
            Assert.Contains(expected, run);
            Assert.Equal(expected.Contains("-Clean"), run.Contains("-Clean"));
            Assert.Equal(0, p.ExitCode);
        }
        finally
        {
            Directory.Delete(root, recursive: true);
        }
    }

    private static string RepoRoot()
    {
        for (DirectoryInfo? d = new(AppContext.BaseDirectory); d != null; d = d.Parent)
            if (File.Exists(Path.Combine(d.FullName, "build.cmd"))) return d.FullName;
        throw new InvalidOperationException("the repository root was not found");
    }
}
