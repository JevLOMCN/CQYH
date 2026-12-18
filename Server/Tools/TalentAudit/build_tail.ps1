param([Parameter(Mandatory=$true)][string]$AuditDirectory)
$ErrorActionPreference='Stop'
$repo='D:\1.05\1.05CQYH\CQYH';Set-Location -LiteralPath $repo
$audit=(Resolve-Path -LiteralPath $AuditDirectory).Path
$cmakeExe='C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$nativeBuildExe='C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe'
$ctestExe=Join-Path (Split-Path -Parent $cmakeExe) 'ctest.exe'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
$result=@{steps=@();built=$false;deployed=$false;head=(git rev-parse HEAD)}
function Save-Report {$result|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $audit 'build-tail.json') -Encoding utf8}
function Check-Step([string]$name,[int]$code,[string]$log){
 $result.steps+=@{name=$name;exit=$code;log=$log};Save-Report
 if($code -ne 0){throw ('Failed build step: '+$name+'; '+$log)}
}
if((git branch --show-current) -ne 'codex/ws-sync-105'){throw 'Wrong branch'}
$log=Join-Path $audit 'gameworld-final-build.log'
& $cmakeExe --build Server/build/vs2022 --config Debug --target gameworld -- /p:VCToolsVersion=14.43.34808 /m:4 /nologo /v:minimal *> $log
Check-Step 'gameworld-final' $LASTEXITCODE $log
foreach($target in @('gameserver','gateserver')){
 $log=Join-Path $audit ($target+'-compile.log')
 $project=Join-Path $repo ('Server\build\vs2022\NewServer\src\'+$target+'\'+$target+'.vcxproj')
 & $nativeBuildExe $project /t:ClCompile /p:Configuration=Debug /p:Platform=x64 /p:BuildProjectReferences=false /p:VCToolsVersion=14.43.34808 /m:4 /nologo /v:minimal *> $log
 Check-Step ($target+'-compile-only') $LASTEXITCODE $log
}
$log=Join-Path $audit 'gate-protocol-test-build.log'
& $cmakeExe --build Server/build/vs2022 --config Debug --target test_ws_protocol -- /p:VCToolsVersion=14.43.34808 /m:4 /nologo /v:minimal *> $log
Check-Step 'gate-protocol-test-build' $LASTEXITCODE $log
$log=Join-Path $audit 'gate-protocol-ctest.log'
& $ctestExe --test-dir Server/build/vs2022 -C Debug -R '^ws_protocol$' --output-on-failure *> $log
Check-Step 'gate-protocol-ctest' $LASTEXITCODE $log
$stage=Join-Path $audit 'binary';New-Item -ItemType Directory -Path $stage -Force|Out-Null
& $python Server/Tools/TalentAudit/stage_binary.py $stage
if($LASTEXITCODE -ne 0){throw 'Isolated link preparation failed'}
foreach($target in @('gameserver','gateserver')){
 $log=Join-Path $audit ($target+'-isolated-link.log')
 & cmd.exe /c (Join-Path $stage ($target+'.cmd')) *> $log
 Check-Step ($target+'-isolated-link') $LASTEXITCODE $log
}
$result.binaries=@();foreach($name in @('gameserver64_d.exe','gateserver64_d.exe')){
 $file=Join-Path $stage $name;$result.binaries+=@{file=$file;sha256=(Get-FileHash -LiteralPath $file).Hash;bytes=(Get-Item -LiteralPath $file).Length}
}
$result.built=$true;Save-Report
$result|ConvertTo-Json -Depth 8
