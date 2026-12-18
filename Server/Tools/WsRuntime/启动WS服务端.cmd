@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0server.ps1" -Action WsStart
if errorlevel 1 pause