from pathlib import Path
p=Path(__file__).parent
s=(p/'candidate/Server/NewServer/src/manageserver/commerce/ws_gmm.cpp').read_text('utf-8-sig')
begin=s.index('INT32 CAuctionMgr::SplitGmmSale(');end=s.index('\nINT32 CAuctionMgr::PaidGmmMoney(',begin)
(p/'split-fixture.cpp').write_text((p/'split-fixture-head.cpp').read_text()+s[begin:end]+(p/'split-fixture-tail.cpp').read_text(),encoding='utf8')
(p/'split-fixture.cmd').write_text('@echo off\ncall "C:\\Program Files\\Microsoft Visual Studio\\2022\\Community\\VC\\Auxiliary\\Build\\vcvars64.bat" -vcvars_ver=14.43 >nul\nif errorlevel 1 exit /b 1\ncd /d "'+str(p)+'"\ncl /nologo /EHsc /std:c++latest /utf-8 /O2 /Fo:split-fixture.obj /Fe:split-fixture.exe split-fixture.cpp\nif errorlevel 1 exit /b 1\nsplit-fixture.exe\n',encoding='ascii')
