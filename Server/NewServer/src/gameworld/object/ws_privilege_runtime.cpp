#include "stdafx.h"
#include "ws_privilege_runtime.h"
#include "ws_pickup_policy.h"
#include "ws_auto_supply.h"
#include "ws_appearance_runtime.h"
#include "ws_privilege_price_policy.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
namespace {
bool WsReadSupremeSettings(cqyh::privilege_price::Settings& settings){
 FILE* file=std::fopen("commonconfig/setting/ws_privilege_price.txt","rb");
 if(!file){if(errno==ENOENT){settings={cqyh::privilege::kSupremeCostYuanbao,cqyh::privilege::kSupremeDays};return true;}return false;}
 char bytes[4097];const size_t count=std::fread(bytes,1,sizeof(bytes),file);const bool ok=!std::ferror(file);std::fclose(file);
 return ok&&cqyh::privilege_price::Parse(std::string_view(bytes,count),settings);
}
}

#include "role.h"
#include "c2g_message.h"
#include "item_bag.h"
#include "title.h"
#include "game_world.h"
#include "message_handler.h"
#include "chat_def.h"
#include <fstream>
#include <sstream>
#include <map>
#include "region.h"
#include "npc.h"
#include "spell.h"
#include "spell_set.h"
#include "spell_instance.h"
#include "trade.h"
#include "stall.h"
#include "sorcerer_auto_skill.h"
#include "warrior_skills.h"
#include "imessage_notifier.h"
#include "ws_battle_policy.h"
#include "ws_hunt_path.h"
#include "ws_f12_protect.h"
#include "ws_f12_settings.h"
#include "ws_f12_protect_items.generated.h"
#include "mount_cast_policy.h"
#include "drop.h"
#include "scene.h"
#include "npc_data.h"
#include "grid_def.h"
#include "shop_data.h"
#include "npc_shop_mgr.h"
#include <array>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <set>

