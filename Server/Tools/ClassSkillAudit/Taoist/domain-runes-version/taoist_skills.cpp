#include "stdafx.h"
#include "taoist_skills.h"
#include "message_handler.h"
#include "role.h"
#include "npc.h"
#include "scene.h"
#include "spell_instance.h"
#include "pet_data.h"
#include "spell_bullet.h"
#include "spell_config.h"
#include "game_world.h"
#include "npc_data.h"
#include "ai_processor.h"
#include "spell_set.h"
#include "tabfile.h"
#include "class_skill_extra.h"
#include "class_skill_monsters.h"
#include <vector>
#include <map>
#include <algorithm>
#include <cstring>

namespace cqyh { namespace taoist {
namespace {
CSpell* Learned(CCharacter* owner,int id)
{
    if(!owner || owner->GetObjType()!=otRole || static_cast<CRole*>(owner)->GetClass()!=clsTaoist)return nullptr;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(id);
    return set && set->GetLevel()>=0?set->GetSpell():nullptr;
}
struct PoisonHit { UINT32 caster,target; };
std::map<CBullet*,PoisonHit>& PoisonHits(){static auto* hits=new std::map<CBullet*,PoisonHit>();return *hits;}
CAuraInstance* Owned(CCharacter* target,int id,UINT32 owner)
{
    for(int type=auetNone;type<auetTotal;++type)
    {
        CAuraInstance* aura=target->GetAuraList().BeginAura(type);
        while((aura=target->GetAuraList().NextAura(type,aura))!=nullptr)
            if(!aura->NeedRemove() && aura->GetID()==id && aura->GetCasterID()==owner)return aura;
    }
    return nullptr;
}
struct MoonAttr { int rune,level,attr,base,source,rate; };
struct DomainBonus { int attack,hp; };
int CoreFamily(CNpc* pet)
{
    if(!pet)return 0;
    switch(pet->GetPetType())
    {
    case 2:case 4:case 7:case 8:return 1;
    case 1:case 5:case 6:case 9:return 2;
    default:return 0;
    }
}
const std::vector<DomainBonus>& DomainBonuses()
{
    static auto* rows=new std::vector<DomainBonus>();static bool loaded=false;
    if(loaded)return *rows;
    loaded=true;CTabFile table;if(!table.Init("commonconfig/setting/taoist_domain.txt",0))return *rows;
    std::vector<DomainBonus> candidate(4);bool seen[4]={};
    for(int i=0;i<table.GetRowCount();++i)
    {
        int rank=0;DomainBonus value={};
        if(!table.ReadData("Rank",i,rank) || !table.ReadData("MaxPhyAttack",i,value.attack) || !table.ReadData("MaxHp",i,value.hp) || rank<0 || rank>3 || seen[rank] || value.attack<=0 || value.attack>1000 || value.hp<=0 || value.hp>1000000)return *rows;
        seen[rank]=true;candidate[rank]=value;
    }
    for(bool present:seen)if(!present)return *rows;
    rows->swap(candidate);return *rows;
}
const std::vector<MoonAttr>& MoonAttrs()
{
    static std::vector<MoonAttr>* rows=new std::vector<MoonAttr>();
    static bool loaded=false;
    if(loaded)return *rows;
    loaded=true;CTabFile table;
    if(!table.Init("commonconfig/setting/taoist_moon.txt",0))return *rows;
    std::vector<MoonAttr> candidate;
    for(int i=0;i<table.GetRowCount();++i)
    {
        MoonAttr r={};
        if(!table.ReadData("Rune",i,r.rune) || !table.ReadData("Level",i,r.level) || !table.ReadData("Attr",i,r.attr) || !table.ReadData("Base",i,r.base) || !table.ReadData("Source",i,r.source) || !table.ReadData("Rate",i,r.rate))return *rows;
        // Numeric2..52 contracts were verified against both attribute enums;
        // foreign112 monster bonus is intentionally not imported into ourABI.
        if(r.rune<0 || r.rune>3 || r.level<0 || r.level>7 || r.attr<2 || r.attr>=catEndExAttr || r.attr==catWalkSpeed || r.attr==catAtkSpeed || r.source<0 || r.source>=catEndExAttr || r.rate<0 || r.rate>RATE_MAX)return *rows;
        candidate.push_back(r);
    }
    if(candidate.size()<32)return *rows;
    rows->swap(candidate);return *rows;
}
bool IsMoon(CNpc* npc)
{
    return npc && npc->GetPetType()>=10 && npc->GetPetType()<=13 && npc->GetNpcData() && npc->GetNpcData()->nTemplateID==2481+npc->GetPetType()-10;
}
void MoonAttributes(CNpc* npc,CRole* owner)
{
    const int rune=npc->GetPetType()-10,level=g_Max(0,g_Min(7,npc->GetPetLevel()));
    for(const auto& r:MoonAttrs())
        if(r.rune==rune && r.level==level)
        {
            INT64 value=r.base+(r.source?static_cast<INT64>(owner->GetAttr(r.source))*r.rate/RATE_MAX:0);
            if(rune==3 && r.attr==catMaxHp)value*=2; // Explicit WS extra-HP reconstruction.
            npc->GetAttrList().SetAttrBase(npc,r.attr,value);
        }
    // Locomotion is the proven owner-speed contract; foreign speed8 is not
    // an engine millisecond value. Retain native buffs on top of base stats.
    npc->GetAttrList().SetAttrBase(npc,catWalkSpeed,owner->GetAttr(catWalkSpeed));
    npc->GetAttrList().SetAttrBase(npc,catRunSpeed,owner->GetAttr(catRunSpeed));
    npc->GetAttrList().SetAttrBase(npc,catLeech,2000);
    npc->SetHighestSpellLevel(g_Max(0,g_Min(3,npc->GetPetInitLevel())));
    if(npc->GetHp()>npc->GetAttr(catMaxHp))npc->SetHp(npc->GetAttr(catMaxHp));
}
int MoonCast(CRole* owner,CSpellInstance* spell)
{
    const int rune=spell->GetRuneSlot(),rank=spell->GetLevel();
    if(rune<0 || rune>3 || rank<0 || rank>3 || MoonAttrs().empty() || !GetPetData(10+rune,rank))return mrcFalse;
    if(owner->GetPetCount()>=owner->GetMaxPetCount())return mrcFalse;
    for(int i=0;i<owner->GetPetCount();++i)
        if(IsMoon(CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i))))return mrcFalse;
    CScene* scene=owner->GetScene();CNpc* pet=nullptr;
    for(int offset=0;offset<8 && !pet;++offset)
    {
        const int direction=(owner->GetFaceDirection()*8/MAX_DIRECTION_COUNT+offset)%8;
        const INT64 x=owner->GetX()+g_nAdjacentX[direction]*GRID_WIDTH,y=owner->GetY()+g_nAdjacentY[direction]*GRID_WIDTH;
        const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;
        if(!scene->GetLowerGrid(x,y,owner->GetZ()+GRID_WIDTH,zone,grid) || !grid || grid->bBlockMove || grid->bOutOfPoly)continue;
        pet=scene->SpawnNpc(2481+rune,x,y,grid->uHighLayer*GRID_LAYER_HEIGHT,owner->GetFaceDirection(),owner->GetObjID(),nullptr);
    }
    if(!pet)return mrcFalse;
    // Explicit finite-lifetime reconstruction:30seconds plus one second per
    // maximumTao, capped180seconds. Reference summon uses infinite lifetime,
    // which conflicts with the actualWS description; do not claim official.
    const int lifetime=1000*g_Max(30,g_Min(180,30+owner->GetAttr(catMaxTaoAtk)));
    if(!pet->TransformToPet(10+rune,rank,rank,2*rank+1,CONVERT_TIME(lifetime),0) || !owner->AddPet(pet->GetObjID(),10+rune))
    {pet->DeleteSelf();return mrcFalse;}
    pet->SetIsSummoned(TRUE);pet->SetGenerateDrop(FALSE);pet->SetHighestSpellLevel(rank);pet->SetAlwaysRun(TRUE);
    MoonAttributes(pet,owner);pet->SetHp(pet->GetAttr(catMaxHp));
    if(pet->GetAIProcessor())pet->GetAIProcessor()->SetFollowParam(owner->GetObjID(),0,-GRID_WIDTH,TRUE);
    return mrcTrue;
}
CAuraInstance* Shield(CCharacter* owner)
{
    if(!owner)return nullptr;
    for(int rune=0;rune<4;++rune)
        if(CAuraInstance* aura=owner->GetFirstAura(30250+2*rune))return aura;
    return nullptr;
}
int ShieldCast(CRole* owner,CSpellInstance* spell)
{
    const int rune=spell->GetRuneSlot();
    if(rune<0 || rune>3 || spell->GetLevel()<0 || spell->GetLevel()>3)return mrcFalse;
    if(Shield(owner))return mrcTrue; // ReferenceB00 does not allow removal.
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(30250+2*rune);
    if(!data)return mrcFalse;
    ExtraParam params=*spell->GetExParam();
    const int ms=params.m_nX[1]*10;
    if(params.m_nX[0]<=0 || ms<=0 || ms>120000)return mrcFalse;
    CAuraInstance* aura=owner->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(ms),1,3025,spell->GetLevel());
    if(!aura)return mrcFalse;
    // A private remaining pool cannot erase or refill another native shield.
    // SaveToDB=0; death, expiry and dispel clear this value with the aura.
    aura->SetEffectValue(params.m_nX[0]);
    return mrcTrue;
}
int LesserBeast(CRole* owner, CSpellInstance* spell)
{
    // The shipped basic skill expressly excludes the advanced skill's runes.
    // Reuse the native saved pet (type1/template9291), not an ephemeral NPC.
    const int rank=spell->GetLevel();
    if(spell->GetRuneSlot()!=0 || rank<0 || rank>1 || !GetPetData(1,rank))return mrcFalse;
    if(CorePetCount(owner)>=2 || owner->GetPetCount()>=owner->GetMaxPetCount())return mrcFalse;
    CScene* scene=owner->GetScene();
    CNpc* pet=nullptr;
    for(int offset=0;offset<8 && !pet;++offset)
    {
        const int direction=(owner->GetFaceDirection()*8/MAX_DIRECTION_COUNT+offset)%8;
        const INT64 x=owner->GetX()+g_nAdjacentX[direction]*GRID_WIDTH;
        const INT64 y=owner->GetY()+g_nAdjacentY[direction]*GRID_WIDTH;
        const ZONE_DATA* zone=nullptr;const GRID_DATA* grid=nullptr;
        if(!scene->GetLowerGrid(x,y,owner->GetZ()+GRID_WIDTH,zone,grid) || !grid || grid->bBlockMove || grid->bOutOfPoly)continue;
        pet=scene->SpawnNpc(9291,x,y,grid->uHighLayer*GRID_LAYER_HEIGHT,owner->GetFaceDirection(),owner->GetObjID(),nullptr);
    }
    if(!pet)return mrcFalse;
    // Match the existing3008 native contract, including its ten-day upper
    // lifetime. TransformToPet owns AI, level stats, timeout, drops and save.
    if(!pet->TransformToPet(1,rank,rank,2*rank+1,CONVERT_TIME(864000000LL),0))
    {pet->DeleteSelf();return mrcFalse;}
    if(!owner->AddPet(pet->GetObjID(),1))
    {pet->DeleteSelf();return mrcFalse;}
    EnhanceCorePet(owner,pet);
    pet->SetHp(pet->GetAttr(catMaxHp));
    return mrcTrue;
}
struct FourRestore
{
    CSpellInstance* spell;int type,relation;ExtraParam params;
    explicit FourRestore(CSpellInstance* s):spell(s),type(s->GetAttr(satTargetObjType)),relation(s->GetAttr(satTargetRelationship)),params(*s->GetExParam()){}
    ~FourRestore(){spell->SetAttr(satTargetObjType,type);spell->SetAttr(satTargetRelationship,relation);*spell->GetExParam()=params;}
};
bool FourScan(CTargetScanner& scan,CRole* owner,CSpellInstance* spell)
{
    CTargetScanner& authored=spell->GetScanner();
    if(!scan.Init(owner,spell,authored.GetDirection()))return false;
    scan.SetCenterPt(authored.GetCenterX(),authored.GetCenterY(),authored.GetCenterZ());
    scan.SetTargetPt(authored.GetTargetX(),authored.GetTargetY(),authored.GetTargetZ());
    return scan.Scan(owner->GetRegion(),owner)!=FALSE;
}
void FourAppend(CCharacter* target,CRole* owner,int id,int capacity,int duration,int rank)
{
    if(!target || target->IsDead() || capacity<=0)return;
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(id))
        if(CAuraInstance* shield=target->AppendAura(aura,owner,owner->GetObjID(),nullptr,CONVERT_TIME(duration),1,3027,rank))
            shield->SetEffectValue(capacity);
}
int FourSymbols(CRole* owner,CSpellInstance* spell)
{
    const int rune=spell->GetRuneSlot(),rank=spell->GetLevel();
    if(rune<0 || rune>3 || rank<0 || rank>3)return mrcFalse;
    const ExtraParam root=*spell->GetExParam();
    // Two native scans share the authored range/point. Only this instance is
    // overridden, and every queued bullet copies its enemy limits/parameters.
    {
        FourRestore restore(spell);spell->SetAttr(satTargetObjType,3);spell->SetAttr(satTargetRelationship,4);
        spell->SetX(0,root.m_nX[1]);
        spell->SetX(1,cqyh::class_skill::Extra(3027,rank,rune,5)*100);
        CTargetScanner scan;
        if(FourScan(scan,owner,spell))scan.DoBullet(spell,owner,betDamage);
    }
    std::vector<CCharacter*> friends;
    {
        FourRestore restore(spell);spell->SetAttr(satTargetObjType,3);spell->SetAttr(satTargetRelationship,3);
        CTargetScanner scan;
        if(FourScan(scan,owner,spell))
        {
            scan.BeginTarget();
            while(TARGET_NODE* node=scan.NextTarget())
                if(CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(node->dwTargetID))
                    if(target->GetObjType()==otRole || (target->GetObjType()==otNpc && target->GetHostID()))friends.push_back(target);
        }
    }
    std::stable_sort(friends.begin(),friends.end(),[](CCharacter* a,CCharacter* b){return a->GetObjType()==otRole && b->GetObjType()!=otRole;});
    const int duration=3100+1000*rank;
    const int limit=g_Max(0,spell->GetAttr(satMaxTargetCount));int count=0;
    for(CCharacter* target:friends)
    {
        if(count++>=limit)break;
        if(!(rune==1 && target==owner))FourAppend(target,owner,30270,root.m_nX[0],duration,rank);
        if(rune==2 && target->GetObjType()==otNpc && target->GetHostID()==owner->GetObjID())
            if(CAura* boost=CSpellConfig::GetInstance().FindAuraTemplate(30273))
            {
                ExtraParam p={};p.m_nX[0]=static_cast<int>(g_Max<INT64>(0,root.m_nX[2]-RATE_MAX));p.m_nX[1]=static_cast<int>(g_Max<INT64>(0,root.m_nX[3]-RATE_MAX));
                target->AppendAura(boost,owner,owner->GetObjID(),&p,CONVERT_TIME(20000),1,3027,rank);
            }
    }
    // Actual WS descriptions: rune1 self protection even outside the area;
    // rune3 Holy damage. Native X6 remains a sidecar, never a fifth ABI slot.
    if(rune==1)FourAppend(owner,owner,30276,cqyh::class_skill::Extra(3027,rank,rune,6),5100+800*rank,rank);
    if(rune==3)
        if(CAura* holy=CSpellConfig::GetInstance().FindAuraTemplate(30274))
        {
            ExtraParam p={};p.m_nX[0]=cqyh::class_skill::Extra(3027,rank,rune,6);
            owner->AppendAura(holy,owner,owner->GetObjID(),&p,CONVERT_TIME(10100),1,3027,rank);
        }
    return mrcTrue;
}
}
int OnCast(CCharacter* caster,int family,int phase)
{
    if(!caster || caster->GetObjType()!=otRole || caster->IsDead())return mrcFalse;
    CRole* owner=static_cast<CRole*>(caster);
    if(owner->GetClass()!=clsTaoist || owner->IsLoading() || !owner->GetScene())return mrcFalse;
    if(family==3024 && phase==1)
    {
        for(int i=0;i<owner->GetPetCount();)
        {
            CNpc* npc=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
            if(!IsMoon(npc)){++i;continue;}
            owner->DelPet(npc->GetObjID());npc->DeleteSelf();
        }
        return mrcTrue;
    }
    CSpellInstance* spell=owner->GetPendingSpell();
    if(!spell || spell->GetID()!=family)return mrcFalse;
    if(family==3019 && phase==2)
        return CorePetCount(owner)<2 && owner->GetPetCount()<owner->GetMaxPetCount()?mrcTrue:mrcFalse;
    if(family==3024 && phase==2)
    {
        if(owner->GetPetCount()>=owner->GetMaxPetCount())return mrcFalse;
        for(int i=0;i<owner->GetPetCount();++i)
            if(IsMoon(CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i))))return mrcFalse;
        return mrcTrue;
    }
    if(phase!=0)return mrcFalse;
    if(family==3019)return LesserBeast(owner,spell);
    if(family==3025)return ShieldCast(owner,spell);
    if(family==3024)return MoonCast(owner,spell);
    if(family==3027)return FourSymbols(owner,spell);
    return mrcFalse;
}
bool TickMoon(CNpc* npc)
{
    if(CoreFamily(npc))EnhanceCorePet(CGameWorld::GetInstance().FindRole(npc->GetHostID()),npc);
    if(!IsMoon(npc))return true;
    npc->SetIsSummoned(TRUE);npc->SetGenerateDrop(FALSE);npc->SetAlwaysRun(TRUE);
    CRole* owner=CGameWorld::GetInstance().FindRole(npc->GetHostID());
    // Native PackUpPet/RecoverPet owns logout. While online, follow the
    // actual host through native scene transfer rather than stranding the
    // Moon in a region which may otherwise become inactive after departure.
    if(!owner || !owner->IsMyPet(npc->GetObjID()))return true;
    if(owner->IsDead() || npc->IsDead() || !npc->GetPetAliveFrm())
    {owner->DelPet(npc->GetObjID());npc->DeleteSelf();return false;}
    if(owner->IsLoading() || !owner->GetScene())return true;
    if(owner->GetScene()!=npc->GetScene())
    {
        if(npc->GetAIProcessor())
        {
            npc->GetAIProcessor()->SetFollowParam(owner->GetObjID(),0,-GRID_WIDTH,TRUE);
            npc->GetAIProcessor()->JumpToHost();
        }
        return true;
    }
    const int now=CGameWorld::GetInstance().GetGameFrame();
    if(now%GAME_FPS==npc->GetObjID()%GAME_FPS)MoonAttributes(npc,owner);
    if(now%CONVERT_TIME(1500)!=npc->GetObjID()%CONVERT_TIME(1500))return true;
    const int attacks[]={6068,6068,6069,6070};
    CSpell* attack=npc->GetSpellBook().GetMainSpell(attacks[npc->GetPetType()-10]);
    CCharacter* target=nullptr;
    if(owner->GetLastTargetTimer()+TARGET_WASHOUT_TIME>=CGameWorld::GetInstance().GetGameTime())
        target=CGameWorld::GetInstance().FindValidCharacter(owner->GetLastTargetID());
    if(target && (target->IsDead() || target->GetScene()!=owner->GetScene() || !owner->CanAttack(target) || g_Abs(target->GetX()-owner->GetX())>20*GRID_WIDTH || g_Abs(target->GetY()-owner->GetY())>20*GRID_WIDTH))target=nullptr;
    if(attack && target)
    {
        const int result=npc->CastSpell(attack,target,target->GetX(),target->GetY(),target->GetZ());
        if(result==errSpellOutOfRange)npc->MoveTo(target->GetX(),target->GetY());
    }
    else if(g_Abs(npc->GetX()-owner->GetX())>2*GRID_WIDTH || g_Abs(npc->GetY()-owner->GetY())>2*GRID_WIDTH)
    {
        if(g_Abs(npc->GetX()-owner->GetX())>20*GRID_WIDTH || g_Abs(npc->GetY()-owner->GetY())>20*GRID_WIDTH)
        {if(npc->GetAIProcessor())npc->GetAIProcessor()->JumpToHost();}
        else npc->MoveTo(owner->GetX(),owner->GetY());
    }
    return true;
}
int CorePetCount(CRole* owner)
{
    if(!owner)return 0;
    int count=owner->GetPetCount();
    for(int i=0;i<owner->GetPetCount();++i)
        if(IsMoon(CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i))))--count;
    return count;
}
bool CanSummonCore(CRole* owner,int spellId,int baseLimit)
{
    if(!owner || owner->GetClass()!=clsTaoist || baseLimit<=0 || owner->GetPetCount()>=owner->GetMaxPetCount())return false;
    const int core=CorePetCount(owner);
    if(core<baseLimit)return true;
    CSpell* domain=Learned(owner,3022);
    if(!domain || domain->GetRuneSlot()<0 || domain->GetRuneSlot()>2 || domain->GetExParam()->m_nX[1]<=0 || core!=baseLimit)return false;
    const int family=spellId==3003?1:spellId==3008?2:0;if(!family)return false;
    int same=0,other=0;
    for(int i=0;i<owner->GetPetCount();++i)
    {
        const int current=CoreFamily(CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i)));
        if(current==family)++same;else if(current)++other;
    }
    // Reference3022 child excludes the other family and permits one of its
    // own family; it does not grant an unrestricted third identical summon.
    return same==0 && other==baseLimit;
}
void EnhanceCorePet(CRole* owner,CNpc* pet,bool newborn)
{
    if(!owner || !pet || !CoreFamily(pet) || owner->GetClass()!=clsTaoist || pet->GetHostID()!=owner->GetObjID() || owner->IsLoading() || pet->IsDead())return;
    CAuraInstance* current=Owned(pet,30236,owner->GetObjID());CSpell* domain=Learned(owner,3022);
    if(newborn && domain && CorePetCount(owner)>2)
    {
        // Only the reference additional-family child advances3022 mastery.
        owner->AddSpellPts(3022,g_Random(0,3)+1); // Same expression as native modifier188.
        domain=Learned(owner,3022);
    }
    const int rank=domain?domain->GetLevel():-1;
    if(rank<0 || rank>3)
    {
        if(current)pet->RemoveAura(current,TRUE);
    }
    else
    {
        const auto& bonuses=DomainBonuses();if(bonuses.size()!=4)return;
        if(current && current->GetSpellLevel()==rank)return;
        CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(30236);if(!data)return;
        if(current)pet->RemoveAura(current,TRUE);
        ExtraParam params={};params.m_nX[0]=bonuses[rank].attack;params.m_nX[1]=bonuses[rank].hp;
        pet->AppendAura(data,owner,owner->GetObjID(),&params,0,1,3022,rank);
    }
    if(pet->GetHp()>pet->GetAttr(catMaxHp))pet->SetHp(pet->GetAttr(catMaxHp));
}
void AfterCast(CCharacter* caster,CSpellInstance* spell)
{
    CSpell* skill=Learned(caster,3101);
    if(!skill || !spell || caster->IsDead() || spell->GetCastSerial()!=1)return;
    switch(spell->GetID())
    {
    case 3002:case 3003:case 3004:case 3005:case 3006:case 3007:case 3008:case 3009:case 3010:case 3011:case 3012:case 3014:case 3015:case 3018:case 3019:case 3020:case 3021:case 3024:case 3025:case 3027:case 3028:break;
    default:return; // no slash3000, child, item or GM internal cast.
    }
    const UINT32 cooldown=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,3101);
    if(!caster->GetCoolDown().CheckReady(cooldown) || g_Random(RATE_MAX)>=skill->GetExParam()->m_nX[0])return;
    CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(31010);
    if(!aura)return;
    ExtraParam self={};self.m_nX[0]=skill->GetExParam()->m_nX[1];self.m_nX[1]=skill->GetExParam()->m_nX[2];
    if(!caster->AppendAura(aura,caster,caster->GetObjID(),&self,CONVERT_TIME(20000),1,3101,skill->GetLevel()))return;
    CRole* owner=static_cast<CRole*>(caster);
    ExtraParam pet={};pet.m_nX[2]=skill->GetExParam()->m_nX[3];pet.m_nX[3]=cqyh::class_skill::Extra(3101,skill->GetLevel(),skill->GetRuneSlot(),5);
    for(int i=0;i<owner->GetPetCount();++i)
        if(CNpc* npc=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i)))
            if(!npc->IsDead() && npc->GetScene()==owner->GetScene())npc->AppendAura(aura,owner,owner->GetObjID(),&pet,CONVERT_TIME(20000),1,3101,skill->GetLevel());
    INT32 duration=CONVERT_TIME(60000);owner->AddCooldown(cooldown,duration);
    if(CAura* cd=CSpellConfig::GetInstance().FindAuraTemplate(31011))owner->AppendAura(cd,owner,owner->GetObjID(),nullptr,duration,1,3101,skill->GetLevel());
}
namespace domain_policy {
inline bool Primary(int id)
{
    switch(id){case 6045:case 6048:case 6049:case 6050:case 6053:case 6055:case 6056:case 6058:return true;default:return false;}
}
inline int StrengthenFlat(bool learnedParent,bool learnedStrength,int family,int id,int configured)
{
    if(!learnedParent || !learnedStrength || family!=2 || (id!=6048 && id!=6049 && id!=6055 && id!=6056))return 0;
    return configured<0?0:configured>4?4:configured;
}
inline bool Tongtian(int rune,int id,bool bothFamilies)
{
    return rune==2 && (id==30052 || id==3010) && bothFamilies;
}
inline int AreaChance(int perLevel,int level)
{
    if(perLevel<=0 || level<=0)return 0;
    if(perLevel>10000)perLevel=10000;if(level>7)level=7;
    const int chance=perLevel*level;return chance>10000?10000:chance;
}
}

