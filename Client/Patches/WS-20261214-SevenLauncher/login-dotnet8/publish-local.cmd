@echo off
setlocal
call "%~dp0publish.cmd" -LocalAcceptance
exit /b %errorlevel%
