param(
    [Parameter(Mandatory = $true)][string]$TargetRoot,
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath($TargetRoot).TrimEnd('\', '/')
if (-not (Test-Path -LiteralPath $root -PathType Container)) { throw "Target root does not exist: $root" }
$manifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'patch-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
if ($manifest.format -ne 1 -or -not $manifest.files -or $manifest.patch_id -notmatch '^[A-Za-z0-9._-]+$') { throw 'Invalid patch manifest.' }
$consoleDirectory = -join (0x5f00,0x533a,0x7ba1,0x7406,0x63a7,0x5236,0x53f0 | ForEach-Object { [char]$_ })
$protectedFiles = @('runtime/my.ini','runtime/mysql-admin.cnf','runtime/credentials.json','runtime/runtime-layout.json','runtime/launcher.json','runtime/.cqyh-python','runtime/processes.json','runtime/ws-account-process.json','runtime/database-imported.flag','runtime/bin/ws-compat.ini','runtime/bin/nameserver.ini','runtime/bin/nameserver/nameserver.ini','runtime/bin/loginserver/auth-ticket.ini',($consoleDirectory + '/console.json'),($consoleDirectory + '/zones.json'))
$protectedPrefixes = @('data/','runtime/private/','runtime/logs/','runtime/reports/','runtime/backups/','runtime/bin/log/','runtime/bin/cache/','runtime/bin/globalconfig/','runtime/bin/_guard/guardconfig/')
$protectedFiles += 'runtime/bin/new-role-test-mode.flag'
function Full-Target([string]$relative, [string]$under) {
    $relative = $relative.Replace('\','/')
    if ($relative -match '(^/|(^|/)\.\.?(/|$)|[<>:"|?*])' -or [string]::IsNullOrWhiteSpace($relative)) { throw "Unsafe patch path: $relative" }
    $full = [IO.Path]::GetFullPath((Join-Path $under $relative))
    if (-not $full.StartsWith($under + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { throw "Path escapes target: $relative" }
    $cursor = $full
    while ($cursor -and $cursor -ne $under) {
        if ((Test-Path -LiteralPath $cursor) -and ((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Reparse point is not allowed in patch target: $cursor" }
        $cursor = Split-Path -Parent $cursor
    }
    return $full
}
function Hash([string]$path) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { return $null }
    $stream = [IO.File]::OpenRead($path)
    $algorithm = [Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($algorithm.ComputeHash($stream))).Replace('-','').ToLowerInvariant() }
    finally { $algorithm.Dispose(); $stream.Dispose() }
}
$plans = @(); $seen = @{}
foreach ($entry in $manifest.files) {
    $relative = ([string]$entry.path).Replace('\','/').ToLowerInvariant()
    if ($seen.ContainsKey($relative)) { throw "Duplicate patch target: $relative" }; $seen[$relative] = $true
    if ($relative -in $protectedFiles -or $relative -match '\.(lock|pid|pyc)$') { throw "Protected instance file: $relative" }
    foreach ($prefix in $protectedPrefixes) { if ($relative.StartsWith($prefix)) { throw "Protected instance path: $relative" } }
    $target = Full-Target ([string]$entry.path) $root
    $payloadRoot = Join-Path $PSScriptRoot 'payload'
    $source = Full-Target ([string]$entry.path) $payloadRoot
    if ((Hash $source) -ne $entry.sha256) { throw "Payload checksum mismatch: $($entry.path)" }
    $current = Hash $target
    if ($current -eq $entry.sha256) { Write-Host "Already current: $($entry.path)"; continue }
    $knownPrevious = @($entry.before_sha256)
    if ($null -ne $entry.accepted_before_sha256) { $knownPrevious += @($entry.accepted_before_sha256) }
    if ($current -notin $knownPrevious) { throw "Target differs from patch baseline. Merge/rebuild the patch; do not force overwrite. File: $target`nExpected: $($knownPrevious -join ', ')`nActual: $current" }
    $plans += [pscustomobject]@{ Entry=$entry; Target=$target; Source=$source; Previous=$current }
}
if ($plans.Count -eq 0) { Write-Host 'Patch already applied. Nothing changed.'; exit 0 }
$runtimeChange = @($plans | Where-Object { $_.Entry.path -like 'runtime/*' }).Count -gt 0
if ($runtimeChange) {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    if (-not ([Security.Principal.WindowsPrincipal]$identity).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Runtime patches require an elevated PowerShell after a normal shutdown.' }
}
$running = @()
foreach ($process in Get-Process) {
    try { $image = $process.Path } catch { continue }
    if (-not $image) { continue }
    $blocksRuntime = $runtimeChange -and $image.StartsWith((Join-Path $root 'runtime') + '\', [StringComparison]::OrdinalIgnoreCase)
    $blocksFile = @($plans | Where-Object { $_.Target.Equals($image,[StringComparison]::OrdinalIgnoreCase) }).Count -gt 0
    if ($blocksRuntime -or $blocksFile) { $running += "$($process.Id): $image" }
}
if ($running.Count) { throw ('Close affected programs / normally stop this realm first. No processes were killed.' + "`n" + ($running -join "`n")) }
if ($CheckOnly) { Write-Host "Preflight OK: $($plans.Count) files. No files changed."; exit 0 }
$lockPath = Join-Path $root '.incremental-release.lock'
$lock = [IO.File]::Open($lockPath,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
$backup = Join-Path $root ('patch-backups/' + $manifest.patch_id + '-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$changed = @()
try {
    New-Item -ItemType Directory -Path $backup -Force | Out-Null
    foreach ($plan in $plans) {
        if ($null -ne $plan.Previous) {
            $saved = Full-Target ([string]$plan.Entry.path) $backup
            New-Item -ItemType Directory -Path (Split-Path -Parent $saved) -Force | Out-Null
            [IO.File]::Copy($plan.Target,$saved,$false)
        }
    }
    foreach ($plan in $plans) {
        if ((Hash $plan.Target) -ne $plan.Previous) { throw "Target changed during application: $($plan.Target)" }
        New-Item -ItemType Directory -Path (Split-Path -Parent $plan.Target) -Force | Out-Null
        $temp = $plan.Target + '.patch-' + [Guid]::NewGuid().ToString('N')
        try {
            [IO.File]::Copy($plan.Source,$temp,$false)
            if ($null -eq $plan.Previous) { [IO.File]::Move($temp,$plan.Target) } else { [IO.File]::Replace($temp,$plan.Target,[System.Management.Automation.Language.NullString]::Value) }
            $changed += $plan
        } finally { if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Force } }
        if ((Hash $plan.Target) -ne $plan.Entry.sha256) { throw "Post-copy checksum mismatch: $($plan.Target)" }
    }
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'patch-manifest.json') -Destination (Join-Path $backup 'applied-manifest.json')
    Write-Host "Applied $($plans.Count) files. Backup and manifest: $backup"
    Write-Host 'No services started; no SQL executed. Perform the relevant acceptance checks yourself.'
} catch {
    $failure = $_
    foreach ($plan in $changed) {
        try {
            if ($null -eq $plan.Previous) { Remove-Item -LiteralPath $plan.Target -Force }
            else { [IO.File]::Copy((Full-Target ([string]$plan.Entry.path) $backup),$plan.Target,$true) }
        } catch { Write-Warning "Rollback failed for $($plan.Target). Restore manually from $backup. $($_.Exception.Message)" }
    }
    throw $failure
} finally { $lock.Dispose(); Remove-Item -LiteralPath $lockPath -Force }
