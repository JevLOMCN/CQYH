#pragma once
#include "OwnedMallDefault.h"
#include "OwnedSceneBegin.h"
#include "SceneMapCatalog.generated.h"
#include <bcrypt.h>
#include <cstdio>
#include <cwctype>
#include <unordered_map>
#include <set>
#include <map>
#pragma comment(lib,"bcrypt.lib")

// Private compileable provider. No network envelope parsing and no target startup.
namespace owned_scene_provider {
using owned_canonical_roles::Memory;
using owned_scene_begin::Begin;
using owned_scene_begin::Bytes;
using owned_scene_begin::Field;
using owned_scene_begin::Function;

inline std::string Hash(const unsigned char* p,std::size_t n) {
    if (n>0xffffffffu) return {};
    BCRYPT_ALG_HANDLE alg=nullptr; BCRYPT_HASH_HANDLE hash=nullptr;
    DWORD objectSize=0,got=0; std::string result;
    if (BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0) return {};
    if (BCryptGetProperty(alg,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&objectSize),4,&got,0)>=0) {
        std::vector<unsigned char> object(objectSize); unsigned char digest[32]{};
        if (BCryptCreateHash(alg,&hash,object.data(),objectSize,nullptr,0,0)>=0) {
            if (BCryptHashData(hash,const_cast<PUCHAR>(p),ULONG(n),0)>=0 && BCryptFinishHash(hash,digest,32,0)>=0) {
                constexpr char hex[]="0123456789abcdef";
                for(auto b:digest) { result+=hex[b>>4]; result+=hex[b&15]; }
            }
            BCryptDestroyHash(hash);
        }
    }
    BCryptCloseAlgorithmProvider(alg,0); return result;
}
inline std::string FileHash(const wchar_t* path,std::uint64_t expectedSize) {
    HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (file==INVALID_HANDLE_VALUE) return {};
    LARGE_INTEGER size{}; DWORD got=0; std::string result;
    if (GetFileSizeEx(file,&size) && std::uint64_t(size.QuadPart)==expectedSize && expectedSize<=0xffffffffu) {
        std::vector<unsigned char> data(static_cast<std::size_t>(expectedSize));
        if (ReadFile(file,data.data(),DWORD(data.size()),&got,nullptr) && got==data.size()) result=Hash(data.data(),data.size());
    }
    CloseHandle(file); return result;
}
inline std::wstring Lower(std::wstring s) { for(auto& c:s)c=wchar_t(towlower(c)); return s; }
inline std::wstring WideAscii(std::string_view s) { return {s.begin(),s.end()}; }
template<class T> inline T Read(const void* p,std::size_t offset=0) {
    T value{}; if(!p)return value; const auto* at=static_cast<const unsigned char*>(p)+offset;
    if (Memory(at,sizeof(T))) std::memcpy(&value,at,sizeof(T)); return value;
}

