#pragma once
// Private, uncompiled diagnostic candidate. Never an untrusted network entry.
// Current Shipping only: 084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E.
#include <windows.h>
#include <array>
#include <cstddef>
#include <utility>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace owned_canonical_roles {
inline std::wstring ClientFile(const wchar_t* relative){
 wchar_t root[32768]{};auto n=GetEnvironmentVariableW(L"CQYH_SWVEN_CLIENT_ROOT",root,32768);
 if(!n||n>=32768)return {};
 std::wstring path(root,n);while(!path.empty()&&(path.back()==L'\\'||path.back()==L'/'))path.pop_back();
 return path+L"\\"+relative;
}
using Bytes = std::span<const std::uint8_t>;
enum class Kind { List, Create };
enum class Code { Applied, AlreadyPresent, Rejected };
struct Result { Code code = Code::Rejected; std::string reason; std::uint32_t roleId = 0; };
struct Field { const char* path; std::uint32_t offset, size, dimension; };

// Supplied by the existing owned-session observer. Every callback is mandatory.
// The backend proof must bind this exact payload, operation and role IDs to the
// REAL backend account/session, not merely assert that PKCS padding was valid.
struct Boundary {
    std::uintptr_t imageBase = 0;
    DWORD gameThreadId = 0;
    bool authoritativeSavedReturn = false; // Set only by signed backend1009 followed by real1004.
    std::function<bool()> isCurrentOwnedDiagnosticSession;
    std::function<bool()> isCreateUiReady; // Attest live UIManager/panels before invoking native UI.
    std::function<unsigned()> currentState; // current reflected state: Login=1, Selecting=2
    std::function<bool(std::string_view, std::string_view)> attestModule;
    std::function<bool(std::span<const Field>)> attestCurrentMetadata;
    std::function<bool(Kind, Bytes, std::span<const std::uint32_t>)> verifyBackendProof;
};

struct Array {
    void* data = nullptr;
    std::int32_t count = 0, capacity = 0;
};
struct WideString {
    wchar_t* data = nullptr;
    std::int32_t count = 0, capacity = 0; // UTF16 units INCLUDING the NUL
};
struct RoleInfo {
    WideString name;
    std::uint32_t id = 0;
    std::int32_t scene = 0, sceneTemplate = 0, sex = 0, career = 0, level = 0;
    std::int32_t layer = 0, x = 0, y = 0, z = 0, direction = 0;
    std::int32_t weaponFx = 0, upgrade = 0, deleteTime = 0, beginTime = 0, saveTime = 0;
    std::int32_t face = 0, hairColor = 0, skinColor = 0, hairType = 0;
    std::int32_t requireRename = 0, wing = 0, show = 0, showNotSelected = 0;
    Array couture;
};
struct Avatar {
    std::uint32_t id = 0;
    std::int32_t mainHand = 0, offHand = 0;
    std::array<std::int32_t, 11> equipment{};
};
static_assert(sizeof(void*) == 8 && sizeof(wchar_t) == 2);
static_assert(sizeof(Array) == 16 && sizeof(WideString) == 16);
static_assert(sizeof(RoleInfo) == 128 && offsetof(RoleInfo, couture) == 112);
static_assert(offsetof(RoleInfo, id) == 16 && offsetof(RoleInfo, deleteTime) == 68);
static_assert(sizeof(Avatar) == 56 && offsetof(Avatar, equipment) == 12);

