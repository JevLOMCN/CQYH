using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;

namespace Wushuang.Launcher.Core;

public sealed class ClientUpdateService(HttpClient http)
{
    private sealed record InstallFile(string Target, string Staged, string? OriginalMd5);

    private static string Target(string root, ClientUpdateFile file) => file.IsPakEntry
        ? ResolveTarget(root, ".", file.PakRelativePath) : ResolveTarget(root, file.Directory, file.FileName);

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

        // Ordinary file lists (including ZIP members) may not replace the launcher itself.
        if (Environment.ProcessPath is string exe &&
            (full.Equals(exe, StringComparison.OrdinalIgnoreCase) ||
             full.StartsWith(exe+".", StringComparison.OrdinalIgnoreCase)))
            throw new InvalidDataException("登录器程序由签名更新管理。");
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

        var packageHashes = new Dictionary<string, string?>(StringComparer.OrdinalIgnoreCase);
        var planned = new List<PlannedClientUpdate>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var modes = new Dictionary<string, bool>(StringComparer.OrdinalIgnoreCase);
        for (var i = 0; i < files.Length; i++)
        {
            ct.ThrowIfCancellationRequested();
            var file = files[i];
            var target = Target(root, file);
            if (modes.TryGetValue(target, out var pakMode) && (!pakMode || !file.IsPakEntry))
                throw new InvalidDataException("同一 PAK 不能同时整包更新和包内更新。");
            modes[target] = file.IsPakEntry;
            if (!seen.Add(target + (file.IsPakEntry ? "|" + file.FileName : "")))
                throw new InvalidDataException("更新列表含重复目标：" + file.FileName);
            if (!file.IsPakEntry && file.ExtractDirectory.Length != 0)
                ResolveTarget(root, file.ExtractDirectory, ".zip-path-check");

            progress?.Report(new ClientUpdateProgress(
                ClientUpdatePhase.Checking, file.FileName, i + 1, files.Length, 0, null, 0,
                i * 100.0 / files.Length));

            if (!packageHashes.TryGetValue(target, out var md5))
            {
                md5 = await Md5Async(target, ct).ConfigureAwait(false);
                packageHashes[target] = md5;
            }
            var contentMd5 = md5;
            if (file.IsPakEntry)
            {
                if (md5 is null) throw new FileNotFoundException("找不到目标 PAK，请使用完整客户端：" + file.PakRelativePath);
                using var archive = new SwvenPakArchive(target);
                contentMd5 = archive.MemberMd5(file.FileName, file.PakPlain);
            }
            if (!string.Equals(contentMd5, file.Md5, StringComparison.OrdinalIgnoreCase))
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

        if (LauncherSettings.ResolveGameRelativePath(plan.ClientRoot) is not null
            && GameInstanceLimit.Default.CountRunning() > 0)
        {
            throw new IOException("请先关闭游戏，再更新客户端文件。");
        }

        var stamp = DateTime.Now.ToString("yyyyMMdd-HHmmss") + "-" + Guid.NewGuid().ToString("N");
        var cacheDir = ResolveTarget(plan.ClientRoot, ".launcher-update-cache", stamp);
        var backupDir = ResolveTarget(plan.ClientRoot, ".launcher-update-backups", stamp);
        Directory.CreateDirectory(cacheDir);

        var installs = new List<InstallFile>();
        var committed = new List<(InstallFile File, string? Backup)>();
        var pakStages = new Dictionary<string, InstallFile>(StringComparer.OrdinalIgnoreCase);
        // Serialize updater instances, including separate launcher windows.
        using var updateLock = new FileStream(ResolveTarget(plan.ClientRoot, ".", ".launcher-update.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
        try
        {
            for (var i = 0; i < plan.Files.Count; i++)
            {
                var item = plan.Files[i];
                var target = Target(plan.ClientRoot, item.File);
                var staged = Path.Combine(cacheDir, "download-" + i);
                await DownloadAsync(item.File, staged, i, plan.Files.Count, progress, ct).ConfigureAwait(false);
                progress?.Report(new ClientUpdateProgress(ClientUpdatePhase.Verifying, item.File.FileName, i + 1, plan.Files.Count, 0));

                var md5 = await Md5Async(staged, ct).ConfigureAwait(false);
                if (!string.Equals(md5, item.File.Md5, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException($"{item.File.FileName} MD5 校验失败。列表：{item.File.Md5}，下载文件：{md5}。原文件未替换，请检查服务器补丁。");

                if (item.File.IsPakEntry)
                {
                    if (new FileInfo(staged).Length > SwvenPakArchive.MaxEntryBytes) throw new InvalidDataException("单个 PAK 更新文件超过 512 MB。");
                    if (!pakStages.TryGetValue(target, out var pakStage))
                    {
                        if (!string.Equals(await Md5Async(target, ct).ConfigureAwait(false), item.OriginalMd5, StringComparison.OrdinalIgnoreCase))
                            throw new IOException("目标 PAK 已变化，请重新检查更新。");
                        var copy = Path.Combine(cacheDir, "pak-" + i + ".pak");
                        File.Copy(target, copy, false);
                        if (!string.Equals(await Md5Async(copy, ct).ConfigureAwait(false), item.OriginalMd5, StringComparison.OrdinalIgnoreCase))
                            throw new IOException("复制 PAK 期间发生并发变化。");
                        pakStage = new InstallFile(target, copy, item.OriginalMd5); pakStages.Add(target, pakStage); installs.Add(pakStage);
                    }
                    if (!string.Equals(pakStage.OriginalMd5, item.OriginalMd5, StringComparison.OrdinalIgnoreCase)) throw new IOException("更新计划中的 PAK 基线不一致，请重新检查。");
                    var payload = await File.ReadAllBytesAsync(staged, ct).ConfigureAwait(false);
                    using (var archive = new SwvenPakArchive(pakStage.Staged, true))
                        archive.Put(item.File.FileName, item.File.PakPlain ? SwvenPakArchive.Transform(payload, item.File.FileName, true) : payload);
                    using (var verify = new SwvenPakArchive(pakStage.Staged))
                        if (!string.Equals(verify.MemberMd5(item.File.FileName, item.File.PakPlain), item.File.Md5, StringComparison.OrdinalIgnoreCase))
                            throw new InvalidDataException("PAK 写入后回读校验失败：" + item.File.FileName);
                }
                else installs.Add(new InstallFile(target, staged, item.OriginalMd5));
                if (!item.File.IsPakEntry && item.File.ExtractDirectory.Length != 0)
                    await ExtractZipAsync(plan.ClientRoot, item.File, staged, cacheDir, installs, progress, i, plan.Files.Count, ct)
                        .ConfigureAwait(false);
            }

            foreach (var pak in pakStages.Values.Where(p => SwvenPakApproval.IsConfig(plan.ClientRoot, p.Target)))
            {
                var receipt = SwvenPakApproval.Describe(pak.Staged);
                var receiptTarget = ResolveTarget(plan.ClientRoot, ".", SwvenPakApproval.ReceiptPath);
                var receiptStage = Path.Combine(cacheDir, "config-receipt.json");
                await File.WriteAllTextAsync(receiptStage, JsonSerializer.Serialize(receipt), ct).ConfigureAwait(false);
                installs.Add(new InstallFile(receiptTarget, receiptStage, await Md5Async(receiptTarget, ct).ConfigureAwait(false)));
            }

            if (installs.Select(static x => x.Target).Distinct(StringComparer.OrdinalIgnoreCase).Count() != installs.Count)
                throw new InvalidDataException("更新文件与 ZIP 内容存在重复目标。");

            // Resolve the final pair, including ZIP members and one-file repairs, before committing anything.
            var gamePath = Path.GetFullPath(Path.Combine(plan.ClientRoot, ShippingApproval.RelativePath));
            var game = installs.SingleOrDefault(x => x.Target.Equals(gamePath, StringComparison.OrdinalIgnoreCase));
            var sig = installs.SingleOrDefault(x => x.Target.Equals(gamePath + ".sig", StringComparison.OrdinalIgnoreCase));
            if (game != null || sig != null)
            {
                var originalGame = ResolveTarget(plan.ClientRoot, ".", ShippingApproval.RelativePath);
                var originalSig = ResolveTarget(plan.ClientRoot, ".", ShippingApproval.RelativePath + ".sig");
                if (!await ShippingApproval.IsSupportedAsync(game?.Staged ?? originalGame, sig?.Staged ?? originalSig, ct).ConfigureAwait(false))
                    throw new InvalidDataException("游戏主程序与发行签名不匹配，未覆盖原文件。请核对更新列表中的 EXE 和 .sig 文件。");
            }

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

                if (!string.Equals(await Md5Async(item.Target, ct).ConfigureAwait(false), item.OriginalMd5, StringComparison.OrdinalIgnoreCase))
                    throw new IOException("提交前目标发生变化：" + relative);
                string? backup = null;
                if (File.Exists(item.Target))
                {
                    backup = Path.Combine(backupDir, relative);
                    Directory.CreateDirectory(Path.GetDirectoryName(backup)!);
                    File.Copy(item.Target, backup, overwrite: false);
                }

                File.Move(item.Staged, item.Target, overwrite: true);
                committed.Add((item, backup));
            }

            if (committed.Count > 0)
            {
                Directory.CreateDirectory(backupDir);
                var files = new System.Text.Json.Nodes.JsonArray();
                foreach (var f in committed)
                    files.Add(new System.Text.Json.Nodes.JsonObject
                    {
                        ["path"] = Path.GetRelativePath(plan.ClientRoot, f.File.Target),
                        ["hadOriginal"] = f.Backup != null
                    });
                var payload = new System.Text.Json.Nodes.JsonObject
                {
                    ["status"] = "completed",
                    ["files"] = files
                };
                await File.WriteAllTextAsync(
                    Path.Combine(backupDir, "transaction.json"),
                    payload.ToJsonString(new JsonSerializerOptions { WriteIndented = true }),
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
                        File.Copy(item.Backup, item.File.Target, overwrite: true);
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
