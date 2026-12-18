param([string[]]$MageSource=@(),[string]$MageHeaderDirectory='')
$ErrorActionPreference='Stop'
$repoMage=Resolve-Path (Join-Path $PSScriptRoot '../../../..')
$vcMage='C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.43.34808'
$sdkMage=Get-ChildItem 'C:/Program Files (x86)/Windows Kits/10/Include' -Directory | Sort-Object Name -Descending | Select-Object -First 1
$env:INCLUDE="$vcMage/include;$($sdkMage.FullName)/ucrt;$($sdkMage.FullName)/shared;$($sdkMage.FullName)/um;$($sdkMage.FullName)/winrt"
$incMage=@('Server/NewServer/src/gameworld','Server/Common/define','Server/Common/fusion/inc','Server/Common/message','Server/NewServer/inc','Server/NewServer/inc/net','Server/NewServer/inc/gameworld','Server/NewServer/inc/baselib','Server/NewServer/3rd/lua/src','Server/NewServer/3rd/zlib','Server/NewServer/3rd/gpk/Include','Server/NewServer/3rd/sol2/include') | ForEach-Object { '/I'+(Join-Path $repoMage $_) }
if($MageHeaderDirectory){$incMage=@('/I'+$MageHeaderDirectory)+$incMage}
# /Zs and /Y-: no object, PDB, PCH, library, tlog or runtime binary output.
if(-not $MageSource){$MageSource=Join-Path $repoMage 'Server/NewServer/src/gameworld/object/mage_skills.cpp'}
$logMage=if($MageSource -like '*runes-version*'){'syntax-check-runes-version.log'}elseif($MageSource -like '*lifecycle-version*'){'syntax-check-lifecycle-version.log'}elseif($MageSource -like '*next-version*'){'syntax-check-next-version.log'}else{'syntax-check-support.log'}
& "$vcMage/bin/Hostx64/x64/cl.exe" /nologo /Zs /Y- /W1 /DWIN32 /DWIN64 /D_MBCS /D_HAS_EXCEPTIONS=1 /D_CRT_SECURE_NO_DEPRECATE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /EHsc /MDd /GR- /std:c++latest /permissive- /source-charset:utf-8 /execution-charset:gbk @incMage @MageSource 2>&1 | Tee-Object (Join-Path $PSScriptRoot $logMage)
exit $LASTEXITCODE
