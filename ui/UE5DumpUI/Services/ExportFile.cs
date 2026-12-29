using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace UE5DumpUI.Services;

/// <summary>
/// Writes an exported file: to a partial file beside it first, which takes the chosen name only once it is complete. An
/// export that is cancelled or fails half-way then leaves the user's earlier file as it was, and no half file under a
/// name that a later program would read as a whole one.
/// </summary>
public static class ExportFile
{
    public static Task WriteTextAsync(string path, string content, CancellationToken ct = default)
        => WriteAsync(path, p => File.WriteAllTextAsync(p, content, ct));

    public static Task WriteBytesAsync(string path, byte[] content, CancellationToken ct = default)
        => WriteAsync(path, p => File.WriteAllBytesAsync(p, content, ct));

    internal static async Task WriteAsync(string path, Func<string, Task> write)
    {
        var partial = path + ".partial";
        try
        {
            await write(partial);
            File.Move(partial, path, overwrite: true);
        }
        catch
        {
            try { File.Delete(partial); } catch { /* the export's own error is the one to report */ }
            throw;
        }
    }
}
