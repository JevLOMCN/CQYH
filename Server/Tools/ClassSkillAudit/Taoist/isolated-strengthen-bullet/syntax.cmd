@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b %errorlevel%
cl @"D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\isolated-strengthen-bullet\syntax.rsp"
exit /b %errorlevel%
