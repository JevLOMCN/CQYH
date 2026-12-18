@echo off
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
if errorlevel 1 exit /b %errorlevel%
cl /nologo /EHsc /std:c++17 /Fe"D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\isolated-domain-policy\policy.exe" /Fo"D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\isolated-domain-policy/policy.obj" "D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\test_domain_runes_policy.cpp"
if errorlevel 1 exit /b %errorlevel%
"D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\isolated-domain-policy\policy.exe"
exit /b %errorlevel%
