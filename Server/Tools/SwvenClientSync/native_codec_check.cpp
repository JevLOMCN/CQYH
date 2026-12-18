// Offline verification with the user's actual client crypto DLL. No process,
// account, network, private key or third-party character payload is accessed.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <vector>
#include <fstream>
#include <filesystem>
static std::vector<unsigned char> read(const std::filesystem::path& path){std::ifstream file(path,std::ios::binary);return {std::istreambuf_iterator<char>(file),{}};}
int wmain(int argc,wchar_t** argv){
 if(argc!=3&&argc!=4)return 2;auto crypto=LoadLibraryW(argv[1]);if(!crypto){printf("crypto-load-error=%lu\n",GetLastError());return 3;}
 if(argc==4){if(!LoadLibraryW(argv[3]))return 8;Sleep(1000);}
 auto import=reinterpret_cast<void*(__cdecl*)(void**,const unsigned char**,long)>(GetProcAddress(crypto,"d2i_RSAPublicKey"));
 auto size=reinterpret_cast<int(__cdecl*)(const void*)>(GetProcAddress(crypto,"RSA_size"));
 auto decrypt=reinterpret_cast<int(__cdecl*)(int,const unsigned char*,unsigned char*,void*,int)>(GetProcAddress(crypto,"RSA_public_decrypt"));
 auto release=reinterpret_cast<void(__cdecl*)(void*)>(GetProcAddress(crypto,"RSA_free"));
 if(!import||!size||!decrypt||!release)return 4;
 std::filesystem::path root(argv[2]);auto der=read(root/L"public.der"),frame=read(root/L"empty-1004.bin");
 if(der.empty()||frame.size()!=1540||frame[0]!=0xec||frame[1]!=3||frame[2]!=4||frame[3]!=6)return 5;
 const unsigned char* cursor=der.data();auto rsa=import(nullptr,&cursor,static_cast<long>(der.size()));
 if(!rsa||cursor!=der.data()+der.size())return 6;int keySize=size(rsa),blocks=0,total=0;bool valid=keySize==128;
 for(size_t at=4;at<frame.size()&&valid;at+=128){unsigned char cipher[128]{},clear[128]{};for(int i=0;i<128;++i)cipher[i]=frame[at+i]^129;
  int count=decrypt(128,cipher,clear,rsa,1);if(count!=(at+128==frame.size()?72:117)){valid=false;break;}
  for(int i=0;i<count;++i)if(clear[i]!=0)valid=false;SecureZeroMemory(clear,sizeof(clear));total+=count;blocks++;
 }
 release(rsa);FreeLibrary(crypto);printf("actual-client-libcrypto key-size=%d valid=%d blocks=%d clear-bytes=%d\n",keySize,valid,blocks,total);
 return valid&&blocks==12&&total==1359?0:7;
}
