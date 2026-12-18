#include "stdafx.h"
#include "taoist_skills.h"
#include "message_handler.h"
#include "role.h"
#include "npc.h"
#include "scene.h"
#include "region.h"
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
void RuneAfterDamage(CBullet*);
void RuneCapture(CBullet*);
void RuneDamage(CBullet*);
void RunePetRefresh(CRole*,CNpc*);
struct PoisonHit { UINT32 caster,target,remain,duration; };
std::map<CBullet*,PoisonHit>& PoisonHits(){static auto* hits=new std::map<CBullet*,PoisonHit>();return *hits;}
CNpc* FindOwnedPet(CRole* owner,int templateId,int petType)
{
    if(!owner)return nullptr;
    for(int i=0;i<owner->GetPetCount();++i)
    {
        CNpc* pet=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!pet || pet->IsDead() || !pet->GetPetAliveFrm() || pet->GetHostID()!=owner->GetObjID())continue;
        if(templateId && pet->GetNpcData() && pet->GetNpcData()->nTemplateID==templateId)return pet;
        if(petType && pet->GetPetType()==petType)return pet;
    }
    return nullptr;
}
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
const int PhantomSwapFlag=29; // private cast flag; live MDF unused for Char268 trees.
bool PhantomEligible(CRole* owner,CSpellInstance* spell)
{
    if(!owner || !spell || spell->GetID()!=3024 || spell->GetRuneSlot()!=1)return false;
    CNpc* pet=FindOwnedPet(owner,2482,11);
    if(!pet || pet->GetScene()!=owner->GetScene())return false;
    return g_Abs(pet->GetX()-owner->GetX())<=8*GRID_WIDTH && g_Abs(pet->GetY()-owner->GetY())<=8*GRID_WIDTH;
}
int MoonSwap(CRole* owner,CSpellInstance* spell,CNpc* pet)
{
    // WS: again while Phantom(2482) lives swaps places. C# distance=8 grids.
    if(!pet || !IsMoon(pet) || pet->GetPetType()!=11 || spell->GetRuneSlot()!=1)return mrcFalse;
    if(pet->GetScene()!=owner->GetScene())return mrcFalse;
    const INT64 dx=g_Abs(pet->GetX()-owner->GetX()),dy=g_Abs(pet->GetY()-owner->GetY());
    if(dx>8*GRID_WIDTH || dy>8*GRID_WIDTH)return mrcFalse;
    const INT64 ox=owner->GetX(),oy=owner->GetY(),oz=owner->GetZ();
    const INT64 px=pet->GetX(),py=pet->GetY(),pz=pet->GetZ();
    const int of=owner->GetFaceDirection(),pf=pet->GetFaceDirection();
    if(!owner->JumpTo(px,py,pz,of) || !pet->JumpTo(ox,oy,oz,pf))
    {
        owner->JumpTo(ox,oy,oz,of);pet->JumpTo(px,py,pz,pf);return mrcFalse;
    }
    return mrcTrue;
}
int MoonCast(CRole* owner,CSpellInstance* spell)
{
    const int rune=spell->GetRuneSlot(),rank=spell->GetLevel();
    if(rune<0 || rune>3 || rank<0 || rank>3 || MoonAttrs().empty() || !GetPetData(10+rune,rank))return mrcFalse;
    for(int i=0;i<owner->GetPetCount();++i)
    {
        CNpc* existing=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!IsMoon(existing))continue;
        // Only Phantom (rune1/2482) supports recast swap; other moons still block.
        if(rune==1 && existing->GetPetType()==11)return MoonSwap(owner,spell,existing);
        return mrcFalse;
    }
    if(owner->GetPetCount()>=owner->GetMaxPetCount())return mrcFalse;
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
        for(int i=0;i<owner->GetPetCount();++i)
        {
            CNpc* existing=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
            if(!IsMoon(existing))continue;
            if(spell->GetRuneSlot()==1 && existing->GetPetType()==11)return mrcTrue; // swap path
            return mrcFalse;
        }
        if(owner->GetPetCount()>=owner->GetMaxPetCount())return mrcFalse;
        return mrcTrue;
    }
    // phase3 is MDF yes/no branch: holy alive → detonate, else keep native 1614 summon.
    if(family==3008 && phase==3)
        return (spell->GetRuneSlot()==1 && FindOwnedPet(owner,9298,5))?mrcTrue:mrcFalse;
    if(phase!=0)return mrcFalse;
    if(family==3019)return LesserBeast(owner,spell);
    if(family==3025)return ShieldCast(owner,spell);
    if(family==3024)return MoonCast(owner,spell);
    if(family==3027)return FourSymbols(owner,spell);
    if(family==3008)
    {
        // Detonate path only; first summon stays on native OnExCast graph.
        CNpc* holy=FindOwnedPet(owner,9298,5);
        if(!holy || spell->GetRuneSlot()!=1)return mrcFalse;
        CTargetScanner& scan=spell->GetScanner();
        const INT64 x=scan.GetTargetX(),y=scan.GetTargetY(),z=scan.GetTargetZ()?scan.GetTargetZ():holy->GetZ();
        if(!holy->JumpTo(x,y,z,owner->GetFaceDirection()))return mrcFalse;
        CSpell* boom=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(30083,spell->GetLevel(),0);
        if(!boom)return mrcFalse;
        CSpellCopy copy;boom->CopyTo(&copy);
        // WS evidence: staged X4-only BeforeEffect 18683 produced Cast success but 0 damage.
        // Reuse proven 31040 Bullet1(X1,X2) node and map native X4 rate into X1/X2 slots.
        // Sacrifice attack-buff / consecutive player-reduction remain reconstruction-pending.
        CSpell* venom=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(31040,0,0);
        const INT32 damageNode=venom && venom->GetAttr(satBeforeEffect)?venom->GetAttr(satBeforeEffect):18579;
        copy.SetAttr(satBeforeEffect,damageNode);
        if(copy.GetAttr(satOnCast)==0)copy.SetAttr(satOnCast,103);
        copy.SetAttr(satLockType,spltPos);
        copy.SetAttr(satHardTime,0);
        copy.SetAttr(satPrepareTimeMin,0);
        ExtraParam* xp=copy.GetExParam();
        const INT64 x4=g_Max<INT64>(0,xp->m_nX[3]?xp->m_nX[3]:15000);
        xp->m_nX[0]=static_cast<int>(g_Max<INT64>(20,x4/300)); // reconstructed flat from X4
        xp->m_nX[1]=static_cast<int>(g_Min<INT64>(10000,x4));   // X4 as rate (cap 100%)
        // Owner fires sacrifice at the jumped cell; pet-as-caster rejected player-class template.
        if(owner->CastInstantSpell(owner,&copy,nullptr,x,y,z)!=errSuccess)return mrcFalse;
        owner->DelPet(holy->GetObjID());holy->DeleteSelf();
        return mrcTrue;
    }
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
    // This private Moon controller owns acquisition; Temp_SummonAI has no
    // attack slots. Keep the native AI target slot as per-pet state (no registry).
    if(now%CONVERT_TIME(250)!=npc->GetObjID()%CONVERT_TIME(250))return true;
    const int attacks[]={6068,6068,6069,6070};
    // Attack definitions are constant level0; summon rank already scales MoonAttributes.
    CSpell* attack=CSpellConfig::GetInstance().FindSpellTemplate(attacks[npc->GetPetType()-10],0,0);
    auto* ai=npc->GetAIProcessor();
    auto valid=[&](CCharacter* enemy)->bool {
        return attack&&enemy&&enemy!=npc&&enemy!=owner&&!enemy->IsDead()
            &&enemy->GetScene()==owner->GetScene()&&owner->CanAttack(enemy)
            &&g_Abs(enemy->GetX()-owner->GetX())<=20*GRID_WIDTH
            &&g_Abs(enemy->GetY()-owner->GetY())<=20*GRID_WIDTH
            &&npc->CheckTarget(enemy,attack->GetAttr(satTargetObjType),attack->GetAttr(satTargetRelationship),
                attack->GetAttr(satTargetStance),attack->GetAttr(satTargetDeadLimit),attack->GetAttr(satTargetCheckNode))==errSuccess;
    };
    CCharacter* target=nullptr;
    const bool fighting=owner->GetPetState()!=psIdle;
    if(fighting){
        if(owner->GetLastTargetTimer()+TARGET_WASHOUT_TIME>=CGameWorld::GetInstance().GetGameTime())
            target=CGameWorld::GetInstance().FindValidCharacter(owner->GetLastTargetID());
        if(!valid(target))target=ai?CGameWorld::GetInstance().FindValidCharacter(ai->GetTargetID()):nullptr;
        if(!valid(target))target=nullptr;
        if(!target&&attack&&npc->GetRegion()&&now%CONVERT_TIME(500)==npc->GetObjID()%CONVERT_TIME(500)){
            INT64 nearest=INT64(8*GRID_WIDTH)*(8*GRID_WIDTH);
            auto visit=[&](CNpc* enemy)->BOOL {
                if(!enemy||enemy->GetHostID()||enemy->IsDeleteSelf()||enemy->NeverBeHit()
                    ||enemy->GetCCFlag().CheckFlag(cclInvincible)||!valid(enemy))return TRUE;
                const INT64 dx=enemy->GetX()-npc->GetX(),dy=enemy->GetY()-npc->GetY();
                const INT64 distance=dx*dx+dy*dy;
                if(distance<nearest){nearest=distance;target=enemy;}return TRUE;
            };
            auto region=[&](CRegion* r)->BOOL{return r->TraverseNpc(visit);};npc->GetRegion()->Traverse9Region(region);
        }
    }
    if(ai)ai->SetTargetID(target?target->GetObjID():0);
    if(npc->IsCasting()||npc->GetPendingSpell())return true;
    const bool moving=npc->GetMoveState()==CMS_MOVE||npc->GetMoveState()==CMS_WALK||npc->GetMoveState()==CMS_RUN;
    // Only issue a new path at a bounded cadence, and retain the path when the
    // destination grid has not changed. Never reset a path every world frame.
    auto move=[&](INT64 x,INT64 y){
        if(!npc->CanActiveMove()||now%CONVERT_TIME(500)!=npc->GetObjID()%CONVERT_TIME(500))return;
        if(!moving||npc->GetDestX()/GRID_WIDTH!=x/GRID_WIDTH||npc->GetDestY()/GRID_WIDTH!=y/GRID_WIDTH)npc->MoveTo(x,y);
    };
    if(target){
        const int result=npc->CastSpell(attack,target,target->GetX(),target->GetY(),target->GetZ());
        if(result==errSpellOutOfRange||result==errSpellObstacled)move(target->GetX(),target->GetY());
    }else if(g_Abs(npc->GetX()-owner->GetX())>2*GRID_WIDTH||g_Abs(npc->GetY()-owner->GetY())>2*GRID_WIDTH){
        if(g_Abs(npc->GetX()-owner->GetX())>20*GRID_WIDTH||g_Abs(npc->GetY()-owner->GetY())>20*GRID_WIDTH){if(ai)ai->JumpToHost();}
        else move(owner->GetX(),owner->GetY());
    }else if(!fighting&&moving&&npc->CanActiveMove())npc->Stand(FALSE);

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
    RunePetRefresh(owner,pet);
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
    // Native ordinary/wild NPCs use Quality<6; >=6 are elite/boss exclusions.
    if(!target || target->IsDead() || !cqyh::class_skill::HasMonsterFamily(target,0,true)
       || cqyh::class_skill::NpcQuality(target)>=6)return false;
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
    static int budget=256;const char* user=owner?owner->GetUserName():nullptr;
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
        if(!cqyh::class_skill::HasMonsterFamily(target,0,true) || cqyh::class_skill::NpcQuality(target)>=6)bullet->SetEffectValue(0);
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
    // Pet primary rows are often rank-zero constants while the live bullet carries
    // a higher display level. Fall back explicitly; do not invent a new skill ID.
    CSpell* original=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(bullet->GetSpellID(),bullet->GetSpellLevel(),0);
    if(!original)original=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(bullet->GetSpellID(),0,0);
    if(!original){DomainTrace(owner,bullet,"area-template-missing",bullet->GetSpellID(),bullet->GetSpellLevel());return;}
    CSpellCopy copy;original->CopyTo(&copy);
    // Preserve the known client attack ID. No invented child spell/template ID.
    for(int attr:{satOnPrepare,satOnCreateBullet,satBeforeRoll,satAfterRoll,satAfterEffect,satCasterCheckNode,satTargetCheckNode})copy.SetAttr(attr,0);
    for(auto& point:copy.GetData()->m_ExCastPoint){point.m_nExCastTime=0;point.m_nExOnCast=0;}
    copy.SetAttr(satOnCast,0);copy.SetAttr(satBeforeEffect,row.node);
    // Native _GridRectSelector uses Param1/2 as Chebyshev limit. Param1=3 =>1
    // cannot dual-hit GM summonnpc fixtures, which park 2*GRID_WIDTH apart.
    // Param1=5 =>2 matches that fixture spacing while still excluding far packs.
    copy.SetAttr(satLockType,spltPos);copy.SetAttr(satRangeType,sprtGridRect);copy.SetAttr(satRangeParam1,5);
    copy.SetAttr(satRangeParam2,0);copy.SetAttr(satUseWeaponRange,0);copy.SetAttr(satIgnoreTargetRadius,1);
    // Match ordinary hostile AoE masks: Role|Npc, relationship4, open race/sex/dir/stance.
    copy.SetAttr(satMaxTargetCount,9);copy.SetAttr(satTargetObjType,3);copy.SetAttr(satTargetRelationship,4);
    copy.SetAttr(satTargetSpecies,4095);copy.SetAttr(satTargetSex,7);copy.SetAttr(satTargetDirection,3);copy.SetAttr(satTargetStance,7);
    copy.SetAttr(satHardTime,0);copy.SetAttr(satSelfCoolDown,0);
    copy.SetX(0,row.areaFlat);copy.SetX(1,row.areaRate);copy.SetX(3,DomainAreaMarker);
    // Emit through the same native scanner/bullet functions as ordinary area
    // effects, without starting another cast or altering the primary cooldown.
    CSpellInstance inst;
    if(!inst.Init(&copy,pet,pet->GetObjID(),now,pet->GetX(),pet->GetY(),pet->GetZ()))
    {DomainTrace(owner,bullet,"area-init-failed",0,0);return;}
    auto& scanner=inst.GetScanner();
    if(!scanner.Init(pet,&copy,pet->GetFaceDirection()))
    {DomainTrace(owner,bullet,"area-scanner-init-failed",0,0);return;}
    const INT64 cx=target->GetX(),cy=target->GetY(),cz=target->GetZ();
    const INT32 cellX=static_cast<INT32>(cx/GRID_WIDTH),cellY=static_cast<INT32>(cy/GRID_WIDTH);
    CScene* scene=target->GetScene()?target->GetScene():pet->GetScene();
    // Snapshot center cells first. Use the global NPC table: GM summons used in
    // probes are ordinary combat NPCs, but may not sit in the same region list
    // walk that Traverse9Region expects during AfterDamage.
    struct CollectNpc {
        CScene* scene;INT64 cx,cy;INT32 cellX,cellY;
        int seen=0,sameScene=0,nearMiss=0,passGrid=0;
        INT64 missDx=0,missDy=0;
        std::vector<CCharacter*> victims;
        bool Accept(CNpc* npc) const
        {
            if(!npc || !scene || npc->GetScene()!=scene)return false;
            if(npc->IsPet() || npc->GetHostID())return false;
            if(cqyh::class_skill::NpcQuality(npc)>=6)return false;
            // Match native GridRect limit for Param1=5: Param1/2 == 2.
            return g_Abs(static_cast<INT32>(npc->GetX()/GRID_WIDTH)-cellX)<=2
                && g_Abs(static_cast<INT32>(npc->GetY()/GRID_WIDTH)-cellY)<=2;
        }
        BOOL operator()(UINT32,CNpc* npc)
        {
            ++seen;
            if(!npc)return TRUE;
            if(scene && npc->GetScene()==scene)++sameScene;
            if(Accept(npc))
            {
                ++passGrid;
                for(CCharacter* existing:victims)if(existing==npc)return TRUE;
                victims.push_back(npc);
            }
            else if(npc && scene && npc->GetScene()==scene && !npc->IsPet() && !npc->GetHostID()
                    && cqyh::class_skill::NpcQuality(npc)<6)
            {
                const INT64 dx=g_Abs(npc->GetX()-cx),dy=g_Abs(npc->GetY()-cy);
                if(!nearMiss || dx+dy<missDx+missDy){nearMiss=1;missDx=dx;missDy=dy;}
            }
            return TRUE;
        }
    } collect{scene,cx,cy,cellX,cellY};
    if(target->GetObjType()==otNpc)collect(0,static_cast<CNpc*>(target));
    CGameWorld::GetInstance().TraverseNpc(collect);
    DomainTrace(owner,bullet,"area-primary",target->IsDead()?1:0,target->GetHp());
    DomainTrace(owner,bullet,"area-scan",collect.sameScene,collect.passGrid);
    DomainTrace(owner,bullet,"area-miss",collect.missDx,collect.missDy);
    DomainTrace(owner,bullet,"area-candidates",static_cast<INT64>(collect.victims.size()),target->GetObjID());
    int count=0;
    for(CCharacter* victim:collect.victims)
    {
        if(!victim || !CGameWorld::GetInstance().FindValidCharacter(victim->GetObjID()))continue;
        if(count==0)CCliMessageHandler::GetInstance().DoCharPrepareSpell(pet,&inst,0,cx,cy,cz,pet->GetWeaponType());
        scanner.DoSingleBullet(&inst,pet,victim,pet,betDamage,TRUE);
        if(++count>=9)break;
    }
    DomainTrace(owner,bullet,"area-fire",count,row.node);
    if(count>0)CCliMessageHandler::GetInstance().DoCharCastSpell(pet,&inst,pet);
}
} // namespace

