<#
.SYNOPSIS
    Stages and encrypts UE3 .ini config files for Shipping builds.

.DESCRIPTION
    Keeps source .ini files in Git plaintext while producing FArchiveEncode-encrypted
    copies in a separate staging/output directory for Shipping binaries
    (MMO_ENCRYPT_FILE_CONTENT == 1).

.PARAMETER OutputDir
    Target staging directory (e.g., a packaged client root). Must not be the
    source UE3 root directory.

.PARAMETER SourceRoot
    Path to the UE3 root directory (defaults to Client/client/UE3 relative to
    this script).

.PARAMETER EncryExe
    Optional path to a prebuilt encry.exe. If omitted, the script builds
    Development/Tools/encry/encry/encry.vcxproj (Release|Win32) via MSBuild.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$OutputDir,

    [string]$SourceRoot = "",

    [string]$EncryExe = ""
)

$ErrorActionPreference = "Stop"

if (-not $SourceRoot) {
    $SourceRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
}

$resolvedSource = (Resolve-Path $SourceRoot).Path.TrimEnd('\', '/')
if (-not (Test-Path $OutputDir)) {
    New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
}
$resolvedOutput = (Resolve-Path $OutputDir).Path.TrimEnd('\', '/')

if ($resolvedOutput -ieq $resolvedSource) {
    throw "OutputDir must not be the same as SourceRoot ('$resolvedSource'). Stage into a separate directory so source .ini files stay decrypted."
}

function Resolve-EncryExe {
    param([string]$ExplicitPath, [string]$Ue3Root)

    if ($ExplicitPath) {
        if (-not (Test-Path $ExplicitPath)) {
            throw "Specified EncryExe not found: $ExplicitPath"
        }
        return (Resolve-Path $ExplicitPath).Path
    }

    $encryDir = Join-Path $Ue3Root "Development\Tools\encry"
    $candidates = @(
        (Join-Path $encryDir "Release\encry.exe"),
        (Join-Path $encryDir "encry\Release\encry.exe")
    )
    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) {
            return $candidate
        }
    }

    $msbuild = (Get-Command msbuild -ErrorAction SilentlyContinue).Source
    if (-not $msbuild) {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $vswhere) {
            $msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find "MSBuild\**\Bin\MSBuild.exe" | Select-Object -First 1
        }
    }
    if (-not $msbuild -or -not (Test-Path $msbuild)) {
        throw "Could not find MSBuild.exe to build encry.vcxproj. Pass -EncryExe explicitly."
    }

    $vcxproj = Join-Path $encryDir "encry\encry.vcxproj"
    Write-Host "Building encry tool ($vcxproj)..."
    & $msbuild $vcxproj /p:Configuration=Release /p:Platform=Win32 /nologo /v:minimal
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed with exit code $LASTEXITCODE"
    }

    foreach ($candidate in $candidates) {
        if (Test-Path $candidate) {
            return $candidate
        }
    }
    throw "Build succeeded but encry.exe was not found under $encryDir"
}

$encryPath = Resolve-EncryExe -ExplicitPath $EncryExe -Ue3Root $resolvedSource

$configDirs = @(
    "Engine\Config",
    "MMOGame\Config"
)

$total = 0
foreach ($relDir in $configDirs) {
    $srcDir = Join-Path $resolvedSource $relDir
    if (-not (Test-Path $srcDir)) {
        Write-Warning "Skipping missing config directory: $srcDir"
        continue
    }

    $dstDir = Join-Path $resolvedOutput $relDir
    if (-not (Test-Path $dstDir)) {
        New-Item -ItemType Directory -Path $dstDir -Force | Out-Null
    }

    $iniFiles = Get-ChildItem -Path $srcDir -Filter "*.ini" -File
    foreach ($file in $iniFiles) {
        $dstFile = Join-Path $dstDir $file.Name
        if (Test-Path -LiteralPath $dstFile) {
            (Get-Item -LiteralPath $dstFile).IsReadOnly = $false
        }
        # Passing 2 path args (argc == 3) triggers DoEncode in encry.exe.
        & $encryPath $file.FullName $dstFile | Out-Null
        if ($LASTEXITCODE -ne 0) {
            throw "encry.exe failed on $($file.FullName) (exit code $LASTEXITCODE)"
        }
        $total++
    }
}

Write-Host "Encrypted $total .ini file(s) into '$resolvedOutput'."
