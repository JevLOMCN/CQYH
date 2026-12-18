#include "PrivilegeExpirySnapshot.h"
#include <cassert>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>
int main(){
 unsigned tests=0;auto check=[&](bool b){++tests;assert(b);};privilege_expiry::View view;
 constexpr unsigned now=1797111111;
 const auto good=privilege_expiry::Encode(123,now,7,now-10,now+604800,0);
 check(privilege_expiry::Parse(good,view)&&view.expire==now+604800);
 for(unsigned n=0;n<50;++n){auto x=std::vector<unsigned char>(n);check(!privilege_expiry::Parse(x,view));}
 for(unsigned type=0;type<256;++type){auto x=good;x[8]=static_cast<unsigned char>(type);check(privilege_expiry::Parse(x,view)==(type==7));}
 for(unsigned i=9;i<12;++i){auto x=good;x[i]=1;check(!privilege_expiry::Parse(x,view));}
 for(unsigned role:{0u,0x10000000u,0xffffffffu}){auto x=good;privilege_expiry::Put(x,0,role);check(!privilege_expiry::Parse(x,view));}
 for(unsigned at:{4u,12u,16u,20u}){auto x=good;privilege_expiry::Put(x,at,0x80000000u);check(!privilege_expiry::Parse(x,view));}
 check(privilege_expiry::Parse(privilege_expiry::Encode(123,now,0,0,0,now-1),view));
 check(!privilege_expiry::Parse(privilege_expiry::Encode(123,now,0,now-1,0,0),view));
 check(!privilege_expiry::Parse(privilege_expiry::Encode(123,now,7,now+1,now+100,0),view));
 check(!privilege_expiry::Parse(privilege_expiry::Encode(123,now,7,now-100,now,0),view));
 // Native E0510 ->12E4F0 has _vsnwprintf_s ABI. A literal format consumes no args.
 wchar_t output[128]{};const wchar_t* literal=L"有效期至 2026-12-20 20:21:22";
 check(_snwprintf_s(output,128,_TRUNCATE,literal,1970,1,31,0,0,0)==int(std::wcslen(literal))&&std::wstring(output)==literal);
 printf("PASS %u expiry body domain and literal formatter checks\n",tests);
}
