#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cwchar>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <array>
unsigned char* g_base{};
void Log(const char*){}
bool Readable(const void* p,std::size_t n){if(!p||!n)return false;MEMORY_BASIC_INFORMATION m{};if(!VirtualQuery(p,&m,sizeof(m))||m.State!=MEM_COMMIT||(m.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;return reinterpret_cast<std::uintptr_t>(p)+n<=reinterpret_cast<std::uintptr_t>(m.BaseAddress)+m.RegionSize;}
template<class T>T Field(const void* p,std::size_t off){T v{};auto at=static_cast<const unsigned char*>(p)+off;if(Readable(at,sizeof(v)))memcpy(&v,at,sizeof(v));return v;}
bool InImage(const void* p){return static_cast<const unsigned char*>(p)>=g_base&&static_cast<const unsigned char*>(p)<g_base+0x2600000;}
using FindFn=void*(__fastcall*)(void*,void*,const wchar_t*,int);FindFn g_find{};
#include "SorcererClothingPatch.h"
int checks{},originalCalls{},clones{},appearanceCalls{},lastProfession{};void* lastTemplates[33]{};
void Check(bool v,const char* text){++checks;if(!v){fprintf(stderr,"FAIL %s\n",text);exit(1);}}
template<class T>void Put(void* p,int offset,T value){memcpy(static_cast<unsigned char*>(p)+offset,&value,sizeof(value));}
void* maleMesh{};void* femaleMesh{};void* advancedMesh{};void* baseAppearance{};void* specialAppearance{};bool failLoad{},failClass{};std::wstring lastPath;
void* __fastcall Find(void*,void*,const wchar_t* name,int){if(wcscmp(name,L"MMOGame.EquipMesh")==0)return failClass?nullptr:g_base+0x100;if(wcscmp(name,L"Common_Set.set_01")==0)return baseAppearance;if(wcscmp(name,L"YS_Set.04")==0)return specialAppearance;return nullptr;}
void* __fastcall Appearance(void* self){++appearanceCalls;return Field<void*>(self,0x200);}
void* __fastcall Advanced(void* self){return Field<void*>(self,0x208);}
void* __fastcall Load(void* klass,void* outer,const wchar_t* path,const wchar_t* file,unsigned flags,void* linker,int reconcile){
 Check(klass&&outer&&!file&&flags==0x2002&&!linker&&reconcile==1,"native load uses exact appearance outer and leaf");lastPath=path;Check(lastPath.find(L'.')==std::wstring::npos,"subobject leaf never parsed as nested UPackage");if(failLoad)return nullptr;
 if(outer==baseAppearance&&lastPath==L"EquipMesh_20")return maleMesh;
 if(outer==baseAppearance&&lastPath==L"EquipMesh_21")return femaleMesh;
 if(outer==specialAppearance&&lastPath==L"EquipMesh_26")return advancedMesh;
 return nullptr;
}
void* __fastcall Cast(void* value){if(!Field<void*>(g_base,0x32b0298))Put(g_base,0x32b0298,static_cast<void*>(g_base+0x100));return value;}void __fastcall PostLoad(void*){}
void* __fastcall Clone(void*,void*,std::uint64_t name,std::uint64_t flags,void* source,void*,void* root,void* graph,void* final){Check(name==0&&flags==0&&!root&&!graph&&!final,"same native clone options");lastTemplates[clones]=source;return reinterpret_cast<void*>(std::uintptr_t(0x10000+(++clones)*0x100));}
void* __fastcall Reallocate(void* old,int bytes,int alignment){Check(alignment==16,"native allocation alignment");return _aligned_realloc(old,bytes,alignment);}
void __fastcall Original(void* self,unsigned char pc,unsigned char,int){++originalCalls;lastProfession=pc;auto list=static_cast<unsigned char*>(self)+0x248;auto data=Field<void*>(list,0);if(!data)data=_aligned_malloc(8,16);Put(list,0,data);Put(list,8,1);Put(list,12,1);Put(data,0,reinterpret_cast<void*>(0xdead));}
void Jump(int at,void* target){unsigned char bytes[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};memcpy(bytes+2,&target,8);memcpy(g_base+at,bytes,sizeof(bytes));}
int main(){
 g_base=static_cast<unsigned char*>(VirtualAlloc(nullptr,0x3400000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));Check(g_base!=nullptr,"isolated image fixture");
 Jump(0xdae8b0,reinterpret_cast<void*>(Appearance));Jump(0xdae970,reinterpret_cast<void*>(Advanced));Jump(0x128410,reinterpret_cast<void*>(Load));Jump(0xdadec0,reinterpret_cast<void*>(Cast));Jump(0x10b320,reinterpret_cast<void*>(PostLoad));Jump(0x126090,reinterpret_cast<void*>(Clone));Jump(0x84310,reinterpret_cast<void*>(Reallocate));g_sorcererEquipInit=Original;g_find=Find;
 Put(g_base,0x32b0298,static_cast<void*>(g_base+0x100));
 std::array<unsigned char,0x220> appearance{},advanced{};std::array<unsigned char,0x70> male{},female{},special{};
 maleMesh=male.data();femaleMesh=female.data();advancedMesh=special.data();baseAppearance=appearance.data();specialAppearance=advanced.data();Put(male.data(),0x40,baseAppearance);Put(female.data(),0x40,baseAppearance);Put(special.data(),0x40,specialAppearance);
 std::array<unsigned char,0x300> equip{};Put(equip.data(),0x200,static_cast<void*>(appearance.data()));Put(equip.data(),0x208,static_cast<void*>(advanced.data()));
 auto setName=[&](int at,const wchar_t* text){Put(equip.data(),at,text);Put(equip.data(),at+8,int(wcslen(text)+1));Put(equip.data(),at+12,int(wcslen(text)+1));};
 setName(0x220,L"EquipAppearence Common_Set.set_01");setName(0x238,L"EquipAppearence'YS_Set.04'");
 for(int pc=0;pc<6;pc++){originalCalls=clones=appearanceCalls=0;SorcererEquipInitHook(equip.data(),pc,1,0);Check(originalCalls==1&&lastProfession==pc&&!clones&&!appearanceCalls,"six professions original-only");}
 for(int sex:{0,3}){originalCalls=clones=appearanceCalls=0;SorcererEquipInitHook(equip.data(),6,sex,0);Check(originalCalls==1&&!clones&&!appearanceCalls,"invalid sex original-only");}
 clones=originalCalls=0;SorcererEquipInitHook(equip.data(),6,1,0);Check(originalCalls==1&&clones==1&&lastTemplates[0]==maleMesh,"male authored YS cloned once");Check(Field<int>(equip.data(),0x250)==1,"native MeshList count");Check(Field<void*>(Field<void*>(equip.data(),0x248),0)==reinterpret_cast<void*>(0x10100),"mesh list stores clone not shared template");
 Put(g_base,0x32b0298,static_cast<void*>(nullptr));clones=0;SorcererEquipInitHook(equip.data(),6,1,0);Check(clones==1,"mesh UClass is found by object identity even with cold inline cache");
 clones=0;SorcererEquipInitHook(equip.data(),6,2,0);Check(clones==1&&lastTemplates[0]==femaleMesh,"female uses authored female path");
 clones=0;SorcererEquipInitHook(equip.data(),6,1,1);Check(clones==1&&lastTemplates[0]==advancedMesh,"advanced authored appearance selected");
 failLoad=true;clones=0;SorcererEquipInitHook(equip.data(),6,1,0);Check(!clones&&Field<void*>(Field<void*>(equip.data(),0x248),0)==reinterpret_cast<void*>(0xdead),"missing resource preserves native fallback");failLoad=false;
 baseAppearance=nullptr;clones=0;SorcererEquipInitHook(equip.data(),6,1,0);Check(!clones,"unknown appearance object identity fails closed");baseAppearance=appearance.data();
 failClass=true;clones=0;SorcererEquipInitHook(equip.data(),6,1,0);Check(!clones,"missing mesh class rejects safely");failClass=false;
 Put(male.data(),0x40,specialAppearance);clones=0;SorcererEquipInitHook(equip.data(),6,1,0);Check(!clones,"same leaf from wrong appearance is rejected");Put(male.data(),0x40,baseAppearance);
 for(const auto& entry:ws::visual::kYsAppearances){Check(entry.gender==1||entry.gender==2,"manifest sex legal");Check(entry.count>=1&&entry.count<=33,"manifest mesh bound");Check(FindYsAppearance(entry.appearance,entry.gender)==&entry,"all extracted authored paths resolve exactly");}
 _aligned_free(Field<void*>(equip.data(),0x248));VirtualFree(g_base,0,MEM_RELEASE);printf("%d clothing authored-path/clone boundary checks passed; no game process accessed\n",checks);
}
