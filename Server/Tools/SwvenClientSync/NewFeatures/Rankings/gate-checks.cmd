@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b 1
cd /d D:\1.05\compat-audit-20261211\new-features\rankings
cl /nologo /std:c++latest /EHsc /utf-8 /DWIN64 /DNOMINMAX /I D:\1.05\1.05CQYH\CQYH\Server\Common\define /I D:\1.05\1.05CQYH\CQYH\Server\Common\message /I D:\1.05\1.05CQYH\CQYH\Server\Common\fusion\inc /I D:\1.05\1.05CQYH\CQYH\Server\NewServer\inc /I D:\1.05\1.05CQYH\CQYH\Server\NewServer\inc\baselib /I D:\1.05\1.05CQYH\CQYH\Server\NewServer\inc\net /I D:\1.05\1.05CQYH\CQYH\Server\NewServer\src\gateserver gate-rank-checks.cpp /Fe:gate-rank-checks.exe
if errorlevel 1 exit /b 1
gate-rank-checks.exe
exit /b %errorlevel%