// Current observed UObject/GNames schema. Unlike the role bridge, it never
// restricts fields to MMOPlayerController. Exact-schema matches reuse only the
// lookup results; every pointer/layout/ABI is revalidated without a full scan.
class Registry {
    unsigned char* image_{}; void** names_{}; int namesCount_{};
    std::unordered_map<int,std::wstring> namesCache_;
    std::unordered_map<int,const void*> nameEntries_;
    std::map<std::uintptr_t,std::uintptr_t> readableRegions_;
    unsigned passDepth_=0;
public:
    void** objects{}; int count{};
    explicit Registry(unsigned char* image):image_(image){}
    class ReadPass {
        Registry* owner_;
    public:
        explicit ReadPass(Registry& r):owner_(&r){if(!r.passDepth_++)r.readableRegions_.clear();}
        ReadPass(const ReadPass&)=delete;ReadPass& operator=(const ReadPass&)=delete;
        ~ReadPass(){if(!--owner_->passDepth_)owner_->readableRegions_.clear();}
    };
    ReadPass BeginReadPass(){return ReadPass(*this);}
    bool Readable(const void* p,std::size_t bytes) {
        const auto at=reinterpret_cast<std::uintptr_t>(p);
        if(!p || bytes>UINTPTR_MAX-at)return false;
        if(!passDepth_)return Memory(p,bytes); // No cache outside an explicit read pass.
        const auto stop=at+bytes;auto cursor=at;
        while(cursor<stop){
            auto hit=readableRegions_.upper_bound(cursor);
            if(hit!=readableRegions_.begin()){--hit;if(cursor>=hit->first && cursor<hit->second){cursor=(std::min)(stop,hit->second);continue;}}
            MEMORY_BASIC_INFORMATION r{};
            if(!VirtualQuery(reinterpret_cast<void*>(cursor),&r,sizeof(r)) || r.State!=MEM_COMMIT ||
               (r.Protect&(PAGE_NOACCESS|PAGE_GUARD)))return false;
            const auto base=reinterpret_cast<std::uintptr_t>(r.BaseAddress);
            if(r.RegionSize>UINTPTR_MAX-base)return false;
            const auto end=base+r.RegionSize;if(end<=cursor)return false;
            readableRegions_[base]=end;cursor=(std::min)(stop,end);
        }
        return true;
    }
    template<class T> T Get(const void* p,std::size_t offset=0) {
        T value{};if(!p)return value;
        const auto at=reinterpret_cast<std::uintptr_t>(p);if(offset>UINTPTR_MAX-at)return value;
        const auto* q=reinterpret_cast<const void*>(at+offset);
        if(Readable(q,sizeof(T)))std::memcpy(&value,q,sizeof(T));return value;
    }
    bool Refresh() {
        // Refresh never carries a page-permission assertion from an older pass.
        readableRegions_.clear();
        auto* names=Get<void**>(image_,0x2659bb0); int nc=Get<int>(image_,0x2659bb8);
        objects=Get<void**>(image_,0x26d9cd8); count=Get<int>(image_,0x26d9ce0);
        if (nc<1 || nc>4000000 || count<100 || count>2000000 ||
            !Readable(names,std::size_t(nc)*8) || !Readable(objects,std::size_t(count)*8)) return false;
        if (names_!=names || namesCount_!=nc){namesCache_.clear();nameEntries_.clear();}
        names_=names; namesCount_=nc; return Name(0)==L"None";
    }
    std::wstring Name(int i) {
        if (i<0 || i>=namesCount_ || !Readable(names_+i,8)) return {};
        const auto* entry=static_cast<const unsigned char*>(names_[i]);
        const auto hit=namesCache_.find(i);const auto ei=nameEntries_.find(i);
        if(hit!=namesCache_.end() && ei!=nameEntries_.end() && ei->second==entry)return hit->second;
        if (!Readable(entry,0x15)) return {};
        const bool wide=(Get<unsigned>(entry,8)&1)!=0;
        std::wstring s;unsigned n=0;
        while(n<512) {
            const auto* at=entry+0x14+n*(wide?2:1);
            if(!Readable(at,wide?2:1))return {};
            std::uintptr_t end=0;
            if(passDepth_){auto r=readableRegions_.upper_bound(reinterpret_cast<std::uintptr_t>(at));if(r==readableRegions_.begin())return {};--r;end=r->second;}
            else {MEMORY_BASIC_INFORMATION r{};if(!VirtualQuery(at,&r,sizeof(r)) || r.State!=MEM_COMMIT ||
                (r.Protect&(PAGE_GUARD|PAGE_NOACCESS)))return {};end=reinterpret_cast<std::uintptr_t>(r.BaseAddress)+r.RegionSize;}
            const auto span=(std::min<std::size_t>)(512-n,(end-reinterpret_cast<std::uintptr_t>(at))/(wide?2:1));
            if(!span)return {};
            for(std::size_t j=0;j<span;++j,++n){wchar_t c=0;
                if(wide)std::memcpy(&c,at+j*2,2);else c=wchar_t(at[j]);
                if(!c){nameEntries_[i]=entry;return namesCache_[i]=s;}s+=c;
            }
        }
        return {};
    }
    bool Live(void* p) {
        if (!Readable(p,0x60)) return false;
        // Read the already-proven complete UObject prefix locally.
        int i=0;std::memcpy(&i,static_cast<unsigned char*>(p)+0x38,4);
        return i>=0 && i<count && Readable(objects+i,8) && objects[i]==p;
    }
    std::wstring ObjectName(void* p) {
        if(!Live(p))return {};int id=0;std::memcpy(&id,static_cast<unsigned char*>(p)+0x48,4);return Name(id);
    }
    std::wstring Path(void* p) {
        std::wstring result; std::set<void*> seen;
        for(unsigned depth=0;p && depth<32;++depth) {
            if (!Live(p) || !seen.insert(p).second) return {};
            const auto name=ObjectName(p); if(name.empty())return {};
            result=result.empty()?name:name+L"."+result; p=Get<void*>(p,0x40);
        }
        return p?std::wstring{}:result;
    }
    std::wstring ClassName(void* p) { return Live(p)?ObjectName(Get<void*>(p,0x50)):std::wstring{}; }
    bool InstanceOfExact(void* p,std::wstring_view expectedClassPath) {
        if (!Live(p)) return false;const auto name=ObjectName(p);
        if (name.empty() || name.rfind(L"Default__",0)==0) return false;
        return Lower(Path(Get<void*>(p,0x50)))==Lower(std::wstring(expectedClassPath));
    }
};

