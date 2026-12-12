@echo off
setlocal
rem Builds MMOGame.exe (UE3 editor) via UE3.sln (Release|Win32).

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "MSBUILD="

if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do (
        set "MSBUILD=%%i"
    )
)

if not defined MSBUILD (
    echo ERROR: MSBuild.exe not found. Ensure Visual Studio Build Tools are installed.
    pause
    exit /b 1
)

echo Using MSBuild: "%MSBUILD%"
"%MSBUILD%" "%~dp0client\UE3\Development\Src\UE3.sln" /p:Configuration=Release /p:Platform=Win32 /m /v:minimal
if errorlevel 1 (
    echo Build failed.
    pause
    exit /b 1
)

echo Build succeeded.
endlocal
