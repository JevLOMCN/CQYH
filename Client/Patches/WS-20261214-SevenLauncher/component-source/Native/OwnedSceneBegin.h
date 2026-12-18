#pragma once
// Private bounded diagnostic candidate; no VM layout guesses, no forced InGame.
#include "OwnedCanonicalRoles.h"
#include <cmath>
#include <utility>

namespace owned_scene_begin {
using Bytes = owned_canonical_roles::Bytes;
using Field = owned_canonical_roles::Field;
using owned_canonical_roles::Memory;
using owned_canonical_roles::U16;
using owned_canonical_roles::U32;

struct Vec3 { float x=0, y=0, z=0; };
static_assert(sizeof(Vec3)==12);
struct Begin {
    std::uint64_t exp=0, maxExp=0;
    std::uint32_t role=0, mapTemplate=0, extraExp=0, serverTime=0;
    std::int32_t pkValue=0;
    std::uint16_t x=0,y=0,z=0,direction=0,maxLevel=0;
    std::uint8_t career=0,sex=0,level=0,pkMode=0;
};
enum class Code { Applied, AlreadyApplied, Rejected };
struct Result {
    Code code=Code::Rejected;
    std::string reason;
    Begin source{};
    Vec3 clientCenter{};
    bool attributeList14StillRequired=true;
};
struct Function {
    const char* path;
    std::uint32_t paramsSize, returnOffset, nativeRva;
    std::uint32_t functionFlags=132096;
};
inline constexpr std::array<Field,18> kFields{{
    {"Engine.Controller.Pawn",584,8,1},
    {"MMOGame.MMOPlayerController.PawnServerId",2552,4,1},
    {"MMOGame.MMOActor.ServerID",2728,4,1},
    {"MMOGame.MMOActor.ServerHeroID",2732,4,1},
    {"MMOGame.MMOActor.ActorAttributes",1632,8,1},
    {"MMOGame.ActorAttribute.ClassType",139,1,1},
    {"MMOGame.ActorAttribute.GenderType",140,1,1},
    {"MMOGame.ActorAttribute.PkMode",136,1,1},
    {"MMOGame.ActorAttribute.PkValue",144,4,1},
    {"MMOGame.ActorAttribute.LevelAttributes",316,24,1},
    {"MMOGame.ActorAttribute.LevelAttribute",0,24,1},
    {"MMOGame.ActorAttribute.LevelAttribute.Level",0,4,1},
    {"MMOGame.ActorAttribute.LevelAttribute.maxLevel",4,4,1},
    {"MMOGame.ActorAttribute.LevelAttribute.CurrentExp",8,4,1},
    {"MMOGame.ActorAttribute.LevelAttribute.MaxExp",12,4,1},
    {"MMOGame.ActorAttribute.LevelAttribute.CurrentExp_HI",16,4,1},
    {"MMOGame.ActorAttribute.LevelAttribute.MaxExp_HI",20,4,1},
    {"MMOGame.MMOActor.GetCollisionHeight.ReturnValue",0,4,1}
}};
inline constexpr std::array<Function,4> kFunctions{{
    {"MMOGame.MMOActor.GetCollisionHeight",4,0,0x415d30},
    {"MMOGame.MMOActor.SetActorLevel",4,0xffff,0x11e27a0},
    {"MMOGame.ActorAttribute.SetHP",4,0xffff,0x11dadb0},
    {"MMOGame.ActorAttribute.SetMP",4,0xffff,0x11dafd0}
}};

// Providers must validate REAL current reflected objects/functions. No callback
// may silently substitute guessed offsets, fixed collision height, or a new role.
struct Boundary {
    std::uintptr_t imageBase=0;
    DWORD gameThreadId=0;
    std::function<bool()> isCurrentOwnedDiagnosticSession;
    std::function<unsigned()> currentState; // Only Selecting2 / Loading3.
    std::function<std::uint32_t()> selectedRoleId;
    std::function<std::uint64_t()> selectedRequestEpoch; // Actual accepted1006/1003 generation.
    std::function<bool(std::string_view,std::string_view)> attestModule;
    std::function<bool(std::span<const Field>,std::span<const Function>)> attestMetadata;
    std::function<bool(Bytes,const Begin&,std::uint64_t)> verifyRealBackendProof;
    std::function<bool(std::uint32_t)> backendConfirmsNoHero;
    std::function<bool(std::uint32_t,std::uint16_t,std::uint16_t,std::uint16_t)> actualClientMapPointExists;
    std::function<bool(void*,void*,void*)> attestLiveControllerPawnAttributes;
    std::function<bool(void*,void*,std::uint32_t,std::uint32_t,std::uint32_t,std::uint64_t)> canRebindSavedRole;
    std::function<bool(void*,void*)> canRegisterAndTeleport;
    // Preflight-only; must validate the above UFunctions, ProcessEvent ABI,
    // parameters, object classes, game-thread access and all helper availability.
    std::function<bool(void*,void*)> canInvokeReflectedMethods;
    std::function<bool(void*,float&)> getActualCollisionHeight;
    std::function<void(void*,std::int32_t)> setActorLevel;
    std::function<void(void*,std::int32_t)> setHP;
    std::function<void(void*,std::int32_t)> setMP;
};

inline std::uint64_t U64(Bytes p,std::size_t at) {
    return std::uint64_t(U32(p,at)) | (std::uint64_t(U32(p,at+4))<<32);
}
inline bool Parse(Bytes p,Begin& b,std::string& why) {
    if (p.size()!=176 || U16(p,0)!=12) { why="canonical176 envelope"; return false; }
    b.exp=U64(p,10); b.maxExp=U64(p,18);
    b.role=U32(p,34); b.mapTemplate=U32(p,38);
    b.extraExp=U32(p,62); b.pkValue=std::int32_t(U32(p,70)); b.serverTime=U32(p,90);
    b.x=U16(p,114); b.y=U16(p,116); b.z=U16(p,118); b.direction=U16(p,120);
    b.maxLevel=U16(p,124); b.career=p[130]; b.sex=p[131]; b.level=p[132]; b.pkMode=p[140];
    if (!b.role || b.role>=0x10000000u) { why="canonical176 role range"; return false; }
    if (!b.mapTemplate || b.mapTemplate>0xffff) { why="canonical176 map range"; return false; }
    if (b.career>6 || b.sex<1 || b.sex>2) { why="canonical176 career/sex range"; return false; }
    // wMaxLevel comes from g_GWConfig.nLevelLimit, NOT the current role level.
    // Existing/GM characters may legitimately exceed that configured growth cap.
    // Both values retain the native absolute MAX_ROLE_LEVEL100 boundary; do not
    // clamp or replace the authenticated backend's actual level or configured cap.
    if (!b.maxLevel || b.maxLevel>100) { why="canonical176 configured maxLevel range"; return false; }
    if (b.level>100) { why="canonical176 role level absolute range"; return false; }
    if (b.pkMode>6 || b.direction>=8192) { why="canonical176 PK/direction range"; return false; }
    if (!b.serverTime || b.serverTime>0x7fffffffu) { why="canonical176 server-time range"; return false; }
    // Validate the exact current Gate EncodeGameDataBegin schema, including
    // absent hero/reserved fields. This adapter does not accept new extensions.
    if (U32(p,58)!=0x7fffffff || p[138]!=1 || p[139]!=2 || p[141]!=1) {
        why="unsupported canonical176 constants"; return false;
    }
    std::array<bool,176> known{};
    const auto mark=[&](std::size_t at,std::size_t n){for(std::size_t i=at;i<at+n;++i) known[i]=true;};
    mark(0,2);mark(10,16);mark(34,8);mark(58,8);mark(70,4);mark(90,4);
    mark(114,8);mark(124,2);mark(130,3);mark(138,4);
    for(std::size_t i=0;i<p.size();++i) if (!known[i] && p[i]) {
        why="unsupported nonzero begin/hero extension"; return false;
    }
    return true;
}

// Float32 operation order mirrors current ConvertCoordN2C / ConvertCoordS2C.
// Keep /fp:precise; do not replace this with a grid shortcut or a double formula.
inline Vec3 Foot(const Begin& b) {
    constexpr float points=1024.0f, width=268435456.0f, k=0.7071068286895752f;
    const float sx=float(b.x)*4.0f*points, sy=float(b.y)*4.0f*points;
    const float sz=float(b.z)*4.0f*points;
    const float xx=sx-width/2.0f, yy=sy;
    return {(xx*k+yy*k)/points,(-xx*k+yy*k)/points,sz/points};
}
inline int Yaw(std::uint16_t direction) { return int((direction+7u*1024u)%8192u)<<3; }

class Adapter {
    Boundary boundary_;
    using Time = void(__fastcall*)(void*,std::uint32_t);
    using Register = void(__fastcall*)(void*,void*);
    using State = void(__fastcall*)(int);
    using Teleport = void(__fastcall*)(void*,int,const Vec3*,int);
    Time time_=nullptr; Register register_=nullptr; State state_=nullptr; Teleport teleport_=nullptr;
    std::uint64_t appliedEpoch_=0;
    std::array<std::uint8_t,176> appliedPayload_{};
    static Result Reject(std::string s,const Begin& b={}) { return {Code::Rejected,std::move(s),b,{}}; }
    template<class T> static bool Read(const void* p,T& out) {
        if (!Memory(p,sizeof(T))) return false;
        std::memcpy(&out,p,sizeof(T)); return true;
    }
    template<class T> static void Write(void* p,const T& value) { std::memcpy(p,&value,sizeof(T)); }
    static void* Offset(void* p,std::size_t offset) { return static_cast<std::uint8_t*>(p)+offset; }
    bool CodeMatches(std::uintptr_t rva,const std::array<std::uint8_t,16>& sig) const {
        const auto* p=reinterpret_cast<const void*>(boundary_.imageBase+rva);
        MEMORY_BASIC_INFORMATION page{};
        return VirtualQuery(p,&page,sizeof(page)) &&
            (page.Protect&(PAGE_EXECUTE|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY)) &&
            Memory(p,16) && std::memcmp(p,sig.data(),16)==0;
    }
    bool Signatures() const;
    bool Check(std::string& why) const {
        if (!boundary_.imageBase || boundary_.imageBase!=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) ||
            !boundary_.gameThreadId || GetCurrentThreadId()!=boundary_.gameThreadId ||
            !boundary_.isCurrentOwnedDiagnosticSession || !boundary_.isCurrentOwnedDiagnosticSession() ||
            !boundary_.currentState || !boundary_.selectedRoleId || !boundary_.selectedRequestEpoch ||
            !boundary_.attestModule || !boundary_.attestMetadata || !boundary_.verifyRealBackendProof ||
            !boundary_.backendConfirmsNoHero || !boundary_.actualClientMapPointExists ||
            !boundary_.attestLiveControllerPawnAttributes || !boundary_.canRegisterAndTeleport ||
            !boundary_.canInvokeReflectedMethods || !boundary_.getActualCollisionHeight ||
            !boundary_.setActorLevel || !boundary_.setHP || !boundary_.setMP) {
            why="owned scene/thread/callback boundary"; return false;
        }
        const auto s=boundary_.currentState();
        if (s!=2 && s!=3) { why="not Selecting2/Loading3; never operate InGame4"; return false; }
        if (!boundary_.attestModule(
            "084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e",
            "c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5") ||
            !boundary_.attestMetadata(kFields,kFunctions) || !Signatures()) {
            why="module/native/metadata identity"; return false;
        }
        return true;
    }
public:
    explicit Adapter(Boundary b):boundary_(std::move(b)) {
        time_=reinterpret_cast<Time>(boundary_.imageBase+0x10ecb20);
        register_=reinterpret_cast<Register>(boundary_.imageBase+0x10fa330);
        state_=reinterpret_cast<State>(boundary_.imageBase+0x1127530);
        teleport_=reinterpret_cast<Teleport>(boundary_.imageBase+0x1127f80);
    }
    Result Apply(Bytes payload) {
        std::string why; Begin b;
        if (!Check(why)) return Reject(why);
        if (!Parse(payload,b,why)) return Reject(why);
        const auto epoch=boundary_.selectedRequestEpoch();
        if (!epoch || boundary_.selectedRoleId()!=b.role ||
            !boundary_.verifyRealBackendProof(payload,b,epoch) ||
            !boundary_.backendConfirmsNoHero(b.role)) return Reject("real selected backend identity/no-hero proof",b);
        if (appliedEpoch_==epoch) {
            if (std::memcmp(appliedPayload_.data(),payload.data(),176)==0)
                return {Code::AlreadyApplied,"same verified begin already consumed; no duplicate Teleport",b,{}};
            return Reject("different begin for already-consumed selection epoch",b);
        }
        if (!boundary_.actualClientMapPointExists(b.mapTemplate,b.x,b.y,b.z))
            return Reject("actual client map/entry point missing",b);
        void* facade=reinterpret_cast<void*>(boundary_.imageBase+0x3089c00);
        void* controller=nullptr; void* pawn=nullptr; void* attributes=nullptr;
        if (!Read(Offset(facade,0x81c),controller) || !Memory(controller,2556,true) ||
            !Read(Offset(controller,584),pawn) || !Memory(pawn,2736,true) ||
            !Read(Offset(pawn,1632),attributes) || !Memory(attributes,448,true) ||
            !boundary_.attestLiveControllerPawnAttributes(controller,pawn,attributes) ||
            !boundary_.canRegisterAndTeleport(facade,pawn) ||
            !boundary_.canInvokeReflectedMethods(pawn,attributes)) return Reject("actual controller/Pawn/attributes/helpers unavailable",b);
        std::uint32_t currentRole=0,currentHero=0,pawnRole=0,received=0;
        if (!Read(Offset(pawn,2728),currentRole) || !Read(Offset(pawn,2732),currentHero) ||
            !Read(Offset(controller,2552),pawnRole) || !Memory(Offset(facade,0x34),4,true) ||
            !Read(Offset(facade,0x34),received) ||
            currentHero || received!=0 ||
            (((currentRole && currentRole!=b.role)||(pawnRole && pawnRole!=b.role))&&
             (!boundary_.canRebindSavedRole||!boundary_.canRebindSavedRole(controller,pawn,currentRole,pawnRole,b.role,epoch))))
            return Reject("current identity/hero/received-begin boundary",b);
        float height=0;
        if (!boundary_.getActualCollisionHeight(pawn,height) || !std::isfinite(height) || height<=0 || height>=65536)
            return Reject("real reflected GetCollisionHeight failed",b);
        Vec3 center=Foot(b); center.z+=height;
        if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z))
            return Reject("nonfinite N2C center",b);
        // Repeat all mutable session/object/flag checks AFTER the read-only
        // reflected height call. No gameplay writes occurred before this point.
        void* againController=nullptr; void* againPawn=nullptr; void* againAttributes=nullptr;
        std::uint32_t againReceived=0,againRole=0,againHero=0,againPawnRole=0;
        if (!Check(why) || boundary_.selectedRequestEpoch()!=epoch || boundary_.selectedRoleId()!=b.role ||
            !Read(Offset(facade,0x81c),againController) || againController!=controller ||
            !Read(Offset(controller,584),againPawn) || againPawn!=pawn ||
            !Read(Offset(pawn,1632),againAttributes) || againAttributes!=attributes ||
            !Read(Offset(facade,0x34),againReceived) || againReceived ||
            !Read(Offset(pawn,2728),againRole) || againRole!=currentRole ||
            !Read(Offset(pawn,2732),againHero) || againHero ||
            !Read(Offset(controller,2552),againPawnRole) || againPawnRole!=pawnRole ||
            (((againRole&&againRole!=b.role)||(againPawnRole&&againPawnRole!=b.role))&&
             (!boundary_.canRebindSavedRole||!boundary_.canRebindSavedRole(controller,pawn,againRole,againPawnRole,b.role,epoch))) ||
            !boundary_.attestLiveControllerPawnAttributes(controller,pawn,attributes) ||
            !boundary_.canRegisterAndTeleport(facade,pawn) ||
            !boundary_.canInvokeReflectedMethods(pawn,attributes)) return Reject("scene boundary changed before commit",b);

        // Begin bounded commit on the normal message/game thread. Native/UE
        // allocation exceptions are NOT claimed to be a rollback-safe transaction.
        time_(facade,b.serverTime); // Original clock conversion, first as native source requires.
        Write(Offset(pawn,2728),b.role);
        Write(Offset(controller,2552),b.role);
        // ServerHeroID was already proven zero, so no fabricated hero write.
        boundary_.setHP(attributes,0); boundary_.setMP(attributes,0);
        boundary_.setActorLevel(pawn,std::int32_t(b.level));
        Write(Offset(attributes,139),b.career); Write(Offset(attributes,140),b.sex);
        Write(Offset(attributes,136),b.pkMode); Write(Offset(attributes,144),b.pkValue);
        const auto level=std::int32_t(b.level),maxLevel=std::int32_t(b.maxLevel);
        const auto expLo=std::uint32_t(b.exp),maxLo=std::uint32_t(b.maxExp);
        const auto expHi=std::uint32_t(b.exp>>32),maxHi=std::uint32_t(b.maxExp>>32);
        Write(Offset(attributes,316),level); Write(Offset(attributes,320),maxLevel);
        Write(Offset(attributes,324),expLo); Write(Offset(attributes,328),maxLo);
        Write(Offset(attributes,332),expHi); Write(Offset(attributes,336),maxHi);
        register_(facade,pawn);
        const std::uint32_t one=1; Write(Offset(facade,0x34),one);
        appliedEpoch_=epoch; std::memcpy(appliedPayload_.data(),payload.data(),176);
        state_(3); // Normal Loading enter; never state4, never raw state overwrite.
        teleport_(facade,int(b.mapTemplate),&center,Yaw(b.direction));
        return {Code::Applied,"canonical begin initialized; normal Loading/Teleport requested; wait actual loader",b,center,true};
    }
};