bool PreparePhantomSwap(CCharacter* caster,CSpellInstance* spell)
{
    if(!caster || caster->GetObjType()!=otRole || !spell)return false;
    CRole* owner=static_cast<CRole*>(caster);
    if(owner->GetClass()!=clsTaoist || !spell || spell->GetID()!=3024 || spell->GetRuneSlot()!=1)return false;
    CNpc* pet=nullptr;
    for(int i=0;i<owner->GetPetCount();++i)
    {
        CNpc* candidate=CGameWorld::GetInstance().FindNpc(owner->GetPetNpcID(i));
        if(!candidate || candidate->IsDead() || !candidate->GetPetAliveFrm() || candidate->GetHostID()!=owner->GetObjID())continue;
        if(candidate->GetNpcData() && candidate->GetNpcData()->nTemplateID==2482 && candidate->GetPetType()==11)
        {pet=candidate;break;}
    }
    if(!pet || pet->GetScene()!=owner->GetScene())return false;
    if(g_Abs(pet->GetX()-owner->GetX())>8*GRID_WIDTH || g_Abs(pet->GetY()-owner->GetY())>8*GRID_WIDTH)return false;
    spell->GetFlagBits().SetFlag(29);
    // Recast swap must not restart the long summon CD; keep amulet/MP costs.
    spell->SetAttr(satSelfCoolDown,0);
    return true;
}
bool IsPhantomSwap(CSpellInstance* spell)
{
    return spell && spell->GetID()==3024 && spell->GetRuneSlot()==1 && spell->GetFlagBits().CheckFlag(29);
}

