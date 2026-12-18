param([Parameter(Mandatory=$true)][string]$CandidateDirectory)
$ErrorActionPreference='Stop'
$runtime='D:\1.05\server-runtime-ws';$repo='D:\1.05\1.05CQYH\CQYH'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
$stage=(Resolve-Path -LiteralPath $CandidateDirectory).Path
if((git -C $repo branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$data=Get-Content -LiteralPath (Join-Path $stage 'manifest.json') -Raw -Encoding utf8 | ConvertFrom-Json
$index=Get-Content -LiteralPath (Join-Path $stage 'equipment-index.json') -Raw -Encoding utf8 | ConvertFrom-Json
$backup=Join-Path $stage ('backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'));New-Item -ItemType Directory -Path $backup|Out-Null
$entries=@();$targets=@(
 @{name='item_armor.txt';target=$data.baseline;expected=$data.baseline_sha256;after=$data.candidate_sha256},
 @{name='equipment-template-ids.txt';target=$index.target;expected=$index.before;after=$index.after},
 @{name='gameserver64_d.exe';target=(Join-Path $runtime 'bin\gameserver\gameserver64_d.exe');expected='';after=''}
)
if(Test-Path -LiteralPath (Join-Path $stage 'gateserver64_d.exe')){
 $targets+=@{name='gateserver64_d.exe';target=(Join-Path $runtime 'bin\gateserver\gateserver64_d.exe');expected='';after=''}
}
foreach($t in $targets){
 $source=Join-Path $stage $t.name;$before=(Get-FileHash -LiteralPath $t.target).Hash;$after=(Get-FileHash -LiteralPath $source).Hash
 if($t.expected -and $before -ne $t.expected){throw ('Stale candidate input: '+$t.name)}
 if($t.after -and $after -ne $t.after){throw ('Candidate hash changed: '+$t.name)}
 $saved=Join-Path $backup $t.name;Copy-Item -LiteralPath $t.target -Destination $saved
 $entries+=@{name=$t.name;source=$source;target=$t.target;before=$before;after=$after;backup=$saved}
}
$unchanged=@{};foreach($name in @('spell.txt','spell_var.txt','aura.txt','modifier_tree.mdf','npc.txt','new_ai.txt')){$unchanged[$name]=(Get-FileHash -LiteralPath (Join-Path $runtime ('bin\commonconfig\setting\'+$name))).Hash}
$report=Join-Path $stage 'deployment.json';$result=@{ready=$false;rolled_back=$false;branch='codex/ws-sync-105';head=(git -C $repo rev-parse HEAD);entries=$entries;unchanged_config_hashes=$unchanged;gate_hash=(Get-FileHash -LiteralPath "$runtime\bin\gateserver\gateserver64_d.exe").Hash;trace_owned_accounts_only=($env:CQYH_EQUIPMENT_TRACE -eq 'owned')}
$result|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $report -Encoding utf8
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal stop incomplete; no files replaced'}
try{
 foreach($e in $entries){
  if((Get-FileHash -LiteralPath $e.target).Hash -ne $e.before -or (Get-FileHash -LiteralPath $e.source).Hash -ne $e.after){throw ('Input changed during stop: '+$e.name)}
  Copy-Item -LiteralPath $e.source -Destination $e.target -Force
 }
 & $python "$runtime\ws_runtime.py" start --runtime $runtime
 if($LASTEXITCODE -ne 0){throw 'Readiness failed'}
 foreach($name in $unchanged.Keys){if((Get-FileHash -LiteralPath (Join-Path $runtime ('bin\commonconfig\setting\'+$name))).Hash -ne $unchanged[$name]){throw ('Unrelated configuration changed: '+$name)}}
 $result.ready=$true
}catch{
 & $python "$runtime\ws_runtime.py" stop --runtime $runtime
 if($LASTEXITCODE -eq 0){foreach($e in $entries){Copy-Item -LiteralPath $e.backup -Destination $e.target -Force};& $python "$runtime\ws_runtime.py" start --runtime $runtime;$result.rolled_back=$true}
 $result|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $report -Encoding utf8
 throw
}
$result|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $report -Encoding utf8
