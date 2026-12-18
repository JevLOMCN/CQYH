$ErrorActionPreference='Stop'
$runtime='D:\1.05\server-runtime-ws'
$python='C:\Users\Administrator\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe'
& $python "$runtime\ws_runtime.py" stop --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Normal save/stop incomplete'}
& $python "$runtime\ws_runtime.py" start --runtime $runtime
if($LASTEXITCODE -ne 0){throw 'Readiness incomplete'}