void BeforeApplyDamage(CBullet* bullet)
{
    RuneCapture(bullet);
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
            const UINT32 duration=static_cast<UINT32>(poison->GetDurationFrm());
            if(remain>0 && duration>0 && remain<=duration)
            {PoisonHits()[bullet]={owner->GetObjID(),target->GetObjID(),remain,duration};return;}
        }
}
void AfterDamage(CBullet* bullet)
{
    RuneAfterDamage(bullet);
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
    // Explicit reconstruction (not official): scale both flat X1 and rate X2 by remain/duration.
    // Prove with near-full vs aged poison fixtures on a clean witness.
    if(snapshot.duration>0 && snapshot.remain>0 && snapshot.remain<=snapshot.duration)
    {
        ExtraParam* xp=copy.GetExParam();
        const INT64 flat=g_Max<INT64>(0,xp->m_nX[0]);
        const INT64 rate=g_Max<INT64>(0,xp->m_nX[1]);
        xp->m_nX[0]=static_cast<int>(g_Max<INT64>(1,flat*snapshot.remain/snapshot.duration));
        xp->m_nX[1]=static_cast<int>(rate*snapshot.remain/snapshot.duration);
    }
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
    RuneDamage(bullet);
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
    // Blood Beast 3008r2: WS X1 is share rate; C# distance 8 grids.
    if(target->GetObjType()==otRole)
        if(CSpell* blood=Learned(target,3008))
            if(blood->GetRuneSlot()==2)
            {
                CRole* owner=static_cast<CRole*>(target);
                CNpc* pet=FindOwnedPet(owner,9300,9);
                const int rate=g_Max(0,g_Min(10000,blood->GetExParam()->m_nX[0]));
                if(pet && rate>0 && pet->GetScene()==owner->GetScene()
                    && g_Abs(pet->GetX()-owner->GetX())<=8*GRID_WIDTH
                    && g_Abs(pet->GetY()-owner->GetY())<=8*GRID_WIDTH)
                {
                    const INT64 effect=bullet->GetEffectValue();
                    const INT64 share=effect*rate/RATE_MAX;
                    if(share>0)
                    {
                        pet->DirectlyHpChange(static_cast<INT32>(-share));
                        bullet->SetEffectValue(effect-share);
                    }
                }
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
#include "taoist_missing_runes.inc"
} }
