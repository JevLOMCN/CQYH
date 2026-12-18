param([Parameter(Mandatory)][string]$InputRoot,[Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$inputDir=(Resolve-Path -LiteralPath $InputRoot).Path
$out=[IO.Path]::GetFullPath($Destination)
if((Test-Path -LiteralPath $out) -or $out.StartsWith($PSScriptRoot+'\',[StringComparison]::OrdinalIgnoreCase)){throw '请选择源码目录外尚不存在的工作目录'}
$inputs=Get-Content "$PSScriptRoot/inputs.json" -Raw -Encoding utf8|ConvertFrom-Json -AsHashtable
foreach($pair in $inputs.GetEnumerator()){
    if($pair.Key -match '(^/|\\|:|\.\.)'){throw '非法相对路径'}
    $src=Join-Path $inputDir $pair.Key
    if((Get-FileHash -LiteralPath $src).Hash -ne $pair.Value){throw "输入校验失败 $($pair.Key)"}
}
[void][IO.Directory]::CreateDirectory($out)
foreach($dir in 'login-dotnet8','Publisher'){Copy-Item -LiteralPath "$PSScriptRoot/$dir" -Destination $out -Recurse}
foreach($pair in $inputs.GetEnumerator()){
    $target=Join-Path "$out/login-dotnet8" $pair.Key
    [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target))
    [IO.File]::Copy((Join-Path $inputDir $pair.Key),$target)
    if((Get-FileHash -LiteralPath $target).Hash -ne $pair.Value){throw "复制校验失败 $($pair.Key)"}
}
Write-Host "已核对 $($inputs.Count) 个本地依赖，工作目录 $out"
