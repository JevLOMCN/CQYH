#include "stdafx.h"
#include "ws_visual_updates.h"
#include <chrono>
#include "ws_appearance_runtime.h"
#include "ws_legend.h"
#include "ws_holy_stone.h"
#include "ws_appearance_data.generated.h"
#include "ws_wing_data.generated.h"
#include "ws_wing_policy.h"
#include "spell_bullet.h"
#include "spell_book.h"
#include "npc.h"
#include "npc_data.h"
#include "aura_instance.h"
#include "item_bag.h"
#include "wings_data.h"
#include "role.h"
#include "team.h"
#include "scene.h"
#include "message_handler.h"
#include "g2c_message.h"
#include "imessage_notifier.h"
#include "game_world.h"
#include "region.h"
#include "attribute_data.h"
#include "modifier_tree.h"
#include "spell_config.h"
#include "chat_def.h"
#include <array>
#include <vector>
#include <map>
#include <algorithm>
#include <climits>
#include <cstring>
#include <fstream>

// Declaration to add to CCliMessageHandler's public interface is supplied in
// Appearance/INTEGRATION.md. No native message or role-save ABI is expanded.
BOOL CCliMessageHandler::DoWsAppearance(CRole* role,UINT16 target,const char* body,UINT32 size,BOOL broadcast){
    if(!role)return FALSE;
    if(target==309 && !body && !size && !broadcast){
        // Native face update on the same fixed-length carrier as the talent acknowledgements.
        constexpr UINT32 bytes=14;
        auto* out=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(bytes));
        if(!out)return FALSE;
        const unsigned char ack[]={254,1,bytes,0,53,1,0,0,0,0,role->GetHairType(),role->GetHairColor(),role->GetFaceType(),0};
        static_assert(sizeof(ack)==bytes);
        memcpy(out,ack,bytes);
        const UINT32 id=role->GetObjID();
        memcpy(out+6,&id,4);
        return m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(out),bytes);
    }
    if(!body||size>65527)return FALSE;
    auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size+8));if(!p)return FALSE;
    const UINT16 message=511,bytes=static_cast<UINT16>(size+8),carrier=907;
    std::memcpy(p,&message,2);std::memcpy(p+2,&bytes,2);std::memcpy(p+4,&carrier,2);std::memcpy(p+6,&target,2);std::memcpy(p+8,body,size);
    return broadcast?_Broadcast9Region(role->GetRegion(),reinterpret_cast<PACKET_BUFFER*>(p),size+8):
        m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size+8);
}

BOOL CCliMessageHandler::SendCoutureSlot(CRole* viewer, CRole* actor, UINT8 slot, INT32 display){
    using namespace ExternalMessage;
    if (!viewer || !actor) return FALSE;
    auto* p = reinterpret_cast<G2C_SYNC_ROLE_AVATAR*>(m_poPacketAllocator->Alloc(sizeof(G2C_SYNC_ROLE_AVATAR)));
    if (!p) return FALSE;
    p->wMsg=g2c_sync_role_avatar;
    p->dwRoleID=actor->GetObjID();
    p->byConSlot=CONSLOT_EQUIPPED;
    p->byItemSlot=slot;
    p->nTemplateID=display;
    p->byRefineFx=0;
    return m_poNotifier->SendToUser(viewer->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),sizeof(*p));
}