inline constexpr std::array<Field, 39> kMetadata{{
    {"MMOGame.MMOPlayerController.AvatarInfoList",1944,16,1},
    {"MMOGame.MMOPlayerController.RoleList",1960,16,1},
    {"MMOGame.MMOPlayerController.DeletingRoleList",1976,16,1},
    {"MMOGame.MMOPlayerController.RoleList.RoleList",0,128,1},
    {"MMOGame.MMOPlayerController.DeletingRoleList.DeletingRoleList",0,128,1},
    {"MMOGame.MMOPlayerController.AvatarInfoList.AvatarInfoList",0,56,1},
    {"MMOGame.MMOPlayerController.RoleInfo.roleName",0,16,1},
    {"MMOGame.MMOPlayerController.RoleInfo.dwRoleID",16,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nSceneID",20,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nSceneTempID",24,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.bySex",28,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.byCareer",32,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.byLevel",36,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.byLayer",40,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.dwPosX",44,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.dwPosY",48,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.dwPosZ",52,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.wDir",56,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.WeaponEffectIndex",60,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.WeaponUpgradePoint",64,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nOverTime",68,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nBeginTime",72,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nSaveTime",76,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nFaceType",80,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nHairColor",84,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nSkinColor",88,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nHairType",92,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.byRequireChangeRoleName",96,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nWingID",100,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nShowType",104,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.nShowTypeNotSelect",108,4,1},
    {"MMOGame.MMOPlayerController.RoleInfo.arrCouturePart",112,16,1},
    {"MMOGame.MMOPlayerController.RoleInfo.arrCouturePart.arrCouturePart",0,4,1},
    {"MMOGame.MMOPlayerController.AvatarInfo.roleId",0,4,1},
    {"MMOGame.MMOPlayerController.AvatarInfo.MainHand",4,4,1},
    {"MMOGame.MMOPlayerController.AvatarInfo.OffHand",8,4,1},
    {"MMOGame.MMOPlayerController.AvatarInfo.EquipList",12,4,11},
    // ScriptStruct size must also be checked by the metadata attestor.
    {"MMOGame.MMOPlayerController.RoleInfo",0,128,1},
    {"MMOGame.MMOPlayerController.AvatarInfo",0,56,1}
}};

inline bool Memory(const void* p, std::size_t n, bool write = false) {
    auto at = reinterpret_cast<std::uintptr_t>(p);
    if (!at || !n || at > (std::numeric_limits<std::uintptr_t>::max)() - n) return false;
    const auto end = at + n;
    while (at < end) {
        MEMORY_BASIC_INFORMATION m{};
        if (!VirtualQuery(reinterpret_cast<const void*>(at), &m, sizeof(m)) ||
            m.State != MEM_COMMIT || (m.Protect & (PAGE_GUARD | PAGE_NOACCESS))) return false;
        const auto access = m.Protect & 0xff;
        const bool readable = access == PAGE_READONLY || access == PAGE_READWRITE ||
            access == PAGE_WRITECOPY || access == PAGE_EXECUTE_READ ||
            access == PAGE_EXECUTE_READWRITE || access == PAGE_EXECUTE_WRITECOPY;
        const bool writable = access == PAGE_READWRITE || access == PAGE_WRITECOPY ||
            access == PAGE_EXECUTE_READWRITE || access == PAGE_EXECUTE_WRITECOPY;
        if (!readable || (write && !writable)) return false;
        const auto next = reinterpret_cast<std::uintptr_t>(m.BaseAddress) + m.RegionSize;
        if (next <= at) return false;
        at = next;
    }
    return true;
}
inline std::uint16_t U16(Bytes p, std::size_t i) {
    return std::uint16_t(p[i]) | (std::uint16_t(p[i+1]) << 8);
}
inline std::uint32_t U32(Bytes p, std::size_t i) {
    return std::uint32_t(p[i]) | (std::uint32_t(p[i+1]) << 8) |
        (std::uint32_t(p[i+2]) << 16) | (std::uint32_t(p[i+3]) << 24);
}
inline bool ArrayShape(const Array& a, std::size_t stride, int limit) {
    return a.count >= 0 && a.count <= limit && a.capacity >= a.count && a.capacity <= 64 &&
        ((!a.data && a.count == 0 && a.capacity == 0) ||
         (a.data && Memory(a.data, std::size_t(a.capacity) * stride, true)));
}
inline bool RoleShape(const RoleInfo& r) {
    if (!r.id || r.id >= 0x10000000u || r.career < 0 || r.career > 6 ||
        r.sex < 1 || r.sex > 2 || r.level < 0 || r.level > 100) return false;
    if (r.name.count < 2 || r.name.count > 25 || r.name.capacity < r.name.count ||
        r.name.capacity > 1024 || !Memory(r.name.data, std::size_t(r.name.count)*2) ||
        r.name.data[r.name.count-1] != 0) return false;
    // Native copy reads Count only, but never accept embedded-NUL identities.
    for (int i=0; i+1<r.name.count; ++i) if (r.name.data[i] == 0) return false;
    return r.couture.count >= 0 && r.couture.count <= 64 &&
        r.couture.capacity >= r.couture.count && r.couture.capacity <= 256 &&
        ((!r.couture.data && !r.couture.count && !r.couture.capacity) ||
         (r.couture.data && Memory(r.couture.data, std::size_t(r.couture.capacity)*4)));
}

struct ParsedRole { RoleInfo value{}; Avatar avatar{}; std::wstring name; };
inline bool Parse94(Bytes r, ParsedRole& out, std::string& why, Kind kind = Kind::List) {
    if (r.size()!=94) { why="role record length"; return false; }
    auto& v=out.value;
    v.id=U32(r,0);
    std::size_t end=4;
    while (end<29 && r[end]) ++end; // REAL native backend name[25], not arbitrary name[57].
    if (end==4 || end>=29 || r[end]) { why="backend role name bound"; return false; }
    for (std::size_t i=4; i<end; ++i) if (r[i]<0x20 || r[i]==0x7f) {
        why="control character in role name"; return false;
    }
    // Canonical Gate producer leaves guild/name-gap and reserved bytes zero.
    for (std::size_t i=end; i<61; ++i) if (r[i]) { why="unsupported name/guild gap"; return false; }
    if (r[93]) { why="unsupported record extension"; return false; }
    const int chars=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,
        reinterpret_cast<const char*>(r.data()+4),int(end-4),nullptr,0);
    if (chars<1 || chars>24) { why="UTF8 role name"; return false; }
    out.name.resize(chars);
    if (MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,
        reinterpret_cast<const char*>(r.data()+4),int(end-4),out.name.data(),chars)!=chars) {
        why="UTF8 conversion"; return false;
    }
    v.career=r[61]; v.sex=r[62]; v.hairType=r[63]; v.hairColor=r[64];
    v.face=r[65]; v.skinColor=r[66]; v.level=r[67];
    v.scene=v.sceneTemplate=std::int32_t(U32(r,68));
    if (kind == Kind::List) {
        v.upgrade=r[72]; v.weaponFx=0; // Exact older list parser's upgrade/Fx split.
        v.saveTime=std::int32_t(U32(r,85)); v.deleteTime=std::int32_t(U32(r,89));
        v.beginTime=std::int32_t(GetTickCount()); // Local deletion-UI clock only.
        if (v.saveTime<0 || (v.deleteTime<0 && v.deleteTime!=-1)) {
            why="unsupported list timestamp range"; return false;
        }
    }
    // Create ACK's producer historically did NOT initialize refinement/save/delete.
    // Exact old ParseCreateRoleAck ignores them. Preserve RoleInfo defaults (zero)
    // here; never use pool garbage to classify a freshly created role as deleted.
    // Level zero is retained from the REAL backend, not fabricated as level one.
    if (!v.id || v.id>=0x10000000u || v.career>6 || v.sex<1 || v.sex>2 ||
        v.hairType>=12 || v.hairColor>=8 || v.face>=8 || v.skinColor>=5 ||
        v.level<0 || v.level>100 || v.sceneTemplate<=0 || v.upgrade>7) {
        why="role semantic range"; return false;
    }
    out.avatar.id=v.id;
    out.avatar.equipment.fill(0); // EC_EventParm initializes the eight unprovided slots to zero.
    for (unsigned i=0;i<3;++i) {
        const auto id=std::int32_t(U32(r,73+i*4));
        if (id < -1) { why="unsupported avatar identifier"; return false; }
        out.avatar.equipment[i]=id>100?id:-1;
    }
    // Fields with NO canonical94 source remain absent: position/layer/direction,
    // rename/couture/wing/show flags, Avatar.MainHand/OffHand. Never invent them.
    return true;
}