class SceneMetadata {
    Registry registry_;
    struct VerifiedFunction {void* object; std::uint32_t flags,params,ret,native;};
    std::unordered_map<std::wstring,VerifiedFunction> functions_;
    unsigned char* image_{};
    FILE* log_{};
    struct CachedField {std::string path;std::uint32_t offset,size,dimension;void* object;};
    struct CachedFunction {std::string path;std::uint32_t params,ret,native,flags;};
    std::vector<CachedField> cachedFields_;
    std::vector<CachedFunction> cachedFunctions_;
    std::array<void*,3> cachedParams_{};
    bool schemaReady_=false;
    inline static constexpr const wchar_t* kParamPaths[]={
        L"mmogame.mmoactor.setactorlevel.level",
        L"mmogame.actorattribute.sethp.val",
        L"mmogame.actorattribute.setmp.val"
    };
    bool SameSchema(std::span<const Field> fields,std::span<const Function> functions) const {
        if(!schemaReady_ || fields.size()!=cachedFields_.size() || functions.size()!=cachedFunctions_.size())return false;
        for(std::size_t n=0;n<fields.size();++n) {
            const auto& a=fields[n];const auto& b=cachedFields_[n];
            if(!a.path || b.path!=a.path || b.offset!=a.offset || b.size!=a.size || b.dimension!=a.dimension)return false;
        }
        for(std::size_t n=0;n<functions.size();++n) {
            const auto& a=functions[n];const auto& b=cachedFunctions_[n];
            if(!a.path || b.path!=a.path || b.params!=a.paramsSize || b.ret!=a.returnOffset ||
                b.native!=a.nativeRva || b.flags!=a.functionFlags)return false;
        }
        return true;
    }
    bool CachedFieldValid(const CachedField& e) {
        auto* object=e.object;
        if(!registry_.Live(object) || Lower(registry_.Path(object))!=Lower(WideAscii(e.path)))return false;
        const auto klass=registry_.ClassName(object);
        if(klass!=ExpectedFieldClass(e.path))return false;
        if(klass==L"ScriptStruct")return registry_.Readable(object,0x9c) && registry_.Get<int>(object,0x98)==int(e.size);
        return registry_.Readable(object,0xa0) && registry_.Get<int>(object,0x9c)==int(e.offset) &&
            registry_.Get<int>(object,0x7c)==int(e.size) && registry_.Get<int>(object,0x78)==int(e.dimension);
    }
    bool RevalidateCached() {
        // No GObjects scan: each cached pointer must STILL be registered with its
        // exact path/class/layout. Never accept merely because schema once passed.
        for(const auto& f:cachedFields_)if(!CachedFieldValid(f))return false;
        for(const auto& f:cachedFunctions_)if(!FunctionObject(WideAscii(f.path)))return false;
        for(unsigned n=0;n<3;++n) {
            auto* p=cachedParams_[n];
            if(!registry_.Live(p) || !registry_.Readable(p,0xa0) || Lower(registry_.Path(p))!=kParamPaths[n] ||
                registry_.ClassName(p)!=L"IntProperty" || registry_.Get<int>(p,0x9c)!=0 ||
                registry_.Get<int>(p,0x7c)!=4 || registry_.Get<int>(p,0x78)!=1)return false;
        }
        return true;
    }
    static std::wstring ExpectedFieldClass(std::string_view path) {
        if(path=="Engine.Controller.Pawn" || path=="MMOGame.MMOActor.ActorAttributes") return L"ObjectProperty";
        if(path=="MMOGame.ActorAttribute.LevelAttributes") return L"StructProperty";
        if(path=="MMOGame.ActorAttribute.LevelAttribute") return L"ScriptStruct";
        if(path=="MMOGame.MMOActor.GetCollisionHeight.ReturnValue") return L"FloatProperty";
        if(path=="MMOGame.ActorAttribute.ClassType" || path=="MMOGame.ActorAttribute.GenderType" ||
            path=="MMOGame.ActorAttribute.PkMode") return L"ByteProperty";
        return L"IntProperty";
    }
public:
    explicit SceneMetadata(unsigned char* image,FILE* log):registry_(image),image_(image),log_(log){}
    bool Validate(std::span<const Field> fields,std::span<const Function> functions) {
        auto readPass=registry_.BeginReadPass();
        if (!registry_.Refresh()) return false;
        if(SameSchema(fields,functions)) {
            const bool valid=RevalidateCached();
            if(!valid && log_){fprintf(log_,"SceneMetadata cached object/layout revalidation rejected\n");fflush(log_);}
            return valid; // Invalid same-schema cache fails closed; never silently rescan.
        }
        // First use or an EXACTLY different field/function set gets a fresh full
        // scan. A different count/path/offset/size/dimension/ABI cannot reuse success.
        schemaReady_=false;functions_.clear();cachedFields_.clear();cachedFunctions_.clear();cachedParams_.fill(nullptr);
        std::vector<void*> matchedFields(fields.size());
        std::array<void*,3> matchedParams{};
        std::unordered_map<std::wstring,std::size_t> fieldPaths,functionPaths;
        std::set<std::wstring> tails;
        std::vector<bool> seenField(fields.size()),seenFunction(functions.size());
        for(std::size_t i=0;i<fields.size();++i) {
            if(!fields[i].path)return false;
            auto path=Lower(WideAscii(fields[i].path));
            if(!fieldPaths.emplace(path,i).second)return false;
            tails.insert(path.substr(path.find_last_of(L'.')+1));
        }
        for(std::size_t i=0;i<functions.size();++i) {
            if(!functions[i].path)return false;
            auto path=Lower(WideAscii(functions[i].path));
            if(!functionPaths.emplace(path,i).second)return false;
            tails.insert(path.substr(path.find_last_of(L'.')+1));
        }
        // Current ScriptText and retained metadata establish the 4-byte scalar
        // parameter shape. Parameter names are case-insensitive FNames.
        struct Param {const wchar_t* path;const wchar_t* klass;};
        const Param params[]={
            {kParamPaths[0],L"IntProperty"},
            {kParamPaths[1],L"IntProperty"},
            {kParamPaths[2],L"IntProperty"}
        };
        unsigned paramsSeen=0; tails.insert(L"level");tails.insert(L"val");
        for(int i=0;i<registry_.count;++i) {
            void* object=registry_.objects[i]; if(!registry_.Live(object))continue;
            const auto shortName=Lower(registry_.ObjectName(object));
            if(!tails.contains(shortName))continue;
            const auto path=Lower(registry_.Path(object)); const auto klass=registry_.ClassName(object);
            if(auto f=fieldPaths.find(path);f!=fieldPaths.end()) {
                const auto n=f->second; const auto& e=fields[n];
                if(seenField[n] || klass!=ExpectedFieldClass(e.path))return false;
                if(klass==L"ScriptStruct") seenField[n]=registry_.Readable(object,0x9c)&&registry_.Get<int>(object,0x98)==int(e.size);
                else seenField[n]=registry_.Readable(object,0xa0)&&registry_.Get<int>(object,0x9c)==int(e.offset)&&
                    registry_.Get<int>(object,0x7c)==int(e.size)&&registry_.Get<int>(object,0x78)==int(e.dimension);
                if(!seenField[n])return false;
                matchedFields[n]=object;
            }
            if(auto f=functionPaths.find(path);f!=functionPaths.end()) {
                const auto n=f->second; const auto& e=functions[n];
                if(seenFunction[n] || klass!=L"Function" || !registry_.Readable(object,0x108))return false;
                seenFunction[n]=registry_.Get<unsigned>(object,0xe0)==e.functionFlags &&
                    registry_.Get<unsigned short>(object,0xf2)==e.paramsSize && registry_.Get<unsigned short>(object,0xf4)==e.returnOffset &&
                    registry_.Get<void*>(object,0x100)==image_+e.nativeRva;
                if(seenFunction[n])functions_.emplace(path,VerifiedFunction{object,e.functionFlags,e.paramsSize,e.returnOffset,e.nativeRva});
            }
            for(unsigned n=0;n<3;++n) if(path==params[n].path) {
                if((paramsSeen&(1u<<n)) || klass!=params[n].klass || !registry_.Readable(object,0xa0) ||
                    registry_.Get<int>(object,0x9c)!=0 || registry_.Get<int>(object,0x7c)!=4 || registry_.Get<int>(object,0x78)!=1)return false;
                paramsSeen|=1u<<n;matchedParams[n]=object;
            }
        }
        for(std::size_t i=0;i<seenField.size();++i) if(!seenField[i]) {
            if(log_){fprintf(log_,"SceneMetadata missing/rejected field: %s\n",fields[i].path);fflush(log_);}return false;
        }
        for(std::size_t i=0;i<seenFunction.size();++i) if(!seenFunction[i]) {
            if(log_){fprintf(log_,"SceneMetadata missing/rejected function: %s\n",functions[i].path);fflush(log_);}return false;
        }
        if(paramsSeen!=7)return false;
        for(std::size_t n=0;n<fields.size();++n) {
            const auto& f=fields[n];cachedFields_.push_back({f.path,f.offset,f.size,f.dimension,matchedFields[n]});
        }
        for(const auto& f:functions)cachedFunctions_.push_back({f.path,f.paramsSize,f.returnOffset,f.nativeRva,f.functionFlags});
        cachedParams_=matchedParams;schemaReady_=true;
        if(log_){fprintf(log_,"SceneMetadata initial/full scan verified %zu fields, %zu functions and 3 params\n",fields.size(),functions.size());fflush(log_);}
        return true;
    }
    bool Objects(void* controller,void* pawn,void* attributes) {
        auto readPass=registry_.BeginReadPass();
        return Memory(controller,2556,true) && Memory(pawn,2736,true) && Memory(attributes,448,true) &&
            registry_.Refresh() && registry_.InstanceOfExact(controller,L"MMOGame.MMOPlayerController") &&
            registry_.InstanceOfExact(pawn,L"MMOGame.MMOPlayer") &&
            registry_.InstanceOfExact(attributes,L"MMOGame.ActorAttribute") &&
            registry_.Get<void*>(image_,0x3089c00+0x81c)==controller &&
            registry_.Get<void*>(controller,584)==pawn && registry_.Get<void*>(pawn,1632)==attributes;
    }
    bool HasFunctions() const { return functions_.size()==4; }
    void* FunctionObject(std::wstring_view path) {
        auto readPass=registry_.BeginReadPass();
        auto i=functions_.find(Lower(std::wstring(path)));
        if(i==functions_.end() || !registry_.Refresh())return nullptr;
        const auto& e=i->second;auto* object=e.object;
        if(!registry_.Live(object) || !registry_.Readable(object,0x108) ||
            Lower(registry_.Path(object))!=Lower(std::wstring(path)) || registry_.ClassName(object)!=L"Function" ||
            registry_.Get<unsigned>(object,0xe0)!=e.flags || registry_.Get<unsigned short>(object,0xf2)!=e.params ||
            registry_.Get<unsigned short>(object,0xf4)!=e.ret || registry_.Get<void*>(object,0x100)!=image_+e.native)return nullptr;
        return object;
    }
};

