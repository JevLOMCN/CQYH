#include "stdafx.h"
#include "ws_wushuang_runtime.h"
#include "message_handler.h"
#include "ws_dragon_runtime.h"
#include "ws_dragon_equipment.generated.h"
#include "role.h"
#include "region.h"
#include "item_bag.h"
#include "item.h"
#include "message_handler.h"
#include "game_world.h"
#include "chat_def.h"
#include "ws_achievement_conditions.h"
#include "npc.h"
#include "npc_data.h"
#include "scene.h"
#include <map>
#include <string>
#include <algorithm>
#include <fstream>
#include <sstream>
namespace cqyh { namespace dragon { namespace {
struct Bound {CRole* owner{};unsigned session{};std::string account;State state;std::array<int,128> applied{};unsigned next{};std::vector<std::uint8_t> last;int inheritance=-1;
 ActiveEffects active;std::array<int,11> tiers{};bool cacheValid=false,snapshotDirty=true;int cachedPower=0,cachedInheritance=0;std::vector<std::uint8_t> current;
};
std::map<unsigned,Bound> states;
struct CorePolicy {int expansionGold=5000000;std::array<int,4> inheritance{8,12,18,25};};
const CorePolicy& Policy(){static const auto value=[](){CorePolicy result;std::ifstream file("commonconfig/setting/dragon_guard_core.txt");std::string line,key;while(std::getline(file,line)){int n=0;std::istringstream row(line);if(!(row>>key>>n))continue;if(key=="ExpansionGold"&&n>=0&&n<=2000000000)result.expansionGold=n;for(int q=1;q<=4;++q)if(key=="Inheritance"+std::to_string(q)&&n>=0&&n<=1000000)result.inheritance[q-1]=n;}return result;}();return value;}
Bound& For(CRole* role){auto& b=states[role->GetObjID()];if(b.owner!=role||b.session!=role->GetSessionID()||b.account!=role->GetUserName()){b={};b.owner=role;b.session=role->GetSessionID();b.account=role->GetUserName();}return b;}
int Tier(CRole* role,int part){
 // The original eight dragon records use 6/7 for the two jewelry positions.
 // Keep those saved keys stable and look up the physical wrist slots only here.
 const auto slot=part==6?NES_WRIST_L:part==7?NES_WRIST_R:part;
 auto* item=role->GetItemBag()->GetItem(CONSLOT_EQUIPPED,static_cast<UINT8>(slot));if(!item||!item->m_pTemplate||!item->m_bAttrEffective||item->m_iteminfo.m_nCurDur<=0)return 0;
 const int id=item->m_pTemplate->m_nTemplateID;auto at=std::lower_bound(std::begin(EquipmentTiers),std::end(EquipmentTiers),id,[](const auto& e,int n){return e.id<n;});return at!=std::end(EquipmentTiers)&&at->id==id?at->tier:0;
}
void Invalidate(Bound& b){b.cacheValid=false;b.snapshotDirty=true;}
void Cache(CRole* role,Bound& b){
 if(!b.state.Enabled()){b.active.clear();b.cachedPower=b.cachedInheritance=0;return;}
 std::array<int,11> tiers{};for(int part:Parts)tiers[part]=Tier(role,part);
 if(b.cacheValid&&tiers==b.tiers)return;
 b.tiers=tiers;auto tier=[&b](int part){return b.tiers[part];};b.active=b.state.Effects(tier);b.cachedPower=0;
 for(const auto& e:b.active)if(const auto* spec=FindEffect(e.id))b.cachedPower+=spec->power[QualityOf(e.id)-1];
 b.cachedInheritance=b.state.Inheritance(tier,Policy().inheritance);b.cacheValid=true;b.snapshotDirty=true;
}
const std::vector<std::uint8_t>& Snapshot(CRole* role,Bound& b){Cache(role,b);if(b.snapshotDirty){b.current=b.state.Snapshot([&b](int part){return b.tiers[part];});b.snapshotDirty=false;}return b.current;}
void Send(CRole* role,const std::vector<std::uint8_t>& wire){if(!wire.empty()&&!role->IsLoading())CCliMessageHandler::GetInstance().DoWsDragon(role,wire.data(),static_cast<UINT32>(wire.size()));}
void PowerView(CRole* role,int n){
 // Same-Shipping g2c_error_notify(9), code1714: writes the exact displayed
 // inheritance power and native code derives its own /50 particle level.
 std::vector<std::uint8_t> power(14);Put(power,0,9,2);Put(power,2,1714,4);Put(power,6,(std::max)(0,n),4);Send(role,power);
 std::vector<std::uint8_t> b(7);Put(b,0,330,2);Put(b,2,role->GetObjID(),4);b[6]=std::uint8_t((std::min)(4,(std::max)(0,n/50)));Send(role,b);
 if(role->GetRegion()&&!role->IsHidden()){auto viewer=[&](CRole* target)->BOOL{if(target!=role&&!target->IsLoading()&&target->GetScene()==role->GetScene())Send(target,b);return TRUE;};auto region=[&](CRegion* value)->BOOL{return value->TraverseRole(viewer);};role->GetRegion()->Traverse9Region(region);}
}
void RecordView(CRole* role,Bound& b,int part,int record){const auto* p=b.state.Record(record,part);if(!p)return;std::vector<std::uint8_t> out(52);Put(out,0,329,2);out[2]=std::uint8_t(record);out[3]=std::uint8_t(part);for(int i=0;i<6;++i){Put(out,4+i*8,p->entries[i].id,4);Put(out,8+i*8,p->entries[i].value,4);}Send(role,out);}
void SlotsView(CRole* role,Bound& b){std::vector<std::uint8_t> out(6);Put(out,0,332,2);Put(out,2,b.state.Records(),4);Send(role,out);}
void NameView(CRole* role,Bound& b,int record){const auto& snap=Snapshot(role,b);std::vector<std::uint8_t> out(19);Put(out,0,401,2);out[2]=std::uint8_t(record);std::copy_n(snap.begin()+8+record*16,16,out.begin()+3);Send(role,out);}
void RecoveryView(CRole* role,Bound& b){const auto& snap=Snapshot(role,b);std::vector<std::uint8_t> out(6+8*97);Put(out,0,345,2);Put(out,2,unsigned(out.size()),2);Put(out,4,8,2);std::copy_n(snap.begin()+136,8*97,out.begin()+6);Send(role,out);}
void ActivationViews(CRole* role,const std::vector<std::uint8_t>& next,const std::vector<std::uint8_t>& previous){for(int i=0;i<8;++i){const unsigned at=136+i*97;if(previous.size()>=912&&std::equal(next.begin()+at,next.begin()+at+25,previous.begin()+at))continue;std::vector<std::uint8_t> out(27);Put(out,0,328,2);std::copy_n(next.begin()+at,25,out.begin()+2);Send(role,out);}}

bool Unlock(CRole* role){auto& b=For(role);if(b.state.Enabled()||role->GetLevel()<40||!role->GetQuestList().IsQuestCompleted(2002))return false;if(!b.state.Activate())return false;Invalidate(b);return true;}
Result Pay(CRole* role,const Cost& cost){
 if(!role||cost.coin<0||role->GetMoveState()==CMS_STALL||role->GetTrade()->IsTrading())return Result::Locked;
 auto* bag=role->GetItemBag();if(bag->GetMoney(MONEYTYPE_02,TRUE)<cost.coin)return Result::Money;
 std::map<int,int> required;for(int i=0;i<3;++i){if(cost.counts[i]<0||cost.counts[i]>32767)return Result::Invalid;if(cost.counts[i]){if(cost.items[i]<=0)return Result::Invalid;required[cost.items[i]]+=cost.counts[i];}}
 struct Debit {unsigned char container,slot;int count;Item* item;};std::vector<Debit> plan;UINT8 sizes[CONSLOT_COUNT]{};bag->GetContainerSizes(sizes);
 for(const auto& need:required){int left=need.second;if(left>32767)return Result::Invalid;for(int container:{CONSLOT_DEFAULT,CONSLOT_RESOURCE})for(unsigned s=0;s<sizes[container]&&left;++s){auto* item=bag->GetItem(static_cast<UINT8>(container),static_cast<UINT8>(s));if(!item||!item->m_pTemplate||item->m_pTemplate->m_nTemplateID!=need.first)continue;const int count=item->m_pTemplate->m_byDurType==DURTYPE_STACK?item->m_iteminfo.m_nCurDur:1;if(count<=0)continue;const int take=(std::min)(left,count);plan.push_back({static_cast<unsigned char>(container),static_cast<unsigned char>(s),take,item});left-=take;}if(left)return Result::Material;}
 // This synchronous world-thread transaction performs every fallible business
 // check before debit. Only real native inventory and gold operations follow;
 // there are no rewards, item creation, scripts or asynchronous calls here.
 for(const auto& d:plan)if(bag->GetItem(d.container,d.slot)!=d.item)return Result::Failed;
 if(cost.coin&&bag->SubMoney(MONEYTYPE_02,cost.coin,MONEYLOG_RANDOMIZE_ITEM,0)!=errSuccess)return Result::Money;
 for(const auto& d:plan){const int r=bag->DeleteItemPos(d.container,d.slot,static_cast<INT16>(d.count),ITEMLOG_SCRIPT,0);if(r!=errSuccess){CRI("Dragon payment invariant failed role=%u container=%u slot=%u",role->GetObjID(),unsigned(d.container),unsigned(d.slot));return Result::Failed;}}
 return Result::Ok;
}
int Error(Result r){switch(r){case Result::Ok:return errSuccess;case Result::Money:return errItemNotEnoughMoneytype02;case Result::Material:return errItemNotEnough;case Result::Locked:return errSpellSlotLocked;case Result::Already:return errPracticeAlreadyMax;case Result::NoRecord:case Result::NotFull:return errItemCannotUse;default:return errItemInvalidPos;}}
}
namespace {
constexpr int DragonNpcTemplate=6500,DragonNpcMap=147,DragonHelp=940000;
struct DragonQuestOption {int id,accept,complete;const char* name;};
const DragonQuestOption DragonQuestOptions[]={
    {2001,940001,940002,reinterpret_cast<const char*>(u8"龙卫传承（一）")},
    {2002,940003,940004,reinterpret_cast<const char*>(u8"龙卫传承（二）")},
    {2003,940005,940006,reinterpret_cast<const char*>(u8"龙卫传承（三）")}
};
bool DragonNpc(CNpc* npc){return npc&&npc->GetNpcData()&&npc->GetNpcData()->nTemplateID==DragonNpcTemplate;}
int DragonNpcGuard(CRole* role,CNpc* npc){
    if(!role||!DragonNpc(npc))return errNpcNotFound;
    if(!role->GetScene()||role->GetScene()->GetSceneTempID()!=DragonNpcMap||npc->GetScene()!=role->GetScene())return errQuestZone;
    return role->CanInteract(npc);
}
void DragonOption(std::string& text,int id,const char* name){text+="<#SO:"+std::to_string(id)+">"+name+"<#SO/>";}
}
bool NpcInteraction(CRole* role,CNpc* npc){
    if(!role||!DragonNpc(npc))return false;
    const int allowed=DragonNpcGuard(role,npc);
    if(allowed!=errSuccess){role->ErrorCodeNotify(allowed,0,0);return true;}
    Refresh(role);
    std::string text=reinterpret_cast<const char*>(u8"<#D>龙卫已逝，传承不止，拱卫玛法，继龙之志。<#D/>");
    if(role->GetLevel()<40)text+=reinterpret_cast<const char*>(u8"<#D>达到40级后，可在此接取龙卫传承任务。<#D/>");
    else for(const auto& quest:DragonQuestOptions){
        if(role->GetQuestList().IsQuestCompleted(quest.id))continue;
        if(role->GetQuestList().GetAcceptedQuest(quest.id)){
            if(quest.id==2002){
                auto* bag=role->GetItemBag();
                text+=reinterpret_cast<const char*>(u8"<#D>请带来沃玛教主之牙、触龙神之足、古旧命运之刃各1个。普通包和资源包均可交付。当前持有：");
                for(int item:{90193,90194,90195})text+=std::to_string(bag->GetItemCount(item))+"/1 ";
                text+="<#D/>";
            }
            const std::string title=reinterpret_cast<const char*>(u8"交付任务：")+std::string(quest.name);
            DragonOption(text,quest.complete,title.c_str());
        }else{
            const std::string title=reinterpret_cast<const char*>(u8"接取任务：")+std::string(quest.name);
            DragonOption(text,quest.accept,title.c_str());
        }
        break;
    }
    if(For(role).state.Enabled())text+=reinterpret_cast<const char*>(u8"<#UI:OpenPhysique>龙卫传承（觉醒、重塑与记录）<#UI/>");
    DragonOption(text,DragonHelp,reinterpret_cast<const char*>(u8"龙卫修习说明"));
    return CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),text.c_str())!=FALSE;
}
bool NpcOption(CRole* role,CNpc* npc,int option,int& result){
    const DragonQuestOption* selected=nullptr;bool completing=false;
    if(option!=DragonHelp){
        for(const auto& quest:DragonQuestOptions)if(option==quest.accept||option==quest.complete){selected=&quest;completing=option==quest.complete;break;}
        if(!selected)return false;
    }
    result=DragonNpcGuard(role,npc);if(result!=errSuccess)return true;
    if(option==DragonHelp){
        const auto* help=reinterpret_cast<const char*>(u8"<#D>40级可在魏隆悟处开始龙卫传承。按顺序接取并交付三步任务；第二步需沃玛教主之牙、触龙神之足、古旧命运之刃各1个。完成传承考验后开放龙卫。<#D/><#D>龙卫传承面板可进行八部位三层觉醒、普通或锁定重塑、记录命名与恢复。材料可放普通包或资源包，所有消耗以面板当前显示为准。<#D/>");
        CCliMessageHandler::GetInstance().DoOpenDialog(role,npc->GetObjID(),help);result=errSuccess;return true;
    }
    auto& quests=role->GetQuestList();
    if(completing){
        result=quests.CanComplete(selected->id);
        if(result==errSuccess)result=quests.Complete(selected->id,0);
    }else{
        result=quests.CanAccept(selected->id,qatNpc,static_cast<INT32>(npc->GetObjID()));
        if(result==errSuccess)result=quests.Accept(selected->id);
    }
    if(result==errSuccess){
        if(completing)CCliMessageHandler::GetInstance().DoDLCompleteQuest(role,selected->id);
        Refresh(role);
        if(!CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE))CRI("WS dragon NPC save request failed role=%u quest=%d",role->GetObjID(),selected->id);
    }
    if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS dragon NPC owner=%u quest=%d complete=%d result=%d",role->GetObjID(),selected->id,int(completing),result);
    NpcInteraction(role,npc);
    return true;
}

