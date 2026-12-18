param([Parameter(Mandatory=$true)][string]$CandidateDirectory)
$ErrorActionPreference='Stop'
$repo='D:\1.05\1.05CQYH\CQYH';$runtime='D:\1.05\server-runtime-ws';$audit='D:\1.05\compat-audit-20261127'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
if((git -C $repo branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$stage=Join-Path $audit $CandidateDirectory
$backup=Join-Path $audit ('class-skills-binary-backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $backup | Out-Null
$entries=@()
foreach($name in @('gameserver','gateserver')){
 $file=$name+'64_d.exe';$src=Join-Path $stage $file;$target=Join-Path $repo ('Server\NewServer\bin\'+$name+'\'+$file)
 $entries+=[pscustomobject]@{name=$name;source=$src;target=$target;hash=(Get-FileHash -LiteralPath $src).Hash;backup=(Join-Path $backup $file)}
 Copy-Item -LiteralPath $target -Destination (Join-Path $backup $file)
}
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal stop unfinished; no binary replaced'}
try{
 foreach($entry in $entries){
  if((Get-FileHash -LiteralPath $entry.source).Hash -ne $entry.hash){throw 'Candidate changed'}
  Copy-Item -LiteralPath $entry.source -Destination $entry.target -Force
 }
}catch{
 foreach($entry in $entries){Copy-Item -LiteralPath $entry.backup -Destination $entry.target -Force}
 & $python "$runtime\ws_runtime.py" start --runtime $runtime
 throw
}
& $python "$runtime\ws_runtime.py" start --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Readiness failed'}
[pscustomobject]@{stage=$stage;backup=$backup;entries=$entries;ready=$true;branch='codex/ws-sync-105'}|ConvertTo-Json -Depth 4|Set-Content (Join-Path $audit ($CandidateDirectory+'-deployment.json')) -Encoding utf8
