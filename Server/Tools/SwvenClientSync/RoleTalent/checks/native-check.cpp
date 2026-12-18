#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#pragma comment(lib,"crypt32.lib")
#include "D:/login-dotnet8/SwvenAdapter/Native/OwnedCanonicalRoleBridge.h"
int main(int argc,char** argv){int n=0;auto check=[&](bool ok){++n;if(!ok){printf("FAIL %d\n",n);ExitProcess(1);}};std::vector<unsigned char> b(849);b[0]=0xec;b[1]=3;check(owned_role_bridge::ValidReturnList(b));b.back()=1;check(!owned_role_bridge::ValidReturnList(b));b.back()=0;b[2]=9;check(!owned_role_bridge::ValidReturnList(b));b[2]=1;check(!owned_role_bridge::ValidReturnList(b));b[2]=0;b.pop_back();check(!owned_role_bridge::ValidReturnList(b));if(argc>1){FILE* f=nullptr;fopen_s(&f,argv[1],"rb");check(f!=nullptr);std::vector<unsigned char> actual(849);check(fread(actual.data(),1,849,f)==849);fclose(f);check(owned_role_bridge::ValidReturnList(actual));if(actual[2]>=2){memcpy(actual.data()+97,actual.data()+3,94);check(!owned_role_bridge::ValidReturnList(actual));}}
printf("PASS %d real-return-list parser boundaries; no UI or player data changed.\n",n);}