// Included in the isolated next-version Taoist TU, never the frozen live TU.
namespace {
constexpr int DomainAreaMarker=-30221;
struct DomainRuneRow {int flat,rate,chance,areaFlat,areaRate,node;};
const std::vector<DomainRuneRow>& DomainRuneRows()
{
    static auto* rows=new std::vector<DomainRuneRow>();static bool loaded=false;
    if(loaded)return *rows;loaded=true;
    CTabFile tab;if(!tab.Init("commonconfig/setting/taoist_domain_runes.txt",0))return *rows;
    std::vector<DomainRuneRow> candidate(4);bool seen[4]={};
    for(int i=0;i<tab.GetRowCount();++i)
    {
        int rank=-1;DomainRuneRow r={};
        if(!tab.ReadData("Rank",i,rank) || rank<0 || rank>3 || seen[rank]
           || !tab.ReadData("PoisonFlat",i,r.flat) || !tab.ReadData("PoisonRate",i,r.rate)
           || !tab.ReadData("AreaChancePerPetLevel",i,r.chance)
           || !tab.ReadData("AreaFlat",i,r.areaFlat) || !tab.ReadData("AreaRate",i,r.areaRate)
           || !tab.ReadData("AreaBeforeEffect",i,r.node)
           || r.flat<0 || r.flat>1000 || r.rate<0 || r.rate>RATE_MAX
           || r.chance<0 || r.chance>RATE_MAX || r.areaFlat<0 || r.areaFlat>1000
           || r.areaRate<0 || r.areaRate>RATE_MAX || r.node<=0)return *rows;
        seen[rank]=true;candidate[rank]=r;
    }
    for(bool present:seen)if(!present)return *rows;
    rows->swap(candidate);return *rows;
}
bool RegisteredCore(CRole* owner,CNpc* pet)
{
    if(!owner || owner->IsDead() || owner->IsLoading() || !pet || !CoreFamily(pet)
       || !pet->IsPet() || pet->IsDead() || pet->GetHostID()!=owner->GetObjID()
       || pet->GetScene()!=owner->GetScene())return false;
    for(int i=0;i<owner->GetPetCount();++i)if(owner->GetPetNpcID(i)==pet->GetObjID())return true;
    return false;
}
bool BothCoreFamilies(CRole* owner)
{
    bool skeleton=false,beast=false;
    for(int i=0;i<owner->GetPetCount();++i)
    {
        CNpc* pet=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!RegisteredCore(owner,pet))continue;
        skeleton|=CoreFamily(pet)==1;beast|=CoreFamily(pet)==2;
    }
    return skeleton && beast;
}
bool PoisonedOrdinary(CCharacter* target,UINT32 owner)
{
    if(!target || target->IsDead() || !cqyh::class_skill::HasMonsterFamily(target,0,true)
       || cqyh::class_skill::NpcQuality(target)!=0)return false;
    for(int id:{30040,30041})if(CAuraInstance* aura=Owned(target,id,owner))
        if(aura->GetRemainFrm()>0)return true;
    return false;
}
bool CoreAttack(int id)
{
    return domain_policy::Primary(id);
}
void DomainTrace(CRole* owner,CBullet* bullet,const char* phase,INT64 before,INT64 after,int chance=-1,int roll=-1)
{
    static int budget=96;const char* user=owner?owner->GetUserName():nullptr;
    if(budget<=0 || !owner || owner->GetObjID()==192 || !user || std::strncmp(user,"wsflow_",7)!=0)return;
    --budget;INF("taoist_domain phase=%s owner=%u actor=%u target=%u spell=%d serial=%d cast=%d effect=%d before=%lld after=%lld chance=%d roll=%d",phase,owner->GetObjID(),bullet->GetCasterID(),bullet->GetTarget()?bullet->GetTarget()->GetObjID():0,bullet->GetSpellID(),bullet->GetSpellSerial(),bullet->GetCastSerial(),bullet->GetEffectSerial(),before,after,chance,roll);
}
std::map<CBullet*,UINT32>& DomainEligibleHits(){static auto* hits=new std::map<CBullet*,UINT32>();return *hits;}
void DomainRuneBeforeDamage(CBullet* bullet)
{
    if(!bullet)return;DomainEligibleHits().erase(bullet);
    if(bullet->GetBulletType()!=betDamage || bullet->GetTargetHpChangeValue()>=0
       || bullet->GetSpellExParam()->m_nX[3]==DomainAreaMarker || !CoreAttack(bullet->GetSpellID()))return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!actor || actor->GetObjType()!=otNpc)return;
    CNpc* pet=static_cast<CNpc*>(actor);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    if(!RegisteredCore(owner,pet) || !PoisonedOrdinary(bullet->GetTarget(),owner->GetObjID()))return;
    CSpell* domain=Learned(owner,3022);
    if(domain && domain->GetRuneSlot()==1)DomainEligibleHits()[bullet]=owner->GetObjID();
}
// Runs at the already integrated post-defense/pre-global Holy hook. Root/rune
// state is read for every hit; removing a rune or losing a pet takes effect now.
void DomainRuneDamage(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage || bullet->GetEffectValue()<=0)return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();if(!actor || !target)return;
    if(bullet->GetSpellExParam()->m_nX[3]==DomainAreaMarker)
    {
        // The dynamic copy is NPC-only; enforce ordinary/wild status here too.
        if(!cqyh::class_skill::HasMonsterFamily(target,0,true) || cqyh::class_skill::NpcQuality(target)!=0)bullet->SetEffectValue(0);
        return;
    }
    if(CSpell* domain=Learned(actor,3022))
        if(domain_policy::Tongtian(domain->GetRuneSlot(),bullet->GetSpellID(),BothCoreFamilies(static_cast<CRole*>(actor))))
        {
            const INT64 before=bullet->GetEffectValue();
            bullet->SetEffectValue(before+g_Max(0,domain->GetExParam()->m_nX[0]));
            DomainTrace(static_cast<CRole*>(actor),bullet,"tongtian",before,bullet->GetEffectValue());
        }
    if(actor->GetObjType()!=otNpc || !CoreAttack(bullet->GetSpellID()))return;
    CNpc* pet=static_cast<CNpc*>(actor);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    if(!RegisteredCore(owner,pet))return;
    // User-authorized minimal reconstruction: only a learned advanced summon
    // and a live registered Beast primary attack; never Skeleton/Moon/area.
    if(CoreFamily(pet)==2 && Learned(owner,3008))
        if(CSpell* strengthened=Learned(owner,3108))
        {
            const INT64 before=bullet->GetEffectValue();
            const int flat=domain_policy::StrengthenFlat(true,true,CoreFamily(pet),bullet->GetSpellID(),strengthened->GetExParam()->m_nX[0]);
            bullet->SetEffectValue(before+flat);DomainTrace(owner,bullet,"strengthen3108",before,bullet->GetEffectValue());
        }
    if(!PoisonedOrdinary(target,owner->GetObjID()))return;
    CSpell* domain=Learned(owner,3022);if(!domain || domain->GetRuneSlot()!=1)return;
    const auto& rows=DomainRuneRows();int rank=domain->GetLevel();if(rows.size()!=4 || rank<0 || rank>3)return;
    const auto& row=rows[rank];
    const INT64 before=bullet->GetEffectValue();
    bullet->SetEffectValue(before*(RATE_MAX+row.rate)/RATE_MAX+row.flat);
    DomainTrace(owner,bullet,"tongling",before,bullet->GetEffectValue());
}
void DomainRuneAfterDamage(CBullet* bullet)
{
    if(!bullet)return;
    auto eligible=DomainEligibleHits().find(bullet);if(eligible==DomainEligibleHits().end())return;
    const UINT32 expectedOwner=eligible->second;DomainEligibleHits().erase(eligible);
    if(bullet->GetTargetHpChangeValue()>=0)return;
    CCharacter* actor=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!actor || actor->GetObjType()!=otNpc)return;
    CNpc* pet=static_cast<CNpc*>(actor);CRole* owner=CGameWorld::GetInstance().FindRole(pet->GetHostID());
    CCharacter* target=bullet->GetTarget();
    if(!RegisteredCore(owner,pet) || owner->GetObjID()!=expectedOwner || !target)return;
    CSpell* domain=Learned(owner,3022);if(!domain || domain->GetRuneSlot()!=1)return;
    const auto& rows=DomainRuneRows();const int rank=domain->GetLevel();if(rows.size()!=4 || rank<0 || rank>3)return;
    // One natural roll per primary attack, not per hit of a multi-target spit.
    struct Attack {UINT32 frame;int serial,cast,effect;};
    static std::map<UINT32,Attack> attacks;const UINT32 now=CGameWorld::GetInstance().GetGameFrame();
    for(auto it=attacks.begin();it!=attacks.end();)if(now-it->second.frame>CONVERT_TIME(10000))it=attacks.erase(it);else ++it;
    auto it=attacks.find(pet->GetObjID());
    if(it!=attacks.end() && now-it->second.frame<CONVERT_TIME(1000)
       && it->second.serial==bullet->GetSpellSerial() && it->second.cast==bullet->GetCastSerial()
       && it->second.effect==bullet->GetEffectSerial())return;
    attacks[pet->GetObjID()]={now,bullet->GetSpellSerial(),bullet->GetCastSerial(),bullet->GetEffectSerial()};
    const auto& row=rows[rank];const int chance=domain_policy::AreaChance(row.chance,pet->GetPetLevel());
    if(chance<=0)return;
    const int roll=g_Random(RATE_MAX);DomainTrace(owner,bullet,"area-roll",0,0,chance,roll);
    if(roll>=chance)return;
    CSpell* original=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(bullet->GetSpellID(),bullet->GetSpellLevel(),0);if(!original)return;
    CSpellCopy copy;original->CopyTo(&copy);
    // Preserve the known client attack ID. No invented child spell/template ID.
    for(int attr:{satOnPrepare,satOnCreateBullet,satBeforeRoll,satAfterRoll,satAfterEffect,satCasterCheckNode,satTargetCheckNode})copy.SetAttr(attr,0);
    for(auto& point:copy.GetData()->m_ExCastPoint){point.m_nExCastTime=0;point.m_nExOnCast=0;}
    copy.SetAttr(satOnCast,0);copy.SetAttr(satBeforeEffect,row.node);
    copy.SetAttr(satLockType,spltPos);copy.SetAttr(satRangeType,sprtGridRect);copy.SetAttr(satRangeParam1,3);
    copy.SetAttr(satRangeParam2,0);copy.SetAttr(satUseWeaponRange,0);copy.SetAttr(satIgnoreTargetRadius,1);
    copy.SetAttr(satMaxTargetCount,9);copy.SetAttr(satTargetObjType,2);copy.SetAttr(satTargetRelationship,4);
    copy.SetAttr(satHardTime,0);copy.SetAttr(satSelfCoolDown,0);
    copy.SetX(0,row.areaFlat);copy.SetX(1,row.areaRate);copy.SetX(3,DomainAreaMarker);
    // Emit through the same native scanner/bullet functions as ordinary area
    // effects, without starting another cast or altering the primary cooldown.
    CSpellInstance inst;
    if(!inst.Init(&copy,pet,pet->GetObjID(),now,pet->GetX(),pet->GetY(),pet->GetZ()))return;
    auto& scanner=inst.GetScanner();
    if(!scanner.Init(pet,&copy,pet->GetFaceDirection()))return;
    scanner.SetCenterPt(target->GetX(),target->GetY(),target->GetZ());
    scanner.SetTargetPt(target->GetX(),target->GetY(),target->GetZ());
    if(!scanner.Scan(pet->GetRegion(),pet))return;
    scanner.BeginTarget();int count=0;
    while(TARGET_NODE* node=scanner.NextTarget())
    {
        CCharacter* victim=CGameWorld::GetInstance().FindValidCharacter(node->dwTargetID);
        if(!victim || victim->IsDead() || !cqyh::class_skill::HasMonsterFamily(victim,0,true)
           || cqyh::class_skill::NpcQuality(victim)!=0)continue;
        // Native grid rectangle expands by body radius even when the ignore
        // flag is set. Enforce the stated3x3 cell boundary independently.
        if(g_Abs(victim->GetX()/GRID_WIDTH-target->GetX()/GRID_WIDTH)>1
           || g_Abs(victim->GetY()/GRID_WIDTH-target->GetY()/GRID_WIDTH)>1)continue;
        if(count==0)CCliMessageHandler::GetInstance().DoCharPrepareSpell(pet,&inst,0,target->GetX(),target->GetY(),target->GetZ(),pet->GetWeaponType());
        scanner.DoSingleBullet(&inst,pet,victim,pet,betDamage,node->bIsLocked);
        if(++count>=9)break;
    }
    if(count>0)CCliMessageHandler::GetInstance().DoCharCastSpell(pet,&inst,pet);
}
} // namespace