class Adapter {
    Boundary boundary_;
    using Realloc = void*(__fastcall*)(void*,std::uint32_t,std::uint32_t);
    using Free = void(__fastcall*)(void*);
    using EmptyRoles = void(__fastcall*)(Array*,std::int32_t);
    using CopyRole = RoleInfo*(__fastcall*)(RoleInfo*,const RoleInfo*);
    using Reset = void(__fastcall*)(void*);
    using CreateUi = void(__fastcall*)(void*);
    Realloc realloc_ = nullptr; Free free_ = nullptr;
    EmptyRoles empty_ = nullptr; CopyRole copy_ = nullptr;
    Reset reset_ = nullptr; CreateUi createUi_ = nullptr;
    static Result Reject(std::string s) { return {Code::Rejected,std::move(s),0}; }

    struct Stage {
        Adapter& owner; Array roles{}, deleted{}, avatars{};
        explicit Stage(Adapter& a):owner(a){}
        ~Stage() {
            if (roles.data) owner.empty_(&roles,0);
            if (deleted.data) owner.empty_(&deleted,0);
            if (avatars.data) owner.free_(avatars.data);
        }
        Stage(const Stage&)=delete; Stage& operator=(const Stage&)=delete;
    };
    bool CodeMatches(std::uintptr_t rva, const std::array<std::uint8_t,16>& sig) const {
        const auto* p=reinterpret_cast<const void*>(boundary_.imageBase+rva);
        MEMORY_BASIC_INFORMATION page{};
        if (!VirtualQuery(p,&page,sizeof(page)) || !(page.Protect &
            (PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) return false;
        return Memory(p,sig.size()) && std::memcmp(p,sig.data(),sig.size())==0;
    }
    void* Controller() const {
        const auto address=boundary_.imageBase+0x3089c00+0x81c;
        if (!Memory(reinterpret_cast<const void*>(address),8)) return nullptr;
        void* p=nullptr; std::memcpy(&p,reinterpret_cast<const void*>(address),8);
        return Memory(p,0x7c8,true)?p:nullptr;
    }
    static Array& At(void* ctrl,std::size_t off) {
        return *reinterpret_cast<Array*>(static_cast<std::uint8_t*>(ctrl)+off);
    }
    bool Check(std::string& why, bool creating) const {
        if (!boundary_.imageBase || boundary_.imageBase!=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr)) ||
            !boundary_.gameThreadId || GetCurrentThreadId()!=boundary_.gameThreadId ||
            !boundary_.isCurrentOwnedDiagnosticSession || !boundary_.isCurrentOwnedDiagnosticSession() ||
            !boundary_.currentState || !boundary_.attestModule || !boundary_.attestCurrentMetadata ||
            !boundary_.verifyBackendProof) { why="owned-session/thread boundary"; return false; }
        const auto state=boundary_.currentState();
        if ((creating && state!=2) || (!creating && state!=1 && state!=2 && !(state==3&&boundary_.authoritativeSavedReturn))) {
            why="not Login/Selecting state"; return false;
        }
        if (!boundary_.attestModule(
            "084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e",
            "c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5") ||
            !boundary_.attestCurrentMetadata(kMetadata)) { why="module/metadata identity"; return false; }
        // Populated below from the exact retained current .text, not masks.
        if (!NativeSignatures()) { why="native code signature"; return false; }
        const auto eventThis=boundary_.imageBase+0x326a3b0;
        std::uintptr_t vt=0;
        if (!Memory(reinterpret_cast<void*>(eventThis),8)) { why="event processor memory"; return false; }
        std::memcpy(&vt,reinterpret_cast<void*>(eventThis),8);
        if (vt!=boundary_.imageBase+0x1e295a0 || !Memory(reinterpret_cast<void*>(vt),8)) {
            why="event processor vtable"; return false;
        }
        std::uintptr_t handler=0; std::memcpy(&handler,reinterpret_cast<void*>(vt),8);
        if (handler!=boundary_.imageBase+0xd8c920) { why="event processor handler"; return false; }
        return true;
    }
    bool NativeSignatures() const; // Definition generated only from retained snapshot bytes.
    bool Existing(void* ctrl,std::string& why) const {
        auto& a=At(ctrl,0x7a8); auto& d=At(ctrl,0x7b8); auto& v=At(ctrl,0x798);
        if (!ArrayShape(a,128,4) || !ArrayShape(d,128,4) || !ArrayShape(v,56,8) ||
            a.count+d.count>8) { why="existing array shape"; return false; }
        std::unordered_set<std::uint32_t> ids;
        for (auto* list:{&a,&d}) for(int i=0;i<list->count;++i) {
            const auto& role=static_cast<const RoleInfo*>(list->data)[i];
            if (!RoleShape(role) || !ids.insert(role.id).second ||
                ((list==&a)!=(role.deleteTime==0))) { why="existing role ownership shape"; return false; }
        }
        std::unordered_set<std::uint32_t> avatarIds;
        for(int i=0;i<v.count;++i) {
            const auto id=static_cast<const Avatar*>(v.data)[i].id;
            if (!ids.contains(id) || !avatarIds.insert(id).second) { why="existing avatar identity"; return false; }
        }
        if (avatarIds.size()!=ids.size()) { why="missing existing avatar"; return false; }
        return true;
    }
    bool Reserve(Array& out,int capacity,std::uint32_t stride) {
        if (!capacity) return true;
        out.data=realloc_(nullptr,std::uint32_t(capacity)*stride,16);
        if (!out.data) return false;
        out.capacity=capacity;
        return Memory(out.data,std::size_t(capacity)*stride,true);
    }
    bool Append(Array& out,const RoleInfo& source) {
        if (!out.data || out.count<0 || out.count>=out.capacity) return false;
        auto* dest=static_cast<RoleInfo*>(out.data)+out.count;
        copy_(dest,&source); // Native deep construction; NEVER a raw persistent pointer copy.
        ++out.count; return RoleShape(*dest);
    }
    bool Append(Array& out,ParsedRole& source) {
        source.value.name={const_cast<wchar_t*>(source.name.c_str()),
            int(source.name.size()+1),int(source.name.size()+1)};
        return Append(out,source.value);
    }
    void Take(Array& destination,Array& staged) {
        destination=staged; staged={}; // Ownership transfer of ENGINE allocations only.
    }
    bool CreateUiReady(void* ctrl) const {
        if (!boundary_.isCreateUiReady || !boundary_.isCreateUiReady()) return false;
        const auto base=boundary_.imageBase+0x326a3c0;
        if (!Memory(reinterpret_cast<void*>(base+0x58),16)) return false;
        void* first=nullptr; void* second=nullptr;
        std::memcpy(&first,reinterpret_cast<void*>(base+0x58),8);
        std::memcpy(&second,reinterpret_cast<void*>(base+0x60),8);
        return first && Memory(first,8) && second==ctrl;
    }
public:
    explicit Adapter(Boundary b):boundary_(std::move(b)) {
        const auto base=boundary_.imageBase;
        realloc_=reinterpret_cast<Realloc>(base+0x82190);
        free_=reinterpret_cast<Free>(base+0x821e0);
        empty_=reinterpret_cast<EmptyRoles>(base+0x11a5c20);
        copy_=reinterpret_cast<CopyRole>(base+0xcec6d0);
        reset_=reinterpret_cast<Reset>(base+0x11a5cf0);
        createUi_=reinterpret_cast<CreateUi>(base+0xd8c6b0);
    }
    Result ApplyList(Bytes payload) {
        std::string why;
        if (!Check(why,false)) return Reject(why);
        if (payload.size()!=849 || U16(payload,0)!=1004 || payload[2]>8) return Reject("canonical list envelope");
        std::vector<ParsedRole> parsed(payload[2]); std::vector<std::uint32_t> ids;
        std::unordered_set<std::uint32_t> seen; int active=0,deleted=0;
        for(std::size_t i=0;i<parsed.size();++i) {
            if (!Parse94(payload.subspan(3+i*94,94),parsed[i],why)) return Reject(why);
            if (!seen.insert(parsed[i].value.id).second) return Reject("duplicate backend role ID");
            ids.push_back(parsed[i].value.id);
            (parsed[i].value.deleteTime?deleted:active)++;
        }
        if (active>4 || deleted>4) return Reject("native account role limits");
        for(std::size_t i=3+parsed.size()*94;i<payload.size();++i)
            if (payload[i]) return Reject("nonzero unused canonical list slots");
        if (!boundary_.verifyBackendProof(Kind::List,payload,ids)) return Reject("backend ownership/signature proof");
        void* ctrl=Controller();
        if (!ctrl || !Existing(ctrl,why)) return Reject(ctrl?why:"controller unavailable");
        Stage stage(*this);
        if (!Reserve(stage.roles,active,128) || !Reserve(stage.deleted,deleted,128) ||
            !Reserve(stage.avatars,int(parsed.size()),56)) return Reject("engine allocation failed");
        for(auto& r:parsed) {
            if (!Append(r.value.deleteTime?stage.deleted:stage.roles,r)) return Reject("native role construction failed");
            static_cast<Avatar*>(stage.avatars.data)[stage.avatars.count++]=r.avatar;
        }
        if (!Check(why,false) || Controller()!=ctrl) return Reject("boundary changed before list commit");
        reset_(ctrl); // Only Login/Selecting. Includes native Pawn reset by design.
        Take(At(ctrl,0x7a8),stage.roles); Take(At(ctrl,0x7b8),stage.deleted); Take(At(ctrl,0x798),stage.avatars);
        // Caller may now use the separately verified bounded Selecting UI path.
        // This candidate never sets InGame and never fabricates a select/create ACK.
        return {Code::Applied,"real backend list normalized; UI not forced",0};
    }
    Result ApplyCreate(Bytes payload) {
        std::string why;
        if (!Check(why,true)) return Reject(why);
        if (payload.size()!=96 || U16(payload,0)!=1005) return Reject("canonical create envelope");
        ParsedRole parsed;
        if (!Parse94(payload.subspan(2,94),parsed,why,Kind::Create) || parsed.value.deleteTime)
            return Reject(why.empty()?"created role is deleted":why);
        const std::array<std::uint32_t,1> ids{parsed.value.id};
        if (!boundary_.verifyBackendProof(Kind::Create,payload,ids)) return Reject("backend ownership/signature proof");
        void* ctrl=Controller();
        if (!ctrl || !Existing(ctrl,why) || !CreateUiReady(ctrl))
            return Reject(ctrl?(why.empty()?"LoginBase/UI not ready":why):"controller unavailable");
        auto& oldRoles=At(ctrl,0x7a8); auto& deleted=At(ctrl,0x7b8); auto& oldAvatars=At(ctrl,0x798);
        for(auto* list:{&oldRoles,&deleted}) for(int i=0;i<list->count;++i)
            if (static_cast<RoleInfo*>(list->data)[i].id==parsed.value.id)
                return {Code::AlreadyPresent,"backend role ID already present; no second append/UI event",parsed.value.id};
        if (oldRoles.count>=4 || oldRoles.count+deleted.count>=8) return Reject("native account role limits");
        Stage stage(*this);
        if (!Reserve(stage.roles,oldRoles.count+1,128) || !Reserve(stage.avatars,oldAvatars.count+1,56))
            return Reject("engine allocation failed");
        for(int i=0;i<oldRoles.count;++i)
            if (!Append(stage.roles,static_cast<RoleInfo*>(oldRoles.data)[i])) return Reject("existing role deep copy failed");
        if (!Append(stage.roles,parsed)) return Reject("new role deep copy failed");
        if (oldAvatars.count) std::memcpy(stage.avatars.data,oldAvatars.data,std::size_t(oldAvatars.count)*56);
        stage.avatars.count=oldAvatars.count;
        static_cast<Avatar*>(stage.avatars.data)[stage.avatars.count++]=parsed.avatar;
        if (!Check(why,true) || Controller()!=ctrl || !CreateUiReady(ctrl)) return Reject("boundary changed before create commit");
        Array retiredRoles=oldRoles,retiredAvatars=oldAvatars;
        Take(oldRoles,stage.roles); Take(oldAvatars,stage.avatars);
        // Do NOT ResetData on create: preserve DeletedRoleList/Pawn/other roles.
        if (retiredRoles.data) empty_(&retiredRoles,0);
        if (retiredAvatars.data) free_(retiredAvatars.data);
        createUi_(reinterpret_cast<void*>(boundary_.imageBase+0x326a3b0));
        return {Code::Applied,"real backend create normalized; native create-success UI invoked",parsed.value.id};
    }
};

