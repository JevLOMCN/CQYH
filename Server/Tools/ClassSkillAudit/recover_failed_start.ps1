param([Parameter(Mandatory=$true)][string]$FailedBackupDirectory)
$ErrorActionPreference='Stop'
$audit='D:\1.05\compat-audit-20261127\class-skill-audit-20261129'
$runtime='D:\1.05\server-runtime-ws'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
$saved=[IO.Path]::GetFullPath($FailedBackupDirectory)
if(!$saved.StartsWith($audit+'\data-backup-', [StringComparison]::OrdinalIgnoreCase)){throw 'Backup outside audit directory'}
$state=& $python "$runtime\ws_runtime.py" status --runtime $runtime | ConvertFrom-Json
if($LASTEXITCODE -ne 0 -or $state.game.processes.gameserver.running){throw 'GS must already have exited; no live binary/config replacement'}
$good=Get-Content -LiteralPath "$audit\rogue-precision-learning-candidate-deployment.json" -Raw -Encoding utf8 | ConvertFrom-Json
$restored=@()
foreach($entry in $good.entries){
 $name=Split-Path -Leaf $entry.target
 if($name -notin @('modifier_tree.mdf','spell.txt','spell_var.txt','aura.txt','missile.txt','gameserver64_d.exe')){throw 'Unexpected restore target'}
 $source=Join-Path $saved $name
 if((Get-FileHash -LiteralPath $source).Hash -ne $entry.after){throw ('Backup does not match last READY deployment: '+$name)}
 $target=[IO.Path]::GetFullPath($entry.target)
 if(!$target.StartsWith('D:\1.05\',[StringComparison]::OrdinalIgnoreCase)){throw 'Restore outside workspace'}
 Copy-Item -LiteralPath $source -Destination $target -Force
 $restored+=[pscustomobject]@{target=$target;hash=(Get-FileHash -LiteralPath $target).Hash}
}
$restored | ConvertTo-Json | Set-Content -LiteralPath "$audit\failed-start-restoration.json" -Encoding utf8
# The failed GS never admitted players. Existing owned services are retained;
# the normal launcher skips living processes and launches the missing GS only.
& $python "$runtime\ws_runtime.py" start --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Restored GS readiness incomplete; no forced termination performed'}
