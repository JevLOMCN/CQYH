param(
    [switch]$LocalAcceptance,
    [switch]$SkipObfuscar,
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

$vcPath = Join-Path $Root 'Wushuang.Launcher/Redist/VC_redist.x64.exe'
$vcSha = [Security.Cryptography.SHA256]::Create()
try { $vcHash = [BitConverter]::ToString($vcSha.ComputeHash([IO.File]::ReadAllBytes($vcPath))).Replace('-','') }
finally { $vcSha.Dispose() }
if ($vcHash -ne '7ACA0477C32519E54D888102ECF02495C8C05F83D61858A73BF75958DDC29835') { throw 'Unexpected VC++ x64 installer hash' }
Write-Host 'Verified embedded Microsoft VC++ x64 14.52 installer'
$Dist = Join-Path $Root "dist"
$Temp = Join-Path $Root "publish-temp"
$Obf = Join-Path $Root "publish-obf"
$Tools = Join-Path $Root "tools"
$Proj = Join-Path $Root "Wushuang.Launcher\Wushuang.Launcher.csproj"
$RidOut = Join-Path $Root "Wushuang.Launcher\bin\$Configuration\net8.0-windows\win-x64"
$AsmDll = "JinlinLauncher.dll"

# Final exe name follows LauncherBuild.props <LauncherName> (UTF-8), not a hardcoded title
$propsPath = Join-Path $Root "LauncherBuild.props"
$propsText = [IO.File]::ReadAllText($propsPath, [Text.Encoding]::UTF8)
if ($propsText -notmatch '<LauncherName>\s*([^<]+?)\s*</LauncherName>') {
    throw "LauncherName missing in LauncherBuild.props"
}
$LauncherName = $Matches[1].Trim()
if ([string]::IsNullOrWhiteSpace($LauncherName)) { throw "LauncherName is empty" }
$invalid = [IO.Path]::GetInvalidFileNameChars()
if ($LauncherName.IndexOfAny($invalid) -ge 0) {
    throw "LauncherName contains invalid filename characters: $LauncherName"
}
$FinalExeName = "$LauncherName.exe"
Write-Host "==> LauncherName from props: $LauncherName"

[xml]$conf=$propsText
$cfg=$conf.Project.PropertyGroup
$LauncherName=([string]$cfg.LauncherName).Trim()
if(!$LauncherName -or $LauncherName.IndexOfAny($invalid) -ge 0 -or $LauncherName.EndsWith('.')){throw "Invalid name"}
$FinalExeName="$LauncherName.exe"
if ($LocalAcceptance) {
    $Dist = Join-Path $Root 'dist-local'
    $FinalExeName = 'JinlinLauncher-Local.exe'
    $cfg.LauncherListUrl = 'http://127.0.0.1:8080/http/list.txt'
    $cfg.LauncherAccountServer = '127.0.0.1:8011'
}
$uri=$null
if(![Uri]::TryCreate($cfg.LauncherListUrl,[UriKind]::Absolute,[ref]$uri) -or $uri.Scheme -notin @('http','https')){throw 'Invalid LauncherListUrl'}
$endpoint=([string]$cfg.LauncherAccountServer).Trim()
if($endpoint -notmatch '^([^\s:/]+):(\d{1,5})$' -or [int]$Matches[2] -lt 1 -or [int]$Matches[2] -gt 65535){throw 'Invalid account host:port'}
Write-Host "List $uri  Account fallback $endpoint"
$manifest=Get-Content -LiteralPath 'SwvenAdapter/bootstrap.manifest.json' -Encoding UTF8 -Raw | ConvertFrom-Json
function Measure-LauncherHash($inputFile){
 $algorithm=[Security.Cryptography.SHA256]::Create()
 $isFile=$inputFile -is [string]
 if($isFile){$stream=[IO.File]::OpenRead($inputFile)}else{$stream=$inputFile}
 try{return [BitConverter]::ToString($algorithm.ComputeHash($stream)).Replace('-','')}
 finally{if($isFile){$stream.Dispose()};$algorithm.Dispose()}
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=[IO.Compression.ZipFile]::OpenRead((Join-Path $Root 'SwvenAdapter/bootstrap.zip'))
try {
 if($manifest.Files.Count -lt 1 -or $manifest.Files.Count -ne $zip.Entries.Count){throw 'Invalid bootstrap count'}
 foreach($item in $manifest.Files){
  $entry=$zip.GetEntry($item.Path)
  if(!$entry -or $entry.Length -ne $item.Length){throw "Missing $($item.Path)"}
  $stream=$entry.Open()
  try {$hash=(Measure-LauncherHash $stream)}finally{$stream.Dispose()}
  if($hash -ne $item.Sha256){throw "Hash mismatch $($item.Path)"}
 }
}finally{$zip.Dispose()}
Write-Host "Verified $($manifest.Files.Count) embedded components"
$bundle=Join-Path $Root 'publish-single'
New-Item -ItemType Directory -Force -Path $Dist,$Temp,$Obf,$bundle | Out-Null
$common=@('-c',$Configuration,'-r','win-x64','--self-contained','true','-p:NuGetAudit=false','-p:IncludeNativeLibrariesForSelfExtract=true','-p:PublishSingleFile=true','-p:EnableCompressionInSingleFile=true','-p:DebugType=None')
# Both targets use the same UI, bootstrap and protection pipeline.
$common += @("-p:LauncherListUrl=$uri", "-p:LauncherAccountServer=$endpoint")
dotnet build $Proj @common
if($LASTEXITCODE){throw 'Build failed'}
foreach($dll in @($AsmDll,'Wushuang.Launcher.Core.dll')){
 if(!(Test-Path (Join-Path $RidOut $dll))){throw "Missing $dll"}
}
$flag='false'
if (-not $SkipObfuscar) {
    $tool = Join-Path $Tools "obfuscar.console.exe"
    if (!(Test-Path $tool)) { throw 'Missing tools/obfuscar.console.exe' }
    $inPath = [Security.SecurityElement]::Escape($RidOut.Replace('\','/'))
    $outPath = [Security.SecurityElement]::Escape($Obf.Replace('\','/'))
    $cfg = @"
<?xml version="1.0" encoding="utf-8"?>
<Obfuscator>
  <Var name="InPath" value="$inPath" />
  <Var name="OutPath" value="$outPath" />
  <Var name="KeepPublicApi" value="true" />
  <Var name="HidePrivateApi" value="true" />
  <Var name="RenameProperties" value="false" />
  <Var name="RenameEvents" value="true" />
  <Var name="RenameFields" value="true" />
  <Var name="UseUnicodeNames" value="true" />
  <Var name="HideStrings" value="true" />
  <Var name="OptimizeMethods" value="false" />
  <Module file="`$(InPath)/JinlinLauncher.dll">
    <SkipType name="Wushuang.Launcher.Program" />
  </Module>
  <Module file="`$(InPath)/Wushuang.Launcher.Core.dll" />
</Obfuscator>
"@
    $cfgPath = Join-Path $Root "obfuscar.generated.xml"
    $utf8NoBom = New-Object System.Text.UTF8Encoding $false
    [IO.File]::WriteAllText($cfgPath, $cfg, $utf8NoBom)
    & $tool $cfgPath
    if ($LASTEXITCODE -ne 0) { throw "obfuscar failed" }

    foreach($file in @($AsmDll,'Wushuang.Launcher.Core.dll')){
        if((Measure-LauncherHash (Join-Path $Obf $file)) -eq (Measure-LauncherHash (Join-Path $RidOut $file))){throw "No obfuscation $file"}
    }
    $flag='true'
}
dotnet publish $Proj @common --no-build "-p:UseProtectedBundle=$flag" -o $bundle
if($LASTEXITCODE){throw 'Bundle failed'}
$built=Join-Path $bundle 'JinlinLauncher.exe'
$final=Join-Path $Dist $FinalExeName
Copy-Item -LiteralPath $built -Destination $final -Force
$hash=(Measure-LauncherHash $final)
if($hash -ne (Measure-LauncherHash $built)){throw 'Copy failed'}
Write-Host "OK $final" -ForegroundColor Green
Write-Host "SHA256 $hash"