namespace {
using cqyh::battle::Options;
constexpr int kMinimumRunningHp=10; // Same threshold as CCharacter::RunTo.
struct BattleCast {
    unsigned id{}; bool switched{}; int expires{};
    std::vector<char> packet;
};
CRole* replayingBattleCast=nullptr;
void RejectBattleCast(CRole* role,const BattleCast& request,int error=errSpellCasting) {
    const int serial=request.switched?0:
        reinterpret_cast<const ExternalMessage::C2G_CAST_SPELL_EX*>(request.packet.data())->bySerial;
    role->ErrorCodeNotify(error,request.id,serial);
}
struct WsBattle {
    CRole* owner{}; CScene* scene{}; Options options{};
    bool explicitlyEnabled{}; // User switch; independent of temporary pause/resume.
    bool active{}, configured{}, walking{}, lootTurn{}, reanchor{}, manualResume{}, patrolling{};
    int patrolAt{}, patrolUntil{};
    int ring=1, edge=0, originX=0, originY=0;
    INT64 closest=LLONG_MAX;
    cqyh::hunt::RouteGuard route;
    cqyh::pickup::Receipts receipts;
    cqyh::supply::SalvageReceipts salvaged;
    cqyh::pickup::Wait lootWait;
    int pickupLogAt{},pickupSyncAt{},supplyAt{};
    int routeLogAt{};
    std::deque<BattleCast> selfCasts;
    INT64 x{},y{},lastX{},lastY{},destX{},destY{};
    UINT32 target{},drop{}; int hp{},targetProgress{},next{},scan{},lootScan{},moveAt{},castAt{},manualUntil{},movedAt{},progressAt{},idleAt{};
    cqyh::battle::Avoid avoid;
};
std::map<UINT32,WsBattle> battles;
struct DamageProtect {
 CRole* owner=nullptr;std::array<cqyh::f12::DamageRule,2> rules{};
 std::array<cqyh::f12::BasicRule,8> basic{};std::array<int,8> basicNext{};int nextInstant=0;
 bool usePackedSettings=false;
 int pending=-1,queuedAt=0,nextAttempt=0,nextPackNotice=0;
};
std::map<UINT32,DamageProtect> damageProtect;
bool ConfigureDamageProtect(CRole* role,const unsigned char* p,unsigned size) {
 if(size!=20||cqyh::battle::Read(p,2)!=902)return false;
 DamageProtect value;auto previous=damageProtect.find(role->GetObjID());
 if(previous!=damageProtect.end()&&previous->second.owner==role)value=previous->second;
 value.owner=role;value.pending=-1;
 for(unsigned i=0;i<2;++i){const auto* row=p+2+i*9;
  if(row[0]>1)return false;
  auto& rule=value.rules[i];rule.enabled=row[0]!=0;rule.threshold=cqyh::battle::Read(row+1,4);rule.item=cqyh::battle::Read(row+5,4);
  if(rule.enabled&&(!rule.threshold||rule.threshold>0x7fffffffu||!cqyh::f12::AllowedProtectionItem(rule.item)))return false;
 }
 damageProtect[role->GetObjID()]=value;return true;
}
bool ConfigureBasicProtect(CRole* role,const unsigned char* p,unsigned size) {
 if(size!=66||cqyh::battle::Read(p,2)!=903)return false;
 std::array<cqyh::f12::BasicRule,4> rules{};
 for(unsigned i=0;i<4;++i){const auto* row=p+2+i*16;const auto enabled=cqyh::battle::Read(row,4);
  auto& rule=rules[i];rule.enabled=enabled!=0;rule.item=cqyh::battle::Read(row+4,4);rule.threshold=cqyh::battle::Read(row+8,4);
  rule.resource=cqyh::battle::Read(row+12,2);rule.intervalMs=cqyh::battle::Read(row+14,2);
  if(enabled>1)return false;
  if(!rule.enabled){rule.item=0;rule.threshold=0;rule.resource=i<2?0u:1u;continue;}
  if(rule.resource!=(i<2?0u:1u)||rule.threshold>0x7fffffffu||
     !cqyh::f12::AllowedBasicPotion(rule.item)||(rule.resource==0&&!rule.threshold))return false;
 }
 auto& value=damageProtect[role->GetObjID()];if(value.owner!=role){value=DamageProtect{};value.owner=role;}
 // A readiness callback with no selected rows used to discard every
 // explicit four-slot request. Preserve a real eight-slot configuration.
 if(value.usePackedSettings && role->GetClientVariable(90)==0){
  value.usePackedSettings=false; value.basic={};
 }
 if(!value.usePackedSettings)std::copy(rules.begin(),rules.end(),value.basic.begin());
 return true; // Preserve pending damage and all running intervals.
}
void ConfigurePackedProtection(CRole* role) {
 const auto decoded=cqyh::f12::swven::Decode([role](unsigned index){
  return static_cast<unsigned>(role->GetClientVariable(index));
 });
 auto& value=damageProtect[role->GetObjID()];
 if(value.owner!=role){value=DamageProtect{};value.owner=role;}
 if(!value.usePackedSettings && role->GetClientVariable(90)==0 &&
    std::any_of(value.basic.begin(),value.basic.end(),[](const auto& rule){return rule.enabled;}))return;
 if(!value.usePackedSettings)value.basicNext.fill(value.nextInstant);
 value.usePackedSettings=true;value.basic=decoded.basic;
 value.rules=decoded.damage;value.pending=-1;
}

bool TryLooseProtectionItem(CRole* role,unsigned selected,int& result) {
 auto* bag=role->GetItemBag();
 for(unsigned pass=0;pass<3;++pass){
  const bool paired=pass!=0;
  if(paired&&!cqyh::f12::swven::PairedInstant(selected))continue;
  for(auto container : {CONSLOT_DEFAULT,CONSLOT_RESOURCE}){
   bag->Begin(container);
   while(auto* item=bag->Next(container)){
    if(!cqyh::f12::swven::MatchesPotion(selected,unsigned(item->m_iteminfo.m_nTemplateID),paired))continue;
    if(paired && ((pass==1)!=(unsigned(item->m_iteminfo.m_nTemplateID)==cqyh::f12::swven::PairedInstant(selected))))continue;
    result=bag->UseItem(container,item->m_iteminfo.m_byItemSlot);
    return true;
   }
  }
 }
 return false;
}

// Only instant strong sun/healing groups can open a matching six-bottle pack.
// Existing directly usable six-charge versions (412/417/413/418) are tried first.
bool TryProtectionItem(CRole* role,unsigned selected,int& result,DamageProtect& cfg,int frame) {
 if(TryLooseProtectionItem(role,selected,result))return true;
 const unsigned group=cqyh::f12::swven::InstantGroup(selected);
 if((group!=2 && group!=3) || role->IsLoading())return false;
 const bool preferBound=selected==357||selected==358||selected==412||selected==413;
 const unsigned first=(preferBound?385u:380u)+group;
 const unsigned second=(preferBound?380u:385u)+group;
 auto* bag=role->GetItemBag();
 for(unsigned pack:{first,second}) {
  for(auto container:{CONSLOT_DEFAULT,CONSLOT_RESOURCE}) {
   bag->Begin(container);
   while(auto* item=bag->Next(container)) {
    if(unsigned(item->m_iteminfo.m_nTemplateID)!=pack)continue;
    const auto slot=item->m_iteminfo.m_byItemSlot;
    result=bag->GetFreeSlots(CONSLOT_DEFAULT)<6 ? errItemBagFull : bag->UseItem(container,slot);
    if(result==errItemBagFull && frame>=cfg.nextPackNotice) {
     cfg.nextPackNotice=frame+CONVERT_TIME(10000);
     // Same WS StringMap code as CCliMessageHandler::OnUseItem.
     role->ErrorCodeNotify(1752,0,0);
    }
    if(result==errSuccess) {
     // The original item and inventory iterator may no longer exist.
     // Re-scan once; if a potion is on cooldown leave the bottles in the bag.
     result=errItemNotFound;
     TryLooseProtectionItem(role,selected,result);
    }
    if(std::getenv("CQYH_WS_PICKUP_TRACE"))
     INF("WS protection role=%u selected=%u pack=%u result=%d",role->GetObjID(),selected,pack,result);
    return true;
   }
  }
 }
 return false;
}

void ProcessBasicProtect(CRole* role) {
 if(role->IsDead()||role->GetState()!=rsPlaying)return;
 auto it=damageProtect.find(role->GetObjID());if(it==damageProtect.end()||it->second.owner!=role)return;
 auto& cfg=it->second;const int frame=CGameWorld::GetInstance().GetGameFrame();
 // The panel orders the first four HP rules before the four MP rules.
 constexpr unsigned panelOrder[]={0,2,4,6,1,3,5,7};
 const unsigned count=cfg.usePackedSettings?cfg.basic.size():4;
 for(unsigned row=0;row<count;++row){
  const unsigned i=cfg.usePackedSettings?panelOrder[row]:row;
  const auto& rule=cfg.basic[i];const bool instant=cqyh::f12::swven::IsInstant(rule.item);
  if(frame<cfg.basicNext[i]||(instant&&frame<cfg.nextInstant)||
     !cqyh::f12::swven::Trigger(rule,role->GetHp(),role->GetAttr(catMaxHp),role->GetMp(),role->GetAttr(catMaxMp)))continue;
  const unsigned interval=cqyh::f12::BasicInterval(rule,instant);
  // No repeat loop, no synthetic cooldown reset, and no HP/MP assignment.
  cfg.basicNext[i]=frame+CONVERT_TIME(interval);
  int result=errItemNotFound;
  if(TryProtectionItem(role,rule.item,result,cfg,frame)){
   if(result==errSuccess&&instant)cfg.nextInstant=frame+CONVERT_TIME(2000);
   return; // At most one attempt per role tick; native requirements/CD retained.
  }
 }
}
void ProcessDamageProtect(CRole* role) {
 auto it=damageProtect.find(role->GetObjID());if(it==damageProtect.end()||it->second.owner!=role)return;
 auto& cfg=it->second;const int frame=CGameWorld::GetInstance().GetGameFrame();
 if(cfg.pending<0)return;
 if(role->IsDead()||role->GetState()!=rsPlaying||frame-cfg.queuedAt>CONVERT_TIME(1000)){cfg.pending=-1;return;}
 if(frame<cfg.nextAttempt)return;
 const auto itemId=cfg.rules[cfg.pending].item;
 if(cqyh::f12::swven::IsInstant(itemId)&&frame<cfg.nextInstant){cfg.pending=-1;return;}
 cfg.pending=-1;cfg.nextAttempt=frame+CONVERT_TIME(100);
 // Defer from the bullet iterator to the role tick. Native UseItem checks all
 // cooldowns and consumes the actual item only on success.
 int result=errItemNotFound;
 if(TryProtectionItem(role,itemId,result,cfg,frame)){
  if(result==errSuccess&&cqyh::f12::swven::IsInstant(itemId))cfg.nextInstant=frame+CONVERT_TIME(2000);
  return;
 }
}
struct FilterRule {std::vector<unsigned> groups;};
const std::map<int,FilterRule>& LootRules() {
    // Actual shipped WS AssistDrop IDs, not guessed item-id bit positions.
    static const auto rules=[] {
        std::map<int,FilterRule> result;
        std::ifstream file("commonconfig/setting/ws_auto_loot.txt");
        std::string line;
        while(std::getline(file,line)) {
            std::istringstream row(line); unsigned group; int item,pick,valuable;
            if(!(row>>group>>item>>pick>>valuable)||group>=1536||item<=0)continue;
            result[item].groups.push_back(group);
        }
        return result;
    }();
    return rules;
}
const std::set<int>& NonCombatTemplates() {
    static const auto ids=[] {
        // Legacy livestock plus explicit client ActorType12 ambient animals.
        // Do not exclude the beast species: it also contains combat monsters.
        std::set<int> result{4009,4010};
        std::ifstream file("commonconfig/setting/ws_auto_battle_targets.txt");
        std::string line;
        while(std::getline(file,line)) {std::istringstream row(line);int id=0;if(row>>id&&id>0)result.insert(id);}
        return result;
    }();
    return ids;
}
WsBattle& Battle(CRole* role) {
    auto& b=battles[role->GetObjID()];
    if(b.owner!=role){b=WsBattle{};b.owner=role;}
    return b;
}
void NotifyBattleSwitch(CRole* role,unsigned command,bool enabled) {
    // 269 is a periodic pause/resume, not an explicit user switch.
    if(command!=900&&command!=265)return;
    auto& b=Battle(role);
    if(b.explicitlyEnabled==enabled)return;
    b.explicitlyEnabled=enabled;
    const bool needFilter=enabled&&b.options.loot&&!role->GetLootFilter().groups();
    const auto* text=reinterpret_cast<const char*>(needFilter?
        u8"自动战斗已开启，请在F12物品页点一次应用，保存自动拾取设置。":
        enabled?u8"自动战斗已开启":u8"自动战斗已关闭");
    CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(),"",0,
        role->GetObjID(),cltTvShow,text,static_cast<INT32>(std::strlen(text)+1));
}
void StopWalking(CRole* role,WsBattle& b) {
    if(b.walking&&role->GetMoveState()==CMS_MOVE) {
        // A grid step has already committed its endpoint and been sent to the
        // client. Release only future steps until its interpolation is over.
        if(role->GetMoveTimer()>CGameWorld::GetInstance().GetGameFrame())role->YieldMovePath();
        else role->Stand(FALSE);
    }
    b.walking=false;
    role->SetCanRun(FALSE);
}
// Grid movement commits its endpoint before the client finishes interpolation.
// Cancel only the remaining path, then wait out the committed step before action.
bool ReadyToAct(CRole* role,WsBattle& b,int frame) {
    if((role->GetMoveState()==CMS_MOVE||role->GetMoveState()==CMS_WALK||role->GetMoveState()==CMS_RUN) && role->GetMoveTimer()>frame) {
        if(role->GetMoveState()==CMS_MOVE)role->MoveTo(role->GetX(),role->GetY());
        return false;
    }
    StopWalking(role,b);
    return true;
}
bool OwnMonster(CRole* role,CNpc* npc) {
    UINT32 owner=npc->GetExclusiveOwnerID();
    if(!owner)owner=npc->GetDropOwnerID();
    if(!owner||owner==role->GetObjID())return true;
    auto* c=CGameWorld::GetInstance().FindValidCharacter(owner);
    if(c&&c->GetHostID())c=CGameWorld::GetInstance().FindValidCharacter(c->GetHostID());
    if(!c)return false;
    if(c==role)return true;
    return c->GetObjType()==otRole&&role->GetTeamID()!=0&&static_cast<CRole*>(c)->GetTeamID()==role->GetTeamID();
}
bool InHunt(const WsBattle& b,INT64 x,INT64 y){
    return cqyh::hunt::Inside(int(x/GRID_WIDTH),int(y/GRID_WIDTH),int(b.x/GRID_WIDTH),int(b.y/GRID_WIDTH));
}
// Incrementally visit rings around the last scan origin. At most 65 regions
// per axis intersect the anchored square. Skip whole rings outside the scene.
template<class Visit>
void ScanDistant(CRole* role,WsBattle& b,Visit& visit,CNpc*& target){
    if(b.ring==1&&!b.edge){
        b.originX=int(role->GetX()/REGION_WIDTH);b.originY=int(role->GetY()/REGION_WIDTH);
    }
    int cx=int(b.x/REGION_WIDTH),cy=int(b.y/REGION_WIDTH);
    int last=32+(std::max)(std::abs(cx-b.originX),std::abs(cy-b.originY));
    for(int budget=128;budget>0&&b.ring<=last;--budget){
        int r=b.ring,side=b.edge/(2*r),t=b.edge%(2*r)-r;
        int x=b.originX+(side==0?t:side==1?r:side==2?-t:-r);
        int y=b.originY+(side==0?-r:side==1?t:side==2?r:-t);
        if(++b.edge==8*r){++b.ring;b.edge=0;}
        if(std::abs(x-cx)>32||std::abs(y-cy)>32)continue;
        if(auto* region=role->GetScene()->GetRegion(x,y))region->TraverseNpc(visit);
        if(target&&!b.edge)break;
    }
    if(target||b.ring>last){b.ring=1;b.edge=0;}
}
bool Enemy(CRole* role,WsBattle& b,CNpc* npc,int frame) {

    return npc&&npc->GetNpcData()&&!NonCombatTemplates().count(npc->GetNpcData()->nTemplateID)
        &&!npc->IsDeleteSelf()&&!npc->IsDead()&&npc->GetHp()>0&&!npc->GetHostID()
        &&npc->GetScene()==role->GetScene()&&!b.avoid.Has(npc->GetObjID(),frame)
        &&InHunt(b,npc->GetX(),npc->GetY())
        &&(!b.options.noSteal||OwnMonster(role,npc))&&role->CanAttack(npc);
}
INT64 Distance(CSceneObject* a,CSceneObject* b) {
    const INT64 x=a->GetX()-b->GetX(),y=a->GetY()-b->GetY();return x*x+y*y;
}
bool Lootable(CRole* role,WsBattle& b,CDrop* drop,int frame,bool& valuable) {
    valuable=false;
    if(!drop||drop->IsDeleteSelf()||drop->GetScene()!=role->GetScene()||b.avoid.Has(drop->GetObjID(),frame)
        ||!drop->CanAutoPick(role->GetObjID(),b.options.ownLoot))return false;
    const INT64 radius=INT64(b.options.lootRange)*GRID_WIDTH;
    if(!cqyh::battle::InRange(drop->GetX(),drop->GetY(),role->GetX(),role->GetY(),radius)
        ||!InHunt(b,drop->GetX(),drop->GetY()))return false;
    const bool money=drop->m_content.m_type==DropContent::DROP_MONEY;
    if(!cqyh::battle::CanLoot(money,role->GetItemBag()->GetFreeSlots(CONSLOT_DEFAULT),b.options))return false;
    if(money)return true;
    if(drop->m_content.m_type!=DropContent::DROP_ITEM||!drop->m_content.m_item)return false;
    auto found=LootRules().find(drop->m_content.m_item->m_iteminfo.m_nTemplateID);
    if(found==LootRules().end())return false;
    const auto& filter=role->GetLootFilter();
    bool pick=false;
    for(unsigned group:found->second.groups)
        if(filter.allows(group,valuable))pick=true;
    return pick;
}
// Keep native pathfinding alive: do not reset its search every decision tick.
bool Walk(CRole* role,WsBattle& b,INT64 x,INT64 y,int frame) {
    x=x/GRID_WIDTH*GRID_WIDTH+GRID_WIDTH/2;y=y/GRID_WIDTH*GRID_WIDTH+GRID_WIDTH/2;
    role->SetCanRun(role->GetHp()>=kMinimumRunningHp && !role->GetCCFlag().CheckFlag(cclSlowed));
    if(frame<b.moveAt)return true;
    if(b.walking&&role->GetMoveState()==CMS_MOVE&&b.destX==x&&b.destY==y)return true;
    b.moveAt=frame+CONVERT_TIME(1000);
    if(!role->MoveTo(x,y))return false;
    b.destX=x;b.destY=y;b.walking=true;return true;
}
// Patrol only when both combat and eligible loot have no work. Bound searches
// and route refreshes, keep native pathfinding, and continue scanning en route.
void Patrol(CRole* role,WsBattle& b,int frame) {
    if(b.patrolling&&b.walking&&role->GetMoveState()==CMS_MOVE
        &&frame<b.patrolUntil&&frame-b.movedAt<CONVERT_TIME(4000))return;
    if(frame<b.patrolAt)return;
    if((role->GetMoveState()==CMS_MOVE||role->GetMoveState()==CMS_WALK||role->GetMoveState()==CMS_RUN)
        &&role->GetMoveTimer()>frame)return;
    b.patrolAt=frame+CONVERT_TIME(1000);b.patrolling=false;
    const int span=(std::min)(6,int(b.options.range));
    if(span<1)return;
    const INT64 radius=INT64(b.options.range)*GRID_WIDTH;
    for(int attempt=0;attempt<8;++attempt) {
        const INT64 x=role->GetX()+INT64(int(g_Random(0,span*2+1))-span)*GRID_WIDTH;
        const INT64 y=role->GetY()+INT64(int(g_Random(0,span*2+1))-span)*GRID_WIDTH;
        if((x==role->GetX()&&y==role->GetY())
            ||!cqyh::battle::InRange(x,y,b.x,b.y,radius))continue;
        const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;
        if(!role->GetScene()->GetLowerGrid(x,y,role->GetZ()+GRID_WIDTH,zone,grid)
            ||!grid||grid->bOutOfPoly||grid->uVolume!=0
            ||role->GetScene()->IsObstacled(role->GetX(),role->GetY(),role->GetZ(),x,y,role->GetZ(),TRUE))continue;
        b.moveAt=frame;
        if(Walk(role,b,x,y,frame)) {
            b.patrolling=true;b.patrolUntil=frame+CONVERT_TIME(8000);b.movedAt=frame;
            return;
        }
    }
    // A blocked patrol must not emit Stand halfway through another path step.
    if(b.walking)role->YieldMovePath();b.walking=false;
}
void Reject(CRole* role,WsBattle& b,UINT32 id,int frame) {
    b.avoid.Add(id,frame+CONVERT_TIME(10000));b.target=b.drop=0;b.lootTurn=false;b.scan=b.lootScan=0;
    if(role->GetClientUploadTargetID()==id)role->SetClientUploadTargetID(0);
    if(role->GetFocusID()==id)role->SelectFocus(0);
    StopWalking(role,b);
}
// Both loot and combat share the same per-thread search and frame budget.
void Follow(CRole* role,WsBattle& b,CSceneObject* goal,bool chasing,int frame){
    using namespace cqyh::hunt;
    if(frame<b.moveAt)return;
    auto cell=[](CSceneObject* obj){return Cell{int(obj->GetX()/GRID_WIDTH),int(obj->GetY()/GRID_WIDTH),int(obj->GetZ()/GRID_LAYER_HEIGHT)};};
    const Cell start=cell(role),end=cell(goal);
    auto stalled=[&](const char* reason){
        if(frame>=b.routeLogAt){
            b.routeLogAt=frame+CONVERT_TIME(10000);
            INF("WS hunt stalled role=%u scene=%d from=%d,%d goal=%u at=%d,%d reason=%s",
                role->GetObjID(),b.scene->GetSceneTempID(),start.x,start.y,goal->GetObjID(),end.x,end.y,reason);
        }
    };
    if(frame-b.movedAt>=CONVERT_TIME(4000)){
        stalled("no-progress");Reject(role,b,goal->GetObjID(),frame);b.movedAt=frame;return;
    }
    static thread_local Search scratch;
    static thread_local int budgetFrame=-1,remaining=0;
    if(budgetFrame!=frame){budgetFrame=frame;remaining=8;}
    if(!remaining){b.next=frame+1;return;}
    --remaining;
    auto ground=[&](Cell& p){
        const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;
        if(b.route.blocked(p.x,p.y,frame)||
            !b.scene->GetLowerGrid(p.x*GRID_WIDTH+GRID_WIDTH/2,p.y*GRID_WIDTH+GRID_WIDTH/2,
                p.z*GRID_LAYER_HEIGHT+GRID_WIDTH,zone,grid)||!zone||!grid||grid->bOutOfPoly||grid->bBlockMove||grid->uVolume
            ||std::abs(int(grid->uHighLayer)-p.z)>8)return false;
        if(grid->uDoor&&b.scene->IsDoorClosed(zone->byDoor[grid->uDoor]))return false;
        const auto* live=b.scene->GetGridInstance(zone,grid);
        if(!live||!OpenCell(live->uCharRef,MAX_CHAR_PER_GRID,grid->bNotBlockChar,live==role->GetGridInstance(),
                            chasing&&live==goal->GetGridInstance()))return false;
        p.z=grid->uHighLayer;return true;
    };
    Cell step{};
    if(!scratch.next(start,end,int(b.x/GRID_WIDTH),int(b.y/GRID_WIDTH),ground,step)){
        stalled("no-path");Reject(role,b,goal->GetObjID(),frame);return;
    }
    if(b.route.retry(start,step,frame,CONVERT_TIME(2000),CONVERT_TIME(12000))){
        stalled("reroute");StopWalking(role,b);b.moveAt=frame;b.next=frame+1;return;
    }
    if(!Walk(role,b,step.x*GRID_WIDTH,step.y*GRID_WIDTH,frame)){
        Reject(role,b,goal->GetObjID(),frame);return;
    }
    if(std::strncmp(role->GetUserName(),"wsflow_",7)==0 && frame==b.targetProgress && b.castAt==frame)
        INF("WS hunt role=%u from=%d,%d target=%d,%d step=%d,%d",role->GetObjID(),start.x,start.y,end.x,end.y,step.x,step.y);
    b.moveAt=frame+CONVERT_TIME(400);
}
unsigned BasicSpell(CRole* role) {
    if(role->GetClass()==clsTaoist)for(int id:{3010,3005,3028})
        if(auto* set=role->GetSpellBook().GetSpellSet(id))if(set->GetLevel()>=0)return id;
    static const unsigned basic[]={1030,2530,1530,2040,3000,1200,3200};
    const int cls=role->GetClass();return cls>=0&&cls<7?basic[cls]:0;
}
CSpell* MainSpell(CRole* role,unsigned selected) {
    // Resolve the same learned sorcerer missile upgrades as manual left click.
    if(role->GetClass()==clsSorcerer&&selected==3200) {
        const auto learned=[&](unsigned id){auto* s=role->GetSpellBook().GetSpellSet(id);return s&&s->GetLevel()>=0;};
        if(learned(3201))selected=3201;
        else if(learned(3217))selected=3217;
    }
    if(role->GetClass()==clsTaoist&&(selected==3005||selected==3028))
        if(auto* blood=role->GetSpellBook().GetSpellSet(3010))if(blood->GetLevel()>=0)selected=3010;
    auto* set=role->GetSpellBook().GetSpellSet(selected);
    return set?set->GetSpell():nullptr;
}
}

