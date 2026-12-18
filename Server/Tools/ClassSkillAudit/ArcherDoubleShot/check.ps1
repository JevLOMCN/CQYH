param([switch]$Isolated,[switch]$ModuleOnly)
$ErrorActionPreference='Stop'
$archerRepo=Resolve-Path (Join-Path $PSScriptRoot '../../../..')
$archerVc='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.43.34808'
$archerSdk=Get-ChildItem 'C:/Program Files (x86)/Windows Kits/10/Include' -Directory | Sort-Object Name -Descending | Select-Object -First 1
$env:INCLUDE="$archerVc/include;$($archerSdk.FullName)/ucrt;$($archerSdk.FullName)/shared;$($archerSdk.FullName)/um;$($archerSdk.FullName)/winrt"
$archerCl="$archerVc/bin/Hostx64/x64/cl.exe"
if($Isolated){
    $archerSdkLib=Join-Path 'C:/Program Files (x86)/Windows Kits/10/Lib' $archerSdk.Name
    $env:LIB="$archerVc/lib/x64;$archerSdkLib/ucrt/x64;$archerSdkLib/um/x64"
    $archerTest=Join-Path $PSScriptRoot 'isolated'
    & $archerCl /nologo /EHsc /MD /std:c++17 /W3 /WX /utf-8 "/I$PSScriptRoot" "$archerTest/queue_test.cpp" "/Fo$archerTest/queue_test.obj" "/Fe$archerTest/queue_test.exe" 2>&1 | Tee-Object "$archerTest/build.log"
    if($LASTEXITCODE -ne 0){exit $LASTEXITCODE}
    & "$archerTest/queue_test.exe" | Tee-Object "$archerTest/result.json"
    exit $LASTEXITCODE
}
$archerInc=@('Server/NewServer/src/gameworld','Server/Common/define','Server/Common/fusion/inc','Server/Common/message','Server/NewServer/inc','Server/NewServer/inc/net','Server/NewServer/inc/gameworld','Server/NewServer/inc/baselib','Server/NewServer/3rd/lua/src','Server/NewServer/3rd/zlib','Server/NewServer/3rd/gpk/Include','Server/NewServer/3rd/sol2/include') | ForEach-Object { '/I'+(Join-Path $archerRepo $_) }
$archerInc=@("/I$PSScriptRoot")+$archerInc
$archerSources=@(Get-ChildItem (Join-Path $PSScriptRoot 'review') -Recurse -Filter '*.cpp' | Select-Object -ExpandProperty FullName)
$archerSources+=Join-Path $PSScriptRoot 'archer_double_shot.cpp'
if($ModuleOnly){$archerSources=@(Join-Path $PSScriptRoot 'archer_double_shot.cpp')}
# Syntax only. No shared object/PCH/PDB/library/tlog/executable output.
& $archerCl /nologo /Zs /Y- /W1 /DWIN32 /DWIN64 /D_MBCS /D_HAS_EXCEPTIONS=1 /D_CRT_SECURE_NO_DEPRECATE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /EHsc /MDd /GR- /std:c++latest /permissive- /source-charset:utf-8 /execution-charset:gbk @archerInc @archerSources 2>&1 | Tee-Object (Join-Path $PSScriptRoot 'syntax.log')
exit $LASTEXITCODE
