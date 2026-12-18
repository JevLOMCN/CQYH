call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul
msbuild "D:\1.05\1.05CQYH\CQYH\Server\build\vs2022\NewServer\src\gameworld\gameworld.vcxproj" /t:ClCompile;Lib /p:Configuration=Debug /p:Platform=x64 /m:4 /v:minimal
exit /b %ERRORLEVEL%
