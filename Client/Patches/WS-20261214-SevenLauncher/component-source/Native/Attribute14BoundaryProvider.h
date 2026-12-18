#pragma once
#include "OwnedAttribute14.h"
#include "SceneBoundaryProvider.h"
namespace owned_attribute14_provider {
using owned_scene_provider::Registry;
using owned_scene_provider::Read;
using owned_canonical_roles::Memory;
using owned_attribute14::Metadata;
inline constexpr std::array<unsigned char,32> kRealloc{{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0xf1,0x48,0x8b,0x0d,0xc7,0xc1,0x51,0x02,0x41,0x8b,0xd8,0x8b,0xfa,0x48,0x85}};
inline constexpr std::array<unsigned char,120> kNotifySetter{{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x48,0x8b,0x89,0x1c,0x08,0x00,0x00,0x41,0x8b,0xf8,0x8b,0xf2,0x48,0x85,0xc9,0x74,0x47,0x48,0x8b,0x89,0x48,0x02,0x00,0x00,0xe8,0x61,0x59,0x99,0xff,0x48,0x85,0xc0,0x74,0x36,0x48,0x8b,0x8b,0x1c,0x08,0x00,0x00,0x48,0x85,0xc9,0x74,0x0f,0x48,0x8b,0x89,0x48,0x02,0x00,0x00,0xe8,0x44,0x59,0x99,0xff,0x48,0x8b,0xc8,0x48,0x8b,0x01,0x44,0x8b,0xc7,0x8b,0xd6,0xff,0x90,0x00,0x0b,0x00,0x00,0x44,0x8b,0xc7,0x8b,0xd6,0x48,0x8b,0xcb,0xe8,0x36,0xd2,0xff,0xff,0x48,0x8b,0x5c,0x24,0x30,0x48,0x8b,0x74,0x24,0x38,0x48,0x83,0xc4,0x20}};
inline constexpr std::array<unsigned char,32> kArraySetter{{0x48,0x8b,0x81,0x60,0x06,0x00,0x00,0x48,0x85,0xc0,0x74,0x14,0x85,0xd2,0x7e,0x10,0x3b,0x50,0x68,0x7d,0x0b,0x48,0x8b,0x40,0x60,0x48,0x63,0xca,0x44,0x89,0x04,0x88}};

template<std::size_t N> inline bool ExecutableSignature(unsigned char* image,std::uintptr_t rva,const std::array<unsigned char,N>& bytes){
    auto* at=image+rva;MEMORY_BASIC_INFORMATION m{};
    if(!VirtualQuery(at,&m,sizeof(m)) || m.State!=MEM_COMMIT ||
       !(m.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)) ||
       !Memory(at,N))return false;
    return std::memcmp(at,bytes.data(),N)==0;
}
// Every call revalidates code and the concrete Pawn virtual dispatch target.
inline bool Helpers(unsigned char* image,void* pawn){
    if(!image || image!=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr)) ||
       !ExecutableSignature(image,0x82190,kRealloc) ||
       !ExecutableSignature(image,0x11289a0,kNotifySetter) ||
       !ExecutableSignature(image,0x1268e60,kArraySetter) || !Memory(pawn,8))return false;
    auto* table=Read<unsigned char*>(pawn);
    return table && Memory(table+0xb00,8) && Read<void*>(table,0xb00)==image+0x1268e60;
}
class Attestor {
    unsigned char* image_;
    Registry registry_;
    bool packageVerified_=false;
    FILE* log_;
    void* cachedArray_=nullptr;void* cachedInner_=nullptr;void* cachedActorProperty_=nullptr;
    bool metadataReady_=false;
    bool Bad(const char* why){if(log_){fprintf(log_,"Attribute14 attestor reject: %s\n",why);fflush(log_);}return false;}
    // 00045 contains a fixed-size, uncompressed MMOGame.u member. Only
    // ASOpenSupportWeb's URL and its four length fields vary. Verify their
    // encoding and the entire rest of the archive against the release SHA256.
    bool SupportMenuPackage(const wchar_t* path){
        constexpr DWORD size=391868876;
        constexpr size_t entry=376416447, script=entry+15400955, serial=entry+555485;
        static constexpr unsigned char decode[256]={190,100,47,46,144,165,231,250,218,133,73,82,102,181,80,98,119,127,49,115,187,79,71,198,54,174,27,222,136,184,180,86,50,76,116,81,51,120,240,253,91,185,96,199,202,238,123,6,228,12,206,7,141,221,167,64,251,178,210,78,0,11,122,4,92,57,41,170,126,209,255,242,30,163,42,31,219,16,14,67,52,168,196,159,216,35,23,254,137,75,69,33,138,56,220,8,53,233,205,72,118,60,230,192,77,145,99,83,237,195,84,18,20,197,45,107,87,65,48,155,103,160,129,213,147,93,252,182,5,97,109,215,225,169,2,63,189,29,85,90,246,36,117,173,113,3,188,194,214,217,150,175,149,148,153,74,143,37,130,164,95,245,140,66,121,131,38,179,139,244,226,171,154,229,61,135,224,17,25,166,223,21,207,204,177,13,128,212,26,172,201,132,24,88,34,243,151,211,59,134,105,114,89,32,94,152,40,125,249,203,106,247,22,111,232,9,70,58,112,55,104,157,234,191,110,19,236,193,10,28,208,186,101,176,241,146,44,1,142,162,200,156,15,108,43,68,239,183,248,39,124,235,161,158,227,62};
        static constexpr unsigned char tail[20]={60,212,63,61,107,60,60,60,134,60,134,60,218,46,60,60,60,60,60,60};
        static constexpr unsigned char original[14]={60,60,60,60,65,60,60,60,114,60,60,60,91,60};
        HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)return false;
        LARGE_INTEGER length{};DWORD got=0;
        if(!GetFileSizeEx(f,&length)||length.QuadPart!=size){CloseHandle(f);return false;}
        std::vector<unsigned char> bytes(size);
        bool read=ReadFile(f,bytes.data(),size,&got,nullptr)&&got==size;
        CloseHandle(f);
        if(!read)return false;
        auto number=[&](size_t at,unsigned count){
            unsigned value=0;
            for(unsigned i=0;i<count;++i)value|=unsigned(decode[bytes[at+i]])<<(8*i);
            return value;
        };
        const unsigned n=number(serial,4)-87u;
        if(n<8||n>2048||number(script+40,4)!=36+n||number(script+44,4)!=24+n||number(script+54,2)!=12+n)return false;
        auto* url=bytes.data()+script+67;
        std::string value;
        for(unsigned i=0;i<n;++i){
            const auto c=decode[url[i]];
            if(c<33||c>126||c=='"')return false;
            value+=char(c);
        }
        if(value.rfind("https://",0)!=0&&value.rfind("http://",0)!=0)return false;
        if(memcmp(url+n,tail,sizeof(tail)))return false;
        for(unsigned i=n+20;i<2068;++i)if(decode[url[i]]!=0)return false;
        memcpy(bytes.data()+serial,original,4);
        memcpy(bytes.data()+script+40,original+4,8);
        memcpy(bytes.data()+script+54,original+12,2);
        memset(url,60,2048);
        memcpy(url+2048,tail,sizeof(tail));
        return owned_scene_provider::Hash(bytes.data(),bytes.size())=="44e009cc6371c810a309bef88be33d70edd2751c3e655ec2b9c8e66fe13fb4b4";
    }
    bool Package(){
        if(packageVerified_)return true;
        // The enum is from the Script package, not Config/00000.pak. Trusted
        // extraction current-char-attribute-enum.json proves E_cat_Total115.
        // v71/v72 changed only MountAD_C_01.upk. All 733 other package
        // members, including the attested MMOGame enum/code, were byte-identical.
        // Keep exact paired archive identities; unknown packages still fail shut.
        const auto package=owned_canonical_roles::ClientFile(L"MMOGame\\CookedPC\\00045.pak");
        packageVerified_=owned_scene_provider::FileHash(package.c_str(),376411392)==
          "e63275bf78013d0a65a80dfa754859fb3e6eeedca383f1f203c375a8928ee431" ||
          owned_scene_provider::FileHash(package.c_str(),376460991)==
          "372ab1f2961730a06c1b48b2d75f293faa1f4e0053d9148f3d4e520e923a04af" || SupportMenuPackage(package.c_str());
        return packageVerified_;
    }
    bool Property(void* p,std::wstring_view klass,unsigned off,unsigned size,unsigned dim){
        return registry_.Live(p) && registry_.ClassName(p)==klass && registry_.Readable(p,0xa0) &&
               registry_.Get<unsigned>(p,0x9c)==off && registry_.Get<unsigned>(p,0x7c)==size && registry_.Get<unsigned>(p,0x78)==dim;
    }
    bool Bindings(void* array,void* inner,void* attrs){
        if(registry_.Path(attrs)!=L"MMOGame.MMOActor.ActorAttributes" ||
           registry_.Path(array)!=L"MMOGame.ActorAttribute.AttributeList" ||
           registry_.Path(inner)!=L"MMOGame.ActorAttribute.AttributeList.AttributeList" ||
           !Property(attrs,L"ObjectProperty",0x660,8,1) ||
           !Property(array,L"ArrayProperty",0x60,16,1) || !Property(inner,L"IntProperty",0,4,1))return Bad("property ABI/registration/path");
        if(!registry_.Readable(array,0xc0) || registry_.Get<void*>(array,0xb8)!=inner || registry_.Get<void*>(inner,0x40)!=array)
            return Bad("ArrayProperty.Inner / inner.Outer identity");
        return true;
    }
