@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b 1
cd /d D:\1.05\compat-audit-20261211\new-features\rankings
cl /nologo /std:c++17 /EHsc /utf-8 production-query-checks.cpp /Fe:production-query-checks.exe
if errorlevel 1 exit /b 1
production-query-checks.exe
exit /b %errorlevel%