State& Progress(CRole* role){auto& b=For(role);Invalidate(b);return b.state;}
const ActiveEffects& ActiveFor(CRole* role){static const ActiveEffects empty;if(!role)return empty;auto& b=For(role);Cache(role,b);return b.active;}
int Power(CRole* role){if(!role)return 0;auto& b=For(role);Cache(role,b);return b.cachedPower;}
void SyncTo(CRole* subject,CRole* viewer){if(!subject||!viewer||subject->GetScene()!=viewer->GetScene()||(subject!=viewer&&subject->IsHidden()))return;auto& b=For(subject);Cache(subject,b);std::vector<std::uint8_t> out(7);Put(out,0,330,2);Put(out,2,subject->GetObjID(),4);out[6]=std::uint8_t((std::min)(4,(std::max)(0,b.cachedInheritance/50)));Send(viewer,out);}
void Sync(CRole* role){if(!role)return;Unlock(role);auto& b=For(role);b.last=Snapshot(role,b);Send(role,b.last);PowerView(role,b.cachedInheritance);}
void Refresh(CRole* role){
 if(!role)return;auto& b=For(role);Unlock(role);if(!b.state.Enabled())return;Cache(role,b);std::array<int,128> attrs{};Attributes(b.active,role->GetClass(),attrs);const int inheritance=b.cachedInheritance;attrs[catMaxHp]+=inheritance;
 for(int attr=catDefault+1;attr<catTotal;++attr)if(attrs[attr]!=b.applied[attr]){const int before=role->GetAttr(attr),delta=attrs[attr]-b.applied[attr];role->GetAttrList().AddAttrA(role,attr,delta);if(std::strncmp(role->GetUserName(),"wsflow_",7)==0)INF("WS dragon attributes owner=%u attr=%d oldApplied=%d newApplied=%d delta=%d before=%d after=%d inheritance=%d catalogPower=%d",role->GetObjID(),attr,b.applied[attr],attrs[attr],delta,before,role->GetAttr(attr),inheritance,b.cachedPower);}b.applied=attrs;
 if(role->GetHp()>role->GetAttr(catMaxHp))role->SetHp(role->GetAttr(catMaxHp));if(role->GetMp()>role->GetAttr(catMaxMp))role->ChangeMp(role->GetAttr(catMaxMp)-role->GetMp());
 if(!role->IsLoading()){
  const auto& next=Snapshot(role,b);if(next!=b.last){ActivationViews(role,next,b.last);b.last=next;Send(role,next);CCliMessageHandler::GetInstance().DoSyncRolePow(role,role);}
  if(inheritance!=b.inheritance){b.inheritance=inheritance;PowerView(role,inheritance);}
 }
}
void Tick(CRole* role){if(!role)return;auto& b=For(role);const unsigned now=CGameWorld::GetInstance().GetGameTick();if(now>=b.next){b.next=now+500;Refresh(role);}EffectTick(role);}
void Forget(CRole* role){if(!role)return;ForgetEffects(role);for(auto i=states.begin();i!=states.end();)if(i->second.owner==role)i=states.erase(i);else ++i;}
std::vector<std::uint8_t> Save(CRole* role){if(!role)return {};Unlock(role);return For(role).state.Enabled()?For(role).state.Save():std::vector<std::uint8_t>{};}
bool LoadTail(CRole* role,const std::uint8_t* tail,unsigned size,unsigned offset){
 if(!role||!tail||offset>size)return false;
 bool found=false;State next;const std::uint8_t* wp=nullptr;unsigned wpLength=0;
 while(offset<size){if(size-offset<6)return false;const auto magic=Read(tail+offset,4),length=Read(tail+offset+4,2);if(length<6||length>size-offset)return false;
  if(magic==0x31304744){if(found||!next.Load(tail+offset,length,role->GetClass()))return false;found=true;}
  else if(magic==0x31305357){if(wp)return false;wp=tail+offset;wpLength=length;}
  else if(magic==0x32314657){if(length!=32&&length!=96)return false;} // preserve existing WF12 tail verbatim
  else return false;
  offset+=length;
 }
 if(wp&&!cqyh::wushuang::Load(role,wp,wpLength))return false;
 if(found){auto& b=For(role);b.state=next;Invalidate(b);}return true;
}
int Handle(CRole* role,const std::uint8_t* p,unsigned size){
 if(!role||!p||size<2)return errItemInvalidPos;auto& b=For(role);Unlock(role);const unsigned id=Read(p,2);auto pay=[role](const Cost& cost){return Pay(role,cost);};auto random=[](int n){return n>0?int(g_Random(n)):0;};Result result=Result::Invalid;
 if(id==226){if(size!=6)return errItemInvalidPos;const unsigned target=Read(p+2,4);if(target&&target!=role->GetObjID())return errItemInvalidPos;Sync(role);return errSuccess;}
 if(role->IsDead()||role->GetMoveState()==CMS_STALL||role->GetTrade()->IsTrading())return errItemCannotUse;
 switch(id){
 case 222:if(size!=4)return errItemInvalidPos;result=b.state.Awaken(p[2],p[3],role->GetClass(),random,pay);break;
 case 223:if(size!=5)return errItemInvalidPos;result=b.state.Wash(p[2],p[3],p[4],role->GetClass(),random,pay);break;
 case 224:if(size!=4)return errItemInvalidPos;result=b.state.RecordPart(p[2],p[3]);break;
 case 225:if(size!=4)return errItemInvalidPos;result=b.state.Restore(p[2],p[3],pay);break;
 case 227:if(size!=2)return errItemInvalidPos;result=b.state.Expand(pay,Policy().expansionGold);break;
 case 235:{if(size!=19)return errItemInvalidPos;const char* name=reinterpret_cast<const char*>(p+3);unsigned n=0;while(n<16&&name[n])++n;result=b.state.Rename(p[2],name,n);break;}
 case 241:if(size!=4||p[2]>1)return errItemInvalidPos;if(p[2]&&!role->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_ITEM,91212)))return errSpellNotReady;result=b.state.RestoreAll(p[3],p[2],pay);if(result==Result::Ok&&p[2]){INT32 duration=CONVERT_TIME(60000);role->AddCooldown(MakeCoolDownID(COOLDOWN_ITEM,91212),duration);}break;
 default:return errItemInvalidPos;
 }
 if(result==Result::Ok){if(id==223)cqyh::achievement::RecordCount(role,cqyh::achievement::DragonReshapes);Invalidate(b);Refresh(role);if(id==222||id==223||id==225)Send(role,b.state.Acknowledge(p[2],id==222?1:id==223?2:5,[&b](int part){return b.tiers[part];}));Sync(role);if(id==224)RecordView(role,b,p[2],p[3]);else if(id==227)SlotsView(role,b);else if(id==235)NameView(role,b,p[2]);else if(id==241)RecoveryView(role,b);CCliMessageHandler::GetInstance().DoSyncRolePow(role,role);CCliMessageHandler::GetInstance().DoSaveRole(role,FALSE);}
 else Sync(role);
 return Error(result);
}
}}



