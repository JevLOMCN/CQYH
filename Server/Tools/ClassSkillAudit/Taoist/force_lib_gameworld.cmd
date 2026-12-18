@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
cd /d "D:\1.05\1.05CQYH\CQYH\Server\build\vs2022\NewServer\src\gameworld"
lib.exe @"D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\force_lib_gameworld.rsp"
exit /b %errorlevel%
