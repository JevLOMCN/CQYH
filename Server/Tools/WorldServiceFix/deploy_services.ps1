param([string]$BinaryDirectory='world-service-binaries-20261129')
$ErrorActionPreference='Stop'
$repo='D:\1.05\1.05CQYH\CQYH';$runtime='D:\1.05\server-runtime-ws'
$audit='D:\1.05\compat-audit-20261127'
$stage=Join-Path $audit 'world-services-candidate-20261129'
$binary=Join-Path $audit $BinaryDirectory
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
if((git -C $repo branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$entries=@()
foreach($file in Get-ChildItem -LiteralPath $stage -Recurse -File){
 $relative=$file.FullName.Substring($stage.Length+1)
 if($relative -eq 'spawn-manifest.json'){continue}
 $entries+= [pscustomobject]@{source=$file.FullName;target=(Join-Path "$runtime\bin\commonconfig" $relative);hash=(Get-FileHash -LiteralPath $file.FullName).Hash;backup=('config\'+$relative)}
}
foreach($name in @('gameserver','gateserver')){
 $file=Join-Path $binary ($name+'64_d.exe')
 $entries+=[pscustomobject]@{source=$file;target=(Join-Path $repo ('Server\NewServer\bin\'+$name+'\'+$name+'64_d.exe'));hash=(Get-FileHash -LiteralPath $file).Hash;backup=($name+'64_d.exe')}
}
$backup=Join-Path $audit ('world-services-backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
foreach($entry in $entries){
 $dest=Join-Path $backup $entry.backup;New-Item -ItemType Directory -Path (Split-Path $dest) -Force|Out-Null
 Copy-Item -LiteralPath $entry.target -Destination $dest
}
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal Guard stop failed'}
try{
 foreach($entry in $entries){
  if((Get-FileHash -LiteralPath $entry.source).Hash -ne $entry.hash){throw 'Candidate changed'}
  Copy-Item -LiteralPath $entry.source -Destination $entry.target -Force
  if((Get-FileHash -LiteralPath $entry.target).Hash -ne $entry.hash){throw 'Deploy hash mismatch'}
 }
}catch{
 foreach($entry in $entries){Copy-Item -LiteralPath (Join-Path $backup $entry.backup) -Destination $entry.target -Force}
 & $python "$runtime\ws_runtime.py" start --runtime $runtime
 throw
}
& $python "$runtime\ws_runtime.py" start --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Service readiness failed'}
[pscustomobject]@{branch='codex/ws-sync-105';backup=$backup;entries=$entries;ready=$true}|ConvertTo-Json -Depth 5|Set-Content "$audit\world-services-deployment-20261129.json" -Encoding utf8
