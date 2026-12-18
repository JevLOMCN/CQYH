@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b 1
cd /d "D:\1.05\compat-audit-20261213\seven-class-leftclick-audit"
cl /nologo /std:c++20 /EHsc /O2 /utf-8 /I"D:\1.05\1.05CQYH\CQYH\Server\Common\define" cadence-checks.cpp /Fe:cadence-checks.exe
if errorlevel 1 exit /b 1
cadence-checks.exe
exit /b %errorlevel%