// Parent layer owns signature-envelope verification and accepted selection epoch.
// These are the only protocol-specific callbacks the provider cannot derive from
// UObject reflection. They must bind to the exact verified OWNSCNE1 body.
struct Host {
    DWORD messageThread=0;
    FILE* log=nullptr;
    std::function<bool()> ownedSession;
    std::function<std::uint32_t()> selectedRole;
    std::function<std::uint64_t()> selectedEpoch;
    std::function<bool(Bytes,const Begin&,std::uint64_t)> verifiedBackendBody;
    std::function<bool(std::uint32_t)> realBackendNoHero;
};

class Provider {
    Host host_;
    unsigned char* image_=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
    SceneMetadata metadata_;
    bool moduleVerified_=false,mapVerified_=false;
    std::string moduleKey_;
    std::uint64_t acceptedEpoch_=0;
    Begin accepted_{};
    using ProcessEvent=void(__fastcall*)(void*,void*,void*,void*);
    bool Sig(std::uintptr_t rva,const std::array<unsigned char,16>& bytes) const {
        return Memory(image_+rva,16) && !std::memcmp(image_+rva,bytes.data(),16);
    }
    bool ProcessEventSignature() const;
    bool OnOwnedThread() const {
        return host_.messageThread && host_.messageThread==GetCurrentThreadId() && host_.ownedSession && host_.ownedSession();
    }
    bool Module(std::string_view disk,std::string_view text) {
        const std::string key=std::string(disk)+"/"+std::string(text);
        if(moduleVerified_ && moduleKey_==key)return true;
        moduleVerified_=false;moduleKey_=key;
        wchar_t path[32768]{};
        if(!GetModuleFileNameW(nullptr,path,32768) ||
            _wcsicmp(path,owned_canonical_roles::ClientFile(L"Binaries\\Win64\\MMOGame-Win64-Shipping.exe").c_str()))return false;
        if(FileHash(path,46395768)!=disk || !Memory(image_+0x1000,26407372) ||
            !owned_mall_default::MatchesCodeHash(Hash(image_+0x1000,26407372),text))return false;
        moduleVerified_=true;return true;
    }
    bool MapCatalog() {
        if(mapVerified_)return true;
        // The owned helper verified scene.txt against this compiled catalogue before launch.
        // Keep exact on-disk package hashing, allowing sanctioned member-only updates.
        char sha[65]{}, bytes[32]{};
        const auto shaLen=GetEnvironmentVariableA("CQYH_SWVEN_CONFIG_PAK_SHA256",sha,65);
        const auto bytesLen=GetEnvironmentVariableA("CQYH_SWVEN_CONFIG_PAK_BYTES",bytes,32);
        if(shaLen==64 && bytesLen>0 && bytesLen<32) {
            bool valid=true;for(unsigned i=0;i<64;++i)if(!((sha[i]>='0'&&sha[i]<='9')||(sha[i]>='a'&&sha[i]<='f')))valid=false;
            unsigned long long size=0;for(unsigned i=0;i<bytesLen;++i){if(bytes[i]<'0'||bytes[i]>'9'||size>10000000000ULL){valid=false;break;}size=size*10+(bytes[i]-'0');}
            mapVerified_=valid && size>0 && FileHash(owned_canonical_roles::ClientFile(L"MMOGame\\Config\\00000.pak").c_str(),size)==sha;
        } else mapVerified_=FileHash(owned_canonical_roles::ClientFile(L"MMOGame\\Config\\00000.pak").c_str(),26805662)==kConfigPakSha256;
        return mapVerified_;
    }
    bool CurrentObjects(void* controller,void* pawn,void* attributes) {
        return OnOwnedThread() && acceptedEpoch_ && host_.selectedEpoch && host_.selectedEpoch()==acceptedEpoch_ &&
            host_.selectedRole && host_.selectedRole()==accepted_.role && accepted_.role &&
            metadata_.Objects(controller,pawn,attributes) &&
            (Read<unsigned>(pawn,2728)==0 || Read<unsigned>(pawn,2728)==accepted_.role) &&
            Read<unsigned>(pawn,2732)==0;
    }
    bool InvokeReady(void* pawn,void* attributes) {
        auto* controller=Read<void*>(image_,0x3089c00+0x81c);
        return CurrentObjects(controller,pawn,attributes) && metadata_.HasFunctions() && ProcessEventSignature() &&
            Function(L"MMOGame.MMOActor.GetCollisionHeight") && Function(L"MMOGame.MMOActor.SetActorLevel") &&
            Function(L"MMOGame.ActorAttribute.SetHP") && Function(L"MMOGame.ActorAttribute.SetMP");
    }
    void* Function(std::wstring_view name) { return metadata_.FunctionObject(name); }
    bool Collision(void* pawn,float& height) {
        auto* attributes=Read<void*>(pawn,1632);
        if(!InvokeReady(pawn,attributes))return false;
        auto* function=Function(L"MMOGame.MMOActor.GetCollisionHeight");if(!function)return false;
        struct Params {float value=0;} p;
        reinterpret_cast<ProcessEvent>(image_+0xb98e0)(pawn,function,&p,&p.value);
        height=p.value;return std::isfinite(height) && height>0;
    }
    void SetScalar(void* receiver,std::int32_t value,bool actor,const wchar_t* method) {
        // Boundary checked before commit; enforce it here as well. A changed
        // receiver/function is never called merely because an old cache passed.
        auto* controller=Read<void*>(image_,0x3089c00+0x81c);
        auto* pawn=Read<void*>(controller,584);auto* attributes=Read<void*>(pawn,1632);
        if(!InvokeReady(pawn,attributes) || receiver!=(actor?pawn:attributes)) {
            if(host_.log){fprintf(host_.log,"Scene setter rejected changed object/session boundary\n");fflush(host_.log);}return;
        }
        auto* function=Function(method);if(!function) {
            if(host_.log){fprintf(host_.log,"Scene setter rejected changed UFunction\n");fflush(host_.log);}return;
        }
        struct Params {std::int32_t value;} p{value};
        reinterpret_cast<ProcessEvent>(image_+0xb98e0)(receiver,function,&p,nullptr);
    }
public:
    explicit Provider(Host h):host_(std::move(h)),metadata_(image_,host_.log){}
    bool AuthoritativeDestinationKnown(unsigned map){return OnOwnedThread()&&MapCatalog()&&KnownScene(map);}
    owned_scene_begin::Boundary Make() {
        owned_scene_begin::Boundary b;
        b.imageBase=reinterpret_cast<std::uintptr_t>(image_);b.gameThreadId=host_.messageThread;
        b.isCurrentOwnedDiagnosticSession=[this]{return OnOwnedThread();};
        b.currentState=[this]{
            const unsigned char sig[]={0x8b,0x05,0x0a,0x0c,0x18,0x02,0xc3};
            if(!Memory(image_+0x10ebd70,7) || std::memcmp(image_+0x10ebd70,sig,7))return ~0u;
            return Read<unsigned>(image_,0x326c980);
        };
        b.selectedRoleId=[this]{return host_.selectedRole?host_.selectedRole():0;};
        b.selectedRequestEpoch=[this]{return host_.selectedEpoch?host_.selectedEpoch():0;};
        b.attestModule=[this](auto disk,auto text){return Module(disk,text);};
        b.attestMetadata=[this](auto fields,auto functions){return metadata_.Validate(fields,functions);};
        b.verifyRealBackendProof=[this](Bytes body,const Begin& value,std::uint64_t epoch){
            acceptedEpoch_=0;
            if(!OnOwnedThread() || !host_.verifiedBackendBody || !host_.selectedRole || !host_.selectedEpoch ||
                host_.selectedRole()!=value.role || host_.selectedEpoch()!=epoch || !host_.verifiedBackendBody(body,value,epoch))return false;
            accepted_=value;acceptedEpoch_=epoch;return true;
        };
        b.backendConfirmsNoHero=[this](auto role){return acceptedEpoch_ && role==accepted_.role &&
            host_.realBackendNoHero && host_.realBackendNoHero(role);};
        b.actualClientMapPointExists=[this](auto map,auto x,auto y,auto z){
            // This proves EXISTENCE + exact signed backend point binding, not
            // navigation. Normal Teleport/loader retains point processing.
            return acceptedEpoch_ && host_.selectedEpoch && host_.selectedEpoch()==acceptedEpoch_ &&
                map==accepted_.mapTemplate && x==accepted_.x && y==accepted_.y && z==accepted_.z &&
                MapCatalog() && KnownScene(map) &&
                std::isfinite(owned_scene_begin::Foot(accepted_).x) && std::isfinite(owned_scene_begin::Foot(accepted_).y);
        };
        b.attestLiveControllerPawnAttributes=[this](auto c,auto p,auto a){return CurrentObjects(c,p,a);};
        b.canRegisterAndTeleport=[this](auto facade,auto pawn){
            auto* c=Read<void*>(image_,0x3089c00+0x81c);auto* a=Read<void*>(pawn,1632);
            // Actual AddMainCharacter machine code immediately dereferences
            // facade+85c then head+8. Check only those proven required reads;
            // do not invent tree balancing/emptiness/navigation requirements.
            auto* head=Read<void*>(facade,0x85c);auto* parent=Read<void*>(head,8);
            return facade==image_+0x3089c00 && CurrentObjects(c,pawn,a) &&
                Memory(head,0x22) && Memory(parent,0x22);
        };
        b.canInvokeReflectedMethods=[this](auto p,auto a){return InvokeReady(p,a);};
        b.getActualCollisionHeight=[this](auto p,float& h){return Collision(p,h);};
        b.setActorLevel=[this](auto p,auto value){SetScalar(p,value,true,L"MMOGame.MMOActor.SetActorLevel");};
        b.setHP=[this](auto a,auto value){SetScalar(a,value,false,L"MMOGame.ActorAttribute.SetHP");};
        b.setMP=[this](auto a,auto value){SetScalar(a,value,false,L"MMOGame.ActorAttribute.SetMP");};
        return b;
    }
};

inline bool Provider::ProcessEventSignature() const {
    return Sig(0xb98e0, {0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0xb0,0x00,0x00,0x00,0x48,0x8d,0x6c});
}
} // namespace owned_scene_provider
