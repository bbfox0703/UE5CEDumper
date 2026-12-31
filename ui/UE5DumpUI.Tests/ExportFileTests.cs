using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;
using UE5DumpUI.Services;
using Xunit;

namespace UE5DumpUI.Tests;

/// <summary>An export that stops half-way must leave the file the user already had, and no leftover beside it.</summary>
public sealed class ExportFileTests : IDisposable
{
    private readonly string _dir = Directory.CreateDirectory(
        Path.Combine(Path.GetTempPath(), "UE5DumpExport_" + Guid.NewGuid().ToString("N"))).FullName;
    private string Target => Path.Combine(_dir, "Game.usmap");
    private static CancellationToken Ct => TestContext.Current.CancellationToken;

    public void Dispose() => Directory.Delete(_dir, recursive: true);

    [Theory]
    [InlineData(false)]
    [InlineData(true)]
    public async Task A_write_that_stops_half_way_keeps_the_earlier_file(bool cancelled)
    {
        await File.WriteAllTextAsync(Target, "the earlier export", Ct);
        Exception stop = cancelled ? new OperationCanceledException() : new IOException("There is not enough space on the disk.");

        var seen = await Assert.ThrowsAnyAsync<Exception>(() => ExportFile.WriteAsync(Target, async p =>
        {
            await File.WriteAllTextAsync(p, "half", Ct);
            throw stop;
        }));

        Assert.Same(stop, seen);
        Assert.Equal("the earlier export", await File.ReadAllTextAsync(Target, Ct));
        Assert.Single(Directory.GetFiles(_dir));
    }

    [Fact]
    public async Task A_first_export_that_stops_half_way_leaves_no_file()
    {
        await Assert.ThrowsAsync<IOException>(() => ExportFile.WriteAsync(Target, async p =>
        {
            await File.WriteAllTextAsync(p, "half", Ct);
            throw new IOException("There is not enough space on the disk.");
        }));

        Assert.Empty(Directory.GetFiles(_dir));
    }

    [Fact]
    public async Task A_finished_write_replaces_the_file_and_leaves_nothing_else()
    {
        await File.WriteAllTextAsync(Target, "the earlier export, which was longer", Ct);

        await ExportFile.WriteTextAsync(Target, "text", Ct);
        Assert.Equal("text", await File.ReadAllTextAsync(Target, Ct));
        await ExportFile.WriteBytesAsync(Target, new byte[] { 1, 2, 3 }, Ct);
        Assert.Equal(new byte[] { 1, 2, 3 }, await File.ReadAllBytesAsync(Target, Ct));

        Assert.Single(Directory.GetFiles(_dir));
    }

    [Fact]
    public async Task A_file_another_program_holds_open_is_an_error_and_leaves_nothing_else()
    {
        await File.WriteAllTextAsync(Target, "the earlier export", Ct);
        await using (new FileStream(Target, FileMode.Open, FileAccess.Read, FileShare.Read))
            await Assert.ThrowsAnyAsync<SystemException>(() => ExportFile.WriteTextAsync(Target, "text", Ct));

        Assert.Equal("the earlier export", await File.ReadAllTextAsync(Target, Ct));
        Assert.Single(Directory.GetFiles(_dir));
    }
}