public:
    explicit Attestor(unsigned char* image,FILE* log=nullptr):image_(image),registry_(image),log_(log){}
    bool Validate(std::span<const Metadata> expected){
        auto readPass=registry_.BeginReadPass();
        // Reject a caller-supplied weakened fieldset or altered guessed ABI.
        if(expected.size()!=owned_attribute14::kMetadata.size())return Bad("fieldset count");
        for(std::size_t i=0;i<expected.size();++i){const auto&a=expected[i];const auto&b=owned_attribute14::kMetadata[i];
            if(!a.path || !a.type || std::string_view(a.path)!=b.path || std::string_view(a.type)!=b.type || a.offset!=b.offset ||
               a.size!=b.size || a.dimension!=b.dimension)return Bad("fieldset content");}
        if(!registry_.Refresh() || !Package())return Bad("registry/package identity");
        if(metadataReady_)return Bindings(cachedArray_,cachedInner_,cachedActorProperty_);
        void* array=nullptr;void* inner=nullptr;void* attrs=nullptr;
        for(int i=0;i<registry_.count;++i){void* p=registry_.objects[i];if(!registry_.Live(p))continue;
            auto name=registry_.ObjectName(p);
            if(name!=L"AttributeList" && name!=L"ActorAttributes")continue;
            auto path=registry_.Path(p);
            if(path==L"MMOGame.ActorAttribute.AttributeList"){
                if(array)return Bad("duplicate array");array=p;
            }else if(path==L"MMOGame.ActorAttribute.AttributeList.AttributeList"){
                if(inner)return Bad("duplicate inner");inner=p;
            }else if(path==L"MMOGame.MMOActor.ActorAttributes"){
                if(attrs)return Bad("duplicate actor property");attrs=p;
            }
        }
        if(!Bindings(array,inner,attrs))return false;
        cachedArray_=array;cachedInner_=inner;cachedActorProperty_=attrs;metadataReady_=true;
        if(log_){fprintf(log_,"Attribute14 metadata initial scan verified 3 fields + Inner/Outer binding\n");fflush(log_);}
        return true;
    }
    bool Objects(void* facade,void* pawn,void* attributes){
        auto readPass=registry_.BeginReadPass();
        if(facade!=image_+0x3089c00 || !registry_.Refresh())return Bad("facade/registry");
        auto* c=Read<void*>(image_,0x3089c00+0x81c);
        return registry_.InstanceOfExact(c,L"MMOGame.MMOPlayerController") &&
            registry_.InstanceOfExact(pawn,L"MMOGame.MMOPlayer") &&
            registry_.InstanceOfExact(attributes,L"MMOGame.ActorAttribute") &&
            Read<void*>(c,0x248)==pawn && Read<void*>(pawn,0x660)==attributes;
    }
    bool NativeHelpers(void* pawn){return Helpers(image_,pawn);}
};
} // namespace owned_attribute14_provider
