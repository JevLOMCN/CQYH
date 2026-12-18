#pragma once
// Offline-authored candidate for the exact owned Shipping SHA below.
// Caller must supply current reflection and real backend/session proof.
#include "OwnedCanonicalRoles.h"
namespace owned_attribute14 {
using Bytes=owned_canonical_roles::Bytes;
using Array=owned_canonical_roles::Array;
using owned_canonical_roles::Memory;
using owned_canonical_roles::U16;
using owned_canonical_roles::U32;
inline constexpr int kAttributeCount=115; // Actual ServerEnum.ECHAR_ATTR_TYPE.E_cat_Total
inline constexpr const char* kShippingSha="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E";
struct Metadata {
    const char* path; const char* type;
    unsigned offset,size,dimension;
};
inline constexpr std::array<Metadata,4> kMetadata{{
    {"MMOGame.MMOActor.ActorAttributes","ObjectProperty",0x660,8,1},
    {"MMOGame.ActorAttribute.AttributeList","ArrayProperty",0x60,16,1},
    {"MMOGame.ActorAttribute.AttributeList.AttributeList","IntProperty",0,4,1},
    {"MMOGame.ServerEnum.ECHAR_ATTR_TYPE.E_cat_Total","EnumValue",115,0,1}
}};
inline bool Shared(unsigned id) {
    return id>=2&&id<=64; // Same-name native -> current Shipping enum, audited 63 fields.
}
struct Values { std::array<std::int32_t,kAttributeCount> value{}; };
inline bool Parse14(Bytes b,Values& out,std::string& why) {
    if(b.size()!=1413 || U16(b,0)!=14 || U16(b,2)!=1413 || U16(b,4)!=0){why="oldWS14 header";return false;}
    for(unsigned i=0;i<=200;++i) {
        auto off=6+i*7;
        if(b[off]!=i || U16(b,off+5)!=0){why="oldWS14 identity/reserved bytes";return false;}
        if(Shared(i))out.value[i]=static_cast<std::int32_t>(U32(b,off+1));
    }
    return true;
}
struct Boundary {
    std::uintptr_t imageBase=0; DWORD gameThreadId=0;
    std::function<bool()> currentOwnedDiagnostic;
    std::function<unsigned()> currentState; // Loading3 or InGame4 only
    std::function<bool(std::string_view)> attestShipping;
    // MUST compare actual UProperty classes, offsets, size, dimension AND array Inner.
    // Enum proof is the actual current package enum, not the old header.
    std::function<bool(std::span<const Metadata>)> attestCurrentMetadata;
    // Bind exact bytes to current authenticated backend account + selected role/epoch.
    std::function<bool(Bytes)> verifyRealBackendPayload;
    // Must attest true current Facade/MainController/Pawn/ActorAttributes identity.
    std::function<bool(void*,void*,void*)> attestLiveFacadePawnAttributes;
    // Verify current native setter11289A0 calls actual Pawn setter1268E60 and HUD notify;
    // allocator82190 is UE allocator, not CRT. Current metadata alone is insufficient.
    std::function<bool()> attestNativeHelpers;
};
struct Result { bool applied=false; std::string reason; unsigned notified=0; };
inline Result Apply14(const Boundary& c,void* facade,void* pawn,void* attrs,Bytes b) {
    Values values;std::string why;
    if(!Parse14(b,values,why))return {false,why,0};
    if(!c.imageBase || c.imageBase!=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) ||
       !c.gameThreadId || GetCurrentThreadId()!=c.gameThreadId ||
       !c.currentOwnedDiagnostic || !c.currentOwnedDiagnostic() || !c.currentState ||
       (c.currentState()!=3&&c.currentState()!=4) || !c.attestShipping || !c.attestShipping(kShippingSha) ||
       !c.attestCurrentMetadata || !c.attestCurrentMetadata(kMetadata) ||
       !c.verifyRealBackendPayload || !c.verifyRealBackendPayload(b) ||
       !c.attestLiveFacadePawnAttributes || !c.attestLiveFacadePawnAttributes(facade,pawn,attrs) ||
       !c.attestNativeHelpers || !c.attestNativeHelpers())return {false,"boundary/reflection/code/proof",0};
    if(!Memory(attrs,0x70,true) || !Memory(pawn,0x668))return {false,"object memory",0};
    void* actual=nullptr;std::memcpy(&actual,static_cast<std::uint8_t*>(pawn)+0x660,8);
    if(actual!=attrs)return {false,"Pawn.ActorAttributes identity",0};
    auto& list=*reinterpret_cast<Array*>(static_cast<std::uint8_t*>(attrs)+0x60);
    // Only canonical zero construction or already-exact native shape. Do not resize
    // unknown/nonempty arrays or replace externally-owned pointers.
    if(!list.data && list.count==0 && list.capacity==0) {
        using Realloc=void*(__fastcall*)(void*,std::uint32_t,std::uint32_t);
        const auto alloc=reinterpret_cast<Realloc>(c.imageBase+0x82190);
        auto* data=alloc(nullptr,kAttributeCount*sizeof(std::int32_t),8);
        if(!data)return {false,"UE allocation failed",0};
        std::memset(data,0,kAttributeCount*sizeof(std::int32_t));
        list.data=data;list.capacity=kAttributeCount;list.count=kAttributeCount;
    } else if(list.count!=kAttributeCount || list.capacity<kAttributeCount || list.capacity>4096 ||
              !Memory(list.data,std::size_t(list.capacity)*sizeof(std::int32_t),true)) {
        return {false,"unexpected preexisting native array shape",0};
    }
    using Setter=void(__fastcall*)(void*,int,int);
    const auto setter=reinterpret_cast<Setter>(c.imageBase+0x11289a0);
    unsigned n=0;
    for(unsigned id=2;id<kAttributeCount;++id)if(Shared(id)){setter(facade,int(id),values.value[id]);++n;}
    // Unknown nonshared IDs are never copied by numeric coincidence; existing ones
    // remain intact. Current HP/MP are separate: wait for genuine LoadFinish 78/79.
    return {true,"native storage + normal notification applied; HP/MP await genuine sync",n};
}
// Transport-only remap of exact oldWS HP/MP; call current native receive dispatcher
// once, and suppress the old duplicate. Never use these to fabricate current HP/MP.
inline bool TranslateVitals(Bytes b,std::vector<std::uint8_t>& out) {
    if(b.size()==14 && U16(b,0)==78) {
        if(!U32(b,2) || static_cast<std::int32_t>(U32(b,6))<0 || static_cast<std::int32_t>(U32(b,10))<0 ||
           U32(b,6)>U32(b,10))return false;
        out.assign(b.begin(),b.end());out[0]=79;return true;
    }
    if(b.size()==6 && U16(b,0)==79) {
        if(static_cast<std::int32_t>(U32(b,2))<0)return false;
        out.assign(b.begin(),b.end());out[0]=80;return true;
    }
    return false;
}
} // namespace owned_attribute14
