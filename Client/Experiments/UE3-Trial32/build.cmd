@echo off
setlocal
set "UE3_VS_INSTALL_DIR=C:\Program Files\Microsoft Visual Studio\2022\Community"
set "UE3_WX32_ROOT=%TEMP%\CQYH-V91-Shipping\Client\client\UE3\Development\Intermediate\wxWidgets-3.2.12"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" -vcvars_ver=14.43 >nul || exit /b 1
cd /d "%TEMP%\CQYH-V91-Shipping\Client\client\UE3\Development\Src" || exit /b 1
..\Intermediate\UnrealBuildTool\Shipping\UnrealBuildTool.exe MMOGame Win64 Shipping -NoXGE -NoEditor -define WITH_LEAN_AND_MEAN_UE3=1 >"%~dp0%1.log" 2>&1
exit /b %errorlevel%