namespace {
unsigned ProtectChecksum(const unsigned char* p,unsigned size){unsigned v=2166136261u;for(unsigned i=0;i<size;++i)v=(v^p[i])*16777619u;return v;}
void ProtectPut(unsigned char* p,unsigned value){for(unsigned i=0;i<4;++i)p[i]=static_cast<unsigned char>(value>>(i*8));}
}
unsigned cqyh::f12::SaveProtection(CRole* role,unsigned char* data) {
 if(!role||!data)return 0;auto it=damageProtect.find(role->GetObjID());
 if(it==damageProtect.end()||it->second.owner!=role)return 0;
 const auto& cfg=it->second;
 if(cfg.usePackedSettings){
  // This WF12 record has no enabled legacy rules. Its ignored fields mark
  // the already-persisted client settings as the source on the next login.
  std::memset(data,0,32);ProtectPut(data,0x32314657u);ProtectPut(data+4,32);
  ProtectPut(data+8,0x50323146u);ProtectPut(data+12,0x314e5653u);
  ProtectPut(data+28,ProtectChecksum(data,28));return 32;
 }
 bool hasBasic=false;for(const auto& rule:cfg.basic)hasBasic=hasBasic||rule.enabled;
 if(!hasBasic&&!cfg.rules[0].enabled&&!cfg.rules[1].enabled)return 0;
 const unsigned bytes=hasBasic?96u:32u;
 std::memset(data,0,bytes);ProtectPut(data,0x32314657u);ProtectPut(data+4,bytes);
 for(unsigned i=0;i<2;++i){ProtectPut(data+8+i*8,cfg.rules[i].threshold);ProtectPut(data+12+i*8,cfg.rules[i].item);}
 ProtectPut(data+24,(cfg.rules[0].enabled?1u:0u)|(cfg.rules[1].enabled?2u:0u));
 if(hasBasic)for(unsigned i=0;i<4;++i){auto* row=data+28+i*16;const auto& rule=cfg.basic[i];
  ProtectPut(row,rule.enabled?1u:0u);ProtectPut(row+4,rule.item);ProtectPut(row+8,rule.threshold);
  const unsigned packed=rule.resource|(rule.intervalMs<<16);ProtectPut(row+12,packed);
 }
 ProtectPut(data+bytes-4,ProtectChecksum(data,bytes-4));return bytes;
}
bool cqyh::f12::LoadProtection(CRole* role,const unsigned char* data,unsigned size) {
 if(!role)return false;damageProtect.erase(role->GetObjID());if(!size)return true;
 if(!data||(size!=32&&size!=96)||cqyh::battle::Read(data,4)!=0x32314657u||cqyh::battle::Read(data+4,4)!=size||
    cqyh::battle::Read(data+size-4,4)!=ProtectChecksum(data,size-4)||cqyh::battle::Read(data+24,4)>3)return false;
 if(size==32&&cqyh::battle::Read(data+24,4)==0&&
    cqyh::battle::Read(data+8,4)==0x50323146u&&cqyh::battle::Read(data+12,4)==0x314e5653u){
  ConfigurePackedProtection(role);
  auto& value=damageProtect[role->GetObjID()];const int frame=CGameWorld::GetInstance().GetGameFrame();
  for(unsigned i=0;i<value.basic.size();++i){
   const auto& rule=value.basic[i];
   value.basicNext[i]=frame+CONVERT_TIME(cqyh::f12::BasicInterval(rule,cqyh::f12::swven::IsInstant(rule.item)));
  }
  value.nextInstant=frame+CONVERT_TIME(2000);return true;
 }
 unsigned char request[20]{};request[0]=134;request[1]=3;
 for(unsigned i=0;i<2;++i){request[2+i*9]=(cqyh::battle::Read(data+24,4)>>i)&1u;
  std::memcpy(request+3+i*9,data+8+i*8,4);std::memcpy(request+7+i*9,data+12+i*8,4);}
 if(!ConfigureDamageProtect(role,request,sizeof(request)))return false;
 if(size==96){unsigned char basic[66]{};basic[0]=135;basic[1]=3;std::memcpy(basic+2,data+28,64);
  if(!ConfigureBasicProtect(role,basic,sizeof(basic))){damageProtect.erase(role->GetObjID());return false;}
  auto& cfg=damageProtect[role->GetObjID()];const int frame=CGameWorld::GetInstance().GetGameFrame();
  for(unsigned i=0;i<4;++i)cfg.basicNext[i]=frame+CONVERT_TIME(cqyh::f12::BasicInterval(cfg.basic[i],cqyh::f12::swven::IsInstant(cfg.basic[i].item)));
  cfg.nextInstant=frame+CONVERT_TIME(2000); // Relog does not create an immediate extra automatic dose.
 }
 return true;
}
void cqyh::f12::OnDamage(CRole* role,CCharacter* attacker,int actualDamage) {
 if(!role||role->IsDead()||actualDamage<=0)return;
 auto it=damageProtect.find(role->GetObjID());if(it==damageProtect.end()||it->second.owner!=role)return;
 bool player=attacker&&attacker!=role&&attacker->GetObjType()==otRole;
 if(attacker&&attacker->GetHostID())if(auto* host=CGameWorld::GetInstance().FindValidCharacter(attacker->GetHostID()))player=host!=role&&host->GetObjType()==otRole;
 auto& cfg=it->second;int selected=-1;
 for(int i=0;i<2;++i)if(TriggerDamage(cfg.rules[i],actualDamage,player,i==1))selected=i;
 if(selected<0)return;
 if(cfg.pending<selected)cfg.pending=selected;
 cfg.queuedAt=CGameWorld::GetInstance().GetGameFrame();
}
#include "ws_auto_supply.inc"
// Both entry points execute on the game-world thread. Never hold a drop
// pointer over PickUp: a successful native pickup frees it before returning.
bool cqyh::pickup::ShouldResyncPosition(CRole* role,unsigned id){
    // Called only after a client distance rejection. Never move the character,
    // grant loot, or cancel an in-progress step.
    if(!role || !role->GetScene() || role->GetMoveState()!=CMS_STAND || !role->GetGridInstance())return false;
    auto& world=CGameWorld::GetInstance();
    auto* drop=world.FindDrop(id);
    if(!drop || drop->GetScene()!=role->GetScene() || !drop->GetGridInstance() ||
       drop->GetGridInstance()==role->GetGridInstance())return false;
    const int frame=world.GetGameFrame();
    auto& state=Battle(role);
    if(frame<state.pickupSyncAt)return false;
    state.pickupSyncAt=frame+GAME_FPS;
    if(frame>=state.pickupLogAt){
        state.pickupLogAt=frame+5*GAME_FPS;
        INF("WS pickup resync role=%u scene=%d drop=%08x roleGrid=(%d,%d,%d) dropGrid=(%d,%d,%d) stun=%d",
            role->GetObjID(),role->GetScene()->GetSceneTempID(),id,
            int(role->GetX()/GRID_WIDTH),int(role->GetY()/GRID_WIDTH),int(role->GetZ()),
            int(drop->GetX()/GRID_WIDTH),int(drop->GetY()/GRID_WIDTH),int(drop->GetZ()),
            int(role->GetCCFlag().CheckFlag(cclStun)));
    }
    return true;
}
int cqyh::pickup::Submit(CRole* role,unsigned id,Source source){
    const auto it=battles.find(role->GetObjID());
    auto* scene=role->GetScene();
    if(!scene||it==battles.end()||it->second.owner!=role)return role->PickUp(id);
    auto& b=it->second;
    auto& world=CGameWorld::GetInstance();
    const int frame=world.GetGameFrame();
    const Scope scope{role->GetObjID(),role->GetSessionID(),scene->GetSceneTempID(),scene->GetSceneID()};
    const auto result=b.receipts.submit(scope,id,source,frame,CONVERT_TIME(3000),
        world.FindDrop(id)!=nullptr,errSuccess,errDropNotFound,[&](){return role->PickUp(id);});
    if(source==Source::Client && result.status==Status::Applied && b.active && b.drop==id){
        b.drop=0;b.lootTurn=false;b.scan=b.lootScan=0;b.progressAt=frame;b.lootWait={};
    }
    static const bool trace=std::getenv("CQYH_WS_PICKUP_TRACE")!=nullptr;
    if(trace || ((result.status==Status::Duplicate||result.status==Status::Missing)&&frame>=b.pickupLogAt)){
        b.pickupLogAt=frame+CONVERT_TIME(2000);
        const char* state=result.status==Status::Applied?"applied":result.status==Status::Duplicate?"duplicate":
                          result.status==Status::Missing?"missing":"failed";
        INF("WS pickup role=%u scene=%d drop=%08x frame=%d source=%s result=%s first=%s code=%d",
            scope.role,scope.map,id,frame,source==Source::Client?"client":"auto",state,
            result.status==Status::Duplicate?(result.first==Source::Client?"client":"auto"):"-",result.code);
    }
    return result.code;
}
void CWsPrivilege::BattleSync(CRole* role,bool enabled) {
    CCliMessageHandler::GetInstance().DoWsBattleSync(role,enabled);
}
void CWsPrivilege::ForgetBattle(CRole* role) {if(role){cqyh::warrior::ForgetAutoBell(role);role->SetCanRun(FALSE);battles.erase(role->GetObjID());damageProtect.erase(role->GetObjID());}}
void CWsPrivilege::RelocateBattle(CRole* role) {
    if(!role)return;auto it=battles.find(role->GetObjID());
    if(it==battles.end()||it->second.owner!=role||!it->second.active)return;
    auto& b=it->second;b.reanchor=true;b.target=b.drop=0;b.lootTurn=false;b.walking=false;b.selfCasts.clear();
    b.scan=b.lootScan=b.moveAt=b.castAt=0;role->SetCanRun(FALSE);
}
void CWsPrivilege::ManualBattleInput(CRole* role) {
    if(!role||replayingBattleCast==role)return;auto it=battles.find(role->GetObjID());
    if(it==battles.end()||it->second.owner!=role||!it->second.active)return;
    auto& b=it->second;
    b.manualUntil=CGameWorld::GetInstance().GetGameFrame()+CONVERT_TIME(350);
    b.manualResume=true;b.patrolling=false;
    // Native manual RunTo/WalkTo must inherit the remaining step timer, not a
    // Stand packet at its already committed endpoint. Only relinquish our path.
    if(b.walking)role->YieldMovePath();
    b.walking=false;b.moveAt=0;b.target=b.drop=0;b.scan=b.lootScan=0;b.selfCasts.clear();
}
bool CWsPrivilege::DeferBattleStop(CRole* role) {
    if(!role)return false;auto it=battles.find(role->GetObjID());
    if(it==battles.end()||it->second.owner!=role||!it->second.active)return false;
    const int state=role->GetMoveState();
    if((state!=CMS_MOVE&&state!=CMS_WALK&&state!=CMS_RUN)
        ||role->GetMoveTimer()<=CGameWorld::GetInstance().GetGameFrame())return false;
    role->YieldMovePath();return true;
}
namespace {
int BattleCastReadiness(CRole* role,unsigned id,bool switched,const char* packet) {
    auto* set=role->GetSpellBook().GetSpellSet(id);
    CSpell* spell=set?set->GetSpell():nullptr;
    if(!spell)return errSpellNotExists;
    // Native recall/swap explicitly bypass ordinary cooldowns. Preserve those
    // exceptions and their original state/target checks at real execution.
    const bool special=(id==3024&&spell->GetRuneSlot()==1)
        ||((id==1541||id==1934)&&spell->GetRuneSlot()==1);
    if(!special&&!role->IsSpellCooldownReady(spell))return errSpellNotReady;
    if(!switched&&!special&&spell->GetAttr(satLockType)==spltObject) {
        const auto* request=reinterpret_cast<const ExternalMessage::C2G_CAST_SPELL_EX*>(packet);
        if(id==3200&&role->GetClass()==clsSorcerer&&request->dwTargetID==0)return errSuccess;
        auto* target=CGameWorld::GetInstance().FindValidCharacter(request->dwTargetID);
        if(!target||target->GetScene()!=role->GetScene())return errSpellNoTarget;
        if(target->IsDead()&&!spell->GetAttr(satTargetDeadLimit))return errSpellInValidTargetDead;
    }
    return errSuccess;
}
}
bool CWsPrivilege::QueueBattleSpell(CRole* role,const char* packet,bool switched) {
    if(!role||!packet||replayingBattleCast==role)return false;
    auto it=battles.find(role->GetObjID());
    if(it==battles.end()||it->second.owner!=role||!it->second.active)return false;
    const unsigned id=switched
        ?reinterpret_cast<const ExternalMessage::C2G_CAST_SWITCH_SPELL*>(packet)->wSpellID
        :reinterpret_cast<const ExternalMessage::C2G_CAST_SPELL_EX*>(packet)->wSpellID;
    const unsigned size=switched?sizeof(ExternalMessage::C2G_CAST_SWITCH_SPELL):sizeof(ExternalMessage::C2G_CAST_SPELL_EX);
    // Rejected hotkeys are acknowledgements only, never movement ownership.
    const int readiness=BattleCastReadiness(role,id,switched,packet);
    if(readiness!=errSuccess) {
        const int serial=switched?0:reinterpret_cast<const ExternalMessage::C2G_CAST_SPELL_EX*>(packet)->bySerial;
        role->ErrorCodeNotify(readiness,id,serial);return true;
    }
    auto& q=it->second.selfCasts;
    const int frame=CGameWorld::GetInstance().GetGameFrame();
    while(!q.empty()&&q.front().expires<=frame){RejectBattleCast(role,q.front());q.pop_front();}
    for(auto& request:q)if(request.id==id&&request.switched==switched){
        // Keep the latest target/serial, but never renew an old request forever.
        request.packet.assign(packet,packet+size);return true;
    }
    if(q.size()>=8){
        const int serial=switched?0:reinterpret_cast<const ExternalMessage::C2G_CAST_SPELL_EX*>(packet)->bySerial;
        role->ErrorCodeNotify(errSpellCasting,id,serial);return true;
    }
    BattleCast request;request.id=id;request.switched=switched;
    request.expires=frame+CONVERT_TIME(5000);request.packet.assign(packet,packet+size);
    q.push_back(std::move(request));return true;
}
int CWsPrivilege::ConfigureBattle(CRole* role,const unsigned char* p,unsigned size) {
    if(!role||!p||size<2)return errItemCannotUse;
    const unsigned command=cqyh::battle::Read(p,2);
    if(command==902)return ConfigureDamageProtect(role,p,size)?errSuccess:errItemCannotUse;
    if(command==903)return ConfigureBasicProtect(role,p,size)?errSuccess:errItemCannotUse;
    if(command==cqyh::f12::swven::ApplySettings&&size==2){ConfigurePackedProtection(role);return errSuccess;}
    if(command==267||command==901) {
        const unsigned expected=command==267?282:386;
        if(size!=expected)return errItemCannotUse;
        if(!role->GetLootFilter().apply(command==267?1120:1536,p+2,size-2))return errItemCannotUse;
        if(std::getenv("CQYH_WS_PICKUP_TRACE"))
            INF("WS loot filter role=%u source=apply groups=%u",role->GetObjID(),role->GetLootFilter().groups());
        auto& b=Battle(role);
        if(b.drop)StopWalking(role,b);
        b.drop=0;b.lootScan=b.scan=0;b.lootWait={};b.lootTurn=false;
        return errSuccess;
    }
    Options options;
    bool resume=false;
    if(command==269) {
        if(size!=6||cqyh::battle::Read(p+2,4)>1)return errItemCannotUse;
        resume=p[2]!=0;
        if(resume){auto it=battles.find(role->GetObjID());if(it==battles.end()||it->second.owner!=role||!it->second.configured)return errItemCannotUse;options=it->second.options;options.enabled=true;}
    } else if(command==900 ? !cqyh::battle::DecodeCurrent(p,size,options) : !cqyh::battle::Decode(p,size,options))return errItemCannotUse;
    if(!options.enabled) {
        auto it=battles.find(role->GetObjID());if(it!=battles.end()){StopWalking(role,it->second);it->second.active=false;it->second.target=it->second.drop=0;it->second.selfCasts.clear();}
        BattleSync(role,false);NotifyBattleSwitch(role,command,false);return errSuccess;
    }
    const auto now=CGameWorld::GetInstance().GetGameTime();
    if(!state_.Active(now)||state_.Current()!=cqyh::privilege::kSupremeType||role->IsDead()||!role->GetScene())return errItemCannotUse;
    if(!options.spell){options.spell=BasicSpell(role);if(!options.spell)return errItemCannotUse;}
    auto* spell=MainSpell(role,options.spell);
    if(!spell||spell->GetAttr(satCastType)!=spctActive)return errSpellNotExists;
    auto& previous=Battle(role);
    if(previous.active&&previous.scene==role->GetScene()) {
        // Repeated enable/resume (or changing options while enabled) is not a
        // fresh start. Keep the committed path, anchor, target and manual owner.
        const bool prioritiesChanged=previous.options.fightFirst!=options.fightFirst
            ||previous.options.range!=options.range||previous.options.lootRange!=options.lootRange
            ||previous.options.loot!=options.loot||previous.options.ownLoot!=options.ownLoot||previous.options.valuableFirst!=options.valuableFirst;
        previous.options=options;previous.configured=true;
        if(prioritiesChanged){previous.drop=0;previous.scan=previous.lootScan=0;previous.lootTurn=false;}
        BattleSync(role,true);NotifyBattleSwitch(role,command,true);return errSuccess;
    }
    const bool explicitlyEnabled=previous.explicitlyEnabled;
    // A client retry can arrive just after a pause/resume.
    const auto receipts=previous.receipts;
    StopWalking(role,previous);previous=WsBattle{};previous.receipts=receipts;
    auto& b=previous;b.owner=role;b.scene=role->GetScene();b.options=options;b.active=b.configured=true;
    b.explicitlyEnabled=explicitlyEnabled;
    // Fresh enable during a manual/run tail must not overwrite that step.
    b.manualResume=true;
    b.x=b.lastX=role->GetX();b.y=b.lastY=role->GetY();b.progressAt=b.movedAt=b.idleAt=CGameWorld::GetInstance().GetGameFrame();
    BattleSync(role,true);NotifyBattleSwitch(role,command,true);return errSuccess;
}
void CWsPrivilege::BattleFrame(CRole* role) {
    auto it=battles.find(role->GetObjID());if(it==battles.end()||!it->second.active)return;
    auto& b=it->second;const auto now=CGameWorld::GetInstance().GetGameTime();
    if(b.reanchor&&b.owner==role&&!role->IsDead()&&state_.Active(now)&&state_.Current()==cqyh::privilege::kSupremeType){
        if(role->GetState()!=rsPlaying||role->IsLoading()||!role->GetScene())return;
        if(std::getenv("CQYH_WS_AUTO_TRACE")&&std::strncmp(role->GetUserName(),"wsflow_",7)==0)
            CRI("[WsAutoReanchor] role=%u old=%lld,%lld new=%lld,%lld",role->GetObjID(),b.x,b.y,role->GetX(),role->GetY());
        b.route={};b.lootWait={};b.receipts={};b.scene=role->GetScene();b.ring=1;b.edge=0;b.x=b.lastX=role->GetX();b.y=b.lastY=role->GetY();
        b.movedAt=b.targetProgress=b.progressAt=CGameWorld::GetInstance().GetGameFrame();b.reanchor=false;
    }
    if(b.owner!=role||b.scene!=role->GetScene()||role->IsDead()||!state_.Active(now)||state_.Current()!=cqyh::privilege::kSupremeType) {
        StopWalking(role,b);battles.erase(it);BattleSync(role,false);return;
    }
    role->SetCanRun(role->GetHp()>=kMinimumRunningHp && !role->GetCCFlag().CheckFlag(cclSlowed));
    const int frame=CGameWorld::GetInstance().GetGameFrame();
    // Assist packets must not bypass ownership while the player is moving.
    if(frame<b.manualUntil)return;
    if(b.manualResume) {
        const int move=role->GetMoveState();
        if(role->GetState()!=rsPlaying||role->IsLoading()||role->IsCasting()||role->GetPendingSpell())return;
        if((move==CMS_MOVE||move==CMS_WALK||move==CMS_RUN)
            &&(role->GetMoveTimer()>frame||role->GetDestX()!=0||role->GetDestY()!=0))return;
        b.manualResume=false;b.patrolling=false;b.walking=false;
        // Resume from the player's final position, not the pre-takeover anchor.
        b.ring=1;b.edge=0;b.x=b.lastX=role->GetX();b.y=b.lastY=role->GetY();
        b.target=b.drop=0;b.lootTurn=false;b.scan=b.lootScan=b.moveAt=b.patrolAt=0;
        b.next=b.castAt=b.movedAt=b.targetProgress=frame;
    }
    if(!b.selfCasts.empty()) {
        if(role->GetState()!=rsPlaying||role->IsLoading()||role->IsFreeMode()||!role->GetRegion()
            ||role->GetTrade()->IsTrading()||role->GetStall()->GetStallState()!=essNotOpen
            ||role->IsCasting()||role->GetPendingSpell())return;
        // A once-valid key may have become invalid while another cast ran.
        const auto& waiting=b.selfCasts.front();
        const int readiness=BattleCastReadiness(role,waiting.id,waiting.switched,waiting.packet.data());
        if(readiness!=errSuccess){RejectBattleCast(role,waiting,readiness);b.selfCasts.pop_front();return;}
        // Do not issue Stand/cast halfway through a committed run step. Keep
        // the combat target/anchor and resume after the real authored hardtime.
        if(!ReadyToAct(role,b,frame))return;
        BattleCast request=std::move(b.selfCasts.front());b.selfCasts.pop_front();
        if(request.expires<=frame){RejectBattleCast(role,request);return;}
        // Replay the original handler, including serial/next-spell acknowledgements,
        // learned-rune resolution, MP/CD/target checks. Never cast around that path.
        struct ReplayScope {
            CRole* previous;
            explicit ReplayScope(CRole* role):previous(replayingBattleCast){replayingBattleCast=role;}
            ~ReplayScope(){replayingBattleCast=previous;}
        } scope(role);
        CCliMessageHandler::GetInstance().ReplayBattleSpell(role,request.packet.data(),request.switched);
        b.next=frame;
        return;
    }
    if(std::getenv("CQYH_WS_AUTO_TRACE")&&std::strncmp(role->GetUserName(),"wsflow_",7)==0&&frame%16==int(role->GetObjID()%16)){
        auto* casting=role->GetCastingSpell();auto* pending=role->GetPendingSpell();
        CRI("[WsAuto] role=%u move=%d cast=%d pending=%d target=%u drop=%u lootTurn=%d xy=%lld,%lld timer=%d frame=%d",role->GetObjID(),role->GetMoveState(),casting?casting->GetID():0,pending?pending->GetID():0,b.target,b.drop,int(b.lootTurn),role->GetX(),role->GetY(),role->GetMoveTimer(),frame);
    }
    if(frame<b.next)return;
    // Stagger expensive idle scans by role ID; active decisions remain responsive.
    b.next=frame+CONVERT_TIME(200);
    if(role->GetState()!=rsPlaying||role->IsLoading()||role->IsFreeMode()||frame<b.manualUntil
        ||role->IsCasting()||role->GetPendingSpell()||!role->GetRegion()
        ||role->GetTrade()->IsTrading()||role->GetStall()->GetStallState()!=essNotOpen)return;
    if(frame>=b.supplyAt){
        b.supplyAt=frame+CONVERT_TIME(3000);
        cqyh::supply::Refill(role,cqyh::supply::ReadOptions(role));
    }
    if(role->GetX()!=b.lastX||role->GetY()!=b.lastY){b.lastX=role->GetX();b.lastY=role->GetY();b.movedAt=frame;}
    if(!InHunt(b,role->GetX(),role->GetY())) {
        b.target=b.drop=0;
        if(frame-b.movedAt>CONVERT_TIME(8000)){b.active=false;StopWalking(role,b);BattleSync(role,false);return;}
        Walk(role,b,b.x,b.y,frame);return;
    }
    // Idle means no kill/loot/damage progress, not merely another timer during combat.
    if(b.options.idleItem&&frame-b.progressAt>=CONVERT_TIME(b.options.idleSeconds*1000)&&frame>=b.idleAt) {
        b.idleAt=frame+CONVERT_TIME(5000);
        auto* bag=role->GetItemBag();bag->Begin(CONSLOT_DEFAULT);
        while(auto* item=bag->Next(CONSLOT_DEFAULT))if(unsigned(item->m_iteminfo.m_nTemplateID)==b.options.item) {
            const auto slot=item->m_iteminfo.m_byItemSlot;
            const bool randomItem=std::strcmp(item->m_pTemplate->m_szScript,"RandomJump")==0;
            StopWalking(role,b);
            // Native item script/requirements/cooldown and consumption remain authoritative.
            const int result=bag->UseItem(CONSLOT_DEFAULT,slot);
            if(result==errSuccess){
                if(randomItem)RelocateBattle(role);
                else {b.active=false;BattleSync(role,false);}
            }
            else if(result!=errItemNoConsumeUse)role->ErrorCodeNotify(result,0,0);
            return;
        }
    }
    CNpc* target=b.target?CGameWorld::GetInstance().FindNpc(b.target):nullptr;
    if(target&&target->GetScene()==b.scene&&target->IsDead())b.progressAt=frame;
    if(b.target&&!Enemy(role,b,target,frame)){Reject(role,b,b.target,frame);target=nullptr;}
    if(target){
        const auto distance=Distance(role,target);
        if(distance<b.closest){b.closest=distance;b.targetProgress=frame;}
        if(target->GetHp()<b.hp)b.progressAt=b.targetProgress=frame;
        b.hp=target->GetHp();
        if(frame-b.targetProgress>CONVERT_TIME(20000)){Reject(role,b,b.target,frame);target=nullptr;}
    }

    const auto x=role->GetX(),y=role->GetY();
    using cqyh::battle::Steps;
    auto steps=[&](CSceneObject* obj){
        return Steps(int(obj->GetX()/GRID_WIDTH-x/GRID_WIDTH),int(obj->GetY()/GRID_WIDTH-y/GRID_WIDTH));
    };
    const bool scanDue=frame>=b.scan;
    CDrop* drop=nullptr;
    CDrop* occupied=nullptr;
    const auto* here=role->GetGridInstance();
    if(b.options.loot&&here){
        int bestSteps=INT_MAX;
        bool bestValuable=false;
        auto visit=[&](CDrop* d)->BOOL {
            bool quality=false;
            if(!d||!d->GetGridInstance()||!Lootable(role,b,d,frame,quality))return TRUE;
            const int n=steps(d);
            const auto* grid=d->GetGridInstance();
            if(!n&&grid!=here)return TRUE; // different floor
            if(cqyh::pickup::Occupied(grid->uCharRef,grid==here)){
                if(!occupied||n<steps(occupied))occupied=d;
                return TRUE;
            }
            if(n<bestSteps || (n==bestSteps&&cqyh::battle::PreferLoot(
                b.options.valuableFirst,quality,bestValuable,n,d->GetObjID(),bestSteps,drop?drop->GetObjID():0))){
                drop=d;bestSteps=n;bestValuable=quality;
            }
            return TRUE;
        };
        // Check the current grid every decision, even between full scans or
        // when following an already selected enemy. Never pick during traversal.
        if(here->uDropRef){
            auto foot=[&](CDrop* d)->BOOL {
                return d&&d->GetGridInstance()==here?visit(d):TRUE;
            };
            role->GetRegion()->TraverseDrop(foot);
        }
        if(!drop&&b.drop){
            if(auto* cached=CGameWorld::GetInstance().FindDrop(b.drop))visit(cached);
            if(!drop)b.lootScan=0;
        }
        if(bestSteps>0&&frame>=b.lootScan){
            b.lootScan=frame+CONVERT_TIME(400+int(role->GetObjID()%5)*40);
            const int range=(std::min)(bestSteps,int(b.options.lootRange));
            cqyh::battle::VisitSquare(x,y,INT64(range)*GRID_WIDTH,REGION_WIDTH,[&](int i,int j){
                if(auto* r=b.scene->GetRegion(i,j))r->TraverseDrop(visit);
            });
        }
    }

    // Check only the square in which a monster can change this decision.
    // A foot pickup has distance zero. A mob on another tile cannot beat it.
    const int lootSteps=drop?steps(drop):-1;
    int range=int(b.options.range);
    if(drop)range=(std::min)(range,lootSteps);
    if(target)range=(std::min)(range,steps(target));
    if(range>0&&(scanDue||drop)){
        if(scanDue)b.scan=frame+CONVERT_TIME(800+int(role->GetObjID()%5)*40);
        int best=target?steps(target):INT_MAX;
        auto visit=[&](CNpc* npc)->BOOL {
            if(!npc||npc==target)return TRUE;
            const int n=steps(npc);
            if(n>range||n>best||!Enemy(role,b,npc,frame))return TRUE;
            // Keep a valid lock on a tie. For new targets favor retaliation.
            if(n==best&&target){
                if(target->GetObjID()==b.target)return TRUE;
                const bool hostile=npc->GetLastTargetID()==role->GetObjID();
                const bool current=target->GetLastTargetID()==role->GetObjID();
                if(hostile!=current){if(!hostile)return TRUE;}
                else if(npc->GetObjID()>=target->GetObjID())return TRUE;
            }
            target=npc;best=n;return TRUE;
        };
        cqyh::battle::VisitSquare(x,y,INT64(range)*GRID_WIDTH,REGION_WIDTH,[&](int i,int j){
            if(auto* r=b.scene->GetRegion(i,j))r->TraverseNpc(visit);
        });
    }
    const int enemySteps=target?steps(target):-1;
    if(!cqyh::battle::LootWins(b.options,lootSteps,enemySteps))drop=nullptr;
    if(!drop&&occupied&&(enemySteps<0||enemySteps>int(b.options.range))){
        b.lootScan=0;drop=occupied;
    }
    auto hunt=[&](){
        if(target||!scanDue)return;
        INT64 best=LLONG_MAX;
        auto visit=[&](CNpc* npc)->BOOL {
            if(!Enemy(role,b,npc,frame))return TRUE;
            INT64 score=Distance(role,npc);
            if(npc->GetLastTargetID()==role->GetObjID())score/=2;
            if(cqyh::battle::Prefer(score,npc->GetObjID(),best,target?target->GetObjID():0)){best=score;target=npc;}
            return TRUE;
        };
        // ScanDistant starts on ring one. With a short patrol radius a
        // distant monster may also be in the player's own region.
        role->GetRegion()->TraverseNpc(visit);
        if(!target)ScanDistant(role,b,visit,target);
        if(b.ring!=1||b.edge)b.scan=frame+CONVERT_TIME(200);
    };
    if(!drop)hunt();
    const UINT32 nextTarget=drop||!target?0:target->GetObjID();
    const UINT32 nextDrop=drop?drop->GetObjID():0;
    if(b.target!=nextTarget||b.drop!=nextDrop){
        // Yield the old route without blacklisting a valid distant target.
        if(b.target&&role->GetClientUploadTargetID()==b.target)role->SetClientUploadTargetID(0);
        if(b.target&&role->GetFocusID()==b.target)role->SelectFocus(0);
        StopWalking(role,b);
        b.route.reset();b.patrolling=false;b.movedAt=b.moveAt=frame;
        b.target=nextTarget;b.drop=nextDrop;b.lootTurn=drop!=nullptr;
        if(nextTarget){
            b.ring=1;b.edge=0;b.closest=Distance(role,target);
            b.hp=target->GetHp();b.targetProgress=b.castAt=frame;
        }
    }
    if(!drop||drop!=occupied){
        if(drop&&b.lootWait.id==drop->GetObjID())b.movedAt=frame;
        b.lootWait={};
    }
    if(drop){
        if(drop==occupied){
            const auto id=drop->GetObjID();
            const bool first=b.lootWait.id!=id;
            if(b.walking)StopWalking(role,b);
            if(b.lootWait.defer(id,frame,CONVERT_TIME(1500))){
                if(first&&std::getenv("CQYH_WS_PICKUP_TRACE"))
                    INF("WS pickup waiting role=%u drop=%08x refs=%u",role->GetObjID(),id,unsigned(drop->GetGridInstance()->uCharRef));
                return;
            }
            // Still occupied. Yield to combat, then recheck after a short delay.
            b.avoid.Add(id,frame+CONVERT_TIME(2000));b.drop=0;b.lootTurn=false;
            b.lootWait={};b.lootScan=b.scan=0;return;
        }
        if(role->GetGridInstance()==drop->GetGridInstance()){
            if(!ReadyToAct(role,b,frame))return;
            const UINT32 id=drop->GetObjID();
            const int result=cqyh::pickup::Submit(role,id,cqyh::pickup::Source::Auto);
            if(result==errSuccess){
                b.progressAt=frame;b.drop=0;b.scan=b.lootScan=0;b.lootTurn=false;
            }else if(result!=errDropFast)Reject(role,b,id,frame);
            return;
        }
        Follow(role,b,drop,false,frame);
        return;
    }
    if(!target){Patrol(role,b,frame);return;}
    b.patrolling=false;
    role->SetClientUploadTargetID(target->GetObjID());role->SelectFocus(target->GetObjID());
    auto* spell=MainSpell(role,b.options.spell);
    if(b.options.secondarySpell && (!spell||!role->IsSpellCooldownReady(spell)))
        if(auto* secondary=MainSpell(role,b.options.secondarySpell))
            if(secondary->GetAttr(satCastType)==spctActive&&role->IsSpellCooldownReady(secondary))spell=secondary;
    if(!spell||spell->GetAttr(satCastType)!=spctActive){b.active=false;StopWalking(role,b);BattleSync(role,false);return;}
    const INT64 reach=(std::max)(INT64(GRID_WIDTH),INT64(spell->GetLengthAttr(satMaxDistance)));
    // Avoid tracing a long ray every tick. Plan a bounded segment and let
    // the native movement subsystem enforce dynamic blockers and collisions.
    const bool beyondReach=!cqyh::battle::InRange(target->GetX(),target->GetY(),role->GetX(),role->GetY(),reach);
    const bool blocked=!beyondReach&&role->GetScene()->IsObstacled(role,target,FALSE)!=FALSE;
    if(beyondReach||blocked){Follow(role,b,target,true,frame);return;}
    b.route.reset();
    if(!ReadyToAct(role,b,frame))return;
    // Existing assist producer retains masks, buffs, MP/CD guards and latest manual intent.
    if(role->GetClass()==clsSorcerer||role->GetClass()==clsTaoist||role->GetClass()==clsRogue){cqyh::sorcerer_auto::Frame(role);if(role->IsCasting()||role->GetPendingSpell())return;}
    if(frame<b.castAt)return;
    if(role->GetFlag().CheckFlag(cfOnMount)&&!cqyh::mount::DoesNotRequireDismount(spell->GetID()))role->OffMount();
    // Directional/projectile skills use the same facing update as normal WS casts.
    role->RotateToMirDir8(g_GetMirDirection8(role->GetX()/GRID_WIDTH,role->GetY()/GRID_WIDTH,target->GetX()/GRID_WIDTH,target->GetY()/GRID_WIDTH),0);
    const int serial=role->GetSpellSerial();
    int result=role->CastSpell(spell,target,target->GetX(),target->GetY(),target->GetZ());
    if(result==errSpellNotReady||result==errSpellOutOfMana||result==errSpellLackOfItem||result==errSpellConditionError) {
        auto* basic=MainSpell(role,BasicSpell(role));
        // Blood first; while it is unavailable, retain ranged talisman fallback.
        if(role->GetClass()==clsTaoist&&spell->GetID()==3010)
            for(int id:{3005,3028,3000})if(auto* talisman=role->GetSpellBook().GetSpellSet(id))
                if(talisman->GetLevel()>=0){basic=talisman->GetSpell();break;}
        if(basic&&basic!=spell&&basic->GetAttr(satCastType)==spctActive) {
            const INT64 range=(std::max)(INT64(GRID_WIDTH),INT64(basic->GetLengthAttr(satMaxDistance)));
            if(cqyh::battle::InRange(target->GetX(),target->GetY(),role->GetX(),role->GetY(),range)) {
                result=role->CastSpell(basic,target,target->GetX(),target->GetY(),target->GetZ());
                if(result==errSuccess)spell=basic;
            }
        }
    }
    b.castAt=frame+CONVERT_TIME(result==errSpellOutOfMana||result==errSpellLackOfItem?1200:300);
    if(result==errSuccess){
        if(role->GetSpellSerial()==serial)role->SetSpellSerial((serial+1)&255);
        auto* casting=role->GetCastingSpell();auto* set=role->GetSpellBook().GetSpellSet(spell->GetID());
        if(casting&&set)set->RecordNextSpell(role,casting->GetAttr(satNextSpell),casting->GetResetTimeFrm());
    }
    else if(result==errSpellOutOfRange||result==errSpellObstacled)Walk(role,b,target->GetX(),target->GetY(),frame);
    else if(result==errSpellInValidTargetDead||result==errSpellInValidTargetRelationship||result==errSpellInValidTargetObjType)Reject(role,b,target->GetObjID(),frame);
}

