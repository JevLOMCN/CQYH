#Requires -Version 7.2
[CmdletBinding()]
param(
 [string]$InputDir=(Join-Path $PSScriptRoot '补丁输入'),
 [string]$Previous=(Join-Path $PSScriptRoot '已发布.json'),
 [string]$Launcher,
 [string]$Output=(Join-Path $PSScriptRoot '待上传'),
 [switch]$Initial
)
$ErrorActionPreference='Stop'
$share='https://www.ilanzou.com/s/Vary52Pcr'
$key=& "$PSScriptRoot/发行工具/Key.ps1"
function Get-BodyBytes([string]$body) {return ,([Text.Encoding]::UTF8.GetBytes("CQYH-CLOUD-1`n"+$body))}
try {
 $records=@{}
 $rev=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
 $app=$null
 if(!$Initial){
  $json=[Text.Json.JsonDocument]::Parse([IO.File]::ReadAllText((Resolve-Path -LiteralPath $Previous).Path),[Text.Json.JsonDocumentOptions]::new())
  $content=$json.RootElement.GetProperty('signed').GetRawText()
  if(!$key.VerifyData((Get-BodyBytes $content),$json.RootElement.GetProperty('signature').GetBytesFromBase64(),[Security.Cryptography.HashAlgorithmName]::SHA256)){throw '旧清单验签失败'}
  $old=$content|ConvertFrom-Json -AsHashtable
  if($old.schema -ne 1 -or $old.share -cne $share -or $old.revision -ge $rev){throw '旧清单不匹配或时钟回退'}
  foreach($file in $old.files){$records[$file.path]=$file}
  $app=$old.launcher
 }elseif(!$Launcher){throw '首发需要指定登录器'}
 $root=(Resolve-Path -LiteralPath $InputDir).Path.TrimEnd('\')
 $out=[IO.Path]::GetFullPath($Output)
 if($out.StartsWith($root+'\',[StringComparison]::OrdinalIgnoreCase) -or $out -eq $root -or (Test-Path -LiteralPath $out)){throw '请先处理待上传目录，或指定新的输出路径'}
 $copy=@{}
 foreach($f in Get-ChildItem -LiteralPath $root -Recurse -Force){
  if($f.Attributes -band [IO.FileAttributes]::ReparsePoint){throw "请移除目录链接 $($f.FullName)"}
  if($f.PSIsContainer){continue}
  $path=[IO.Path]::GetRelativePath($root,$f.FullName).Replace('\','/')
  if($path -cnotmatch '^(Binaries/|Engine/|MMOGame/|CQYHData/bootstrap\.zip$|CliV\.ini$|LocalVersion\.xml$|zlibwapi\.dll$|zlibwapid\.dll$|ZlibWrap\.dll$)' -or $path -match '(\.log|\.dmp|\.bak|\.tmp|\.key|\.pfx|\.pem)$|^(MMOGame/(Logs|Saved|LocalSkillPreview)/|MMOGame/Config/IP.ini$)' -or $path.Length -gt 183 -or $path.Split('/').Count -gt 36){throw "不允许自动发布 $path"}
  if($f.Length -eq 0){throw "空文件无法可靠同步，请移出输入目录 $path"}
  $sha=(Get-FileHash -LiteralPath $f.FullName).Hash
  if($records[$path] -and $records[$path].sha256 -ceq $sha){continue}
  if($path -eq 'CQYHData/bootstrap.zip' -and !$Initial -and !$Launcher){throw '变更组件包须配套新版登录器'}
  $source="cqyh/$rev/$path"
  $records[$path]=[ordered]@{path=$path;source=$source;size=$f.Length;sha256=$sha}
  $copy[$source]=@($f.FullName,$sha)
 }
 foreach($req in 'Binaries/Win64/MMOGame-Win64-Shipping.exe','Binaries/Win64/libcrypto-1_1-x64.dll','MMOGame/Config/00000.pak','CQYHData/bootstrap.zip'){
  if(!$records.ContainsKey($req)){throw "缺少 $req"}
 }
 if($Launcher){
  $f=Get-Item -LiteralPath $Launcher
  $v=$f.VersionInfo
  $ver="$($v.FileMajorPart).$($v.FileMinorPart).$($v.FileBuildPart)"
  if([version]$ver -lt [version]'9.8.0' -or ($app -and [version]$ver -le [version]$app.version) -or $f.Length -gt 512MB){throw '需要更高版本的蓝奏登录器'}
  $sha=(Get-FileHash -LiteralPath $f.FullName).Hash
  $app=[ordered]@{version=$ver;source="cqyh/$rev/Launcher.exe";size=$f.Length;sha256=$sha}
  $copy[$app.source]=@($f.FullName,$sha)
 }
 if(!$copy.Count){Write-Host '没有文件变化，无需上传。';return}
 $data=[ordered]@{schema=1;share=$share;revision=$rev;launcher=$app;files=@($records.Values|Sort-Object path)}
 $body=ConvertTo-Json -InputObject $data -Depth 8 -Compress
 $signature=[Convert]::ToBase64String($key.SignData((Get-BodyBytes $body),[Security.Cryptography.HashAlgorithmName]::SHA256))
 $text='{"signed":'+$body+',"signature":"'+$signature+'"}'
 if([Text.Encoding]::UTF8.GetByteCount($text) -gt 16MB){throw '清单过大'}
 [void][IO.Directory]::CreateDirectory($out)
 foreach($source in $copy.Keys){
  $to=Join-Path $out $source
  [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
  [IO.File]::Copy($copy[$source][0],$to)
  if((Get-FileHash -LiteralPath $to).Hash -cne $copy[$source][1]){throw "复制校验失败 $source"}
 }
 [IO.File]::WriteAllText((Join-Path $out 'cqyh-update.json'),$text)
 Write-Host "清单 $rev 共 $($records.Count) 个客户端文件。先上传 $($copy.Count) 个变更文件，再替换根目录 cqyh-update.json。"
} finally {$key.Dispose()}
