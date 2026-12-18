#Requires -Version 7.2
$ErrorActionPreference='Stop'
$pending=Join-Path $PSScriptRoot '待上传'
$current=Join-Path $PSScriptRoot '已发布.json'
$next=if(Test-Path -LiteralPath $pending){Join-Path $pending 'cqyh-update.json'}else{$current}
if(!(Test-Path -LiteralPath $next)){throw '待上传目录不完整，请先核对上次生成日志。'}
& "$PSScriptRoot/发行工具/检查/Check.exe" $next "$PSScriptRoot/../同步到网站/cloud.json"
if($LASTEXITCODE -ne 0){throw '检查未通过，未改变本地发布记录。'}
if($next -ne $current){
 $rev=(Get-Content -LiteralPath $next -Raw|ConvertFrom-Json).signed.revision
 if("$rev" -notmatch '^\d{13}$'){throw '批次编号不正确'}
 $to=Join-Path $PSScriptRoot "历史批次/$rev"
 if(Test-Path -LiteralPath $to){throw '已有同名归档'}
 if((Get-Item -LiteralPath $pending).Attributes -band [IO.FileAttributes]::ReparsePoint){throw '不接受链接目录'}
 [void][IO.Directory]::CreateDirectory((Split-Path $to))
 [IO.File]::Copy($next,$current+'.next',$true)
 [IO.File]::Replace($current+'.next',$current,$current+".$rev.bak")
 [IO.Directory]::Move($pending,$to)
 Write-Host "已更新本地发布记录并归档到 $to"
}