bool CWsPrivilege::Load(const unsigned char* p,unsigned size){
 if(!p||size==0){Reset();return true;}
 if(size<40)return false;
 return state_.Load(p,40);
}

cqyh::privilege::BuyResult CWsPrivilege::Buy(CRole* role,unsigned char type,unsigned char count){
 using R=cqyh::privilege::BuyResult;
 if(!role)return R::Internal;
 if(type!=cqyh::privilege::kSupremeType||count!=1)return R::UnsupportedType;
 const auto now=CGameWorld::GetInstance().GetGameTime();
 state_.ExpireIfNeeded(now);
 auto* bag=role->GetItemBag();
 if(!bag)return R::Internal;
 cqyh::privilege_price::Settings settings;
 if(!WsReadSupremeSettings(settings)){ERR("Invalid commonconfig/setting/ws_privilege_price.txt; privilege purchase refused");return R::Internal;}
 if(!GetTitleTemplate(cqyh::privilege::kSupremeTitle))return R::Internal;
 int price=0;
 if(!cqyh::privilege_price::WalletCost(settings,price))return R::Internal;
 const std::uint64_t base=state_.Active(now)&&state_.Current()==type?state_.Expire():now;
 if(base+std::uint64_t(settings.days)*86400u>0x7fffffffu)return R::Internal;
 if(bag->GetMoney(MONEYTYPE_04)<price)return R::InsufficientFunds;
 if(price>0&&bag->SubMoney(MONEYTYPE_04,price,MONEYLOG_REAL_MONEY_SHOP,0)!=errSuccess)
  return R::InsufficientFunds;
 state_.ActivateOrRenew(type,now,settings.days);
 role->GetTitle().SetTitleExpiry(cqyh::privilege::kSupremeTitle,state_.Expire());
 Sync(role);
 // The monthly-card UI reads this authoritative wallet cache as well as the generic money delta.
 const UINT32 balance=static_cast<UINT32>(bag->GetMoneyInfo(MONEYTYPE_04));
 CCliMessageHandler::GetInstance().DoCommerceNotify(role,657,&balance,sizeof(balance));
 std::time_t expiry=state_.Expire();std::tm local{};char until[32]{},message[256]{};
 if(localtime_s(&local,&expiry)==0)std::strftime(until,sizeof(until),"%Y-%m-%d %H:%M:%S",&local);
 ::snprintf(message,sizeof(message),reinterpret_cast<const char*>(u8"玛法至尊购买成功，已扣除%d元宝，有效期至%s。"),settings.price,until);
 CCliMessageHandler::GetInstance().DoChatMessage(role->GetSessionID(),"",0,role->GetObjID(),cltTvShow,message,static_cast<INT32>(std::strlen(message)+1));
 return R::Ok;
}

