@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Publish-CppLocal.ps1" %*
set "publish_exit=%errorlevel%"
endlocal & exit /b %publish_exit%
