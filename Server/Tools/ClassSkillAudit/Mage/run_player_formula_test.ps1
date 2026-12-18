param([string]$TestName='player_formula')
$ErrorActionPreference='Stop'
$vcMage='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.43.34808'
$sdkMage=Get-ChildItem 'C:/Program Files (x86)/Windows Kits/10/Include' -Directory | Sort-Object Name -Descending | Select-Object -First 1
$env:INCLUDE="$vcMage/include;$($sdkMage.FullName)/ucrt;$($sdkMage.FullName)/shared;$($sdkMage.FullName)/um"
$sdkLibMage=Join-Path 'C:/Program Files (x86)/Windows Kits/10/Lib' $sdkMage.Name
$env:LIB="$vcMage/lib/x64;$sdkLibMage/ucrt/x64;$sdkLibMage/um/x64"
$folderMage=Join-Path $PSScriptRoot 'native-tests'
if($TestName -notin @('player_formula','passive_lifecycle','element_routes','element_runes')){throw 'Unknown isolated test'}
& "$vcMage/bin/Hostx64/x64/cl.exe" /nologo /EHsc /MD /std:c++17 /W3 /WX /utf-8 (Join-Path $folderMage "$TestName.cpp") "/Fo$folderMage/$TestName.obj" "/Fe$folderMage/$TestName.exe" 2>&1 | Tee-Object (Join-Path $folderMage "$TestName-build.log")
if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
$resultMage=if($TestName -eq 'player_formula'){'result.json'}else{"$TestName-result.json"}
& (Join-Path $folderMage "$TestName.exe") | Tee-Object (Join-Path $folderMage $resultMage)
exit $LASTEXITCODE
