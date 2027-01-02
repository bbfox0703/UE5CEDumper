using UE5DumpUI.Core;

namespace UE5DumpUI.Helpers;

/// <summary>
/// The disk half of <see cref="AtomicFileHygiene"/>'s quarantine, for a store that answers a failed load with an empty
/// document: the file is copied aside before the store replaces or deletes what nobody has read.
/// </summary>
internal static class UnreadFileCopies
{
    /// <summary>Copy <paramref name="path"/> to <c>&lt;file&gt;.corrupt-&lt;stamp&gt;</c> and keep at most
    /// <see cref="AtomicFileHygiene.MaxCorruptCopies"/> of them. The copy is unguarded on purpose: its failure goes to
    /// the caller's catch, which then leaves the file alone.</summary>
    public static void CopyAside(string path, ILoggingService? log, string category, string who)
    {
        var dir   = Path.GetDirectoryName(path)!;
        var name  = Path.GetFileName(path);
        var fresh = AtomicFileHygiene.QuarantineNameFor(name, DateTime.UtcNow);
        File.Copy(path, Path.Combine(dir, fresh), overwrite: false);
        log?.Warn(category, $"{who}: {name} had not been read, copied aside to {fresh}");
        try
        {
            // The copy just made is never a prune candidate, and it still counts toward the cap: hence the -1.
            var others = Directory.EnumerateFiles(dir, AtomicFileHygiene.CorruptPrefixFor(name) + "*")
                                  .Select(p => Path.GetFileName(p)!)
                                  .Where(n => !string.Equals(n, fresh, StringComparison.OrdinalIgnoreCase));
            foreach (var stale in AtomicFileHygiene.SelectCorruptCopiesToPrune(
                         others, name, AtomicFileHygiene.MaxCorruptCopies - 1))
                File.Delete(Path.Combine(dir, stale));
        }
        catch (Exception ex)
        {
            log?.Warn(category, $"{who}: pruning old copies failed: {ex.Message}");
        }
    }
}
