<#
.SYNOPSIS
    Builds UE3 MMOGame Shipping binaries and stages a runnable Shipping directory
    with encrypted .ini configs.

.DESCRIPTION
    1. Unless -SkipScripts is set, runs Build-Client.ps1 (-Configuration Release)
       first so UnrealScript packages are compiled against the plaintext in-tree
       .ini files.
    2. Builds MMOGame in the Shipping configuration (MMO_ENCRYPT_FILE_CONTENT == 1)
       for each requested platform.
    3. Unless -SkipStage is set, copies runtime directories (Binaries, Engine,
       MMOGame) into -OutputDir and runs EncryptShippingConfigs.ps1 on -OutputDir
       so the Shipping binary receives FArchiveEncode-encrypted .ini files while
       the source tree remains plaintext.
#>
[CmdletBinding()]
param(
    [ValidateSet('Win32', 'Win64')]
    [string[]]$Platform = @('Win32', 'Win64'),
    [string]$OutputDir = "",
    [switch]$SkipScripts,
    [switch]$SkipStage
)

$ErrorActionPreference = 'Stop'

$ue3Root = (Resolve-Path (Join-Path $PSScriptRoot 'client/UE3')).Path
$source = Join-Path $ue3Root 'Development/Src'
$logDirectory = Join-Path $ue3Root 'Development/Intermediate/BuildLogs'
New-Item -ItemType Directory -Force $logDirectory | Out-Null

if (-not $OutputDir) {
    $OutputDir = Join-Path $PSScriptRoot 'Shipping'
}

if (-not $SkipScripts) {
    Write-Host 'Step 1: Building Release and compiling script packages against plaintext configs...'
    & (Join-Path $PSScriptRoot 'Build-Client.ps1') -Platform $Platform -Configuration Release
} else {
    & (Join-Path $PSScriptRoot 'Build-WxWidgets.ps1') -Platform $Platform -Configuration Release
}

Write-Host 'Step 2: Building Shipping binaries...'
$failed = @()
Push-Location $source
try {
    foreach ($targetPlatform in $Platform) {
        $label = "$targetPlatform-Shipping"
        $log = Join-Path $logDirectory "$label.log"
        Write-Host "Building $label (log: $log)"
        & cmd.exe /d /c "Targets\Build.bat MMOGame $targetPlatform Shipping -NoXGE > `"$log`" 2>&1"
        if ($LASTEXITCODE -ne 0) {
            $failed += $label
            Get-Content $log -Tail 20 | Out-Host
        } else {
            Write-Host "$label succeeded"
        }
    }
} finally {
    Pop-Location
}

if ($failed.Count) {
    throw "Shipping builds failed: $($failed -join ', '). See $logDirectory."
}

if ($SkipStage) {
    Write-Host 'Skipping staging (-SkipStage).'
    return
}

if (-not (Test-Path $OutputDir)) {
    New-Item -ItemType Directory -Force $OutputDir | Out-Null
}
$resolvedOutput = (Resolve-Path $OutputDir).Path.TrimEnd('\', '/')
if ($resolvedOutput -ieq $ue3Root.TrimEnd('\', '/')) {
    throw "OutputDir must not be the same as UE3 root ('$ue3Root')."
}

Write-Host "Step 3: Staging runtime files into '$resolvedOutput'..."
$runtimeDirs = @('Engine', 'MMOGame')
foreach ($targetPlatform in $Platform) {
    $runtimeDirs += "Binaries\$targetPlatform"
}

foreach ($relDir in $runtimeDirs) {
    $srcDir = Join-Path $ue3Root $relDir
    if (-not (Test-Path $srcDir)) {
        Write-Warning "Skipping missing runtime directory: $srcDir"
        continue
    }
    $dstDir = Join-Path $resolvedOutput $relDir
    & robocopy $srcDir $dstDir /E /NFL /NDL /NJH /NJS /NP /XF *.pdb *.ilk *.exp *.lib | Out-Null
    # robocopy exit codes 0-7 indicate success (bits 0-2: copied/extra/mismatch)
    if ($LASTEXITCODE -ge 8) {
        throw "robocopy failed for '$relDir' with exit code $LASTEXITCODE"
    }
}

Write-Host "Step 4: Encrypting staged .ini configs in '$resolvedOutput'..."
$encryptScript = Join-Path $ue3Root 'Development/Build/EncryptShippingConfigs.ps1'
& $encryptScript -OutputDir $resolvedOutput -SourceRoot $ue3Root

Write-Host "Shipping build and staging complete: $resolvedOutput"
