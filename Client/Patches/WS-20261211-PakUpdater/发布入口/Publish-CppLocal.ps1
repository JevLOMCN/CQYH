param(
    [string]$Output = (Join-Path $PSScriptRoot 'dist-cpp-single'),
    [string]$ListUrl = '',
    [string]$Configuration = 'Release',
    [string]$RestoreConfigFile = '',
    [string]$RuntimeFrameworkVersion = '',
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
$propsPath=Join-Path $PSScriptRoot 'LauncherBuild.props'
if([string]::IsNullOrWhiteSpace($ListUrl)){
    [xml]$props=[IO.File]::ReadAllText($propsPath)
    $ListUrl=[string]$props.Project.PropertyGroup.LauncherListUrl
}
$uri=$null
if(-not [Uri]::TryCreate($ListUrl,[UriKind]::Absolute,[ref]$uri) -or $uri.Scheme -notin @('http','https')){throw 'LauncherListUrl must be an HTTP(S) list endpoint'}
foreach($relative in @(
 'SwvenAdapter/Runtime/Launcher.csproj',
 'SwvenAdapter/payload/keys/swven_multi_tables.bin',
 'SwvenAdapter/payload/SwvenLoginTrace.dll',
 'SwvenAdapter/payload/SwvenRoleDispatchTrace.dll',
 'SwvenAdapter/payload/components/CQYHHook.dll',
 'Wushuang.Launcher.Core/Resources/StormLib.dll',
 'Wushuang.Launcher.Core/src/SwvenPakArchive.cs',
 'ClientPatch/MMOGame/Config/00000.pak',
 'New-SwvenBootstrap.ps1')){
    if(-not (Test-Path -LiteralPath (Join-Path $PSScriptRoot $relative) -PathType Leaf)){throw "Missing publish input: $relative"}
}
if($RestoreConfigFile -and -not (Test-Path -LiteralPath $RestoreConfigFile -PathType Leaf)){throw 'RestoreConfigFile does not exist'}
$dotnet=(Get-Command dotnet -ErrorAction Stop).Source
$common=@('-c',$Configuration,'-r','win-x64','--self-contained','true','-p:PublishSingleFile=true','-p:IncludeNativeLibrariesForSelfExtract=true','-p:DebugType=None')
if($RestoreConfigFile){$common+="-p:RestoreConfigFile=$RestoreConfigFile"}
if($RuntimeFrameworkVersion){$common+="-p:RuntimeFrameworkVersion=$RuntimeFrameworkVersion"}
Write-Host ('ListUrl: '+$uri.AbsoluteUri)
Write-Host ('Output: '+[IO.Path]::GetFullPath($Output))
if($CheckOnly){Write-Host 'Publish inputs OK. Plan: helper -> embedded bootstrap -> single EXE. No build or deployment performed.';return}

& $dotnet publish (Join-Path $PSScriptRoot 'SwvenAdapter/Runtime/Launcher.csproj') @common -o (Join-Path $PSScriptRoot 'SwvenAdapter/payload')
if($LASTEXITCODE -ne 0){throw 'Runtime publish failed'}
& (Join-Path $PSScriptRoot 'New-SwvenBootstrap.ps1')
& $dotnet publish (Join-Path $PSScriptRoot 'Wushuang.Launcher/Wushuang.Launcher.csproj') @common "-p:LauncherListUrl=$($uri.AbsoluteUri)" '-p:LauncherClientAdapter=SwvenCpp' -o $Output
if($LASTEXITCODE -ne 0){throw 'Launcher publish failed'}
$exe=Join-Path $Output 'JinlinLauncher.exe'
if(-not (Test-Path -LiteralPath $exe -PathType Leaf)){throw 'Single launcher EXE missing'}
Write-Host ('Give the customer only '+$exe)
Get-FileHash -LiteralPath $exe -Algorithm SHA256