void BeforeApplyDamage(CBullet* bullet)
{
    DomainRuneBeforeDamage(bullet);
    if(!bullet)return;PoisonHits().erase(bullet);
    if(bullet->GetBulletType()!=betDamage || bullet->GetSpellID()==31040)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();CSpell* skill=Learned(owner,3104);
    if(!skill || owner->IsDead() || !target || target->IsDead() || target->GetHp()<=0 || bullet->GetTargetHpChangeValue()>=0 || -static_cast<INT64>(bullet->GetTargetHpChangeValue())<target->GetHp())return;
    if(target->GetHostID() || (target->GetObjType()!=otRole && !cqyh::class_skill::HasMonsterFamily(target,0,true)))return;
    const UINT32 cd=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,3104);
    if(!owner->GetCoolDown().CheckReady(cd))return;
    // Capture before normal death removes the poison; retain actual owner.
    for(int id:{30040,30041})
        if(CAuraInstance* poison=Owned(target,id,owner->GetObjID()))
        {
            const UINT32 remain=poison->GetRemainFrm();
            if(remain>0 && remain<=static_cast<UINT32>(poison->GetDurationFrm()))
            {PoisonHits()[bullet]={owner->GetObjID(),target->GetObjID()};return;}
        }
}
void AfterDamage(CBullet* bullet)
{
    DomainRuneAfterDamage(bullet);
    if(!bullet)return;
    CCharacter* source=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* hit=bullet->GetTarget();
    if(source && source->GetObjType()==otNpc && IsMoon(static_cast<CNpc*>(source)) && bullet->GetSpellID()==6069 && bullet->GetTargetHpChangeValue()<0 && hit)
    {
        if(!hit->IsDead())
            if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(60690))hit->AppendAura(aura,source,source->GetObjID(),nullptr,CONVERT_TIME(3000),1,3024,bullet->GetSpellLevel());
        if(g_Random(RATE_MAX)<5000)
            if(CSpell* area=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(60690,bullet->GetSpellLevel(),0))
                source->CastInstantSpell(source,area,nullptr,hit->GetX(),hit->GetY(),hit->GetZ());
    }
    auto it=PoisonHits().find(bullet);if(it==PoisonHits().end())return;
    const PoisonHit snapshot=it->second;PoisonHits().erase(it);
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(snapshot.caster);
    CCharacter* victim=bullet->GetTarget();CSpell* skill=Learned(owner,3104);
    if(!skill || owner->IsDead() || !victim || victim->GetObjID()!=snapshot.target || !victim->IsDead() || victim->GetHp()>0)return;
    const UINT32 cd=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,3104);
    if(!owner->GetCoolDown().CheckReady(cd))return;
    CSpell* attack=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(31040,skill->GetLevel(),0);
    if(!attack)return;
    CSpellCopy copy;attack->CopyTo(&copy);copy.SetAttr(satLockType,spltPos);
    // Arm before normal child cast to prevent nested explosion recursion.
    INT32 duration=CONVERT_TIME(g_Max(1000,skill->GetExParam()->m_nX[0]));owner->AddCooldown(cd,duration);
    if(owner->CastInstantSpell(owner,&copy,nullptr,victim->GetX(),victim->GetY(),victim->GetZ())!=errSuccess)
    {INT32 undo=-duration;owner->ChangeCooldown(cd,undo);return;}
    if(CAura* aura=CSpellConfig::GetInstance().FindAuraTemplate(31040))owner->AppendAura(aura,owner,owner->GetObjID(),nullptr,duration,1,3104,skill->GetLevel());
}
void AddHolyDamage(CBullet* bullet)
{
    DomainRuneDamage(bullet);
    if(!bullet || bullet->GetBulletType()!=betDamage)return;
    CCharacter* source=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!source || source->GetObjType()!=otRole || static_cast<CRole*>(source)->GetClass()!=clsTaoist)return;
    if(!CSpellConfig::GetInstance().FindAuraTemplate(30274))return;
    CAuraInstance* aura=source->GetFirstAura(30274);
    if(!aura || aura->GetCasterID()!=source->GetObjID())return;
    const int maximum=g_Max(0,g_Min(1000,aura->GetExtraParam()->m_nX[0]));
    if(!maximum)return;
    const int roll=g_Random(maximum+1),add=roll/(bullet->GetSpellAttr(satMaxTargetCount)>1?4:1);
    const INT64 before=bullet->GetEffectValue();bullet->SetEffectValue(before+add);
    const INT64 after=bullet->GetEffectValue();
    // Bounded read-only evidence, restricted to disposable local WS accounts.
    // Log zero rolls too, so an expired state can be distinguished from RNG.
    static int budget=64;const char* user=static_cast<CRole*>(source)->GetUserName();
    if(budget>0 && source->GetObjID()!=192 && user && std::strncmp(user,"wsflow_",7)==0)
    {
        --budget;INF("taoist_four_holy role=%u target=%u spell=%d maximum=%d roll=%d added=%d before=%lld after=%lld",source->GetObjID(),bullet->GetTarget()?bullet->GetTarget()->GetObjID():0,bullet->GetSpellID(),maximum,roll,add,before,after);
    }
}
void AdjustDamage(CBullet* bullet)
{
    if(!bullet || bullet->GetBulletType()!=betDamage || bullet->GetEffectValue()<=0)return;
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(!caster || !target)return;
    if(caster->GetObjType()==otNpc && IsMoon(static_cast<CNpc*>(caster)) && bullet->GetSpellID()==6070)
        bullet->SetEffectValue(bullet->GetEffectValue()+g_Max(0,bullet->GetSpellExParam()->m_nX[0]));
    if(CSpellConfig::GetInstance().FindAuraTemplate(60690) && caster->GetFirstAura(60690))
    {
        const int type=bullet->GetSpellAttr(satAttackType);
        if(type==spatPhy || type==spatStab || type==spatArchery)bullet->SetEffectValue(bullet->GetEffectValue()*8000/RATE_MAX);
    }
    if(CSpell* skill=Learned(target,3024))
    {
        CRole* owner=static_cast<CRole*>(target);
        if(owner->GetLastTargetTimer()+TARGET_WASHOUT_TIME<CGameWorld::GetInstance().GetGameTime())
            for(int i=0;i<owner->GetPetCount();++i)
            {
                CNpc* pet=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
                if(!IsMoon(pet) || pet->IsDead() || !pet->GetPetAliveFrm() || pet->GetScene()!=owner->GetScene())continue;
                // NativeX1=9500..9200 interpreted as remaining damage while
                // a live Moon is idle; exact form animation remains GUI work.
                bullet->SetEffectValue(bullet->GetEffectValue()*g_Max(0,g_Min(10000,skill->GetExParam()->m_nX[0]))/RATE_MAX);break;
            }
    }
    if(CAuraInstance* aura=Shield(caster))
        if(aura->GetID()==30254)
            bullet->SetEffectValue(bullet->GetEffectValue()*(100+g_Max(0,g_Min(100,aura->GetExtraParam()->m_nX[2])))/100);
    if(caster->GetObjType()==otNpc && caster->GetHostID())
        if(CRole* owner=CGameWorld::GetInstance().FindRole(caster->GetHostID()))
            if(CAuraInstance* aura=Shield(owner))
                // Reference30251..57: pet damage penalty50/40/30/20%.
                bullet->SetEffectValue(bullet->GetEffectValue()*(5000+1000*g_Max(0,g_Min(3,aura->GetSpellLevel())))/RATE_MAX);
    auto absorb=[&](CAuraInstance* aura)
    {
        if(!aura || aura->GetEffectValue()<=0 || bullet->GetEffectValue()<=0)return;
        const int amount=static_cast<int>(g_Min<INT64>(bullet->GetEffectValue(),aura->GetEffectValue()));
        bullet->SetEffectValue(bullet->GetEffectValue()-amount);aura->SetEffectValue(aura->GetEffectValue()-amount);
        if(!aura->GetEffectValue())target->RemoveAura(aura,TRUE);
    };
    // Reference30270/30276 reduce incoming damage30percent before the
    // independent remaining shield pool is consumed. Scale before3025 too.
    bool four=false;
    for(int id:{30270,30276})
        if(CSpellConfig::GetInstance().FindAuraTemplate(id))
            if(CAuraInstance* aura=target->GetFirstAura(id))if(aura->GetEffectValue()>0)four=true;
    if(four)bullet->SetEffectValue(bullet->GetEffectValue()*7000/RATE_MAX);
    absorb(Shield(target));
    for(int id:{30270,30276})
        if(CSpellConfig::GetInstance().FindAuraTemplate(id))absorb(target->GetFirstAura(id));
}
} }
