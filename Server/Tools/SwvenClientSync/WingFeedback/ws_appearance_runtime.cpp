#include "stdafx.h"
#include "ws_appearance_runtime.h"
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
#include "message_handler.h"
#include "imessage_notifier.h"
#include "game_world.h"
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
    if(!role||!body||size>65527)return FALSE;
    auto* p=reinterpret_cast<unsigned char*>(m_poPacketAllocator->Alloc(size+8));if(!p)return FALSE;
    const UINT16 message=511,bytes=static_cast<UINT16>(size+8),carrier=907;
    std::memcpy(p,&message,2);std::memcpy(p+2,&bytes,2);std::memcpy(p+4,&carrier,2);std::memcpy(p+6,&target,2);std::memcpy(p+8,body,size);
    return broadcast?_Broadcast9Region(role->GetRegion(),reinterpret_cast<PACKET_BUFFER*>(p),size+8):
        m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size+8);
}

namespace cqyh::appearance {
namespace {
constexpr int FirstExpiry=1960,Selection=1975;
constexpr int FirstWingSlot=1957;
constexpr bool WingsEnabled=true; // Explicit server feature policy for this rollout; possession is separate.
bool CurrentWing(int id){return id>=39501&&id<=39526;}
constexpr unsigned WingHidden=1u<<18;
struct Applied {CRole* owner{};unsigned next{},healAt{},flowAt{},monsterAt{},featherAt{};std::array<int,catTotal> attributes{},rates{};std::vector<int> auras;int power{},holy{},holyMin{},holyResistMin{},holyResistMax{},heal{},burn{},bleedResist{},magHit{},bind{},slow{};};
std::map<unsigned,Applied> applied;
const WingPolicy& Policy(){static const WingPolicy loaded=[](){WingPolicy result,candidate;std::ifstream f("commonconfig/setting/wing_skill_defaults.txt");if(!f)return result;std::string line;bool valid=true;while(std::getline(f,line)){if(line.size()>=3&&static_cast<unsigned char>(line[0])==0xef&&static_cast<unsigned char>(line[1])==0xbb&&static_cast<unsigned char>(line[2])==0xbf)line.erase(0,3);if(!candidate.ParseLine(line))valid=false;}if(valid&&candidate.Valid())return candidate;WRN("Invalid wing_skill_defaults.txt; retaining documented user-approved defaults");return result;}();return loaded;}
Applied* State(CCharacter* r){if(!r||r->GetObjType()!=otRole)return nullptr;auto i=applied.find(r->GetObjID());return i!=applied.end()&&i->second.owner==r?&i->second:nullptr;}
unsigned Read(const unsigned char* p,unsigned bytes){unsigned n=0;for(unsigned i=0;i<bytes;++i)n|=unsigned(p[i])<<(8*i);return n;}
void Put(std::vector<unsigned char>& b,unsigned at,unsigned value,unsigned bytes){for(unsigned i=0;i<bytes;++i)b[at+i]=static_cast<unsigned char>(value>>(8*i));}
const data::Couture* Find(int id){for(const auto& c:data::Coutures)if(c.id==id)return &c;return nullptr;}
int Index(int id){for(unsigned i=0;i<std::size(data::Coutures);++i)if(data::Coutures[i].id==id)return int(i);return -1;}
bool Owned(CRole* r,int id,unsigned now){const int index=Index(id);if(index<0)return false;const int expiry=r->GetVariable(FirstExpiry+index);return expiry==-1||(expiry>0&&unsigned(expiry)>now);}
unsigned Packed(CRole* r){return static_cast<unsigned>(r->GetVariable(Selection));}
int Selected(CRole* r,int slot){return int((Packed(r)>>(slot*5))&31);}
bool Visible(CRole* r,int slot){return !(Packed(r)&(1u<<(15+slot)));}
void Select(CRole* r,int slot,int id){unsigned v=Packed(r);v=(v&~(31u<<(slot*5)))|(unsigned(id)<<(slot*5));r->SetVariable(Selection,int(v));}
void Say(CRole* r,const char* text){r->Say(r->GetObjID(),cltTvShow,text);}
const data::Wing* Wing(int id){for(const auto& w:data::Wings)if(w.id==id)return &w;return nullptr;}
int WingPower(CRole* r){int total=0;for(const auto& w:data::Wings)if(r->HasWing(w.id))total+=w.exp;return total;}
bool SlotReady(CRole* r,int slot){return slot>=0&&slot<3&&r->GetWingLevel()>=(slot+1)*20&&WingPower(r)>=(200<<slot);}
bool WingSkill(CRole* r,int id){for(int slot=0;slot<3;++slot)if(SlotReady(r,slot)&&r->GetVariable(FirstWingSlot+slot)==id&&r->HasWing(id))return true;return false;}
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
    r->SetVariable(ROLE_VAR_WING_LEVEL,level);r->ApplyWingLevelAttr(old,level);r->SyncWingInfo(TRUE);return errSuccess;
}
void Send(CRole* viewer,unsigned opcode,const std::vector<unsigned char>& b,bool broadcast=false){CCliMessageHandler::GetInstance().DoWsAppearance(viewer,UINT16(opcode),reinterpret_cast<const char*>(b.data()),unsigned(b.size()),broadcast?TRUE:FALSE);}
std::vector<unsigned char> FashionBroadcast(CRole* r){std::vector<unsigned char>b(18,0);Put(b,0,420,2);Put(b,2,r->GetObjID(),4);const unsigned now=CGameWorld::GetInstance().GetGameTime();for(int slot=0;slot<3;++slot){const int id=Selected(r,slot);if(Visible(r,slot)&&Owned(r,id,now))Put(b,6+slot*4,id,4);}return b;}
void SendFashion(CRole* r){
    const unsigned now=CGameWorld::GetInstance().GetGameTime();unsigned count=0;for(const auto& c:data::Coutures)if(Owned(r,c.id,now))++count;
    std::vector<unsigned char>b(436,0);Put(b,0,419,2);Put(b,2,b.size(),2);Put(b,4,count,4);unsigned at=8;
    for(const auto& c:data::Coutures)if(Owned(r,c.id,now)){Put(b,at,c.id,4);at+=4;}
    for(int slot=0;slot<3;++slot){const int id=Selected(r,slot);if(Owned(r,id,now))Put(b,408+slot*4,id,4);Put(b,420+slot*4,Visible(r,slot)?1:0,4);}
    Send(r,419,b);
}
void Broadcast(CRole* r){auto b=FashionBroadcast(r);Send(r,420,b,true);std::vector<unsigned char>w(8,0);Put(w,0,r->GetObjID(),4);Put(w,4,(Packed(r)&WingHidden)||!CurrentWing(r->GetCurrentWingID())?0:r->GetCurrentWingID(),4);Send(r,393,w,true);}
}
void SyncWing(CRole* r){if(!r)return;std::vector<unsigned char>b(28,0);Put(b,0,WingsEnabled?1:0,4);Put(b,4,CurrentWing(r->GetCurrentWingID())?r->GetCurrentWingID():0,4);Put(b,8,unsigned((std::max)(0,r->GetWingLevel())),4);for(int slot=0;slot<3;++slot){const int id=r->GetVariable(FirstWingSlot+slot);Put(b,12+slot*4,SlotReady(r,slot)&&CurrentWing(id)&&r->HasWing(id)?id:0xffffffffu,4);}unsigned count=0;for(int bit=0;bit<26;++bit)if(r->GetWingMask()&(1u<<bit)){b.resize(b.size()+4);Put(b,28+count*4,39501+bit,4);++count;}Put(b,24,count,4);Send(r,392,b);}
void SyncTo(CRole* r,CRole* viewer){if(!r||!viewer)return;auto f=FashionBroadcast(r);Send(viewer,420,f);std::vector<unsigned char>w(8,0);Put(w,0,r->GetObjID(),4);Put(w,4,(Packed(r)&WingHidden)||!CurrentWing(r->GetCurrentWingID())?0:r->GetCurrentWingID(),4);Send(viewer,393,w);}
void BroadcastToScene(CRole* r){if(r)Broadcast(r);}
void Sync(CRole* r){if(!r)return;Refresh(r);SyncWing(r);SendFashion(r);SyncTo(r,r);}
void Forget(CRole* r){if(r)applied.erase(r->GetObjID());}
int Power(CRole* r){if(!r)return 0;auto it=applied.find(r->GetObjID());return it!=applied.end()&&it->second.owner==r?it->second.power:0;}
int HolyMaximum(CRole* r){if(!r)return 0;auto it=applied.find(r->GetObjID());return it!=applied.end()&&it->second.owner==r?it->second.holy:0;}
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
    const int holy=g_Random(s->holyMin,(std::max)(s->holyMin,s->holy)+1);int resistance=0;if(auto* other=State(target))resistance=g_Random(other->holyResistMin,(std::max)(other->holyResistMin,other->holyResistMax)+1);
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
void AppliedDamage(CBullet* b,int actual){
    if(!b||actual<=0||b->GetBulletType()!=betDamage)return;auto* source=CGameWorld::GetInstance().FindValidCharacter(b->GetCasterID());auto* target=b->GetTarget();auto* s=State(source);if(!s||!target||target->IsDead())return;
    // Reference MapObject damage status rolls: strength/(strength+cap).
    // Only an actual successful damaging hit may trigger these statuses.
    auto append=[&](int id,int strength,int resist,int cap){strength=(std::max)(0,strength-resist);if(!strength||g_Random(strength+cap)>=strength)return;auto* info=CSpellConfig::GetInstance().FindAuraTemplate(id);if(info)target->AppendAura(info,source,source->GetObjID(),nullptr,0,1,0,0);};
    append(2576,s->slow,0,3000);append(2577,s->bind,0,4000);
    const int attack=b->GetSpellAttr(satAttackType);const bool physical=attack==spatPhy||attack==spatStab||attack==spatArchery;
    append(physical?2578:2579,s->burn,physical?StatusBonus(target,1):target->GetAttr(catBurnResist),2000);
}
void AuraTimeup(CAuraInstance* aura,CCharacter* owner){
    if(!aura||!owner||owner->IsDead())return;const int id=aura->GetID();if(id!=27135&&id!=2578&&id!=2579)return;auto* caster=CGameWorld::GetInstance().FindValidCharacter(aura->GetCasterID());if(!caster||caster->GetScene()!=owner->GetScene())return;int damage=id==27135?(std::max)(0,aura->GetExtraParam()->m_nX[0]):(std::min)(30,(std::max)(0,owner->GetHp()-1));damage=AbsorbDamage(owner,damage);if(damage){owner->SetLastCasterID(caster->GetObjID());owner->DirectlyHpChange(-damage);}
}
void Refresh(CRole* r){
    if(!r)return;const unsigned now=CGameWorld::GetInstance().GetGameTime();auto& cache=applied[r->GetObjID()];if(cache.owner!=r){cache=Applied{};cache.owner=r;}if(now<cache.next)return;cache.next=now+1;
    bool expired=false;for(unsigned i=0;i<std::size(data::Coutures);++i){const int expiry=r->GetVariable(FirstExpiry+i);if(expiry>0&&unsigned(expiry)<=now){r->SetVariable(FirstExpiry+i,0);expired=true;}}
    for(int slot=0;slot<3;++slot)if(Selected(r,slot)&&!Owned(r,Selected(r,slot),now)){Select(r,slot,0);expired=true;}
    std::array<int,catTotal> attributes{},rates{};std::vector<int> auras;int power=0,holy=0;
    cache.holyMin=cache.holyResistMin=cache.holyResistMax=cache.heal=cache.burn=cache.bleedResist=cache.magHit=cache.bind=cache.slow=0;
    // The retained server applies the worn wing's B bonus. Convert that into
    // the current/reference collection bonus without applying it twice.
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
    // Native speed attributes store step duration. 1/1.16 rounded to RATE_MAX
    // is 8620, so -1380 duration units gives the described +16% movement.
    if(r->GetFirstAura(27140)&&WingSkill(r,39523)){rates[catWalkSpeed]-=1380;rates[catRunSpeed]-=1380;attributes[catMaxPhyDef]+=10;attributes[catMaxMagDef]+=10;if(main)attributes[main+1]+=5;
        for(int type=0;type<auetTotal;++type){auto* a=r->GetAuraList().BeginAura(type);while((a=r->GetAuraList().NextAura(type,a))!=nullptr)if(a->GetID()==2576||(a->GetAttr(aatType)==auetType16&&a->GetAttr(aatCategory)==acNegative))r->RemoveAura(a,FALSE);}}
    if(!r->IsLoading())for(const auto& active:std::array<std::array<int,2>,3>{{{{39516,27128}},{{39521,27133}},{{39523,27136}}}}){bool available=WingSkill(r,active[0]);auto* learned=r->GetSpellBook().GetSpellSet(active[1]);if(available&&!learned&&CSpellConfig::GetInstance().FindSpellTemplate(active[1],0,0))r->LearnSpell(active[1],0,FALSE,TRUE);if(!available&&learned)r->RemoveSpell(active[1]);}
    for(const auto& set:data::Sets){if(set.cls!=r->GetClass())continue;int count=0;for(const auto& c:data::Coutures)if(c.set==set.id&&Owned(r,c.id,now))++count;if(count<set.count)continue;
        // All current CoutureSet attributes are audited cmi_A scalar rows.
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
        if(!cache.healAt)cache.healAt=now+30;
        if(now>=cache.healAt){if(cache.heal>0)r->DirectlyHpChange(cache.heal);cache.healAt=now+30;}
        if(WingSkill(r,39507)){if(!cache.flowAt)cache.flowAt=now+10;if(now>=cache.flowAt){r->DirectlyHpChange(15);cache.flowAt=now+10;}}
        else cache.flowAt=0;
    }
    if(expired&&!r->IsLoading()){SendFashion(r);Broadcast(r);CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);}
}
bool ActivateItem(CRole* r,int item,int& result){
    if(CurrentWing(item)){
        result=errItemCannotUse;if(!r)return true;if(r->HasWing(item)){Say(r,reinterpret_cast<const char*>(u8"该幻翼已激活，无需重复使用。"));return true;}
        if(!r->GrantWing(item))return true;result=r->EquipWing(item);applied[r->GetObjID()].next=0;Sync(r);Broadcast(r);CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);return true;
    }
    const data::Activation* a=nullptr;for(const auto& entry:data::Activations)if(entry.item==item){a=&entry;break;}if(!a)return false;
    result=errItemCannotUse;if(!r)return true;const int index=Index(a->couture);if(index<0)return true;
    const unsigned now=CGameWorld::GetInstance().GetGameTime();const int old=r->GetVariable(FirstExpiry+index);if(old==-1){Say(r,reinterpret_cast<const char*>(u8"该时装已永久激活，无需重复使用。"));return true;}
    unsigned long long expiry=0;if(a->seconds){expiry=static_cast<unsigned long long>((std::max)(now,old>0?unsigned(old):0u))+unsigned(a->seconds);if(expiry>INT_MAX)return true;}
    r->SetVariable(FirstExpiry+index,a->seconds?int(expiry):-1);auto* c=Find(a->couture);Select(r,c->slot,c->id);
    auto& cache=applied[r->GetObjID()];cache.next=0;Refresh(r);Sync(r);Broadcast(r);CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);result=errSuccess;return true;
}
int Handle(CRole* r,const unsigned char* p,unsigned n){
    if(!r||!p||n<2)return errItemCannotUse;const unsigned op=Read(p,2);int result=errSuccess;
    // Applying the wing snapshot can make the client re-submit its visibility
    // setting. A visibility acknowledgement must not send another full392
    // snapshot (or rebuild attributes), otherwise the UI feeds it back forever.
    // Repeated settings are a successful no-op, including after login/reentry.
    if(op==297&&n==6&&Read(p+2,4)<=1){
        const unsigned old=Packed(r),next=Read(p+2,4)?old&~WingHidden:old|WingHidden;
        if(old==next)return errSuccess;
        r->SetVariable(Selection,int(next));Broadcast(r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    if(op==524&&n==7&&Read(p+2,4)<3&&p[6]<=1){
        const unsigned bit=1u<<(15+Read(p+2,4)),old=Packed(r),next=p[6]?old&~bit:old|bit;
        if(old==next)return errSuccess;
        r->SetVariable(Selection,int(next));Broadcast(r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);
        return errSuccess;
    }
    if(op==296&&n==2){Sync(r);return errSuccess;}
    if(op==293&&n==2){result=Upgrade(r);applied[r->GetObjID()].next=0;Sync(r);if(result==errSuccess){CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);}return result;}
    if(op==295&&n==6){const unsigned wing=Read(p+2,4);if(!CurrentWing(wing)||!r->HasWing(wing))return errItemCannotUse;result=r->EquipWing(wing);}
    else if(op==523&&n==6){const unsigned id=Read(p+2,4);auto* c=Find(id);if(!c||!Owned(r,id,CGameWorld::GetInstance().GetGameTime()))return errItemCannotUse;Select(r,c->slot,Selected(r,c->slot)==int(id)?0:id);}
    else if(op==294&&n==10){
        const int id=int(Read(p+2,4)),slot=int(Read(p+6,4));
        if(!CurrentWing(id)||!r->HasWing(id))return errItemCannotUse;
        if(slot==-1){bool removed=false;for(int i=0;i<3;++i)if(r->GetVariable(FirstWingSlot+i)==id){r->SetVariable(FirstWingSlot+i,0);removed=true;}if(!removed)return errItemCannotUse;}
        else {if(!SlotReady(r,slot)){Say(r,reinterpret_cast<const char*>(u8"幻翼等级或化形之力不足，尚未解锁该技能槽。"));return errItemCannotUse;}for(int i=0;i<3;++i)if(i!=slot&&r->GetVariable(FirstWingSlot+i)==id){Say(r,reinterpret_cast<const char*>(u8"同一幻翼不能同时放入多个技能槽。"));return errItemCannotUse;}r->SetVariable(FirstWingSlot+slot,id);}
        applied[r->GetObjID()].next=0;
    }
    else return errItemCannotUse;
    if(result==errSuccess){applied[r->GetObjID()].next=0;Sync(r);Broadcast(r);CCliMessageHandler::GetInstance().DoSyncRolePow(r,r);CCliMessageHandler::GetInstance().DoSaveRole(r,FALSE);}return result;
}
}
