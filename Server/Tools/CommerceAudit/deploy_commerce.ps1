param([Parameter(Mandatory=$true)][string]$CandidateDirectory)
$ErrorActionPreference='Stop'
$runtime='D:\1.05\server-runtime-ws';$repo='D:\1.05\1.05CQYH\CQYH'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
$stage=(Resolve-Path -LiteralPath $CandidateDirectory).Path
# Deploy all three matching commerce endpoints together.
$env:CQYH_WS_COMMERCE_ENABLED='1'
if((git -C $repo branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$data=Get-Content -LiteralPath (Join-Path $stage 'manifest.json') -Raw -Encoding utf8|ConvertFrom-Json
if($data.entries.Count -notin @(1,6)){throw 'Unexpected deployment scope'}
function Test-Inputs {
 foreach($e in $data.entries){if((Get-FileHash -LiteralPath $e.target).Hash -ne $e.before -or (Get-FileHash -LiteralPath $e.source).Hash -ne $e.after){throw ('Stale input: '+$e.name)}}
 foreach($p in $data.unchanged.PSObject.Properties){if((Get-FileHash -LiteralPath $p.Name).Hash -ne $p.Value){throw ('Protected configuration changed: '+$p.Name)}}
}
Test-Inputs
$backup=Join-Path $stage ('backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'));New-Item -ItemType Directory -Path $backup|Out-Null
foreach($e in $data.entries){Copy-Item -LiteralPath $e.target -Destination (Join-Path $backup $e.name)}
$result=@{ready=$false;rolled_back=$false;backup=$backup;entries=$data.entries;head=(git -C $repo rev-parse HEAD);gui_verified=$false;commerce_adapter='disabled_pending_three_executable_deployment'}
$report=Join-Path $stage 'deployment.json'
$result|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $report -Encoding utf8
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal save/stop incomplete; no replacement performed'}
try{
 Test-Inputs
 foreach($e in $data.entries){Copy-Item -LiteralPath $e.source -Destination $e.target -Force}
 & $python "$runtime\ws_runtime.py" start --runtime $runtime
 if($LASTEXITCODE -ne 0){throw 'Runtime did not become ready'}
 foreach($p in $data.unchanged.PSObject.Properties){if((Get-FileHash -LiteralPath $p.Name).Hash -ne $p.Value){throw ('Protected configuration changed: '+$p.Name)}}
 foreach($e in $data.entries){if((Get-FileHash -LiteralPath $e.target).Hash -ne $e.after){throw ('Installed hash differs: '+$e.name)}}
 $result.ready=$true
}catch{
 $result.failure=$_.Exception.Message
 & $python "$runtime\ws_runtime.py" stop --runtime $runtime
 if($LASTEXITCODE -eq 0){foreach($e in $data.entries){Copy-Item -LiteralPath (Join-Path $backup $e.name) -Destination $e.target -Force};$restoredLauncher=Get-Content -LiteralPath (Join-Path $runtime 'launcher.json') -Raw|ConvertFrom-Json;$env:CQYH_WS_COMMERCE_ENABLED=if($restoredLauncher.commerce_enabled -eq $true){'1'}else{'0'};& $python "$runtime\ws_runtime.py" start --runtime $runtime;$result.rolled_back=($LASTEXITCODE -eq 0)}
 $result|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $report -Encoding utf8
 throw
}
$result|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $report -Encoding utf8
