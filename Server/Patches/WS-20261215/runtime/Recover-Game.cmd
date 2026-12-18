@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist "bin\gameserver\gameserver64.exe" goto wrong
if not exist "control.py" goto wrong
if not exist "..\python\python.exe" goto wrong
chcp 65001 >nul
set "PYTHONIOENCODING=utf-8"
"..\python\python.exe" -B -X utf8 -u "control.py" recover-game
set "rc=%errorlevel%"
pause
exit /b %rc%
:wrong
echo Please extract both files into the release runtime folder.
pause
exit /b 1
