using System;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace UE5DumpUI.Services;

/// <summary>
/// Writes an exported file.
/// </summary>
public static class ExportFile
{
    public static Task WriteTextAsync(string path, string content, CancellationToken ct = default)
        => WriteAsync(path, p => File.WriteAllTextAsync(p, content, ct));

    public static Task WriteBytesAsync(string path, byte[] content, CancellationToken ct = default)
        => WriteAsync(path, p => File.WriteAllBytesAsync(p, content, ct));

    internal static Task WriteAsync(string path, Func<string, Task> write) => write(path);
}
