@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0server.ps1" -Action Stop
if errorlevel 1 pause