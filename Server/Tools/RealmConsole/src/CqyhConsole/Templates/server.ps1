param(
    [ValidateSet('Status', 'Start', 'Stop', 'WsStart', 'WsStatus', 'WsStopAccount')]
    [string]$Action = 'Status',
    [switch]$ForceAccount
)
$ErrorActionPreference = 'Stop'
$Runtime = $PSScriptRoot

function Resolve-CqyhPython {
    if ($env:CQYH_PYTHON -and (Test-Path -LiteralPath $env:CQYH_PYTHON)) {
        return $env:CQYH_PYTHON
    }

    $marker = Join-Path $PSScriptRoot '.cqyh-python'
    if (Test-Path -LiteralPath $marker) {
        $p = (Get-Content -LiteralPath $marker -Raw).Trim()
        if ($p -and (Test-Path -LiteralPath $p)) {
            return $p
        }
    }

    $cmd = Get-Command python.exe -ErrorAction SilentlyContinue
    if ($cmd -and $cmd.Source -and ($cmd.Source -notmatch 'WindowsApps') -and (Test-Path -LiteralPath $cmd.Source)) {
        return $cmd.Source
    }

    $roots = @(
        (Join-Path $env:LOCALAPPDATA 'Programs\Python'),
        'C:\Python314',
        'C:\Python313',
        'C:\Python312',
        'C:\Python311',
        'C:\Python310',
        (Join-Path $env:ProgramFiles 'Python312'),
        (Join-Path $env:ProgramFiles 'Python311')
    )
    foreach ($root in $roots) {
        if (-not $root) { continue }
        if (-not (Test-Path -LiteralPath $root)) { continue }
        $hit = Get-ChildItem -LiteralPath $root -Filter python.exe -Recurse -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -notmatch 'WindowsApps' } |
            Select-Object -First 1 -ExpandProperty FullName
        if ($hit) { return $hit }
    }

    throw 'python.exe not found. Set Python in console setup, or install Python 3.11+ and add it to PATH.'
}

$Python = Resolve-CqyhPython

function Invoke-WsRuntime {
    param([string]$Verb)
  $args = @(
    (Join-Path $Runtime 'ws_runtime.py'),
    $Verb,
    '--runtime',
    $Runtime
  )
    if ($ForceAccount) { $args += '--force-account' }
    & $Python @args
    if ($LASTEXITCODE -ne 0) {
        throw "ws_runtime.py $Verb failed (exit $LASTEXITCODE)"
    }
}

switch ($Action) {
    'WsStart'   { Invoke-WsRuntime 'start'; exit 0 }
    'WsStatus'  { Invoke-WsRuntime 'status'; exit 0 }
    'Stop'      { Invoke-WsRuntime 'stop'; exit 0 }
    'WsStopAccount' { Invoke-WsRuntime 'stop-account'; exit 0 } # pass -ForceAccount for immediate taskkill
}

& $Python (Join-Path $Runtime 'control.py') ($Action.ToLowerInvariant())
if ($LASTEXITCODE -ne 0) {
    throw 'Control command failed'
}

if ($Action -eq 'Start') {
    $end = (Get-Date).AddMinutes(15)
    do {
        $s = (& $Python (Join-Path $PSScriptRoot 'control.py') status) | ConvertFrom-Json
        if ($s.ready) { exit 0 }
        Start-Sleep -Seconds 2
    } while ((Get-Date) -lt $end)
    throw 'READY timeout'
}
