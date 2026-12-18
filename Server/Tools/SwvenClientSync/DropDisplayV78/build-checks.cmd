@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b 1
cd /d "D:\1.05\compat-audit-20261213\v78-drop-display"
cl /nologo /std:c++20 /EHsc /O2 /utf-8 body-check.cpp /Fe:body-check.exe
if errorlevel 1 exit /b 1
body-check.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++20 /EHsc /O2 /utf-8 /c /I"D:\1.05\compat-audit-20261213\v55-guide-guild\launcher-source\SwvenAdapter\Native" native-check.cpp /Fo:native-check.obj
exit /b %errorlevel%
