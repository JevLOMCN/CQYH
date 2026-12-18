@echo off
chcp 65001 >nul
pwsh.exe -NoProfile -File "%~dp0生成云地址.ps1" -DeployLocal
pause

