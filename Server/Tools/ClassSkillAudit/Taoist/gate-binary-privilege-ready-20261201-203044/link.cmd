@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
link.exe @"D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\gate-binary-privilege-ready-20261201-203044\gate_full.rsp"
exit /b %errorlevel%
