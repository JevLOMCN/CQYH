using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;

namespace Wushuang.Launcher.Core;

public sealed class ClientUpdateService(HttpClient http)
{
    private sealed record InstallFile(string Target, string Staged, string? OriginalMd5);

    public static string ResolveTarget(string clientRoot, string directory, string fileName)
    {
        var root = Path.GetFullPath(clientRoot).TrimEnd(Path.DirectorySeparatorChar) + Path.DirectorySeparatorChar;
        var relative = Path.Combine(
            directory.Replace('\\', Path.DirectorySeparatorChar).Replace('/', Path.DirectorySeparatorChar),
            fileName);

        if (Path.IsPathRooted(relative) || relative.Contains(':') || relative.Any(char.IsControl))
            throw new InvalidDataException("更新目标必须为客户端内的相对路径。");

        var full = Path.GetFullPath(Path.Combine(root, relative));
        if (!full.StartsWith(root, StringComparison.OrdinalIgnoreCase))
            throw new InvalidDataException("更新路径超出客户端目录。");

        foreach (var part in Path.GetRelativePath(root, full).Split(Path.DirectorySeparatorChar))
        {
            if (part.Length == 0
                || part.TrimEnd(' ', '.') != part
                || part.IndexOfAny(Path.GetInvalidFileNameChars()) >= 0
                || IsReservedName(part))
            {
                throw new InvalidDataException("更新目标包含无效文件名。");
            }
        }

        for (var walk = full; walk is not null && walk.Length >= root.Length; walk = Path.GetDirectoryName(walk))
        {
            if ((File.Exists(walk) || Directory.Exists(walk))
                && (File.GetAttributes(walk) & FileAttributes.ReparsePoint) != 0)
            {
                throw new InvalidDataException("更新目标经过链接或重解析点，已停止写入。");
            }
        }

        return full;
    }

    private static bool IsReservedName(string name)
    {
        var stem = name.Split('.')[0].ToUpperInvariant();
        if (stem is "CON" or "PRN" or "AUX" or "NUL")
            return true;
        return stem.Length == 4
               && stem[3] is >= '1' and <= '9'
               && (stem.StartsWith("COM", StringComparison.Ordinal) || stem.StartsWith("LPT", StringComparison.Ordinal));
    }

