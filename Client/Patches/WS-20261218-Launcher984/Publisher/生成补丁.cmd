@echo off
chcp 65001 >nul
pwsh.exe -NoProfile -File "%~dp0生成更新.ps1"
pause
