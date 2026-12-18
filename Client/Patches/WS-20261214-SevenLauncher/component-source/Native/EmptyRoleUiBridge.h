#pragma once
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <string_view>
#include <map>
#include <set>
#include <vector>
#include <cwctype>
#include <cstdint>
#include <algorithm>
// Exact 084cece9 build. No data/return writes: use the normal Selecting state
// only after the owned bridge's real, signed EMPTY account list is verified.
namespace empty_ui {
inline bool Readable(const void* pointer,size_t size){MEMORY_BASIC_INFORMATION r{};return pointer&&VirtualQuery(pointer,&r,sizeof(r))&&r.State==MEM_COMMIT&&!(r.Protect&(PAGE_NOACCESS|PAGE_GUARD))&&reinterpret_cast<uintptr_t>(pointer)+size<=reinterpret_cast<uintptr_t>(r.BaseAddress)+r.RegionSize;}
template<class T>T Field(const void* p,size_t offset){T value{};if(Readable(static_cast<const unsigned char*>(p)+offset,sizeof(value)))memcpy(&value,static_cast<const unsigned char*>(p)+offset,sizeof(value));return value;}
inline bool VerifyEmpty(const unsigned char* bytes,int size){
 if(size!=1540||bytes[0]!=0xec||bytes[1]!=3||bytes[2]!=4||bytes[3]!=6)return false;
 wchar_t text[2048]{};DWORD derSize=0;auto n=GetEnvironmentVariableW(L"CQYH_SWVEN_NETWORK_PUBLIC_DER",text,2048);if(!n||n>=2048||!CryptStringToBinaryW(text,n,CRYPT_STRING_BASE64,nullptr,&derSize,nullptr,nullptr)||derSize>512)return false;
 std::vector<unsigned char> der(derSize);if(!CryptStringToBinaryW(text,n,CRYPT_STRING_BASE64,der.data(),&derSize,nullptr,nullptr))return false;
 auto crypto=GetModuleHandleW(L"libcrypto-1_1-x64.dll");if(!crypto)return false;
 auto import=reinterpret_cast<void*(__cdecl*)(void**,const unsigned char**,long)>(GetProcAddress(crypto,"d2i_RSAPublicKey"));
 auto decrypt=reinterpret_cast<int(__cdecl*)(int,const unsigned char*,unsigned char*,void*,int)>(GetProcAddress(crypto,"RSA_public_decrypt"));
 auto release=reinterpret_cast<void(__cdecl*)(void*)>(GetProcAddress(crypto,"RSA_free"));if(!import||!decrypt||!release)return false;
 const unsigned char* cursor=der.data();auto rsa=import(nullptr,&cursor,static_cast<long>(der.size()));if(!rsa)return false;
 bool valid=true;int total=0;
 // CMessageHandler dispatch already removed XOR129: runtime fingerprint and
 // native crypto checks proved this boundary. Never unmask a second time.
 for(int at=4;at<size&&valid;at+=128){unsigned char clear[128]{};int count=decrypt(128,bytes+at,clear,rsa,1);if(count!=(at+128==size?72:117)){valid=false;break;}total+=count;for(int i=0;i<count;++i)if(clear[i]!=0)valid=false;SecureZeroMemory(clear,sizeof(clear));}
 release(rsa);return valid&&total==1359;
}
struct Metadata {
 unsigned char* image{};void** names{};int nameCount{};void* controller{};unsigned controllerCount{};
 std::unordered_map<int,std::wstring> cache;
 std::unordered_map<int,const void*> cachedNameEntries;
 struct Region {uintptr_t end;};
 std::map<uintptr_t,Region> regions;
 void** objects{};int objectCount{};
 struct RoleField {const char* path;unsigned offset,size,dimension;};
 enum class Kind {Property,Struct,Active,Current};
 struct Need {std::wstring path,klass;Kind kind;unsigned offset,element,dimension;bool operator==(const Need&)const=default;};
 struct Match {Need need;void* object;};
 std::vector<Need> schema;
 std::vector<Match> matches;
 bool complete=false;
 static std::wstring Lower(std::wstring s){for(auto& c:s)c=wchar_t(towlower(c));return s;}
 // Region permissions are cached ONLY during this synchronous read pass. No
 // lifetime-wide readable-page assertion survives Validate()/PanelReady().
 bool Read(const void* p,size_t size){
  auto at=reinterpret_cast<uintptr_t>(p);if(!p||size>UINTPTR_MAX-at)return false;
  auto i=regions.upper_bound(at);
  if(i!=regions.begin()){--i;if(at>=i->first&&at+size<=i->second.end)return true;}
  MEMORY_BASIC_INFORMATION r{};
  if(!VirtualQuery(p,&r,sizeof(r))||r.State!=MEM_COMMIT||(r.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
  auto base=reinterpret_cast<uintptr_t>(r.BaseAddress);if(r.RegionSize>UINTPTR_MAX-base)return false;
  auto end=base+r.RegionSize;regions[base]={end};return at+size<=end;
 }
 template<class T>T Get(const void* p,size_t offset){T value{};if(!p)return value;auto at=reinterpret_cast<uintptr_t>(p);if(offset>UINTPTR_MAX-at)return value;
  auto q=reinterpret_cast<const void*>(at+offset);if(Read(q,sizeof(T)))memcpy(&value,q,sizeof(T));return value;}
 bool Live(void* p){if(!Read(p,0x60))return false;auto i=Get<int>(p,0x38);return i>=0&&i<objectCount&&objects[i]==p;}
 std::wstring Name(int index){
  if(index<0||index>=nameCount||!Read(names+index,8))return {};
  auto* entry=static_cast<unsigned char*>(names[index]);
  auto hit=cache.find(index);auto ei=cachedNameEntries.find(index);
  if(hit!=cache.end()&&ei!=cachedNameEntries.end()&&ei->second==entry)return hit->second;
  if(!Read(entry,0x15))return {};
  bool wide=(Get<unsigned>(entry,8)&1)!=0;auto* data=entry+0x14;
  // Prove each contiguous region once, then read characters locally. This is
  // not one VirtualQuery per character. Reject unterminated/oversized names.
  std::wstring value;size_t consumed=0;
  while(consumed<512){
   auto at=reinterpret_cast<uintptr_t>(data)+consumed*(wide?2:1);
   if(!Read(reinterpret_cast<void*>(at),wide?2:1))return {};
   auto r=regions.upper_bound(at);if(r==regions.begin())return {};--r;
   size_t available=std::min<size_t>(512-consumed,(r->second.end-at)/(wide?2:1));if(!available)return {};
   for(size_t n=0;n<available;++n){wchar_t c=wide?reinterpret_cast<const wchar_t*>(at)[n]:reinterpret_cast<const unsigned char*>(at)[n];
    if(!c){cachedNameEntries[index]=entry;return cache[index]=value;}value+=c;}
   consumed+=available;
  }
  return {};
 }
 // Hash is only a negative filter. Positive matches still undergo the full
 // original name/path/class/property checks. Never use a hash as identity proof.
 static std::uint64_t NameKey(std::wstring_view name){
  std::uint64_t h=14695981039346656037ull;
  for(auto c:name){if(c>127)return 0;if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';h^=unsigned(c);h*=1099511628211ull;}return h;
 }
 bool NameMayMatch(const unsigned char* entry,const std::unordered_set<std::uint64_t>& wanted){
  if(!Read(entry,0x15))return false;bool wide=(Get<unsigned>(entry,8)&1)!=0;
  const auto* data=entry+0x14;std::uint64_t h=14695981039346656037ull;size_t consumed=0;
  while(consumed<512){
   auto at=reinterpret_cast<uintptr_t>(data)+consumed*(wide?2:1);
   if(!Read(reinterpret_cast<void*>(at),wide?2:1))return false;
   auto r=regions.upper_bound(at);if(r==regions.begin())return false;--r;
   auto available=(std::min<size_t>)(512-consumed,(r->second.end-at)/(wide?2:1));if(!available)return false;
   for(size_t i=0;i<available;i++){
    unsigned c=wide?reinterpret_cast<const wchar_t*>(at)[i]:reinterpret_cast<const unsigned char*>(at)[i];
    if(c==0)return wanted.contains(h);if(c>127)return false;if(c>='A'&&c<='Z')c+='a'-'A';h^=c;h*=1099511628211ull;
   }consumed+=available;
  }return false;
 }
 std::wstring ObjectName(void* p){return Read(p,0x60)?Name(Get<int>(p,0x48)):L"";}
 std::wstring Path(void* p){std::wstring path;std::set<void*> seen;
  for(int depth=0;p&&depth<24;++depth){if(!Live(p)||!seen.insert(p).second)return {};auto name=ObjectName(p);if(name.empty())return {};path=path.empty()?name:name+L"."+path;p=Get<void*>(p,0x40);}return p?L"":path;}
 bool Refresh(){
  regions.clear();auto* next=Get<void**>(image,0x2659bb0);int nc=Get<int>(image,0x2659bb8);
  objects=Get<void**>(image,0x26d9cd8);objectCount=Get<int>(image,0x26d9ce0);
  if(nc<1||nc>4000000||objectCount<100||objectCount>2000000||!Read(next,size_t(nc)*8)||!Read(objects,size_t(objectCount)*8))return false;
  if(names!=next||nameCount!=nc){cache.clear();cachedNameEntries.clear();}names=next;nameCount=nc;return Name(0)==L"None";
 }
 bool MatchOne(void* object,const Need& n){
  if(!Live(object)||Lower(Path(object))!=n.path)return false;
  auto* cp=Get<void*>(object,0x50);if(!Live(cp))return false;auto klass=ObjectName(cp);
  if(!n.klass.empty()&&klass!=n.klass)return false;
  if(n.kind==Kind::Struct)return klass==L"ScriptStruct"&&Read(object,0x9c)&&Get<int>(object,0x98)==int(n.element);
  if(n.kind==Kind::Property)return klass.size()>=8&&klass.substr(klass.size()-8)==L"Property"&&Read(object,0xa0)&&
   Get<int>(object,0x9c)==int(n.offset)&&Get<int>(object,0x7c)==int(n.element)&&Get<int>(object,0x78)==int(n.dimension);
  if(klass!=L"Function"||!Read(object,0x108)||Get<unsigned short>(object,0xf2)!=1)return false;
  if(n.kind==Kind::Active)return Get<void*>(object,0x100)==image+0x1233c40&&(Get<unsigned>(object,0xe0)&0x2400)==0x2400;
  return Get<void*>(object,0x100)==image+0x1233bf0&&Get<unsigned short>(object,0xf4)==0;
 }
 bool ControllerValid(bool savedScene=false){
  if(!Live(controller)||Get<void*>(image,0x3089c00+0x81c)!=controller)return false;
  auto* klass=Get<void*>(controller,0x50);
  return Live(klass)&&!_wcsicmp(ObjectName(controller).c_str(),L"MMOPlayerController")&&
   ObjectName(klass)==L"MMOPlayerController"&&Path(klass)==L"MMOGame.MMOPlayerController"&&
   (Path(controller).rfind(L"login_fast.TheWorld.PersistentLevel.MMOPlayerController",0)==0||
    (savedScene&&Path(controller).find(L".TheWorld.PersistentLevel.MMOPlayerController")!=std::wstring::npos));
 }
 bool Validate(FILE* log){const std::vector<RoleField> none;return Validate(log,none,false);}
 bool Validate(FILE* log,const std::vector<RoleField>& extra,bool panels,bool savedScene=false){
  if(!Refresh())return false;
  std::vector<Need> wanted={
   {L"mmogame.mmoplayercontroller.avatarinfolist",L"ArrayProperty",Kind::Property,0x798,16,1},
   {L"mmogame.mmoplayercontroller.rolelist",L"ArrayProperty",Kind::Property,0x7a8,16,1},
   {L"mmogame.mmoplayercontroller.deletingrolelist",L"ArrayProperty",Kind::Property,0x7b8,16,1},
   {L"mmogame.mmoplayercontroller.roleinfo.rolename",L"StrProperty",Kind::Property,0,16,1},
   {L"mmogame.mmouimanager.activegamestate.gs",L"ByteProperty",Kind::Property,0,1,1},
   {L"mmogame.mmoplayercontroller.roleinfo",L"ScriptStruct",Kind::Struct,0,128,1},
   {L"mmogame.mmouimanager.activegamestate",L"Function",Kind::Active,0,0,0},
   {L"mmogame.mmouimanager.getcurrentgamestate",L"Function",Kind::Current,0,0,0}};
  for(const auto& f:extra){
   if(!f.path)return false;std::wstring path=Lower(std::wstring(f.path,f.path+strlen(f.path)));
   Kind kind=(path==L"mmogame.mmoplayercontroller.roleinfo"||path==L"mmogame.mmoplayercontroller.avatarinfo")?Kind::Struct:Kind::Property;
   bool duplicate=false;
   for(const auto& n:wanted)if(n.path==path){if(n.offset!=f.offset||n.element!=f.size||n.dimension!=f.dimension||n.kind!=kind)return false;duplicate=true;break;}
   if(!duplicate)wanted.push_back({path,kind==Kind::Struct?L"ScriptStruct":L"",kind,f.offset,f.size,f.dimension});
  }
  if(panels){wanted.push_back({L"mmogame.mmouimanager.panel_login_select",L"NameProperty",Kind::Property,0x68,8,1});wanted.push_back({L"mmogame.mmouimanager.panel_login_create",L"NameProperty",Kind::Property,0x70,8,1});}
  if(complete&&schema==wanted){
   bool cachedValid=ControllerValid(savedScene);
   for(const auto& m:matches)if(!MatchOne(m.object,m.need)){cachedValid=false;break;}
   if(cachedValid)return true;
   // Scene travel can replace controllers/reflection objects. Discard stale
   // bindings and repeat full identity/offset validation; never trust the cache.
   if(log){fprintf(log,"Role metadata cache invalidated after native scene/controller change; full re-attestation follows\n");fflush(log);}
  }
  complete=false;schema.clear();matches.clear();controller=nullptr;controllerCount=0;
  std::unordered_map<std::wstring,size_t> byPath;std::set<std::wstring> tails;std::vector<void*> found(wanted.size());
  for(size_t n=0;n<wanted.size();++n){if(!byPath.emplace(wanted[n].path,n).second)return false;tails.insert(wanted[n].path.substr(wanted[n].path.find_last_of(L'.')+1));}
  std::unordered_set<std::uint64_t> nameKeys;for(const auto& tail:tails)nameKeys.insert(NameKey(tail));
  nameKeys.insert(NameKey(L"MMOPlayerController"));
  struct NameKind {const void* entry;bool controller,wanted;};
  std::unordered_map<int,NameKind> classified;classified.reserve((std::min)(nameCount,8192));
  size_t nameClassifications=0,nameCacheHits=0;const auto scanStarted=GetTickCount64();
  for(int i=0;i<objectCount;++i){
   auto* object=objects[i];if(!Read(object,0xa0))continue;
   // The complete structure is proven readable above; copy these fields locally
   // rather than issuing VirtualQuery repeatedly for every scalar.
   int index;int nameIndex;void* classObject;
   memcpy(&index,static_cast<unsigned char*>(object)+0x38,4);if(index!=i)continue;
   memcpy(&nameIndex,static_cast<unsigned char*>(object)+0x48,4);memcpy(&classObject,static_cast<unsigned char*>(object)+0x50,8);
   if(nameIndex<0||nameIndex>=nameCount||!Read(names+nameIndex,8))continue;
   auto* entry=names[nameIndex];auto label=classified.find(nameIndex);
   if(label==classified.end()||label->second.entry!=entry){
    NameKind kind{entry,false,false};
    if(NameMayMatch(static_cast<const unsigned char*>(entry),nameKeys)){
     auto name=Name(nameIndex);kind.controller=!_wcsicmp(name.c_str(),L"MMOPlayerController");kind.wanted=tails.contains(Lower(name));
    }
    label=classified.insert_or_assign(nameIndex,kind).first;++nameClassifications;
   }else ++nameCacheHits;
   if(label->second.controller&&ObjectName(classObject)==L"MMOPlayerController"){
    auto path=Path(object);if((path.rfind(L"login_fast.TheWorld.PersistentLevel.MMOPlayerController",0)==0||(savedScene&&path.find(L".TheWorld.PersistentLevel.MMOPlayerController")!=std::wstring::npos))&&Get<void*>(image,0x3089c00+0x81c)==object){controller=object;++controllerCount;}
   }
   if(!label->second.wanted)continue;
   auto it=byPath.find(Lower(Path(object)));if(it==byPath.end())continue;
   if(found[it->second]||!MatchOne(object,wanted[it->second]))return false;found[it->second]=object;
  }
  if(controllerCount!=1||!ControllerValid(savedScene))return false;
  for(size_t n=0;n<wanted.size();++n){if(!found[n]){if(log){fwprintf(log,L"Role metadata missing: %ls\n",wanted[n].path.c_str());fflush(log);}return false;}matches.push_back({wanted[n],found[n]});}
  schema=std::move(wanted);complete=true;
  if(log){fprintf(log,"TIMING metadata scan objects=%d names-classified=%zu repeated-name-hits=%zu elapsed-ms=%llu\n",objectCount,nameClassifications,nameCacheHits,GetTickCount64()-scanStarted);fflush(log);}
  if(log){fprintf(log,"Role metadata combined scan verified: fields/functions=%zu controllers=%u ui=%d\n",matches.size(),controllerCount,panels);fflush(log);}return true;
 }
 bool PanelReady(){
  if(!Refresh()||!complete||!ControllerValid())return false;
  bool select=false,create=false;
  for(const auto& m:matches)if(m.need.path==L"mmogame.mmouimanager.panel_login_select"||m.need.path==L"mmogame.mmouimanager.panel_login_create"){
   if(!MatchOne(m.object,m.need))return false;if(m.need.offset==0x68)select=true;else if(m.need.offset==0x70)create=true;
  }
  if(!select||!create)return false;
  auto* klass=Get<void*>(image,0x326b878);if(!Live(klass)||ObjectName(klass)!=L"MMOUIManager")return false;
  auto* ui=Get<void*>(klass,0x1e4);
  if(!Read(ui,0x78)||!Live(ui)||ObjectName(ui)!=L"Default__MMOUIManager"||Get<void*>(ui,0x50)!=klass)return false;
  for(size_t offset:{size_t(0x68),size_t(0x70)}){auto panel=Name(Get<int>(ui,offset));if(panel.empty()||panel==L"None")return false;}
  return true;
 }
};
// Cache belongs to one message thread and exact image, not a process-global
// "controller once passed" flag. Each Validate rechecks its exact requested set.
inline Metadata& SharedMetadata(unsigned char* image){static thread_local Metadata m;if(m.image!=image){m=Metadata{};m.image=image;}return m;}
inline void Advance(FILE* log){
 static LONG attempted=0;if(InterlockedCompareExchange(&attempted,1,0)!=0)return;
 auto image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
 const unsigned char activeBytes[]={0x40,0x53,0x48,0x83,0xec,0x30,0x3b,0x0d,0x44,0x54,0x14,0x02,0x8b,0xd9,0x48,0xc7};
 const unsigned char stateBytes[]={0x8b,0x05,0x0a,0x0c,0x18,0x02,0xc3};
 if(!Readable(image+0x1127530,sizeof(activeBytes))||memcmp(image+0x1127530,activeBytes,sizeof(activeBytes))||memcmp(image+0x10ebd70,stateBytes,sizeof(stateBytes))){fprintf(log,"Empty-list UI skipped: exact new state signatures differ\n");fflush(log);return;}
 Metadata metadata;metadata.image=image;if(!metadata.Validate(log)){fprintf(log,"Empty-list UI skipped: runtime reflection guard failed\n");fflush(log);return;}
 using GetState=int(__fastcall*)();auto state=reinterpret_cast<GetState>(image+0x10ebd70);int before=state();
 // 10ee210 was an unconfirmed accessor and returned a different UObject in
 // real runtime comparison. Never use it as a player-controller getter.
 auto controller=metadata.controller;bool empty=controller!=nullptr;
 if(empty)for(size_t offset:{size_t(0x798),size_t(0x7a8),size_t(0x7b8)})if(!Readable(static_cast<unsigned char*>(controller)+offset,16)||Field<int>(controller,offset+8)!=0||Field<int>(controller,offset+12)!=0)empty=false;
 fprintf(log,"Verified real empty account UI gate: state=%d main-controller=%d all-three-arrays-empty=%d thread=%lu\n",before,controller!=nullptr,empty,GetCurrentThreadId());fflush(log);
 if(before!=1||!empty)return;
 // This is the native implementation reached by reflected ActiveGameState(gs).
 // Selecting.OnEnter performs its normal setup; never request Loading/InGame.
 reinterpret_cast<void(__fastcall*)(int)>(image+0x1127530)(2);
 fprintf(log,"Requested normal Selecting after verified empty list: before=%d after=%d; GUI not assumed\n",before,state());fflush(log);
}
}