// Exact, unmasked signatures from run-role-ui-observe.
inline bool Adapter::NativeSignatures() const {
    return
        CodeMatches(0x82190, {{0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x57,0x48,0x83,0xec,0x20,0x48}}) &&
        CodeMatches(0x821e0, {{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x48,0x8b,0x0d,0x80,0xc1,0x51,0x02}}) &&
        CodeMatches(0x11a5c20, {{0x40,0x57,0x41,0x54,0x41,0x55,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe}}) &&
        CodeMatches(0xcec6d0, {{0x48,0x89,0x4c,0x24,0x08,0x57,0x48,0x83,0xec,0x30,0x48,0xc7,0x44,0x24,0x20,0xfe}}) &&
        CodeMatches(0x11a5cf0, {{0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0xd9,0x33,0xd2,0x48,0x81,0xc1,0xa8,0x07}}) &&
        CodeMatches(0xd8c6b0, {{0x40,0x57,0x48,0x83,0xec,0x50,0x48,0xc7,0x44,0x24,0x30,0xfe,0xff,0xff,0xff,0x48}}) &&
        CodeMatches(0x10eb570, {{0x48,0x8b,0x81,0x1c,0x08,0x00,0x00,0xc3,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc}}) &&
        CodeMatches(0xd8c920, {{0x48,0x89,0x5c,0x24,0x08,0x57,0x48,0x83,0xec,0x20,0x48,0x8b,0x02,0x48,0x8b,0xf9}});
}

} // namespace owned_canonical_roles