    public static async Task<string?> Md5Async(string path, CancellationToken ct)
    {
        if (!File.Exists(path))
            return null;

        await using var fs = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 131072, true);
        return Convert.ToHexString(await MD5.HashDataAsync(fs, ct).ConfigureAwait(false));
    }

    public async Task<ClientUpdatePlan> CheckAsync(
        string root,
        IEnumerable<ClientUpdateFile> updates,
        string serverName,
        IProgress<ClientUpdateProgress>? progress,
        CancellationToken ct)
    {
        root = Path.GetFullPath(root);
        if (!Directory.Exists(root))
            throw new DirectoryNotFoundException("客户端目录不存在，请先设置客户端目录。");

        var files = updates
            .Where(u => u.OwnerServer.Length == 0 || u.OwnerServer.Equals(serverName, StringComparison.OrdinalIgnoreCase))
            .ToArray();

        var planned = new List<PlannedClientUpdate>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < files.Length; i++)
        {
            ct.ThrowIfCancellationRequested();
            var file = files[i];
            var target = ResolveTarget(root, file.Directory, file.FileName);
            if (!seen.Add(target))
                throw new InvalidDataException("更新列表含重复目标：" + file.FileName);
            if (file.ExtractDirectory.Length != 0)
                ResolveTarget(root, file.ExtractDirectory, ".zip-path-check");

            progress?.Report(new ClientUpdateProgress(
                ClientUpdatePhase.Checking, file.FileName, i + 1, files.Length, 0, null, 0,
                i * 100.0 / files.Length));

            var md5 = await Md5Async(target, ct).ConfigureAwait(false);
            if (!string.Equals(md5, file.Md5, StringComparison.OrdinalIgnoreCase))
                planned.Add(new PlannedClientUpdate(file, target, md5));
        }

        return new ClientUpdatePlan(root, planned, files.Length);
    }

    public async Task ApplyAsync(ClientUpdatePlan plan, IProgress<ClientUpdateProgress>? progress, CancellationToken ct)
    {
        if (plan.Files.Count == 0)
        {
            progress?.Report(new ClientUpdateProgress(ClientUpdatePhase.Completed, "", 0, 0, 0, null, 0, 100));
            return;
        }

        if (File.Exists(Path.Combine(plan.ClientRoot, LauncherSettings.GameRelativePath)))
        {
            var running = Process.GetProcessesByName("MMOGame-Win64-Shipping");
            if (running.Length > 0)
            {
                running[0].Dispose();
                throw new IOException("请先关闭游戏，再更新客户端文件。");
            }
        }

        var stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + Guid.NewGuid().ToString("N");
        var cacheDir = ResolveTarget(plan.ClientRoot, ".launcher-update-cache", stamp);
        var backupDir = ResolveTarget(plan.ClientRoot, ".launcher-update-backups", stamp);
        Directory.CreateDirectory(cacheDir);

        var installs = new List<InstallFile>();
        var committed = new List<(InstallFile File, string? Backup)>();
        try
        {
            for (var i = 0; i < plan.Files.Count; i++)
            {
                var item = plan.Files[i];
                var target = ResolveTarget(plan.ClientRoot, item.File.Directory, item.File.FileName);
                var staged = Path.Combine(cacheDir, "download-" + i);
                await DownloadAsync(item.File, staged, i, plan.Files.Count, progress, ct).ConfigureAwait(false);
                progress?.Report(new ClientUpdateProgress(ClientUpdatePhase.Verifying, item.File.FileName, i + 1, plan.Files.Count, 0));

                var md5 = await Md5Async(staged, ct).ConfigureAwait(false);
                if (!string.Equals(md5, item.File.Md5, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException($"{item.File.FileName} MD5 校验失败。列表：{item.File.Md5}，下载文件：{md5}。原文件未替换，请检查服务器补丁。");

                installs.Add(new InstallFile(target, staged, item.OriginalMd5));
                if (item.File.ExtractDirectory.Length != 0)
                    await ExtractZipAsync(plan.ClientRoot, item.File, staged, cacheDir, installs, progress, i, plan.Files.Count, ct)
                        .ConfigureAwait(false);
            }

            if (installs.Select(static x => x.Target).Distinct(StringComparer.OrdinalIgnoreCase).Count() != installs.Count)
                throw new InvalidDataException("更新文件与 ZIP 内容存在重复目标。");

            foreach (var item in installs)
            {
                if (!string.Equals(await Md5Async(item.Target, ct).ConfigureAwait(false), item.OriginalMd5, StringComparison.OrdinalIgnoreCase))
                    throw new IOException("下载期间目标文件已发生变化，请重新检查更新：" + Path.GetFileName(item.Target));
            }

            foreach (var item in installs)
            {
                ct.ThrowIfCancellationRequested();
                var relative = Path.GetRelativePath(plan.ClientRoot, item.Target);
                ResolveTarget(plan.ClientRoot, ".", relative);
                progress?.Report(new ClientUpdateProgress(ClientUpdatePhase.Installing, relative, committed.Count + 1, installs.Count, 0));
                Directory.CreateDirectory(Path.GetDirectoryName(item.Target)!);

                string? backup = null;
                if (File.Exists(item.Target))
                {
                    backup = Path.Combine(backupDir, relative);
                    Directory.CreateDirectory(Path.GetDirectoryName(backup)!);
                    File.Copy(item.Target, backup, overwrite: false);
                }

                LauncherMetadataFiles.MoveReplacingPreservingHidden(item.Staged, item.Target);
                committed.Add((item, backup));
            }

            if (committed.Count > 0)
            {
                Directory.CreateDirectory(backupDir);
                var payload = new
                {
                    status = "completed",
                    files = committed.Select(f => new
                    {
                        path = Path.GetRelativePath(plan.ClientRoot, f.File.Target),
                        hadOriginal = f.Backup != null
                    })
                };
                await File.WriteAllTextAsync(
                    Path.Combine(backupDir, "transaction.json"),
                    JsonSerializer.Serialize(payload, new JsonSerializerOptions { WriteIndented = true }),
                    CancellationToken.None).ConfigureAwait(false);
            }

            progress?.Report(new ClientUpdateProgress(ClientUpdatePhase.Completed, "", plan.Files.Count, plan.Files.Count, 0, null, 0, 100));
        }
        catch (Exception ex)
        {
            var rollbackErrors = new List<Exception>();
            foreach (var item in committed.AsEnumerable().Reverse())
            {
                try
                {
                    if (item.Backup is null)
                        File.Delete(item.File.Target);
                    else
                        LauncherMetadataFiles.CopyReplacingPreservingHidden(item.Backup, item.File.Target);
                }
                catch (Exception rb)
                {
                    rollbackErrors.Add(rb);
                }
            }

            if (rollbackErrors.Count > 0)
                throw new AggregateException("更新失败，部分文件回退失败。请保留备份目录：" + backupDir, new[] { ex }.Concat(rollbackErrors));
            throw;
        }
        finally
        {
            try { Directory.Delete(cacheDir, true); }
            catch (IOException) { }
            catch (UnauthorizedAccessException) { }
        }
    }

    private async Task DownloadAsync(
        ClientUpdateFile file,
        string path,
        int index,
        int count,
        IProgress<ClientUpdateProgress>? progress,
        CancellationToken ct)
    {
        using var headerCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
        headerCts.CancelAfter(TimeSpan.FromSeconds(30));
        using var response = await http.GetAsync(file.Url, HttpCompletionOption.ResponseHeadersRead, headerCts.Token)
            .ConfigureAwait(false);
        headerCts.CancelAfter(Timeout.InfiniteTimeSpan);
        response.EnsureSuccessStatusCode();

        var contentLength = response.Content.Headers.ContentLength;
        if (contentLength > 8_589_934_592L)
            throw new InvalidDataException("单个更新文件超过 8 GB 限制。");

        await using var network = await response.Content.ReadAsStreamAsync(ct).ConfigureAwait(false);
        await using var fs = new FileStream(path, FileMode.CreateNew, FileAccess.Write, FileShare.None, 131072, true);
        var buffer = new byte[131072];
        long received = 0;
        var sw = Stopwatch.StartNew();
        long lastReport = -100;

        while (true)
        {
            using var readCts = CancellationTokenSource.CreateLinkedTokenSource(ct);
            readCts.CancelAfter(TimeSpan.FromSeconds(30));
            var n = await network.ReadAsync(buffer, readCts.Token).ConfigureAwait(false);
            if (n == 0)
                break;

            received += n;
            if (received > 8_589_934_592L)
                throw new InvalidDataException("更新文件超过大小限制。");

            await fs.WriteAsync(buffer.AsMemory(0, n), ct).ConfigureAwait(false);
            if (sw.ElapsedMilliseconds - lastReport >= 100)
            {
                lastReport = sw.ElapsedMilliseconds;
                var frac = contentLength > 0 ? Math.Min(1.0, (double)received / contentLength.Value) : 0.0;
                progress?.Report(new ClientUpdateProgress(
                    ClientUpdatePhase.Downloading,
                    file.FileName,
                    index + 1,
                    count,
                    received,
                    contentLength,
                    received / Math.Max(0.001, sw.Elapsed.TotalSeconds),
                    (index + frac) * 100.0 / count));
            }
        }

        if (contentLength.HasValue && received != contentLength.Value)
            throw new IOException("下载文件长度不完整：" + file.FileName);

        await fs.FlushAsync(ct).ConfigureAwait(false);
        progress?.Report(new ClientUpdateProgress(
            ClientUpdatePhase.Downloading,
            file.FileName,
            index + 1,
            count,
            received,
            contentLength,
            received / Math.Max(0.001, sw.Elapsed.TotalSeconds),
            (index + 1.0) * 100.0 / count));
    }

    private static async Task ExtractZipAsync(
        string clientRoot,
        ClientUpdateFile file,
        string zipPath,
        string cacheDir,
        List<InstallFile> installs,
        IProgress<ClientUpdateProgress>? progress,
        int index,
        int count,
        CancellationToken ct)
    {
        progress?.Report(new ClientUpdateProgress(ClientUpdatePhase.Extracting, file.FileName, index + 1, count, 0));
        using var zip = ZipFile.OpenRead(zipPath);
        if (zip.Entries.Count > 10_000)
            throw new InvalidDataException("ZIP 文件条目过多。");

        long total = 0;
        foreach (var entry in zip.Entries)
        {
            var normalized = entry.FullName.Replace('\\', '/');
            if (normalized.Split('/').Any(static p => p == "..")
                || entry.FullName.Contains(':')
                || entry.FullName.StartsWith('/')
                || entry.FullName.StartsWith('\\'))
            {
                throw new InvalidDataException("ZIP 内容含不安全路径。");
            }

            if (entry.FullName.EndsWith('/'))
                continue;

            if (((entry.ExternalAttributes >> 16) & 0xF000) == 0xA000)
                throw new InvalidDataException("ZIP 不允许符号链接。");

            total += entry.Length;
            if (total > 8_589_934_592L)
                throw new InvalidDataException("ZIP 解压大小超限。");

            var target = ResolveTarget(clientRoot, file.ExtractDirectory, entry.FullName);
            var staged = Path.Combine(cacheDir, "zip-" + Guid.NewGuid().ToString("N"));
            await using (var entryStream = entry.Open())
            await using (var outFs = new FileStream(staged, FileMode.CreateNew, FileAccess.Write, FileShare.None, 131072, true))
            {
                await entryStream.CopyToAsync(outFs, ct).ConfigureAwait(false);
            }

            installs.Add(new InstallFile(target, staged, await Md5Async(target, ct).ConfigureAwait(false)));
        }
    }
}
