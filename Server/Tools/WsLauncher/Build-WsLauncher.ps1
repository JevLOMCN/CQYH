param(
    [string]$SourceRoot = 'D:\WSCY\CQYH_无双\login-dotnet8',
    [string]$Output = 'D:\1.05\client-build-105\ws-launcher-publish'
)
$ErrorActionPreference = 'Stop'
$project = Join-Path $SourceRoot 'Wushuang.Launcher\Wushuang.Launcher.csproj'
if (-not (Test-Path -LiteralPath $project)) { throw 'Original launcher source project was not found.' }
# LauncherBuild.props remains outside the repository; never echo its private key values.
$packages = Join-Path $env:USERPROFILE '.nuget\packages'
& dotnet restore $project --packages $packages --ignore-failed-sources -p:NuGetAudit=false -r win-x64 --nologo
if ($LASTEXITCODE -ne 0) { throw 'Launcher restore failed.' }
& dotnet publish $project -c Release -r win-x64 --self-contained true --no-restore -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true -p:EnableCompressionInSingleFile=true -o $Output --nologo
if ($LASTEXITCODE -ne 0) { throw 'Launcher publish failed.' }
Write-Host ('Published staging executable: ' + (Join-Path $Output 'JinlinLauncher.exe'))
