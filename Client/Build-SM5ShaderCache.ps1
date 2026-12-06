<#
.SYNOPSIS
    Precompiles all DirectX 11 (SM5) material shaders into LocalShaderCache-PC-D3D-SM5.upk.

.DESCRIPTION
    Runs UE3's PrecompileShaders commandlet with platform=pc_sm5 so all packages (or a single
    specified package) compile into Client/client/UE3/MMOGame/Content/LocalShaderCache-PC-D3D-SM5.upk
    before launching the game. If Client/Shipping/MMOGame/Content exists, copies the updated cache
    there as well.
#>
[CmdletBinding()]
param(
    [ValidateSet('Win64', 'Win32')]
    [string]$Platform = 'Win64',
    [string]$Package = '',
    [switch]$SkipMaps,
    [switch]$NoUI
)

$ErrorActionPreference = 'Stop'

$ue3Root = (Resolve-Path (Join-Path $PSScriptRoot 'client/UE3')).Path
$binDir = Join-Path $ue3Root "Binaries/$Platform"
$exePath = Join-Path $binDir 'MMOGame.exe'
if (-not (Test-Path -LiteralPath $exePath)) {
    throw "Client executable not found: $exePath. Build $Platform Release first."
}

$logDir = Join-Path $ue3Root 'Development/Intermediate/BuildLogs'
New-Item -ItemType Directory -Force $logDir | Out-Null
$logPath = Join-Path $logDir "PrecompileSM5-$Platform.log"

$cmdArgs = @(
    'PrecompileShaders',
    'platform=pc_sm5',
    '-AllowScriptWarnings',
    '-NoSplash',
    '-NoGADWarning',
    '-NoPause',
    '-FORCELOGFLUSH',
    "ABSLOG=`"$logPath`""
)

if ($Package) {
    $cmdArgs += "package=$Package"
}
if ($SkipMaps) {
    $cmdArgs += '-skipmaps'
}
if (-not $NoUI) {
    $cmdArgs += '-ShowCompileProgress'
} else {
    $cmdArgs += '-unattended'
}

Write-Host "Running SM5 PrecompileShaders ($Platform)..."
Write-Host "Log: $logPath"
$proc = Start-Process -FilePath $exePath -WorkingDirectory $binDir -ArgumentList $cmdArgs -Wait -PassThru
if ($proc.ExitCode -ne 0) {
    if (Test-Path -LiteralPath $logPath) {
        Get-Content -LiteralPath $logPath -Tail 30 | Out-Host
    }
    throw "PrecompileShaders failed with exit code $($proc.ExitCode). See $logPath."
}

$cacheFile = Join-Path $ue3Root 'MMOGame/Content/LocalShaderCache-PC-D3D-SM5.upk'
if (-not (Test-Path -LiteralPath $cacheFile)) {
    throw "PrecompileShaders exited cleanly, but SM5 shader cache was not found: $cacheFile"
}

$cacheInfo = Get-Item -LiteralPath $cacheFile
Write-Host "Generated SM5 shader cache: $($cacheInfo.FullName) ($($cacheInfo.Length) bytes)"

$shippingContentDir = Join-Path $PSScriptRoot 'Shipping/MMOGame/Content'
if (Test-Path -LiteralPath $shippingContentDir) {
    Copy-Item -LiteralPath $cacheFile -Destination (Join-Path $shippingContentDir 'LocalShaderCache-PC-D3D-SM5.upk') -Force
    Write-Host "Copied LocalShaderCache-PC-D3D-SM5.upk to $shippingContentDir"
}