namespace cqyh::appearance {
namespace {
constexpr int FirstExpiry=1960,Selection=1975;
// Keep the 15 existing save slots including wedding costumes. Skip selection.
int Expiry(int index){return index>=21 ? 1935+index-21 : FirstExpiry+index+(index>=15);}
struct PendingCouture { CRole* role; const void* scene; unsigned until; long long guid; int item,base; unsigned char bag,slot; };
std::map<unsigned,PendingCouture> menus;
thread_local int choice=-1;
int nextOption=910000;
constexpr int FirstWingSlot=1957;
constexpr bool WingsEnabled=true; // Explicit server feature policy for this rollout; possession is separate.
bool CurrentWing(int id){return id>=39501&&id<=39526;}
struct SceneLook {
    const CScene* scene{};
    unsigned session{};
    long long firstFrame{},retryMs{};
};
struct PendingWing {
    unsigned actorSession{},viewerSession{},actorVisit{};
    long long due{};
};
struct Applied {
    unsigned visit{};
    std::map<unsigned,PendingWing> pendingWings;
    SceneLook arrival{};bool headShown{};bool reserveSynced{};VisualUpdates visuals{};CRole* owner{};std::array<int,13> panel{};bool panelReady{};unsigned next{},flowAt{},monsterAt{},featherAt{};std::array<int,catTotal> attributes{},rates{};std::vector<int> auras;int monsterMax{},power{},holy{},holyMin{},holyResistMin{},holyResistMax{},heal{},burn{},bleedResist{},magHit{},bind{},slow{};};
std::map<unsigned,Applied> applied;
Applied& RoleState(CRole* r){
    auto& state=applied[r->GetObjID()];
    if(state.owner!=r){state=Applied{};state.owner=r;}
    return state;
}
long long VisualMs(){
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
// Native grant and equip callbacks run synchronously, including an intermediate
// unequip. Only suppress WS replays for the role being changed on this thread.
thread_local CRole* changingWing=nullptr;
struct WingChange {
    CRole* previous=changingWing;
    explicit WingChange(CRole* r){changingWing=r;}
    ~WingChange(){changingWing=previous;}
};
const WingPolicy& Policy(){static const WingPolicy loaded=[](){WingPolicy result,candidate;std::ifstream f("commonconfig/setting/wing_skill_defaults.txt");if(!f)return result;std::string line;bool valid=true;while(std::getline(f,line)){if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.erase(0,3);if(!candidate.ParseLine(line))valid=false;}if(valid&&candidate.Valid())return candidate;WRN("Invalid wing_skill_defaults.txt; retaining documented user-approved defaults");return result;}();return loaded;}
Applied* State(CCharacter* r){if(!r||r->GetObjType()!=otRole)return nullptr;auto i=applied.find(r->GetObjID());return i!=applied.end()&&i->second.owner==r?&i->second:nullptr;}
unsigned Read(const unsigned char* p,unsigned bytes){unsigned n=0;for(unsigned i=0;i<bytes;++i)n|=unsigned(p[i])<<(8*i);return n;}
void Put(std::vector<unsigned char>& b,unsigned at,unsigned value,unsigned bytes){for(unsigned i=0;i<bytes;++i)b[at+i]=static_cast<unsigned char>(value>>(8*i));}
const data::Couture* Find(int id){for(const auto& c:data::Coutures)if(c.id==id)return &c;return nullptr;}
int Index(int id){for(unsigned i=0;i<std::size(data::Coutures);++i)if(data::Coutures[i].id==id)return int(i);return -1;}
bool Owned(CRole* r,int id,unsigned now){const int index=Index(id);if(index<0)return false;const int expiry=r->GetVariable(Expiry(index));return expiry==-1||(expiry!=0&&unsigned(expiry)>now);}
unsigned Packed(CRole* r){return static_cast<unsigned>(r->GetVariable(Selection));}
int Selected(CRole* r,int slot){const unsigned v=Packed(r);return int(((v>>(slot*5))&31)|(((v>>(19+slot))&1)<<5));}
bool Visible(CRole* r,int slot){return !(Packed(r)&(1u<<(15+slot)));}
void Select(CRole* r,int slot,int id){unsigned v=Packed(r);v=(v&~((31u<<(slot*5))|(1u<<(19+slot))))|((unsigned(id)&31)<<(slot*5))|(((unsigned(id)>>5)&1)<<(19+slot));r->SetVariable(Selection,int(v));}
void Say(CRole* r,const char* text){r->Say(r->GetObjID(),cltTvShow,text);}
const data::Wing* Wing(int id){for(const auto& w:data::Wings)if(w.id==id)return &w;return nullptr;}
bool RestoreEarnedWingMilestones(CRole* role)
{
    const auto owned = role->GetWingMask();
    const auto earned = WithEarnedWingMilestones(owned, role->GetWingLevel());
    if (earned == owned)
        return false;

    // Publish once through the normal variable and wing snapshot paths.
    role->SetVariable(ROLE_VAR_WING_MASK, static_cast<INT32>(earned));
    return true;
}
void EnsureWingActivated(CRole* r){
    // Native395 initializes the first real wing to level1. Older grants only
    // saved ownership, leaving a level0 character permanently "not activated".
    // Repair through the normal role/load path and apply the actual level row
    // once; never fabricate a client-only level or touch stored items directly.
    if(r&&(r->GetWingMask()&0x03ffffffu)&&r->GetWingLevel()==0&&CDataManager<WINGS_LEVEL_ENTRY>::GetInstance().GetData(1)){
        r->SetVariable(ROLE_VAR_WING_LEVEL,1);r->ApplyWingLevelAttr(0,1);
        INF("Wing activation level initialized role=%u level=1 from authoritative owned mask",r->GetObjID());
    }
}
int WingPower(CRole* r){int total=0;for(const auto& w:data::Wings)if(r->HasWing(w.id))total+=w.exp;return total;}
bool SlotReady(CRole* r,int slot){return slot>=0&&slot<3&&r->GetWingLevel()>=(slot+1)*20&&WingPower(r)>=(200<<slot);}
bool WingSkill(CRole* r,int id){if(r->GetCurrentWingID()==id&&r->HasWing(id))return true;for(int slot=0;slot<3;++slot)if(SlotReady(r,slot)&&r->GetVariable(FirstWingSlot+slot)==id&&r->HasWing(id))return true;return false;}
CAuraInstance* Append(CRole* r,int id,int ms,int x=0,int stacks=1){auto* t=CSpellConfig::GetInstance().FindAuraTemplate(id);if(!t)return nullptr;ExtraParam ex{};ex.m_nX[0]=x;return r->AppendAura(t,r,r->GetObjID(),&ex,ms?CONVERT_TIME(ms):0,stacks,0,0);}
int Main(CRole* r){switch(r->GetClass()){case clsWarrior:case clsSpear:return catPhyAtk;case clsMage:case clsSorcerer:return catMagAtk;case clsTaoist:return catTaoAtk;case clsRogue:return catStabAtk;case clsArcher:return catArcheryAtk;default:return 0;}}
int Upgrade(CRole* r){
    if(!r||r->GetMoveState()==CMS_STALL||r->GetTrade()->IsTrading())return errItemCannotUse;
    if(!r->GetWingMask()){Say(r,reinterpret_cast<const char*>(u8"请先激活一种幻翼。"));return errItemCannotUse;}
    const int old=r->GetWingLevel(),level=old+1;const auto* row=CDataManager<WINGS_LEVEL_ENTRY>::GetInstance().GetData(level);
    if(!row){Say(r,reinterpret_cast<const char*>(u8"幻翼已达到最高等级。"));return errItemCannotUse;}
    if(level>r->GetLevel()){Say(r,reinterpret_cast<const char*>(u8"幻翼等级不能超过角色等级。"));return errItemCannotUse;}
    auto* bag=r->GetItemBag();if(!bag)return errItemCannotUse;
    struct Take{unsigned char con,slot;short count;};std::vector<Take> take;std::map<int,int> costs;
    for(int i=0;i<2;++i)if(row->m_nConsumeItemID[i]>0&&row->m_nConsumeItemCnt[i]>0)costs[row->m_nConsumeItemID[i]]+=row->m_nConsumeItemCnt[i];
    UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);
    for(const auto& cost:costs){int left=cost.second;for(int con:{CONSLOT_DEFAULT,CONSLOT_RESOURCE})for(int slot=0;slot<sizes[con]&&left>0;++slot){auto* item=bag->GetItem(static_cast<UINT8>(con),static_cast<UINT8>(slot));if(!item||item->m_pTemplate->m_nTemplateID!=cost.first)continue;int available=item->m_pTemplate->m_byDurType==DURTYPE_STACK?item->m_iteminfo.m_nCurDur:1;while(available>0&&left>0){int amount=(std::min)({left,available,32767});take.push_back({static_cast<unsigned char>(con),static_cast<unsigned char>(slot),static_cast<short>(amount)});left-=amount;available-=amount;}}if(left){Say(r,reinterpret_cast<const char*>(u8"升级幻翼所需材料不足。"));return errItemNotEnough;}}
    // World processing is single-threaded. The complete plan is verified before
    // any deletion; both bags are included and no INT16 aggregate may overflow.
    for(const auto& t:take)if(bag->DeleteItemPos(t.con,t.slot,t.count,ITEMLOG_SCRIPT,0)!=errSuccess){WRN("Wing material deletion failed after complete precheck role=%u",r->GetObjID());return errItemCannotUse;}
    r->SetVariable(ROLE_VAR_WING_LEVEL, level);
    RestoreEarnedWingMilestones(r);
    r->ApplyWingLevelAttr(old, level);
    r->SyncWingInfo(TRUE);
    return errSuccess;
}
void Send(CRole* viewer,unsigned opcode,const std::vector<unsigned char>& b,bool broadcast=false){CCliMessageHandler::GetInstance().DoWsAppearance(viewer,UINT16(opcode),reinterpret_cast<const char*>(b.data()),unsigned(b.size()),broadcast?TRUE:FALSE);}
std::vector<unsigned char> FashionBroadcast(CRole* r){std::vector<unsigned char>b(18,0);Put(b,0,420,2);Put(b,2,r->GetObjID(),4);const unsigned now=CGameWorld::GetInstance().GetGameTime();for(int slot=0;slot<3;++slot){const int id=Selected(r,slot);if(Visible(r,slot)&&Owned(r,id,now))Put(b,6+slot*4,id,4);}return b;}
void SendFashion(CRole* r){
    const unsigned now=CGameWorld::GetInstance().GetGameTime();unsigned count=0;for(const auto& c:data::Coutures)if(Owned(r,c.id,now))++count;
    // The list and the panel's ID -> expiry lookup are distinct.
    // Permanent parts have a present key with no positive deadline.
    std::vector<unsigned char>b(436+count*8,0);
    Put(b,432,count,4);
    unsigned entry=436;
    for(const auto& c:data::Coutures){
        if(!Owned(r,c.id,now))continue;
        const int expiry=r->GetVariable(Expiry(Index(c.id)));
        Put(b,entry,c.id,4);
        Put(b,entry+4,expiry==-1?0u:unsigned(expiry),4);
        entry+=8;
    }
    Put(b,0,419,2);Put(b,2,b.size(),2);Put(b,4,count,4);unsigned at=8;
    for(const auto& c:data::Coutures)if(Owned(r,c.id,now)){Put(b,at,c.id,4);at+=4;}
    for(int slot=0;slot<3;++slot){const int id=Selected(r,slot);if(Owned(r,id,now))Put(b,408+slot*4,id,4);Put(b,420+slot*4,Visible(r,slot)?1:0,4);}
    Send(r,419,b);
}
// WS297 is a local display callback, also emitted while assembling a scene.
// Never use it or the legacy saved bit 18 to mask the equipped model.
std::vector<unsigned char> WingBroadcast(CRole* r){
    std::vector<unsigned char>b(8,0);Put(b,0,r->GetObjID(),4);
    const int id=r->GetCurrentWingID();
    Put(b,4,CurrentWing(id)?id:0,4);return b;
}
void BroadcastWing(CRole* r){
    if(!r||!r->GetRegion())return;
    auto role=[&](CRole* viewer)->BOOL{SyncWingTo(r,viewer);return TRUE;};
    auto region=[&](CRegion* value)->BOOL{return value->TraverseRole(role);};
    r->GetRegion()->Traverse9Region(region);
}
// 419 initializes the wardrobe. 420 addresses the live scene actor.
// Do not depend on region membership to deliver a player's own appearance.
// Supplemental armor models are visual only. Restore the equipped chest on hide.
void SendLook(CRole* r,CRole* viewer,const std::vector<unsigned char>& frame,bool restore=false,bool restoreHead=false){
    const int body=BodyOverride(r);
    const int head=HeadOverride(r);
    auto& messages=CCliMessageHandler::GetInstance();
    auto sendSlot=[&](UINT8 slot,int display,bool clear){
        if(!display && !clear)return;
        if(!display){
            auto* bag=r->GetItemBag();
            if(!bag)return;
            auto* item=bag->GetItem(CONSLOT_EQUIPPED,slot);
            display=item?item->m_iteminfo.m_nTemplateID:0;
        }
        messages.SendCoutureSlot(viewer,r,slot,display);
    };
    // Rebuild the base before the hair. Apply native face/hair last.
    sendSlot(NES_BODY,body,restore);
    sendSlot(NES_HEAD,head,restoreHead);
    if(viewer==r)RoleState(r).headShown=head!=0;
    Send(viewer,420,frame);
    if(viewer==r && frame.size()==18 && !Read(frame.data()+6,4) &&
       (restoreHead || r->GetHairType() || r->GetHairColor() || r->GetFaceType()))
        messages.DoWsAppearance(r,309,nullptr,0,FALSE);
    // The local actor also rebuilds its skeleton after the last costume frame.
    // Coalesce a single late reattach per scene visit and resolve the current wing at delivery.
    if(viewer==r && CurrentWing(r->GetCurrentWingID()) && r->GetSessionID()){
        auto& state=RoleState(r);
        state.pendingWings[r->GetObjID()]={r->GetSessionID(),r->GetSessionID(),state.visit,VisualMs()+500};
    }
    if(viewer!=r)SyncWingTo(r,viewer);
}
void SendOwnLook(CRole* r,bool restore=false){
    SendLook(r,r,FashionBroadcast(r),restore,RoleState(r).headShown && !HeadOverride(r));

}
void PublishLook(CRole* r,bool restore=false){
    // An explicit choice supersedes both pending scene refreshes.
    RoleState(r).arrival={};
    const bool restoreHead=RoleState(r).headShown && !HeadOverride(r);
    const bool updateChest=restore || BodyOverride(r)!=0;
    if(updateChest)CCliMessageHandler::GetInstance().SendRoleAppearance(r,r,0,true);
    SendOwnLook(r,restore);
    if(!r->GetRegion())return;
    const auto frame=FashionBroadcast(r);
    auto other=[&](CRole* viewer)->BOOL{if(viewer!=r){
        if(updateChest)CCliMessageHandler::GetInstance().SendRoleAppearance(viewer,r,0,true);
        SendLook(r,viewer,frame,restore,restoreHead);
    }return TRUE;};
    auto region=[&](CRegion* cell)->BOOL{return cell->TraverseRole(other);};
    r->GetRegion()->Traverse9Region(region);
}
void FlushSceneLook(CRole* r, SceneLook& arrival){
    if(!arrival.scene)return;
    if(arrival.scene!=r->GetScene() || arrival.session!=r->GetSessionID()){
        arrival={};return;
    }
    // EnterScene is followed by actor creation and equipment updates in the
    // same world turn. An earlier role snapshot can be overwritten by them.
    const long long now=VisualMs();
    if(arrival.firstFrame){
        if(CGameWorld::GetInstance().GetGameFrame()<arrival.firstFrame)return;
        arrival.firstFrame=0;
        if(now>=arrival.retryMs)arrival={};
    }else{
        if(now<arrival.retryMs)return;
        arrival={};
    }
    // Recheck ownership, expiry and visibility. Never replay captured IDs.
    const auto gameTime=CGameWorld::GetInstance().GetGameTime();
    const bool body=Visible(r,1)&&Owned(r,Selected(r,1),gameTime);
    const bool head=Visible(r,0)&&Owned(r,Selected(r,0),gameTime);
    if(!body && !head){
        if(CurrentWing(r->GetCurrentWingID()))SyncWingTo(r,r);
        else arrival={};
        return;
    }
    if(body && BodyOverride(r))
        CCliMessageHandler::GetInstance().SendRoleAppearance(r,r,0,true);
    SendOwnLook(r);
}
// WS64 can create a remote actor before its skeleton is available. Coalesce
// appearance events and recheck both endpoints on the viewer's normal tick.
// Never retain a role pointer or replay an old model from a queued request.
void FlushPendingWings(CRole* viewer,Applied& state){
    if(state.pendingWings.empty())return;
    const auto now=VisualMs();
    for(auto it=state.pendingWings.begin();it!=state.pendingWings.end();){
        if(now<it->second.due){++it;continue;}
        const auto id=it->first;
        const auto task=it->second;
        it=state.pendingWings.erase(it);
        if(task.viewerSession!=viewer->GetSessionID() || now-task.due>3000)continue;
        auto* actor=CGameWorld::GetInstance().FindRole(id);
        if(!actor || actor->GetSessionID()!=task.actorSession ||
           (actor!=viewer && actor->IsHidden()) || actor->IsLoading() || actor->GetState()!=rsPlaying ||
           !viewer->GetScene() || actor->GetScene()!=viewer->GetScene() ||
           RoleState(actor).visit!=task.actorVisit)continue;
        auto* a=actor->GetRegion();
        auto* b=viewer->GetRegion();
        if(!a || !b || g_Abs(a->GetRegionX()-b->GetRegionX())>1 ||
           g_Abs(a->GetRegionY()-b->GetRegionY())>1)continue;
        if(actor==viewer && !CurrentWing(actor->GetCurrentWingID()))continue;
        Send(viewer,393,WingBroadcast(actor));
    }
}
void FlushVisuals(CRole* r){
    if(r->IsLoading()||r->GetState()!=rsPlaying||!r->GetRegion())return;
    auto& state=RoleState(r);
    auto pending=state.visuals.Take(VisualMs());
    if(pending.wing){SyncWing(r);BroadcastWing(r);}
    if(pending.costume){
        SendFashion(r);
        PublishLook(r,pending.restore && !BodyOverride(r));
    }
    FlushSceneLook(r,state.arrival);
    FlushPendingWings(r,state);
}
}
bool WingFeatureEnabled(){return WingsEnabled;}
void SyncWing(CRole* r){if(!r)return;std::vector<unsigned char>b(28,0);Put(b,0,WingsEnabled?1:0,4);Put(b,4,CurrentWing(r->GetCurrentWingID())?r->GetCurrentWingID():0,4);Put(b,8,unsigned((std::max)(0,r->GetWingLevel())),4);for(int slot=0;slot<3;++slot){const int id=r->GetVariable(FirstWingSlot+slot);// UI_UnrealWing uses a negative slot to mean locked, 0 for unlocked empty.
        const unsigned value=!SlotReady(r,slot) ? 0xffffffffu :
            (CurrentWing(id)&&r->HasWing(id) ? unsigned(id) : 0u);
        Put(b,12+slot*4,value,4);}unsigned count=0;for(int bit=0;bit<26;++bit)if(r->GetWingMask()&(1u<<bit)){b.resize(b.size()+4);Put(b,28+count*4,39501+bit,4);++count;}Put(b,24,count,4);Send(r,392,b);}
int BodyOverride(CRole* r){
    if (!r || !Visible(r,1)) return 0;
    const int id = Selected(r,1);
    if (!id || !Owned(r,id,CGameWorld::GetInstance().GetGameTime())) return 0;
    // Normal display carriers indexed by the client. Combat variants remain
    // available to the client's animation logic. Never equip a display item.
    switch(id){
        case 1: return 99999300;
        case 4: return 99999200;
        case 7: return 99999400;
        case 10: return 99999600;
        case 13: return 99999500;
        case 16: return 99999700;
        case 19: return 99999800;
        case 22: return 99999900;
        case 25: return 99999910;
        case 28: return 99999920;
        case 31: return 99999930;
        default: return 0;
    }
}
int HeadOverride(CRole* r){
    if (!r || !Visible(r,0)) return 0;
    const int id=Selected(r,0);
    if (!id || !Owned(r,id,CGameWorld::GetInstance().GetGameTime())) return 0;
    switch(id){
        case 5: return 99999201;
        case 23: return 99999901;
        case 26: return 99999911;
        case 29: return 99999921;
        case 32: return 99999931;
        default: return 0;
    }
}
void EquipmentVisualChanged(CRole* r,unsigned container,unsigned slot){
    if(!r || container!=CONSLOT_EQUIPPED || r->IsLoading())return;
    if((slot==NES_HEAD && HeadOverride(r)) || (slot==NES_BODY && (BodyOverride(r)||HeadOverride(r))))
        RoleState(r).visuals.Costume(false);
}
void SyncWingTo(CRole* r,CRole* viewer){
    if(!r||!viewer||(viewer!=r && r->IsHidden()))return;
    if(r==viewer){Send(viewer,393,WingBroadcast(r));return;}
    if(!viewer->GetScene() || r->GetScene()!=viewer->GetScene() ||
       !viewer->GetSessionID() || !r->GetSessionID())return;
    auto& tasks=RoleState(viewer).pendingWings;
    if(!CurrentWing(r->GetCurrentWingID())){
        tasks.erase(r->GetObjID());
        Send(viewer,393,WingBroadcast(r));
        return;
    }
    // One pending update per pair. A subsequent WS64 can rebuild the mesh.
    tasks[r->GetObjID()]={r->GetSessionID(),viewer->GetSessionID(),
                          RoleState(r).visit,VisualMs()+500};
}
void SyncTo(CRole* r,CRole* viewer){
    if(!r||!viewer)return;
    if(viewer==r){SyncWingTo(r,r);SendOwnLook(r);}
    else SendLook(r,viewer,FashionBroadcast(r));
}
void BroadcastToScene(CRole* r){if(r && changingWing!=r)BroadcastWing(r);}
void CancelSceneLook(CRole* r){
    if(!r)return;
    auto it=applied.find(r->GetObjID());
    if(it!=applied.end() && it->second.owner==r){
        it->second.arrival={};
        it->second.pendingWings.clear();
        ++it->second.visit;
    }
}
void QueueSceneLook(CRole* r){
    if(!r || !r->GetScene() || !r->GetSessionID())return;
    auto& arrival=RoleState(r).arrival;
    arrival={};
    const auto now=CGameWorld::GetInstance().GetGameTime();
    if(!(Visible(r,1)&&Owned(r,Selected(r,1),now)) &&
       !(Visible(r,0)&&Owned(r,Selected(r,0),now)) && !CurrentWing(r->GetCurrentWingID()))return;
    // One early owner-only model refresh and one bounded slow-load retry.
    // Intra-map teleports use the same leave/enter sequence as cross-map.
    arrival={r->GetScene(),r->GetSessionID(),
        static_cast<long long>(CGameWorld::GetInstance().GetGameFrame())+1,VisualMs()+1500};
}
void Sync(CRole* r){if(!r||changingWing==r)return;Refresh(r);SyncWing(r);SendFashion(r);SyncTo(r,r);
    auto& state=applied[r->GetObjID()];
    if(!state.reserveSynced){
        state.reserveSynced=true;
        if(r->GetExtraExp()>0)CCliMessageHandler::GetInstance().DoExtraExpChange(r);
    }}
void Forget(CRole* r){if(r){menus.erase(r->GetObjID());applied.erase(r->GetObjID());}}
int Power(CRole* r){if(!r)return 0;auto it=applied.find(r->GetObjID());return it!=applied.end()&&it->second.owner==r?it->second.power:0;}
int HolyMaximum(CRole* r){if(!r)return 0;auto it=applied.find(r->GetObjID());return it!=applied.end()&&it->second.owner==r?it->second.holy:0;}
int PanelBonus(CRole* r,int wire){
    if(!r)return 0;
    auto* s=State(r);
    if(wire==67)return (s?s->holyMin:0)+cqyh::holy_stone::Min(r);
    if(wire==68)return (s?s->holy:0)+cqyh::holy_stone::Max(r);
    if(!s)return 0;
    const int main=Main(r);
    const bool magic=main==catMagAtk||main==catTaoAtk;
    auto rate=[](int points,int base){return points>0?int(INT64(points)*RATE_MAX/(base+points)):0;};
    switch(wire){
      case 77:return rate(s->slow,3000);
      case 78:return rate(s->bind,4000);
      case 79:return magic?0:rate(s->burn,2000);
      case 80:return magic?rate(s->burn,2000):0;
      case 83:return rate(s->bleedResist,2000);
      case 84:return rate(r->GetAttr(catBurnResist),2000);
      case 87:return magic?0:s->heal;
      case 88:return magic?s->heal:0;
      case 100:return s->magHit;
      case 101:return s->holyResistMin;
      case 102:return s->holyResistMax;
      case 107:return s->monsterMax;
      default:return 0;
    }
}
bool CanCast(CRole* r,int spell){if(!r)return false;int wing=spell==27128?39516:spell==27133?39521:spell==27136?39523:0;return !wing||WingSkill(r,wing);}
void Cast(CRole* r,int spell){
    if(!r||!CanCast(r,spell))return;const auto& policy=Policy();
    if(spell==27128){if(auto* old=r->GetFirstAura(27128))r->RemoveAura(old,FALSE);Append(r,27128,policy.shieldDurationMs,int(INT64(r->GetAttr(catMaxHp))*policy.shieldRate/10000));}
    else if(spell==27133){if(auto* old=r->GetFirstAura(27133))r->RemoveAura(old,FALSE);Append(r,27133,0,6,6);}
    else if(spell==27136){if(auto* old=r->GetFirstAura(27140))r->RemoveAura(old,FALSE);Append(r,27140,12000);applied[r->GetObjID()].next=0;Refresh(r);}
}
int MagicHit(CCharacter* r){auto* s=State(r);return s?s->magHit:0;}
int StatusBonus(CCharacter* r,int kind){auto* s=State(r);if(!s)return 0;switch(kind){case 0:return s->burn;case 1:return s->bleedResist;case 2:return s->bind;case 3:return s->slow;default:return 0;}}
void Outgoing(CBullet* b){
    if(!b||b->GetBulletType()!=betDamage||b->GetEffectValue()<0||b->GetEffectFlag().CheckFlag(sfbDodge)||b->GetEffectFlag().CheckFlag(sfbMiss))return;
    auto* caster=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* target=b->GetTarget();auto* s=State(caster);if(!s||!target||target->IsDead())return;auto* r=static_cast<CRole*>(caster);INT64 value=b->GetEffectValue();
    if(value>0 && s->monsterMax && target->GetObjType()==otNpc){
        auto* npc=static_cast<CNpc*>(target);
        if(!npc->GetPetType() && npc->GetNpcData()->bProfit)value+=g_Random(s->monsterMax+1);
    }
    const int low=s->holyMin+cqyh::holy_stone::Min(r), high=s->holy+cqyh::holy_stone::Max(r);
    const int holy=g_Random(low,(std::max)(low,high)+1);int resistance=0;if(auto* other=State(target))resistance=g_Random(other->holyResistMin,(std::max)(other->holyResistMin,other->holyResistMax)+1);
    value+=(std::max)(0,holy-resistance)/(b->GetSpellAttr(satMaxTargetCount)>1?4:1);
    const auto now=CGameWorld::GetInstance().GetGameTick();const auto& policy=Policy();
    if(WingSkill(r,39514)&&target->GetObjType()==otNpc){auto* npc=static_cast<CNpc*>(target);if(!npc->GetPetType()&&npc->GetNpcData()->bProfit){if(!s->monsterAt)s->monsterAt=now;if((now-s->monsterAt)%unsigned(policy.monsterCycleMs)<unsigned(policy.monsterDurationMs)){const int rate=policy.redMoonFlesh.count(npc->GetNpcData()->nTemplateID)?policy.redMoonRate:policy.monsterRate;value+=value*rate/10000;}}}
    if(value>0&&WingSkill(r,39521)&&now>=s->featherAt)if(auto* feathers=r->GetFirstAura(27133)){
        int& remaining=feathers->GetExtraParam()->m_nX[0];if(remaining>0){--remaining;s->featherAt=now+1000;value+=value*policy.featherRate/10000;
            auto* delay=target->GetFirstAura(27135);int stacks=delay&&delay->GetCasterID()==r->GetObjID()?(std::min)(6,delay->GetStackCount()+1):1;
            if(delay&&delay->GetCasterID()==r->GetObjID())target->RemoveAura(delay,FALSE);
            if(auto* aura=CSpellConfig::GetInstance().FindAuraTemplate(27135)){ExtraParam ex{};ex.m_nX[0]=int(INT64(r->GetAttr(Main(r)+1))*policy.delayedMainRate*stacks/10000);target->AppendAura(aura,r,r->GetObjID(),&ex,CONVERT_TIME(3000),stacks,0,0);}
            if(!remaining)r->RemoveAura(feathers,FALSE);else{feathers->SetStackCount(remaining);CCliMessageHandler::GetInstance().DoAuraChange(r,feathers);}
        }
    }
    b->SetEffectValue(int((std::min)(value,INT64(INT_MAX))));
}
void Incoming(CBullet* b){
    if(!b||b->GetBulletType()!=betDamage||b->GetEffectValue()<=0)return;b->SetEffectValue(AbsorbDamage(b->GetTarget(),b->GetEffectValue()));
}
int AbsorbDamage(CCharacter* target,int damage){
    if(!target||target->GetObjType()!=otRole||damage<=0)return damage;auto* r=static_cast<CRole*>(target);if(!WingSkill(r,39516))return damage;
    if(auto* shield=r->GetFirstAura(27128)){int& left=shield->GetExtraParam()->m_nX[0];int absorbed=(std::min)((std::max)(0,left),damage);left-=absorbed;damage-=absorbed;if(!left)r->RemoveAura(shield,FALSE);}return damage;
}
// Full collection bonuses follow CoutureSet ownership, independently of visual selection.
// The client defines durations. The three balance values below are local defaults.
namespace {
constexpr int kCoutureRootBasisPoints = 1000;
constexpr int kCoutureTeamRadiusTiles = 8;
constexpr int kCoutureHasteBasisPoints = 1000;
constexpr int kCoutureStepReduction = 10000 - (100000000 + (10000 + kCoutureHasteBasisPoints) / 2) /
                                               (10000 + kCoutureHasteBasisPoints);

bool CoutureComplete(CRole* role, int set, unsigned now) {
    for (const auto& row : data::Sets) {
        if (row.id != set || row.cls != role->GetClass()) continue;
        int count = 0;
        for (const auto& piece : data::Coutures)
            if (piece.set == set && Owned(role, piece.id, now)) ++count;
        return count >= row.count;
    }
    return false;
}

void CoutureHit(CRole* role, CCharacter* target) {
    if (!role || role == target || role->IsDead() || role->IsLoading() ||
        !role->GetScene() || role->GetScene() != target->GetScene() || role->GetState() != rsPlaying)
        return;
    auto& world = CGameWorld::GetInstance();
    const auto now = world.GetGameTime();
    // 200241: one roll per second, then a separate cooldown after an actual application.
    if (!target->IsDead() && role->GetFirstAura(25940) && !role->GetFirstAura(25941) &&
        !role->GetFirstAura(25943) && CoutureComplete(role, 5, now) && Append(role, 25941, 0) &&
        g_Random(10000) < kCoutureRootBasisPoints) {
        if (auto* root = CSpellConfig::GetInstance().FindAuraTemplate(25942))
            if (target->AppendAura(root, role, role->GetObjID(), nullptr, 0, 1, 0, 0))
                Append(role, 25943, 0);
    }
    // 200242: positive chase effect on nearby teammates, negative lockout on caster.
    if (!role->GetTeamID() || !role->GetFirstAura(25950) || role->GetFirstAura(25952) ||
        !CoutureComplete(role, 6, now)) return;
    auto* team = world.FindTeam(role->GetTeamID());
    auto* haste = CSpellConfig::GetInstance().FindAuraTemplate(25951);
    if (!team || !haste) return;
    const INT64 radius = INT64(kCoutureTeamRadiusTiles) * GRID_WIDTH;
    bool triggered = false;
    for (int i = 0; i < team->GetMaxMemberCount(); ++i) {
        const auto id = team->GetMemberTable(i).dwRoleID;
        if (!id || id == role->GetObjID()) continue;
        auto* member = world.FindValidRole(id);
        if (!member || member->GetState() != rsPlaying || member->IsDead() || member->IsLoading() ||
            member->GetScene() != role->GetScene() || member->GetTeamID() != role->GetTeamID() ||
            member->GetFirstAura(25951)) continue;
        const INT64 dx = INT64(member->GetX()) - role->GetX();
        const INT64 dy = INT64(member->GetY()) - role->GetY();
        if (dx * dx + dy * dy > radius * radius) continue;
        if (member->AppendAura(haste, role, role->GetObjID(), nullptr, 0, 1, 0, 0)) {
            triggered = true;
            if (auto* state = State(member)) state->next = 0;
            Refresh(member);
        }
    }
    if (triggered) Append(role, 25952, 0);
}
} // namespace


void AppliedDamage(CBullet* b,int actual){
    if(!b||actual<=0||b->GetBulletType()!=betDamage)return;auto* source=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* target=b->GetTarget();auto* s=State(source);
    if(!s||!target)return;
    CoutureHit(static_cast<CRole*>(source),target);
    if(target->IsDead())return;
    // Reference MapObject damage status rolls: strength/(strength+cap).
    // Only an actual successful damaging hit may trigger these statuses.
    auto append=[&](int id,int strength,int resist,int cap){strength=(std::max)(0,strength-resist);if(!strength||g_Random(strength+cap)>=strength)return;auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);if(info)target->AppendAura(info,source,source->GetObjID(),nullptr,0,1,0,0);};
    append(2576,s->slow,0,3000);append(2577,s->bind,0,4000);
    const int attack=b->GetSpellAttr(satAttackType);const bool physical=attack==spatPhy||attack==spatStab||attack==spatArchery;
    append(physical?2578:2579,s->burn,physical?StatusBonus(target,1):target->GetAttr(catBurnResist),2000);
}
void AuraTimeup(CAuraInstance* aura,CCharacter* owner){
    if(!aura||!owner||owner->IsDead())return;const int id=aura->GetID();if(id==38580||id==47530||id==47910||id==47560){
        auto* caster=CGameWorld::GetInstance().FindValidCharacter(aura->GetCasterID());
        if(caster&&caster->GetScene()==owner->GetScene()&&!caster->IsDead()&&caster->CanAttack(owner)){
            owner->SetLastCasterID(caster->GetObjID());
            owner->DirectlyHpChange(-5*aura->GetStackCount());
        }
        return;
    }
    if(id==39460){auto* source=CGameWorld::GetInstance().FindValidCharacter(aura->GetCasterID());if(source&&source->GetScene()==owner->GetScene()){owner->SetLastCasterID(source->GetObjID());owner->DirectlyHpChange(-20);}return;}
    if(id==2600){if(owner->GetHp()>1)owner->DirectlyHpChange(-(std::min)(owner->GetHp()-1,(std::max)(1,owner->GetAttr(catMaxHp)/100)));return;}
    if(id!=27135&&id!=2578&&id!=2579)return;auto* caster=CGameWorld::GetInstance().FindValidCharacter(aura->GetCasterID());if(!caster||caster->GetScene()!=owner->GetScene())return;int damage=id==27135?(std::max)(0,aura->GetExtraParam()->m_nX[0]):(std::min)(30,(std::max)(0,owner->GetHp()-1));damage=AbsorbDamage(owner,damage);if(damage){owner->SetLastCasterID(caster->GetObjID());owner->DirectlyHpChange(-damage);}
}
void LegendChanged(CRole* r){
    if(!r)return;
    applied[r->GetObjID()].next=0;
    Refresh(r);
    CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);
}
void Refresh(CRole* r){
    if (!r) return;
    EnsureWingActivated(r);
    const bool restoredWing = RestoreEarnedWingMilestones(r);
    const unsigned now = CGameWorld::GetInstance().GetGameTime();
    auto& cache = applied[r->GetObjID()];
    if (cache.owner != r) { cache = Applied{}; cache.owner = r; }
    // Flush pending visual state on the role tick even while attributes are cached.
    if (!restoredWing && now < cache.next){FlushVisuals(r);return;}
    cache.next = now + 1;
    const bool hadBody=Selected(r,1)!=0 && Visible(r,1);bool expired=false;for(unsigned i=0;i<std::size(data::Coutures);++i){const int expiry=r->GetVariable(Expiry(i));if(expiry!=-1&&expiry!=0&&unsigned(expiry)<=now){r->SetVariable(Expiry(i),0);expired=true;}}
    for(int slot=0;slot<3;++slot)if(Selected(r,slot)&&!Owned(r,Selected(r,slot),now)){Select(r,slot,0);expired=true;}
    std::array<int,catTotal> attributes{},rates{};std::vector<int> auras;int power=0,holy=0;
    if(r->GetFirstAura(39380)){rates[catWalkSpeed]+=5000;rates[catRunSpeed]+=5000;}
    if(r->GetFirstAura(43341))attributes[catMaxHp]+=25;
    else if(r->GetFirstAura(43342))attributes[catMaxHp]+=30;
    else if(r->GetFirstAura(43343))attributes[catMaxHp]+=40;
    if(r->GetFirstAura(2596))attributes[catMaxHp]+=100;
    if(r->GetFirstAura(2597)){attributes[catPhyDef]+=5;attributes[catMaxPhyDef]+=5;}
    if(r->GetFirstAura(2598)){attributes[catMagDef]+=5;attributes[catMaxMagDef]+=5;}
    cache.monsterMax=cache.holyMin=cache.holyResistMin=cache.holyResistMax=cache.heal=cache.burn=cache.bleedResist=cache.magHit=cache.bind=cache.slow=0;
    // The retained server applies the worn wing's B bonus. Convert that into
    // the current/reference collection bonus without applying it twice.
    cqyh::legend::Each(r,[&](const auto& step){
        auto apply=[&](int key,int value){
            if(key>catDefault&&key<catTotal)attributes[key]+=value;
            else if(key==-101)cache.holyMin+=value;
            else if(key==-102)holy+=value;
        };
        apply(step.a,step.v);apply(step.b,step.w);power+=step.power;
    });
    for(const auto& w:data::Wings)if(r->HasWing(w.id)){rates[catMaxHp]+=w.hpRate;power+=w.power;}
    if(auto* worn=Wing(r->GetCurrentWingID()))rates[catMaxHp]-=worn->hpRate;
    const int main=Main(r);
    for(const auto& lv:data::WingLevels)if(lv.level<=r->GetWingLevel()){
        if(main){attributes[main]+=lv.minMain;attributes[main+1]+=lv.maxMain;}
        cache.heal+=lv.heal;cache.burn+=lv.burn;attributes[catAccurate]+=lv.accurate;cache.magHit+=lv.magHit;
        cache.holyMin+=lv.extra[0];holy+=lv.extra[1];cache.holyResistMin+=lv.extra[2];cache.holyResistMax+=lv.extra[3];attributes[catBurnResist]+=lv.extra[4];cache.bleedResist+=lv.extra[5];power+=lv.power;
    }
    if(WingSkill(r,39503)&&main){attributes[main]+=1;attributes[main+1]+=2;}
    if(WingSkill(r,39504))cache.holyResistMax=cache.holyResistMax*150/100;
    if(WingSkill(r,39510))cache.holyResistMax+=10;
    if(WingSkill(r,39511))cache.burn+=45;
    if(WingSkill(r,39518)){cache.bind+=90;cache.slow+=90;}
    if(WingSkill(r,39522))attributes[catMaxHp]+=50;
    // A single 25951 applies once. The existing rate diff removes it at expiry.
    if(r->GetFirstAura(25951)){
        rates[catWalkSpeed]-=kCoutureStepReduction;
        rates[catRunSpeed]-=kCoutureStepReduction;
    }
    // Native speed attributes store step duration. 1/1.16 rounded to RATE_MAX
    // is 8620, so -1380 duration units gives the described +16% movement.
    if(r->GetFirstAura(27140)&&WingSkill(r,39523)){rates[catWalkSpeed]-=1380;rates[catRunSpeed]-=1380;attributes[catMaxPhyDef]+=10;attributes[catMaxMagDef]+=10;if(main)attributes[main+1]+=5;
        for(int type=0;type<auetTotal;++type){auto* a=r->GetAuraList().BeginAura(type);while((a=r->GetAuraList().NextAura(type,a))!=nullptr)if(a->GetID()==2576||(a->GetAttr(aatType)==auetType16&&a->GetAttr(aatCategory)==acNegative))r->RemoveAura(a,FALSE);}}
    if(!r->IsLoading())for(const auto& active:std::array<std::array<int,2>,3>{{{{39516,27128}},{{39521,27133}},{{39523,27136}}}}){bool available=WingSkill(r,active[0]);auto* learned=r->GetSpellBook().GetSpellSet(active[1]);if(available&&!learned&&CSpellConfig::GetInstance().FindSpellTemplate(active[1],0,0))r->LearnSpell(active[1],0,FALSE,TRUE);if(!available&&learned)r->RemoveSpell(active[1]);}
    for(const auto& set:data::Sets){if(set.cls!=r->GetClass())continue;int count=0;for(const auto& c:data::Coutures)if(c.set==set.id&&Owned(r,c.id,now))++count;if(count<set.count)continue;
        // The two +80 resists share the native general resistance multiplier.
        // 66204 is absent from this client. Use the item description and a 0-4 holy guard.
        if(set.id==9){cache.monsterMax+=2;cache.holyResistMax+=4;}
        // Scalar bonuses here. On-hit 200241/200242 are handled in CoutureHit.
        // Apply their current values rather than silently relying on older
        // three-class ATTRIBUTE_DATA IDs (which omit stab/archery/holy rows).
        for(int id:set.attrs)if(id>0)for(const auto& effect:data::Effects)if(effect.id==id){if(effect.attribute>catDefault&&effect.attribute<catTotal)attributes[effect.attribute]+=effect.value;holy+=effect.holyMax;break;}
        if(set.aura>0&&CSpellConfig::GetInstance().FindAuraTemplate(set.aura))auras.push_back(set.aura);
        power+=set.power;
    }
    for(const auto& w:data::Wings)if(w.aura&&WingSkill(r,w.id)&&CSpellConfig::GetInstance().FindAuraTemplate(w.aura))auras.push_back(w.aura);
    for(int id=catDefault+1;id<catTotal;++id)if(attributes[id]!=cache.attributes[id])r->GetAttrList().AddAttrA(r,id,attributes[id]-cache.attributes[id]);cache.attributes=attributes;
    for(int id=catDefault+1;id<catTotal;++id)if(rates[id]!=cache.rates[id])r->GetAttrList().AddAttrB(r,id,rates[id]-cache.rates[id]);cache.rates=rates;
    for(int id:cache.auras)if(std::find(auras.begin(),auras.end(),id)==auras.end())if(auto* buff=r->GetFirstAura(id))r->RemoveAura(buff,FALSE);
    for(int id:auras)if(!r->GetFirstAura(id)){auto* aura=CSpellConfig::GetInstance().FindAuraTemplate(id);if(aura)r->AppendAura(aura,r,r->GetObjID(),nullptr,0,1,0,0);}cache.auras=auras;cache.power=power;cache.holy=holy;
    if(r->GetHp()>r->GetAttr(catMaxHp))r->SetHp(r->GetAttr(catMaxHp));
    if(r->GetMp()>r->GetAttr(catMaxMp))r->ChangeMp(r->GetAttr(catMaxMp)-r->GetMp());
    if(!r->IsDead()&&!r->IsLoading()){
        // HealAttrValue participates in the class hit-recovery calculation.
        // Only the specific 39507 form grants independent timed regeneration.
        if(WingSkill(r,39507)){if(!cache.flowAt)cache.flowAt=now+10;if(now>=cache.flowAt){r->DirectlyHpChange(15);cache.flowAt=now+10;}}
        else cache.flowAt=0;
    }
    // Includes equipment changes, level grants, activated forms and timed expirations.
    // DisplayAttributes already watches physical/magical recovery separately.
    if(!r->IsLoading()&&r->GetSessionID()&&r->GetScene()){
        constexpr int ids[]={67,68,77,78,79,80,83,84,100,101,102,107,87};
        std::array<int,13> current{};
        for(size_t i=0;i<current.size();++i)current[i]=PanelBonus(r,ids[i]);
        current.back()+=PanelBonus(r,88);
        if(!cache.panelReady||cache.panel!=current){
            cache.panelReady=CCliMessageHandler::GetInstance().DoTalentAttributes(r)!=FALSE;
            if(cache.panelReady)cache.panel=current;
        }
    }else cache.panelReady=false;
    if(expired&&!r->IsLoading()){SendFashion(r);PublishLook(r,hadBody && !BodyOverride(r));CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);}
    FlushVisuals(r);
}
bool ActivateItem(CRole* r,int item,int& result){
    if(CurrentWing(item)){
        result=errItemCannotUse;if(!r)return true;if(r->HasWing(item)){result=errItemNoConsumeUse;Say(r,reinterpret_cast<const char*>(u8"该幻翼已激活，无需重复使用。"));return true;}
        {
            WingChange change(r);
            if(!r->GrantWing(item))return true;
            result=r->EquipWing(item);
        }
        auto& state=RoleState(r);
        state.visuals.dirty.wing=true;
        state.next=0;
        Refresh(r);
        // Real first-grant notification. Native395 updates the wing panel and
        // activation hint; existing ownership queries/relogins must not emit it.
        if(result==errSuccess){std::vector<unsigned char> b(4,0);Put(b,0,unsigned(item),4);Send(r,395,b);}
        CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);return true;
    }
    return false;
}
bool CoutureOption(CRole* r,int option){
    if(option<910000||option>=940000)return false;
    auto it=menus.find(r->GetObjID());
    if(it==menus.end())return false;
    const auto menu=it->second;
    int part=option-menu.base;
    if(part<0||part>3)return false;
    menus.erase(it);
    if(part==3)return true;
    auto* bag=r->GetItemBag();
    auto* item=bag->GetItem(menu.bag,menu.slot);
    if(menu.role!=r||menu.scene!=r->GetScene()||CGameWorld::GetInstance().GetGameTime()>=menu.until||
       !item||item->m_iteminfo.m_llGuid!=menu.guid||item->m_pTemplate->m_nTemplateID!=menu.item){
        Say(r,reinterpret_cast<const char*>(u8"选择已失效，请重新打开时装礼包。"));return true;
    }
    choice=part;
    int result=bag->UseItem(menu.bag,menu.slot);
    choice=-1;
    if(result!=errSuccess)Say(r,reinterpret_cast<const char*>(u8"当前不能使用此时装礼包，物品已保留。"));
    return true;
}
bool UseCouture(CRole* r,int item,unsigned char bag,unsigned char slot,long long guid,int& result,bool& consumed){
    int first=0,days=0,count=1;
    bool choose=false,sets=false;
    constexpr int starts[]={4,1,7,10};
    if(item>=102001&&item<=102004){first=starts[item-102001];days=14;choose=true;}
    else if(item>=1500741&&item<=1500748){first=starts[(item-1500741)/2];days=item%2?7:30;choose=true;}
    else if(item>=1501629&&item<=1501631){first=1;days=item==1501629?30:item==1501630?14:7;choose=sets=true;count=3;}
    else if(item>=1501612&&item<=1501619){first=1+3*((item-1501612)/2);days=item%2?14:7;count=3;}
    else if(item>=1501621&&item<=1501628){constexpr int order[]={10,1,4,7};first=order[(item-1501621)/2];days=item%2?30:0;count=3;}
    else if(item==1500722||item==1500723||item==1500727||item==1500731||item==1501501){
        choose=item==1500722||item==1500723;first=item==1500731?1:4;days=item==1500723||item==1500727?14:7;count=choose?1:3;
    }else if(item==1501705||item==1501706||item==1501712){first=19;days=item==1501705?7:item==1501706?60:14;count=3;}
    int seconds=days*86400;
    if(!first)for(const auto& a:data::Activations)if(a.item==item){first=a.couture;seconds=a.seconds;break;}
    if(!first)return false;
    result=errSuccess;consumed=false;
    unsigned now=CGameWorld::GetInstance().GetGameTime();
    menus.erase(r->GetObjID());
    if(choose&&choice<0){
        const auto text=[](auto p){return reinterpret_cast<const char*>(p);};
        const char* names[]={text(u8"锁子黄金甲"),text(u8"凤翅紫金冠"),text(u8"藕丝步云履"),text(u8"藕混天"),text(u8"怒冲冠"),text(u8"步红莲"),text(u8"骨之铠"),text(u8"魂之冠"),text(u8"骸之步"),text(u8"龙鳞甲"),text(u8"虬龙顶"),text(u8"碧波步")};
        int base=nextOption;nextOption+=4;if(nextOption>=940000)nextOption=910000;
        std::string prompt=text(u8"<#Dft>请选择时装，确认后立即激活并开始计时，有效期");
        prompt+=std::to_string(days)+text(u8"天。<br>");
        for(int i=0;i<(sets?2:3);++i){
            auto label=sets?(i?text(u8"焱躯莲童全套"):text(u8"齐天大圣全套")):names[first-1+i];
            prompt+="<#SO:"+std::to_string(base+i)+">"+label+"<#SO/>";
        }
        prompt+="<#SO:"+std::to_string(base+3)+text(u8">取消<#SO/>");
        if(CCliMessageHandler::GetInstance().DoOpenDialog(r,0,prompt.c_str()))
            menus[r->GetObjID()]={r,r->GetScene(),now+60,guid,item,base,bag,slot};
        else result=errItemCannotUse;
        return true;
    }
    if(choose){if(choice<0||choice>=(sets?2:3))return true;first+=choice*(sets?3:1);}
    const bool hadBody=BodyOverride(r)!=0;
    unsigned expiry[3]{};bool change=false;
    for(int i=0;i<count;++i){
        int idx=Index(first+i);if(idx<0){result=errItemCannotUse;return true;}
        unsigned old=r->GetVariable(Expiry(idx));
        if(old==UINT_MAX)continue;
        unsigned long long end=seconds<0?2548152000ull:seconds?static_cast<unsigned long long>((std::max)(now,old))+seconds:UINT_MAX;
        if(end<=now||end<=old||(seconds&&end>=UINT_MAX))continue;
        expiry[i]=unsigned(end);change=true;
    }
    if(!change){Say(r,reinterpret_cast<const char*>(u8"已激活且无需续期，已保留道具。"));return true;}
    for(int i=0;i<count;++i){
        auto c=Find(first+i);
        if(expiry[i])r->SetVariable(Expiry(Index(c->id)),int(expiry[i]));
        Select(r,c->slot,c->id);
        r->SetVariable(Selection,int(Packed(r)&~(1u<<(15+c->slot))));
    }
    if(seconds>0){
        auto notice=std::string(reinterpret_cast<const char*>(u8"已激活时装，本次增加有效期 "))+std::to_string(seconds/86400)+reinterpret_cast<const char*>(u8" 天。");
        Say(r,notice.c_str());
    }else Say(r,reinterpret_cast<const char*>(seconds<0?u8"已激活限时时装，有效至2050年9月30日20时。":u8"已永久激活时装。"));
    consumed=true;applied[r->GetObjID()].next=0;
    auto& state=RoleState(r);
    state.visuals.Costume(hadBody);
    Refresh(r);
    CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);
    return true;
}

