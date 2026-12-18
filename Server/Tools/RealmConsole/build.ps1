param([switch]$SelfContained)
$ErrorActionPreference = 'Stop'
# 发布 开区管理控制台.exe 到本目录的「发布」文件夹。
#   默认：依赖框架，目标机器需要装 .NET 8 桌面运行时（Microsoft.WindowsDesktop.App 8.x）。
#   -SelfContained：自带运行时的单文件 exe，服务器上不用另装 .NET。
$here = $PSScriptRoot
$project = Join-Path $here 'src\CqyhConsole\CqyhConsole.csproj'
$out = Join-Path $here '发布'

dotnet test (Join-Path $here 'CqyhConsole.sln') -c Release
if ($LASTEXITCODE -ne 0) { throw "单元测试没通过，没有发布" }

$keep = Join-Path $out 'console.json'
$saved = if (Test-Path -LiteralPath $keep) { Get-Content -LiteralPath $keep -Raw } else { $null }
if (Test-Path -LiteralPath $out) {
    Get-ChildItem -LiteralPath $out -Exclude 'logs' | Where-Object {
        $_.Name -notlike '*.ps1' -and $_.Name -ne 'BundledAccountServer' -and $_.Name -ne 'Templates'
    } | Remove-Item -Recurse -Force
}

$publishArgs = @($project, '-c', 'Release', '-r', 'win-x64', '-o', $out)
if ($SelfContained) { $publishArgs += @('--self-contained', 'true', '-p:PublishSingleFile=true', '-p:IncludeNativeLibrariesForSelfExtract=true') }
else { $publishArgs += @('--self-contained', 'false') }
dotnet publish @publishArgs
if ($LASTEXITCODE -ne 0) { throw "发布失败（dotnet 退出码 $LASTEXITCODE）" }

# 保留已经按这台机器改过的 console.json，不被默认值覆盖。
if ($saved) { Set-Content -LiteralPath $keep -Value $saved -NoNewline -Encoding utf8 }
Get-ChildItem -LiteralPath $out -Filter *.pdb | Remove-Item -Force
Write-Output "发布完成：$(Join-Path $out '开区管理控制台.exe')"
