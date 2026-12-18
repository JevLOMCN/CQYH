#Requires -Version 7.2
[CmdletBinding()]
param([string]$Settings="$PSScriptRoot/云地址设置.json",[string]$Output="$PSScriptRoot/../同步到网站/cloud.json",[switch]$DeployLocal)
$ErrorActionPreference='Stop'
$obj=Get-Content -LiteralPath $Settings -Raw -Encoding UTF8|ConvertFrom-Json -AsHashtable
function ConvertTo-CloudSite($entry){
 $link=([string]$entry.cloudUrl).Trim()
 $code=([string]$entry.password).Trim()
 $folder=([string]$entry.rootDirectory).Trim().Replace('\','/').Trim('/')
 if($link -cnotmatch '^https://(?:www\.)?ilanzou\.com/s/[a-zA-Z0-9_-]{1,64}/?(?:\?[^#\s]*)?$'){throw '请填写完整的蓝奏优享文件夹分享链接，例如 https://www.ilanzou.com/s/分享ID'}
 $uri=[uri]$link
 $q=[System.Web.HttpUtility]::ParseQueryString($uri.Query)
 $inUrl=if($q['code']){$q['code']}else{$q['pwd']}
 if($inUrl -and $code -and $code -cne $inUrl){throw '链接中的提取码与单独填写的提取码不一致'}
 if(!$code){$code=[string]$inUrl}
 if($code.Length -gt 128 -or $code -match '\p{Cc}' -or $folder.Length -gt 240){throw '提取码或目录无效'}
 if($folder){foreach($s in $folder.Split('/')){if(!$s -or $s -in '.','..' -or $s.Trim() -ne $s -or $s.IndexOfAny([IO.Path]::GetInvalidFileNameChars()) -ge 0){throw '分享内目录无效'}}}
 return [ordered]@{cloudUrl=$uri.GetLeftPart([UriPartial]::Path).TrimEnd('/');password=$code;rootDirectory=$folder}
}
$main=ConvertTo-CloudSite $obj
$main.schema=1
$main.revision=[DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
if($obj.backup.cloudUrl){$main.backup=ConvertTo-CloudSite $obj.backup}
$body=ConvertTo-Json -InputObject $main -Compress -Depth 5
$key=& "$PSScriptRoot/发行工具/Key.ps1"
try{
 $sig=$key.SignData([Text.Encoding]::UTF8.GetBytes("CQYH-SITES-1`n"+$body),[Security.Cryptography.HashAlgorithmName]::SHA256)
 $raw='{"signed":'+$body+',"signature":"'+[Convert]::ToBase64String($sig)+'"}'
}finally{$key.Dispose()}
$target=[IO.Path]::GetFullPath($Output)
$paths=@($target)
if($DeployLocal){
 if(!(Test-Path -LiteralPath 'D:\WSCY\http\list.txt')){throw '未能定位本机 list.txt'}
 $paths+='D:\WSCY\http\cloud.json'
}
foreach($p in $paths){
 if([IO.Path]::GetFileName($p) -ne 'cloud.json'){throw '目标文件必须为 cloud.json'}
 if(Test-Path -LiteralPath $p){
  $backup="$PSScriptRoot/地址备份"
  [void][IO.Directory]::CreateDirectory($backup)
  [IO.File]::Copy($p,"$backup/$($main.revision)-$([Guid]::NewGuid().ToString('N')).json")
 }
 [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($p))
 $tmp=$p+'.'+[Guid]::NewGuid().ToString('N')
 [IO.File]::WriteAllText($tmp,$raw)
 [IO.File]::Move($tmp,$p,$true)
 Write-Host "已生成 $p"
}
Write-Host '仅同步 cloud.json 至网站 list.txt 同级。配置对玩家可见，不要填网盘账号密码。'
