@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b 1
cd /d "D:\1.05\compat-audit-20261213\v69-privilege-ui"
cl /nologo /std:c++20 /EHsc /O2 /utf-8 title-branch-check.cpp /Fe:title-branch-check.exe
if errorlevel 1 exit /b 1
title-branch-check.exe
