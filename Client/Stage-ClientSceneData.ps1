param(
    [Parameter(Mandatory = $true)][string]$ClientRoot,
    [string]$ServerSceneRoot = (Join-Path $PSScriptRoot '../Server/NewServer/bin/commonconfig/scene')
)
$ErrorActionPreference = 'Stop'
$client = (Resolve-Path -LiteralPath $ClientRoot).Path
$source = (Resolve-Path -LiteralPath $ServerSceneRoot).Path
if (!(Test-Path -LiteralPath (Join-Path $client 'Binaries/Win64/MMOGame.exe')) -or
    !(Test-Path -LiteralPath (Join-Path $client 'MMOGame/Config/DefaultEditor.ini'))) {
    throw 'Expected a staged Win64 source client with DefaultEditor.ini.'
}
$destination = Join-Path $client 'MMOGame/CookedPC/scene'
New-Item -ItemType Directory -Path $destination -Force | Out-Null
$count = 0
foreach ($folder in Get-ChildItem -LiteralPath $source -Directory) {
    foreach ($extension in '.phx', '.nav', '.scn') {
        $inputFile = Join-Path $folder.FullName ($folder.Name + $extension)
        if (!(Test-Path -LiteralPath $inputFile -PathType Leaf)) { continue }
        $outputFolder = Join-Path $destination $folder.Name
        New-Item -ItemType Directory -Path $outputFolder -Force | Out-Null
        $outputFile = Join-Path $outputFolder ($folder.Name + $extension)
        Copy-Item -LiteralPath $inputFile -Destination $outputFile -Force
        if ((Get-FileHash -LiteralPath $inputFile -Algorithm SHA256).Hash -ne
            (Get-FileHash -LiteralPath $outputFile -Algorithm SHA256).Hash) {
            throw "Scene data verification failed: $outputFile"
        }
        $count++
    }
}
$setting = 'ServerSceneDataExport=..\..\MMOGame\CookedPC\scene\'
foreach ($name in 'DefaultEditor.ini', 'MMOEditor.ini') {
    $path = Join-Path $client "MMOGame/Config/$name"
    if (!(Test-Path -LiteralPath $path)) { continue }
    $bytes = [IO.File]::ReadAllBytes($path)
    $unicode = $bytes.Length -ge 2 -and $bytes[0] -eq 255 -and $bytes[1] -eq 254
    $encoding = if ($unicode) { [Text.Encoding]::Unicode } else { [Text.Encoding]::GetEncoding(936) }
    $text = [IO.File]::ReadAllText($path, $encoding)
    if (![regex]::IsMatch($text, '(?m)^ServerSceneDataExport=')) { throw "Missing scene setting: $path" }
    $text = [regex]::Replace($text, '(?m)^ServerSceneDataExport=[^\r\n]*', [Text.RegularExpressions.MatchEvaluator]{ param($match) $setting })
    (Get-Item -LiteralPath $path).IsReadOnly = $false
    [IO.File]::WriteAllText($path, $text, $encoding)
}
Write-Host "Staged and verified $count scene files; client scene data is self-contained."
