param(
    [string]$Output = 'D:\1.05\releases\ws-release-20261201-v2\account',
    [switch]$SkipSelfTest
)
$ErrorActionPreference = 'Stop'
# 唯一源工程已迁到 D:\AccountServer（net8 自包含）。本脚本只做转发，避免再从本目录发错包。
$canonical = 'D:\AccountServer\publish-win-x64-sc.ps1'
if (-not (Test-Path $canonical)) {
    throw "Missing canonical publish script: $canonical"
}
& $canonical -Output $Output -SkipSelfTest:$SkipSelfTest
if ($LASTEXITCODE -ne 0) { throw "Canonical AccountServer publish failed: $LASTEXITCODE" }