// Exact current native entries plus the observed received-game-data FALSE-store anchor.
inline bool Adapter::Signatures() const {
    return
        CodeMatches(0x10ecb20, {{0x48,0x89,0x5c,0x24,0x18,0x48,0x89,0x74,0x24,0x20,0x57,0x48,0x83,0xec,0x70,0x48}}) &&
        CodeMatches(0x10fa330, {{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x30,0x4c,0x8b,0xca,0x48,0x8b,0xd9}}) &&
        CodeMatches(0x1127530, {{0x40,0x53,0x48,0x83,0xec,0x30,0x3b,0x0d,0x44,0x54,0x14,0x02,0x8b,0xd9,0x48,0xc7}}) &&
        CodeMatches(0x1127f80, {{0x48,0x8b,0xc4,0x55,0x48,0x8b,0xec,0x48,0x81,0xec,0x80,0x00,0x00,0x00,0x48,0xc7}}) &&
        CodeMatches(0xb98e0, {{0x40,0x55,0x41,0x55,0x41,0x56,0x48,0x81,0xec,0xb0,0x00,0x00,0x00,0x48,0x8d,0x6c}}) &&
        CodeMatches(0x10eb570, {{0x48,0x8b,0x81,0x1c,0x08,0x00,0x00,0xc3,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc}}) &&
        CodeMatches(0x415d30, {{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0xff,0x42,0x24,0x48,0x8b}}) &&
        CodeMatches(0x11e27a0, {{0x48,0x89,0x5c,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0x42,0x24,0xc7,0x44}}) &&
        CodeMatches(0x11dadb0, {{0x48,0x89,0x5c,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0x42,0x24,0xc7,0x44}}) &&
        CodeMatches(0x11dafd0, {{0x48,0x89,0x5c,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0x42,0x24,0xc7,0x44}}) &&
        CodeMatches(0x103d90e, {{0x89,0x1d,0x20,0xc3,0x04,0x02,0x41,0xb9,0x01,0x00,0x00,0x00,0x45,0x8b,0xc1,0x48}});
}

} // namespace owned_scene_begin
