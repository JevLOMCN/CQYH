param(
    [Parameter(Mandatory=$true)][string]$SourceRuntime,
    [Parameter(Mandatory=$true)][string]$ReleaseRuntime,
    [Parameter(Mandatory=$true)][string]$Python,
    [Parameter(Mandatory=$true)][string]$ReportDirectory,
    [switch]$WindowConfirmed,
    [switch]$ReuseDatabaseCopy
)
$ErrorActionPreference='Stop'
if(-not $WindowConfirmed){throw 'Explicit maintenance window is required'}
$source=(Resolve-Path -LiteralPath $SourceRuntime).Path
$candidate=(Resolve-Path -LiteralPath $ReleaseRuntime).Path
if($source -eq $candidate){throw 'Candidate must be isolated from source runtime'}
New-Item -ItemType Directory -Force -Path $ReportDirectory | Out-Null
$report=(Resolve-Path -LiteralPath $ReportDirectory).Path
$result=@{release_ready=$false;smoke_passed=$false;original_restored=$false;database_copy=$false;gui_verified=$false}
function Invoke-PythonLogged([string[]]$CommandArguments,[string]$LogPath){
    $previousPreference=$ErrorActionPreference
    try{
        # Windows PowerShell5 turns native stderr into NativeCommandError.
        # Keep cleanup controlled by the real exit code, even on startup failure.
        $ErrorActionPreference='Continue'
        & $Python @CommandArguments *> $LogPath
        return $LASTEXITCODE
    }finally{$ErrorActionPreference=$previousPreference}
}
$code=Invoke-PythonLogged @("$source/ws_runtime.py",'status','--runtime',$source) "$report/original-status-before.json"
if($code -ne 0){throw 'Cannot inspect original runtime'}
$code=Invoke-PythonLogged @("$source/ws_runtime.py",'stop','--runtime',$source) "$report/original-stop.log"
if($code -ne 0){
    $result.failure='Original graceful stop incomplete; no database copied or candidate started'
    $result | ConvertTo-Json | Set-Content "$report/lifecycle-result.json" -Encoding utf8
    throw $result.failure
}
try{
    $ini=Get-Content -LiteralPath "$source/my.ini" -Raw
    $matchesData=[regex]::Matches($ini,'(?m)^datadir=(.+)\r?$')
    if($matchesData.Count -ne 1){throw 'Expected one explicit source datadir'}
    $dataSource=$matchesData[0].Groups[1].Value.Trim().Trim('"')
    $dataTarget=Join-Path (Split-Path $candidate -Parent) 'data/mysql'
    if(Test-Path -LiteralPath $dataTarget){
        if(-not $ReuseDatabaseCopy){throw 'Use a fresh candidate database copy or explicitly reuse the stopped owned copy'}
        if((Get-Item -LiteralPath $dataTarget).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Database copy must be a physical directory'}
        $result.reused_database_copy=$true
    }else{
        & $Python -c 'import shutil,sys;shutil.copytree(sys.argv[1],sys.argv[2],symlinks=False)' $dataSource $dataTarget
        if($LASTEXITCODE -ne 0){throw 'Cold database copy failed'}
    }
    $candidateIni=Get-Content -LiteralPath "$candidate/my.ini" -Raw
    $updated=[regex]::Replace($candidateIni,'(?m)^datadir=.*$',('datadir='+$dataTarget.Replace('\','/')))
    [IO.File]::WriteAllText((Join-Path $candidate 'my.ini'),$updated,(New-Object Text.UTF8Encoding($false)))
    $result.database_copy=$true
    $code=Invoke-PythonLogged @("$candidate/ws_runtime.py",'start','--runtime',$candidate) "$report/release-start.log"
    if($code -ne 0){throw 'Release start failed; inspect release-start.log'}
    $code=Invoke-PythonLogged @("$candidate/ws_runtime.py",'status','--runtime',$candidate) "$report/release-status.json"
    if($code -ne 0){throw 'Release status failed'}
    $status=Get-Content -LiteralPath "$report/release-status.json" -Raw | ConvertFrom-Json
    if(-not $status.ready){throw 'Release not READY'}
    $result.release_ready=$true
    $code=Invoke-PythonLogged @((Join-Path $PSScriptRoot 'probe_release_smoke.py'),'--runtime',$candidate,'--probe-source',$source,'--output',"$report/release-smoke.json",'--window-confirmed') "$report/release-smoke.log"
    if($code -ne 0){throw 'Release smoke failed'}
    $result.smoke_passed=$true
}catch{
    $result.failure=$_.Exception.Message
}finally{
    $code=Invoke-PythonLogged @("$candidate/ws_runtime.py",'stop','--runtime',$candidate) "$report/release-stop.log"
    $result.release_stop_exit=$code
    if($code -eq 0){
        $code=Invoke-PythonLogged @("$source/ws_runtime.py",'start','--runtime',$source) "$report/original-restore.log"
        $result.original_restore_exit=$code
        if($code -eq 0){
            $code=Invoke-PythonLogged @("$source/ws_runtime.py",'status','--runtime',$source) "$report/original-status-after.json"
            if($code -eq 0){
                $restored=Get-Content -LiteralPath "$report/original-status-after.json" -Raw | ConvertFrom-Json
                $result.original_restored=($restored.ready -eq $true)
            }
        }
    }else{
        $result.restore_blocked='Candidate graceful stop incomplete; no second stack launched'
    }
    $result | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath "$report/lifecycle-result.json" -Encoding utf8
}
if(-not ($result.release_ready -and $result.smoke_passed -and $result.original_restored)){
    throw ('Release acceptance incomplete; inspect '+$report+'/lifecycle-result.json')
}
$result | ConvertTo-Json
