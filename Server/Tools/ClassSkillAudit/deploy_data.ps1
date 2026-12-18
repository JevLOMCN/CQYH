param([Parameter(Mandatory=$true)][string]$CandidateDirectory,[string]$BinaryCandidateDirectory='')
$ErrorActionPreference='Stop'
$repo='D:\1.05\1.05CQYH\CQYH';$runtime='D:\1.05\server-runtime-ws'
$audit='D:\1.05\compat-audit-20261127\class-skill-audit-20261129'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
if((git -C $repo branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$stage=Join-Path $audit $CandidateDirectory
$manifest=Get-Content -LiteralPath (Join-Path $stage 'manifest.json') -Raw -Encoding utf8 | ConvertFrom-Json
$backup=Join-Path $audit ('data-backup-'+(Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $backup | Out-Null
$entries=@()
foreach($name in @('modifier_tree.mdf','spell.txt','spell_var.txt','aura.txt','missile.txt','npc.txt','new_ai.txt','class_skill_monsters.txt','rune.txt')){
 $src=Join-Path $stage $name
 if(!(Test-Path -LiteralPath $src)){continue}
 $target=Join-Path $runtime ('bin\commonconfig\setting\'+$name)
 $expected=$manifest.input_hashes.$name
 $before=if(Test-Path -LiteralPath $target){(Get-FileHash -LiteralPath $target).Hash}else{'__MISSING__'}
 if($expected -and $before -ne $expected){throw ('Stale candidate input: '+$name)}
 if($before -eq '__MISSING__' -and $name -ne 'class_skill_monsters.txt'){throw ('Unexpected missing target: '+$name)}
 $entries+=[pscustomobject]@{source=$src;target=$target;before=$before;after=(Get-FileHash -LiteralPath $src).Hash;backup=(Join-Path $backup $name)}
 if($before -ne '__MISSING__'){Copy-Item -LiteralPath $target -Destination (Join-Path $backup $name)}
}
if(!$entries.Count){throw 'Empty candidate'}
foreach($sceneEntry in $manifest.scene_entries){
 $relative=[string]$sceneEntry.relative
 if($relative -notmatch '^scene/[^/\\]+/[^/\\]+\.scn$'){throw 'Invalid scene relative path'}
 $src=Join-Path $stage $relative;$target=Join-Path "$runtime\bin\commonconfig" $relative
 if((Get-FileHash -LiteralPath $target).Hash -ne $sceneEntry.before){throw ('Stale scene input: '+$relative)}
 if((Get-FileHash -LiteralPath $src).Hash -ne $sceneEntry.after){throw ('Scene candidate changed: '+$relative)}
 $saved=Join-Path $backup ('scene-'+$sceneEntry.map+'.scn')
 Copy-Item -LiteralPath $target -Destination $saved
 $entries+=[pscustomobject]@{source=$src;target=$target;before=$sceneEntry.before;after=$sceneEntry.after;backup=$saved}
}
if($BinaryCandidateDirectory){
 foreach($name in @('gameserver','gateserver')){
  $file=$name+'64_d.exe';$src=Join-Path $BinaryCandidateDirectory $file
  if(!(Test-Path -LiteralPath $src)){continue}
  $target=Join-Path $repo ('Server\NewServer\bin\'+$name+'\'+$file)
  $entries+=[pscustomobject]@{source=$src;target=$target;before=(Get-FileHash -LiteralPath $target).Hash;after=(Get-FileHash -LiteralPath $src).Hash;backup=(Join-Path $backup $file)}
  Copy-Item -LiteralPath $target -Destination (Join-Path $backup $file)
 }
}
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal stop incomplete; no data replaced'}
try{
 foreach($entry in $entries){
  $actual=if(Test-Path -LiteralPath $entry.target){(Get-FileHash -LiteralPath $entry.target).Hash}else{'__MISSING__'}
  if($actual -ne $entry.before){throw 'Runtime changed during stop'}
  if((Get-FileHash -LiteralPath $entry.source).Hash -ne $entry.after){throw 'Candidate changed'}
  Copy-Item -LiteralPath $entry.source -Destination $entry.target -Force
 }
 & $python "$runtime\ws_runtime.py" start --runtime $runtime
 if($LASTEXITCODE -ne 0){throw 'Candidate readiness failed'}
}catch{
 # Return to a normally stopped state before restoring files already loaded.
 & $python "$runtime\ws_runtime.py" stop --runtime $runtime
 if($LASTEXITCODE -eq 0){
  foreach($entry in $entries){
   if($entry.before -eq '__MISSING__'){if(Test-Path -LiteralPath $entry.target){Remove-Item -LiteralPath $entry.target}}
   else{Copy-Item -LiteralPath $entry.backup -Destination $entry.target -Force}
  }
  & $python "$runtime\ws_runtime.py" start --runtime $runtime
 }
 throw
}
[pscustomobject]@{stage=$stage;backup=$backup;entries=$entries;ready=$true;branch='codex/ws-sync-105'}|ConvertTo-Json -Depth 4|Set-Content (Join-Path $audit ($CandidateDirectory+'-deployment.json')) -Encoding utf8