void CWsPrivilege::Sync(CRole* role){
 if(!role)return;
 CCliMessageHandler::GetInstance().DoPrivilegeSync(role);
}

int CWsPrivilege::Claim(CRole* role,unsigned char period,unsigned char slot){
 if(!role||period<1||period>2||slot>=28)return errItemInvalidPos;
 const auto now=CGameWorld::GetInstance().GetGameTime();
 state_.ExpireIfNeeded(now);
 const bool previous=period==2;
 if(!state_.CanClaim(previous,slot,now))return errItemCannotUse;
 // Numeric, per-day configuration. Read on claim so operators can change
 // rewards without rewriting stored claim bits or inventing item templates.
 std::ifstream file("commonconfig/setting/ws_privilege_rewards.txt");
 if(!file)return errItemCannotUse;
 std::string line;int selected=0,count=0,matches=0;
 while(std::getline(file,line)){
  std::istringstream row(line);int type,day,item,amount;
  if(!(row>>type>>day>>item>>amount))continue;
  if(type==cqyh::privilege::kSupremeType&&day==slot){selected=item;count=amount;++matches;}
 }
 if(matches!=1||selected<=0||count<=0||count>32767)return errItemCannotUse;
 auto* bag=role->GetItemBag();
 // Reserve a conservative slot per unit so AddItem cannot partly deliver
 // a multi-item reward and leave the claim bit reusable on failure.
 if(!bag||bag->GetFreeSlots(CONSLOT_DEFAULT)<static_cast<UINT32>(count))return errItemCannotUse;
 const int result=bag->AddItem(selected,count,ITEMLOG_CHECKIN_AWARD,0,FALSE);
 if(result!=errSuccess)return result;
 state_.MarkClaimed(previous,slot);Sync(role);return errSuccess;
}

