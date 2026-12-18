@echo off
chcp 65001 >nul
pwsh.exe -NoProfile -File "%~dp0检查并归档.ps1"
pause
