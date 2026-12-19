[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Runtime,[string]$ConsoleDir,[switch]$Apply,[string]$Restore)
$ErrorActionPreference='Stop'
$root=(Get-Item -LiteralPath $Runtime).FullName
$parent=Split-Path $root -Parent
if(!$ConsoleDir){$ConsoleDir=Join-Path $parent '开区管理控制台'}
$consoleRoot=(Get-Item -LiteralPath $ConsoleDir).FullName
function Get-ReleaseHash($File){(Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash}
$manifest=Join-Path $PSScriptRoot 'SHA256.json'
if((Get-ReleaseHash $manifest) -ne 'C90FABED8187D82684AD5D580C6580B19D4DBA1F902A8E60061A344C0704F908'){throw '清单已改变'}
$rows=Get-Content -LiteralPath $manifest -Encoding UTF8 -Raw | ConvertFrom-Json
$todo=@()
if($Restore){
 $record=Get-Content -LiteralPath (Join-Path $Restore 'backup.json') -Encoding UTF8 -Raw|ConvertFrom-Json
 if($record.runtime -ne $root -or $record.console -ne $consoleRoot){throw '备份路径与目标不一致'}
}
foreach($r in $rows){
 $k=$r.path
 $dst=if($k.StartsWith('runtime/')){Join-Path $root $k.Substring(8)}else{Join-Path $consoleRoot $k.Substring(8)}
 $current=Get-ReleaseHash $dst
 if($r.required){if($current -ne $r.required){throw "基线不符，请核实 V10.1 和自定义修改 $dst"};continue}
 $src=Join-Path $PSScriptRoot $k
 $desired=$r.after
 if($Restore){
  $saved=@($record.files|Where-Object {$_.path -eq $k})
  if(!$saved.Count){continue}
  $src=Join-Path $Restore $k
  $desired=$saved[0].hash
  if($desired -notin (@($r.before)+$r.after)){throw "未知备份 $k"}
 }
 if((Get-ReleaseHash $src) -ne $desired){throw "来源校验失败 $src"}
 if($current -eq $desired){continue}
 if(($Restore -and $current -ne $r.after) -or (!$Restore -and $current -notin $r.before)){throw "未知版本，未覆盖 $dst"}
 $todo+=[pscustomobject]@{path=$k;hash=$current;src=$src;dst=$dst;desired=$desired}
}
$todo|ForEach-Object {Write-Host $_.dst}
Write-Host "预检通过，待替换 $($todo.Count) 个文件"
if(!$Apply -or !$todo.Count){return}
foreach($process in Get-Process){
 if($process.ProcessName -notmatch 'server64$|^开区管理控制台$'){continue}
 $file=$process.Path
 if(!$file -or $file.StartsWith(($root+'\'),[StringComparison]::OrdinalIgnoreCase) -or $file.StartsWith(($consoleRoot+'\'),[StringComparison]::OrdinalIgnoreCase)){throw "请先正常停服并退出控制台，或检查进程权限 $($process.Id)"}
}
$backup=Join-Path $parent ('WS-backup-'+(Get-Date -Format yyyyMMdd-HHmmss-fff))
New-Item -ItemType Directory -Path $backup|Out-Null
Write-Host "备份目录 $backup"
foreach($item in $todo){
 $copy=Join-Path $backup $item.path
 New-Item -ItemType Directory -Force -Path (Split-Path $copy -Parent)|Out-Null
 Copy-Item -LiteralPath $item.dst -Destination $copy
 if((Get-ReleaseHash $copy) -ne $item.hash){throw '原文件已变动'}
}
@{runtime=$root;console=$consoleRoot;files=@($todo|Select-Object path,hash)}|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $backup 'backup.json') -Encoding UTF8
$started=@()
try{
 foreach($item in $todo){
  if((Get-ReleaseHash $item.dst) -ne $item.hash){throw '目标已变动'}
  $started+=$item
  Copy-Item -LiteralPath $item.src -Destination $item.dst -Force
  if((Get-ReleaseHash $item.dst) -ne $item.desired){throw "写入校验失败 $($item.path)"}
 }
}catch{
 foreach($item in $started){
  try{Copy-Item -LiteralPath (Join-Path $backup $item.path) -Destination $item.dst -Force
  if((Get-ReleaseHash $item.dst) -ne $item.hash){throw '恢复校验失败'}}catch{Write-Warning "请手工恢复 $($item.path)"}
 }
 throw
}
Write-Host '替换和校验完成'
