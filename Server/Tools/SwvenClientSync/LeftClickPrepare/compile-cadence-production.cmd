@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b 1
cd /d "D:\1.05\1.05CQYH\CQYH\Server\build\release-publish-20261201-v2\NewServer\src\gameworld"
cl @"D:\1.05\compat-audit-20261213\seven-class-leftclick-audit\production\role.rsp"
if errorlevel 1 exit /b 1
cl @"D:\1.05\compat-audit-20261213\seven-class-leftclick-audit\production\char_spell.rsp"
exit /b %errorlevel%
