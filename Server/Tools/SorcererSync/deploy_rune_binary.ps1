param([Parameter(Mandatory=$true)][string]$CandidateDirectory)
$ErrorActionPreference='Stop'
$repo='D:\1.05\1.05CQYH\CQYH';$runtime='D:\1.05\server-runtime-ws'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
$stage=(Resolve-Path -LiteralPath $CandidateDirectory).Path
if((git -C $repo branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$src=Join-Path $stage 'gameserver64_d.exe';$target=Join-Path $runtime 'bin\gameserver\gameserver64_d.exe'
$before=(Get-FileHash -LiteralPath $target).Hash;$after=(Get-FileHash -LiteralPath $src).Hash
$backup=Join-Path $stage ('backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'));New-Item -ItemType Directory -Path $backup|Out-Null
$saved=Join-Path $backup 'gameserver64_d.exe';Copy-Item -LiteralPath $target -Destination $saved
$configHashes=@{};foreach($n in @('item.txt','item_armor.txt','rune.txt','aura.txt','spell.txt','spell_var.txt','modifier_tree.mdf')){$configHashes[$n]=(Get-FileHash -LiteralPath (Join-Path $runtime ('bin\commonconfig\setting\'+$n))).Hash}
$manifest=[ordered]@{branch='codex/ws-sync-105';head=(git -C $repo rev-parse HEAD);source=$src;target=$target;before=$before;after=$after;backup=$saved;config_hashes=$configHashes;ready=$false;rolled_back=$false}
$report=Join-Path $stage 'deployment.json';$manifest|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $report -Encoding utf8
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal save/stop incomplete; no binary replaced'}
try{
 if((Get-FileHash -LiteralPath $target).Hash -ne $before){throw 'Runtime binary changed during stop'}
 if((Get-FileHash -LiteralPath $src).Hash -ne $after){throw 'Candidate changed'}
 Copy-Item -LiteralPath $src -Destination $target -Force
 & $python "$runtime\ws_runtime.py" start --runtime $runtime
 if($LASTEXITCODE -ne 0){throw 'Candidate readiness failed'}
 $manifest.ready=$true
}catch{
 & $python "$runtime\ws_runtime.py" stop --runtime $runtime
 if($LASTEXITCODE -eq 0){Copy-Item -LiteralPath $saved -Destination $target -Force;& $python "$runtime\ws_runtime.py" start --runtime $runtime;$manifest.rolled_back=$true}
 $manifest|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $report -Encoding utf8
 throw
}
$manifest|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $report -Encoding utf8
