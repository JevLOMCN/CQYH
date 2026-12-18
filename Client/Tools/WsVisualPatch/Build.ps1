param(
 [switch]$SkipTests,
 [string]$DetoursLibrary = 'D:\TLCY\天龙传永\ImGui\Detours\x64\detours.lib'
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
if (-not (Test-Path -LiteralPath $DetoursLibrary -PathType Leaf)) { throw 'Specify the existing x64 Detours 4.0.1 library with -DetoursLibrary.' }
$DetoursLibrary = (Resolve-Path -LiteralPath $DetoursLibrary).Path
if ((Get-FileHash -LiteralPath $DetoursLibrary -Algorithm SHA256).Hash -ne '8fe9c4c0d11f4c04d60c985d692292031e0e8f53c8de050ace204d8284c40a2a') { throw 'Detours library differs from the verified 4.0.1 x64 build.' }
$build = Join-Path $root 'build'
New-Item -ItemType Directory -Path $build -Force | Out-Null
$commands = @(
 '@echo off',
 'call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul',
 'cl /nologo /LD /O2 /MT /EHsc /std:c++20 /utf-8 /I"%PATCHROOT%\vendor\Detours\include" "%PATCHROOT%\WsVisualPatch.cpp" /Fe:ws_105_visual_patch.dll /link "%PATCHDETOURSLIB%" bcrypt.lib',
 'if errorlevel 1 exit /b 1',
 'cl /nologo /O2 /MT /EHsc /std:c++20 /utf-8 "%PATCHROOT%\SorcererClothingTests.cpp" /Fe:SorcererClothingTests.exe',
 'if errorlevel 1 exit /b 1',
 'cl /nologo /O2 /MT /EHsc /std:c++20 /utf-8 "%PATCHROOT%\PreviewPatchTests.cpp" /Fe:PreviewPatchTests.exe',
 'if errorlevel 1 exit /b 1'
)
$commandPath = Join-Path $build 'compile.cmd'
foreach ($test in @('AutoSkillPriorityTests','AutoSkillPriorityHookTests','ManualPendingTests','SorcererAutoSkillTests')) {
 $commands += 'cl /nologo /O2 /MT /EHsc /std:c++20 /utf-8 "%PATCHROOT%\' + $test + '.cpp" /Fe:' + $test + '.exe'
 $commands += 'if errorlevel 1 exit /b 1'
}
$commands | Set-Content -LiteralPath $commandPath -Encoding ascii
$previous = $env:PATCHROOT
$previousLibrary = $env:PATCHDETOURSLIB
try {
 $env:PATCHROOT = $root
 $env:PATCHDETOURSLIB = $DetoursLibrary
 Push-Location $build
 try {
  & cmd.exe /c $commandPath
  if ($LASTEXITCODE -ne 0) { throw 'Preview sidecar build failed' }
  Copy-Item -LiteralPath (Join-Path $root 'ws_105_visual_patch.ini') -Destination (Join-Path $build 'ws_105_visual_patch.ini') -Force
  if (-not $SkipTests) {
   foreach ($test in @('AutoSkillPriorityTests','AutoSkillPriorityHookTests','ManualPendingTests','SorcererAutoSkillTests')) {
    & (Join-Path $build ($test + '.exe'))
    if ($LASTEXITCODE -ne 0) { throw "$test failed" }
   }
   & (Join-Path $build 'SorcererClothingTests.exe')
   if ($LASTEXITCODE -ne 0) { throw 'Clothing authored-field tests failed' }
   & (Join-Path $build 'PreviewPatchTests.exe') (Join-Path $build 'ws_105_visual_patch.dll')
   if ($LASTEXITCODE -ne 0) { throw 'Preview sidecar isolated tests failed' }
  }
 } finally { Pop-Location }
} finally { $env:PATCHROOT = $previous; $env:PATCHDETOURSLIB = $previousLibrary }
Get-FileHash -LiteralPath (Join-Path $build 'ws_105_visual_patch.dll') -Algorithm SHA256
