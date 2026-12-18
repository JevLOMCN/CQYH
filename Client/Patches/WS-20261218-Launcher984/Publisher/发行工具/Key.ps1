param([switch]$Initialize,[string]$BackupPath)
$ErrorActionPreference='Stop'
$folder=Join-Path $env:LOCALAPPDATA 'CQYHLauncherPublisher'
$file=Join-Path $folder 'Signing-v1.dpapi'
$pub=Join-Path $PSScriptRoot '../../login-dotnet8/Wushuang.Launcher/src/PublisherKey.cs'
$key=[Security.Cryptography.ECDsa]::Create([Security.Cryptography.ECCurve+NamedCurves]::nistP256)
$scope=[Security.Cryptography.DataProtectionScope]::CurrentUser
if(Test-Path -LiteralPath $file){
 $bytes=[Security.Cryptography.ProtectedData]::Unprotect([IO.File]::ReadAllBytes($file),$null,$scope)
 try{$n=0;$key.ImportPkcs8PrivateKey($bytes,[ref]$n)}finally{[Array]::Clear($bytes)}
}elseif($Initialize -and !(Test-Path -LiteralPath $pub)){
 [void][IO.Directory]::CreateDirectory($folder)
 $bytes=$key.ExportPkcs8PrivateKey()
 try{
  $enc=[Security.Cryptography.ProtectedData]::Protect($bytes,$null,$scope)
  $f=[IO.File]::Open($file,'CreateNew','Write','None')
  try{$f.Write($enc)}finally{$f.Dispose()}
 }finally{[Array]::Clear($bytes)}
}else{throw 'Missing publisher key. Restore the original key before signing.'}
$text=[Convert]::ToBase64String($key.ExportSubjectPublicKeyInfo())
$src='namespace Wushuang.Launcher; internal static class PublisherKey {internal const string Public="'+$text+'";}'
if($Initialize -and !(Test-Path -LiteralPath $pub)){[IO.File]::WriteAllText($pub,$src)}
if([IO.File]::ReadAllText($pub).Trim() -cne $src){throw 'Wrong signing key'}
if($BackupPath){
 $password=Read-Host '请输入离线备份密码，至少16个字符' -MaskInput
 if($password.Length -lt 16){throw 'Password too short'}
 if(!("PublisherBackup" -as [type])){Add-Type -Path "$PSScriptRoot/BackupCodec.cs"}
 $data=[PublisherBackup]::Protect($key,$password)
 $f=[IO.File]::Open($BackupPath,'CreateNew','Write','None')
 try{$f.Write($data)}finally{$f.Dispose();$key.Dispose();$password=$null}
}else{return $key}