void CWsPrivilege::OnLogin(CRole* role){
 // Load/select-role path only refreshes expiry. Sync/title gift wait until
 // Buy or an in-world tick so early SendToUser cannot stall enter.
 if(!role)return;
 cqyh::warrior::ForgetAutoBell(role);
 battles.erase(role->GetObjID());
 if(std::getenv("CQYH_WS_PICKUP_TRACE"))
    INF("WS loot filter role=%u source=login groups=%u",role->GetObjID(),role->GetLootFilter().groups());
 welcomed_=false;
 if(auto it=damageProtect.find(role->GetObjID());it!=damageProtect.end()){
  if(it->second.owner!=role)damageProtect.erase(it);else {it->second.pending=-1;it->second.nextAttempt=0;}
 }
 state_.ExpireIfNeeded(CGameWorld::GetInstance().GetGameTime());
}

void CWsPrivilege::Tick(CRole* role){
 if(!role)return;
 cqyh::warrior::TickHalfMoon(role);
 cqyh::warrior::AutoBell(role);
 ProcessDamageProtect(role);
 ProcessBasicProtect(role);
 BattleFrame(role);
 // Only after the role is fully playing: early SendToUser during load/select
 // was observed to stall enter with no select-role reply.
 if(role->GetState()!=rsPlaying)return;
 cqyh::appearance::Refresh(role);
 const auto now=CGameWorld::GetInstance().GetGameTime();
 const bool wasSupreme=state_.Current()==cqyh::privilege::kSupremeType;
 state_.ExpireIfNeeded(now);
 if(state_.Active(now)&&state_.Current()==cqyh::privilege::kSupremeType){
  role->GetTitle().SetTitleExpiry(cqyh::privilege::kSupremeTitle,state_.Expire());
  if(!welcomed_)Sync(role);
 }else{
  const bool hadTitle=role->GetTitle().IsTitleExist(cqyh::privilege::kSupremeTitle);
  if(wasSupreme&&hadTitle)role->GetTitle().DeleteTitle(cqyh::privilege::kSupremeTitle,DEL_BY_EXPIRE);
  if(wasSupreme)Sync(role);
 }
 if(!welcomed_){
  // Restore all saved titles only after enter is complete. Never grant
  // entitlement from a title alone or extend its persisted expiry.
  role->GetTitle().MainLoop();
  CCliMessageHandler::GetInstance().DoSyncTitle(role);
  CCliMessageHandler::GetInstance().DoSyncEquipTitle(role);
 }
 welcomed_=true;
}