int Handle(CRole* r,const unsigned char* p,unsigned n){
    if(!r||!p||n<2)return errItemCannotUse;const unsigned op=Read(p,2);int result=errSuccess;
    // Loading and rebuilding the panel can alternate 0 and 1 with no
    // equipment change. Do not persist or echo either callback.
    if(op==297)return n==6 && Read(p+2,4)<=1 ? errSuccess : errItemCannotUse;
    if(op==524&&n==7&&Read(p+2,4)<3&&p[6]<=1){
        const unsigned bit=1u<<(15+Read(p+2,4)),old=Packed(r),next=p[6]?old&~bit:old|bit;
        const bool hadBody=BodyOverride(r)!=0;
        if(old==next)return errSuccess;
        r->SetVariable(Selection,int(next));
        SendFashion(r);
        PublishLook(r,RoleState(r).visuals.ClearCostume(hadBody) && !BodyOverride(r));
        CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    if (op==340 && n==2) {
        // Browsing needs the wardrobe only. Never rebuild the scene actor here.
        if(RoleState(r).visuals.WardrobeQuery(VisualMs()))SendFashion(r);
        return errSuccess;
    }
    if (op==296 && n==2) {
        // Opening the panel only needs the wing state and owned list.
        // World entry and the regular role tick handle appearance and effects.
        if(RoleState(r).visuals.WingQuery(VisualMs()))SyncWing(r);
        return errSuccess;
    }
    if(op==293&&n==2){result=Upgrade(r);applied[r->GetObjID()].next=0;Sync(r);if(result==errSuccess){CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);}return result;}
    if (op==295 && n==6) {
        const int wing=static_cast<int>(Read(p+2,4));
        if (!CurrentWing(wing) || !r->HasWing(wing)) return errItemCannotUse;
        if (r->GetCurrentWingID()==wing)return errSuccess;
        WingChange change(r);
        result=r->EquipWing(wing);
    }
    else if(op==523&&n==6){const unsigned id=Read(p+2,4);auto* c=Find(id);if(!c||!Owned(r,id,CGameWorld::GetInstance().GetGameTime()))return errItemCannotUse;// 338 is selection by ID, not a toggle. 339 owns visibility.
        const bool hadBody=BodyOverride(r)!=0;
        if(Selected(r,c->slot)!=int(id)||(c->slot!=0&&!Visible(r,c->slot))){
            if(c->slot!=0)r->SetVariable(Selection,int(Packed(r)&~(1u<<(15+c->slot))));
            Select(r,c->slot,id);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        }else return errSuccess;
        SendFashion(r);
        PublishLook(r,RoleState(r).visuals.ClearCostume(hadBody) && !BodyOverride(r));
        return errSuccess;}
    else if(op==294&&n==10){
        const int id=int(Read(p+2,4)),slot=int(Read(p+6,4));
        if(!CurrentWing(id)||!r->HasWing(id))return errItemCannotUse;
        if (slot==-1) {
            bool removed=false;
            for (int i=0;i<3;++i) {
                if (r->GetVariable(FirstWingSlot+i)!=id) continue;
                r->SetVariable(FirstWingSlot+i,0);
                removed=true;
            }
            if (!removed) return errItemCannotUse;
        } else {
            if (!SlotReady(r,slot)) {
                Say(r,reinterpret_cast<const char*>(u8"幻翼等级或化形之力不足，尚未解锁该技能槽。"));
                return errItemCannotUse;
            }
            for (int i=0;i<3;++i) {
                if (i==slot || r->GetVariable(FirstWingSlot+i)!=id) continue;
                Say(r,reinterpret_cast<const char*>(u8"同一幻翼不能同时放入多个技能槽。"));
                return errItemCannotUse;
            }
            if (r->GetVariable(FirstWingSlot+slot)==id) {
                SyncWing(r);
                return errSuccess;
            }
            r->SetVariable(FirstWingSlot+slot,id);
        }
        // Skill slots affect stats and abilities, not the equipped model.
        applied[r->GetObjID()].next=0;
        Refresh(r);
        SyncWing(r);
        CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);
        CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    else return errItemCannotUse;
    if(result==errSuccess){auto& state=RoleState(r);state.visuals.dirty.wing=true;state.next=0;Refresh(r);CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);}return result;
}
}
