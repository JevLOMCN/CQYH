#include "stdafx.h"
#include "spear_skills.h"
#include "role.h"
#include "spell_set.h"
#include "spell_config.h"
#include "spell_bullet.h"
#include "game_world.h"
#include "class_skill_monsters.h"
#include "class_skill_extra.h"
#include "spell_instance.h"
#include "message_handler.h"
#include "missile.h"
#include "npc.h"
#include "region.h"
namespace cqyh { namespace spear {
namespace {
CSpell* Learned(CCharacter* owner,int id)
{
    if(!owner || owner->GetObjType()!=otRole || static_cast<CRole*>(owner)->GetClass()!=clsSpear)return nullptr;
    CSpellSet* set=owner->GetSpellBook().GetSpellSet(id);
    return set && set->GetLevel()>=0?set->GetSpell():nullptr;
}
CAuraInstance* Add(CCharacter* target,CCharacter* owner,CSpell* skill,int id,int ms,int stacks=0)
{
    CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id);
    return data?target->AppendAura(data,owner,owner->GetObjID(),skill->GetExParam(),CONVERT_TIME(ms),stacks,skill->GetID(),skill->GetLevel()):nullptr;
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
void RefreshBlood(CCharacter* owner)
{
    CSpell* skill=Learned(owner,1211);if(!skill || owner->IsDead())return;
    const bool fury=owner->GetFirstAura(12060)!=nullptr,roaming=owner->GetFirstAura(12061)!=nullptr;
    const bool both=(fury || roaming) && skill->GetRuneSlot()==3;
    for(int id:{12110,12111,12112,12114})
        if((id<=12111 && !fury && !both) || (id>=12112 && !roaming && !both))
            while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
    if((fury || both) && !owner->GetFirstAura(12110))Add(owner,owner,skill,12110,7200000);
    if((roaming || both) && !owner->GetFirstAura(12112))Add(owner,owner,skill,12112,7200000);
}
}
int OnCast(CCharacter* owner,int family)
{
    if(family==1211){RefreshBlood(owner);return mrcTrue;}
    if(family==1218)
    {
        CSpell* skill=Learned(owner,1218);if(!skill || skill->GetRuneSlot()!=2)return mrcFalse;
        const int count=g_Max(1,g_Min(4,skill->GetExParam()->m_nX[2]));
        ExtraParam params=*skill->GetExParam();params.m_nX[0]=g_Max(1,cqyh::class_skill::Extra(1218,skill->GetLevel(),skill->GetRuneSlot(),6)/count);
        if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(12181))
            owner->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(3000+(count-1)*1000),count,1218,skill->GetLevel());
        return mrcTrue;
    }
    if(family==1207)
    {
        CSpell* skill=Learned(owner,1207);CSpellInstance* pending=owner?owner->GetPendingSpell():nullptr;
        if(!skill || !pending)return mrcFalse;
        const int id=owner->GetFirstAura(12060)?12070:owner->GetFirstAura(12061)?12071:0;
        // The reference emits a dedicated cosmetic child: 威 for 狂龙, 镇 for 游龙.
        // These authored templates have no damage/status nodes; no parent recast.
        if(id) {
            const int visuals[]={12072,12076,12078};
            const int visual=visuals[g_Max(0,g_Min(2,skill->GetRuneSlot()))]+(id==12071?1:0);
            if(CSpell* effect=CSpellConfig::GetInstance().FindSpellTemplate(visual,skill->GetLevel(),0))
                owner->CastInstantSpell(owner,effect,owner,owner->GetX(),owner->GetY(),owner->GetZ());
        }
        auto& scan=pending->GetScanner();scan.ClearTarget();scan.Scan(owner->GetRegion(),owner);scan.BeginTarget();
        while(TARGET_NODE* entry=scan.NextTarget())if(CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(entry->dwTargetID))
        {
            if(!id)continue;
            ExtraParam params=*skill->GetExParam();const int amount[]={3,5,7,10};params.m_nX[0]=amount[g_Max(0,g_Min(3,skill->GetLevel()))];
            // The WS self-effect120 is interpreted as120percent, explicitly.
            if(target==owner && skill->GetRuneSlot()==1)params.m_nX[0]=params.m_nX[0]*skill->GetExParam()->m_nX[1]/100;
            if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id))target->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(15000+1000*skill->GetLevel()),0,1207,skill->GetLevel());
        }
        if(skill->GetRuneSlot()==2)
        {
            pending->SetAttr(satTargetRelationship,4);pending->SetAttr(satTargetObjType,2);
            CTargetScanner enemies;enemies.Init(owner,pending,owner->GetFaceDirection());enemies.SetCenterPt(owner->GetX(),owner->GetY(),owner->GetZ());enemies.SetTargetPt(owner->GetX(),owner->GetY(),owner->GetZ());enemies.Scan(owner->GetRegion(),owner);enemies.BeginTarget();
            while(TARGET_NODE* entry=enemies.NextTarget())if(CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(entry->dwTargetID))
                if(target->GetObjType()==otNpc && !target->GetHostID() && cqyh::class_skill::NpcQuality(target)<6)Add(target,owner,skill,49160,3000);
            pending->SetAttr(satTargetRelationship,3);pending->SetAttr(satTargetObjType,1);
        }
        return mrcTrue;
    }
    if(family==1214)
    {
        CSpell* skill=Learned(owner,1214);if(!skill || owner->IsDead())return mrcFalse;
        for(int id=12140;id<=12143;++id)while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
        Add(owner,owner,skill,12140+skill->GetRuneSlot(),skill->GetExParam()->m_nX[1],skill->GetExParam()->m_nX[0]);return mrcTrue;
    }
    if(family==1212)
    {
        CSpell* skill=Learned(owner,1212);if(!skill || owner->IsDead())return mrcFalse;
        for(int id:{12120,12121,12122,12123,12124,12126,12127,12128})
            while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
        Add(owner,owner,skill,12120+skill->GetRuneSlot(),skill->GetExParam()->m_nX[0]);return mrcTrue;
    }
    if(family==1209 || family==1213)
    {
        CSpell* skill=Learned(owner,family);if(!skill || owner->IsDead())return mrcFalse;
        const int first=family==1209?12090:12130;
        for(int id=first;id<=first+3;++id)while(CAuraInstance* old=owner->GetFirstAura(id))owner->RemoveAura(old,TRUE);
        ExtraParam params=*skill->GetExParam();
        if(family==1209)
        {
            // Native X2 base plus reference half Attack. Courage doubling
            // of the Attack part is an explicit reconstruction.
            params.m_nX[3]=params.m_nX[1]+owner->GetAttr(catMaxPhyAtk)*(skill->GetRuneSlot()==2?100:50)/100;
        }
        CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(first+skill->GetRuneSlot());
        return data && owner->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(params.m_nX[0]),0,family,skill->GetLevel())?mrcTrue:mrcFalse;
    }
    if(family==1203 || family==1208 || family==1215 || family==1210)
    {
        CSpell* mode=Learned(owner,family);if(!mode || owner->IsDead())return mrcFalse;
        const int id=family==1203?12030:family==1210?(owner->GetFirstAura(12060)?12100:12101):12080;
        if(CAuraInstance* old=owner->GetFirstAura(id))
        {
            owner->RemoveAura(old,TRUE);
            if(family==1203)while(CAuraInstance* phase=owner->GetFirstAura(12031))owner->RemoveAura(phase,TRUE);
        }
        else
        {
            if(family==1210)for(int mark:{12100,12101})while(CAuraInstance* old=owner->GetFirstAura(mark))owner->RemoveAura(old,TRUE);
            Add(owner,owner,mode,id,family==1203?7200000:15000);
        }
        return mrcTrue;
    }
    if(family==1600 || family==1601 || family==1602 || family==1607 || family==1603 || family==1604)
    {
        const int parent=family<=1601?1203:family==1602?1208:family==1607?1215:1210;
        CSpell* mode=Learned(owner,parent);if(!mode)return mrcFalse;
        if(family==1600)Add(owner,owner,mode,12031,3000);
        else if(family==1601)while(CAuraInstance* old=owner->GetFirstAura(12031))owner->RemoveAura(old,TRUE);
        else if(family==1602 || family==1607)while(CAuraInstance* old=owner->GetFirstAura(12080))owner->RemoveAura(old,TRUE);
        else
        {
            CSpellInstance* pending=owner->GetPendingSpell();
            CCharacter* target=pending?CGameWorld::GetInstance().FindValidCharacter(pending->GetScanner().GetLockedTarget()):nullptr;
            if(!target || target->IsDead() || target->GetScene()!=owner->GetScene())return mrcFalse;
            const int dir=ConvertToDir8(g_GetDirection(target->GetX(),target->GetY(),owner->GetX(),owner->GetY()));
            const INT64 x=target->GetX()+g_nAdjacentX[dir]*GRID_WIDTH,y=target->GetY()+g_nAdjacentY[dir]*GRID_WIDTH;
            if((x!=owner->GetX() || y!=owner->GetY()) && !owner->BlinkTo(x,y))return mrcFalse;
            for(int mark:{12100,12101})while(CAuraInstance* old=owner->GetFirstAura(mark))owner->RemoveAura(old,TRUE);
            pending->GetScanner().SetCenterPt(owner->GetX(),owner->GetY(),owner->GetZ());
            if(mode->GetRuneSlot()==1)
                if(const MISSILE_DATA* data=CDataManager<MISSILE_DATA>::GetInstance().GetData(12100))
                    if(CMissile* field=CGameWorld::GetInstance().NewMissile())
                        field->Init(data,owner,pending,owner->GetX(),owner->GetY(),owner->GetZ(),owner->GetFaceDirection(),0);
        }
        return mrcTrue;
    }
    CSpell* skill=Learned(owner,1206);
    if(!skill || owner->IsDead() || (family!=1206 && family!=1606))return mrcFalse;
    const bool fury=owner->GetFirstAura(12060)!=nullptr;
    const bool roaming=owner->GetFirstAura(12061)!=nullptr;
    const bool nextRoaming=fury || (!roaming && family==1606);
    for(int id:{12060,12061,12062,12063,12064})
        while(CAuraInstance* aura=owner->GetFirstAura(id))owner->RemoveAura(aura,TRUE);
    Add(owner,owner,skill,nextRoaming?12061:12060,7200000);
    if(skill->GetRuneSlot()==2)Add(owner,owner,skill,nextRoaming?12064:12063,7200000);
    RefreshBlood(owner);
    return mrcTrue;
}
bool SmartSweep(CCharacter* owner) {
    return owner&&owner->GetObjType()==otRole&&static_cast<CRole*>(owner)->GetClass()==clsSpear
        &&(static_cast<unsigned>(static_cast<CRole*>(owner)->GetClientVariable(103))&(1u<<11))!=0;
}
bool MultipleSweepEnemies(CCharacter* owner) {
    if(!owner||!owner->GetRegion())return false;
    int count=0;
    auto visit=[&](CNpc* npc)->BOOL {
        if(count>=2)return FALSE;
        if(npc&&!npc->IsDeleteSelf()&&!npc->IsDead()&&npc->GetHp()>0&&!npc->GetHostID()
            &&npc->GetScene()==owner->GetScene()
            &&llabs(npc->GetX()-owner->GetX())<=2*GRID_WIDTH
            &&llabs(npc->GetY()-owner->GetY())<=2*GRID_WIDTH&&owner->CanAttack(npc))++count;
        return count<2;
    };
    auto region=[&](CRegion* r)->BOOL {if(count>=2)return FALSE;return r->TraverseNpc(visit);};
    owner->GetRegion()->Traverse9Region(region);return count>=2;
}
CSpell* SelectAttack(CCharacter* owner,CSpell* requested)
{
    if(!requested || !Learned(owner,1200))return requested;
    const int requestedID=requested->GetID();
    if(requestedID!=1200&&requestedID!=1600&&requestedID!=1601&&requestedID!=1602
        &&requestedID!=1603&&requestedID!=1604&&requestedID!=1607)return requested;
    const auto active=[&](int aura)->CAuraInstance* {auto* state=owner->GetFirstAura(aura);return state&&!state->NeedRemove()?state:nullptr;};
    const bool smart=SmartSweep(owner);
    constexpr int automaticMark=0x535750;
    CAuraInstance* sweep=active(12030);bool automaticRemoved=false;
    if(!smart&&sweep){
        INT32 marker=0;
        if(sweep->GetExtraData(0,marker)&&marker==automaticMark){
            owner->RemoveAura(sweep,TRUE);sweep=nullptr;automaticRemoved=true;
            while(CAuraInstance* phase=owner->GetFirstAura(12031))owner->RemoveAura(phase,TRUE);
        }
    }
    const bool useSweep=smart?MultipleSweepEnemies(owner):sweep!=nullptr;
    if(smart&&useSweep&&!sweep) {
        if(CSpell* mode=Learned(owner,1203)) {
            sweep=Add(owner,owner,mode,12030,7200000);
            if(sweep)sweep->SetExtraData(0,automaticMark);
        }
    }
    // WS may send an already selected sweep child. Re-evaluate it too, so one
    // remaining enemy cannot keep the client stuck in its previous AoE mode.
    if(automaticRemoved&&(requestedID==1600||requestedID==1601))return Learned(owner,1200);
    CAuraInstance* dragon=active(12080);
    const bool secondSweep=active(12031)!=nullptr;
    // Preserve only a currently authorized native-selected child. A stale
    // consumed phase or a forged child must still be reselected by the GS.
    const bool validSweep=!automaticRemoved&&useSweep&&sweep&&Learned(owner,1203)
        &&(requestedID==1600?!secondSweep:requestedID==1601&&secondSweep);
    const bool validDragon=dragon&&(requestedID==1607?
        dragon->GetSpellID()==1215&&Learned(owner,1215):
        requestedID==1602&&dragon->GetSpellID()!=1215&&Learned(owner,1208));
    const bool validCloud=Learned(owner,1210)&&
        ((requestedID==1603&&active(12100))||(requestedID==1604&&active(12101)));
    if(validSweep||validDragon||validCloud)if(CSpell* child=Learned(owner,requestedID))return child;
    const int id=active(12101)?1604:active(12100)?1603:
        dragon?(dragon->GetSpellID()==1215?1607:1602):
        useSweep&&sweep?(secondSweep?1601:1600):1200;
    CSpell* child=Learned(owner,id);
    return child?child:requested;
}
void SyncThrust(CCharacter* owner)
{
    CSpell* skill=Learned(owner,1204);if(!skill || owner->IsLoading())return;
    const int maximum=skill->GetRuneSlot()==1?3:2;int count=0,next=0;
    for(int i=0;i<maximum;++i)
    {
        const int remaining=g_Max(0,owner->GetCoolDown().GetRemainFrm(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,12040+i)));
        if(!remaining || owner->GetCoolDown().IsDisabled())++count;
        else if(!next || remaining<next)next=remaining;
    }
    CCliMessageHandler::GetInstance().DoSyncSpellCharges(static_cast<CRole*>(owner),1204,static_cast<UINT8>(count),static_cast<UINT32>(next*1000/GAME_FPS));
}
int ThrustReady(CCharacter* owner,CSpell* requested)
{
    if(!requested || requested->GetID()!=1204 || !Learned(owner,1204))return -1;
    if(owner->GetCoolDown().IsDisabled())return 1;
    for(int i=0;i<requested->GetData()->m_nCdGrpCount;++i)
        if(!owner->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_GROUP,requested->GetData()->m_CdGrp[i].m_nCdGrpID)))return 0;
    const int maximum=requested->GetRuneSlot()==1?3:2;
    for(int i=0;i<maximum;++i)
        if(owner->GetCoolDown().CheckReady(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,12040+i)))return 1;
    return 0;
}
bool ConsumeThrust(CCharacter* owner,CSpellInstance* cast)
{
    if(!cast || cast->GetID()!=1204 || !Learned(owner,1204))return false;
    if(owner->GetCoolDown().IsDisabled()){SyncThrust(owner);return true;}
    const int maximum=cast->GetRuneSlot()==1?3:2;int available=-1,tail=0;
    for(int i=0;i<3;++i)
    {
        const int remaining=g_Max(0,owner->GetCoolDown().GetRemainFrm(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,12040+i)));
        if(i<maximum && !remaining && available<0)available=i;
        tail=g_Max(tail,remaining);
    }
    if(available<0)return false;
    INT32 recharge=tail+cast->GetSelfCoolDownFrm();
    // Existing native cooldown persistence stores these timers; one recharge
    // every period, no fresh charges merely by logout/rune switching.
    owner->CCharacter::AddCooldown(MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,12040+available),recharge);
    SyncThrust(owner);return true;
}
void CastAccepted(CCharacter* owner,int spellID)
{
    if(!owner || spellID==1212)return;
    for(int id:{12120,12121,12122})while(CAuraInstance* state=owner->GetFirstAura(id))owner->RemoveAura(state,TRUE);
}
int SteedExit(CCharacter* owner)
{
    CAuraInstance* state=owner?owner->GetPendingAura():nullptr;
    if(!state || state->GetID()<12120 || state->GetID()>12122 || owner->IsDead())return mrcFalse;
    const int rune=state->GetID()-12120;
    ExtraParam exitParams=*state->GetExtraParam();
    if(rune==2)exitParams.m_nX[1]=-exitParams.m_nX[1];
    auto append=[&](int id,int ms){if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(id))owner->AppendAura(data,owner,owner->GetObjID(),&exitParams,CONVERT_TIME(ms),0,1212,state->GetSpellLevel());};
    append(12126+rune,10000);
    if(rune)append(12122+rune,5000);
    const UINT32 remaining=state->GetRemainFrm();
    if(remaining>CONVERT_TIME(5000) && remaining<=static_cast<UINT32>(CONVERT_TIME(state->GetExtraParam()->m_nX[0])))
    {
        INT32 delta=-CONVERT_TIME(g_Max(0,state->GetExtraParam()->m_nX[3]));
        owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL,1212),delta);
        if(CSpell* skill=Learned(owner,1212))for(int i=0;i<skill->GetData()->m_nCdGrpCount;++i)
        {
            delta=-CONVERT_TIME(g_Max(0,state->GetExtraParam()->m_nX[3]));
            owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_GROUP,skill->GetData()->m_CdGrp[i].m_nCdGrpID),delta);
        }
    }
    return mrcTrue;
}
bool SteedImmune(CCharacter* target,CCharacter* caster,int spellID)
{
    if(!target || !caster || caster->GetObjType()!=otRole)return false;
    if(spellID!=25340 && spellID!=20472 && spellID!=20473 && spellID!=20474)return false;
    return target->GetFirstAura(12120) || target->GetFirstAura(12121) || target->GetFirstAura(12122);
}
int Decay(CCharacter* owner)
{
    CAuraInstance* aura=owner?owner->GetPendingAura():nullptr;
    if(!aura || aura->GetID()!=12181)return mrcFalse;
    owner->ReduceAuraStack(aura,1);return mrcTrue;
}
int HolyMax(CCharacter* owner)
{
    if(!owner)return 0;int result=0;
    if(CAuraInstance* realm=owner->GetFirstAura(12070))result+=realm->GetExtraParam()->m_nX[0];
    if(CAuraInstance* dragon=owner->GetFirstAura(12181))result+=dragon->GetEffectValue();
    return g_Max(0,result);
}
void DamageApplied(CCharacter* source,CCharacter* target,int loss,bool attack)
{
    if(!source || !target || source==target || loss<=0)return;
    auto count=[&](CCharacter* owner,int counterID,int buffID,int increment,int threshold)
    {
        CSpell* skill=Learned(owner,1211);if(!skill || owner->IsDead())return;
        RefreshBlood(owner);CAuraInstance* counter=owner->GetFirstAura(counterID);if(!counter)return;
        INT32 previous=0;counter->GetExtraData(0,previous);
        const INT64 total=static_cast<INT64>(previous)+increment;threshold=g_Max(1,threshold);
        const int stacks=static_cast<int>(g_Min<INT64>(5,total/threshold));
        // Native ExtraData is write-once until explicitly reset.
        counter->ResetExtraData(0);counter->SetExtraData(0,static_cast<INT32>(total%threshold));
        if(stacks)Add(owner,owner,skill,buffID,skill->GetExParam()->m_nX[2],stacks);
    };
    if(CSpell* skill=Learned(source,1211))count(source,12110,12111,loss,skill->GetExParam()->m_nX[0]);
    if(attack)if(CSpell* skill=Learned(target,1211))count(target,12112,12114,1,skill->GetExParam()->m_nX[1]);
}
int Roar(CBullet* bullet,bool after)
{
    CCharacter* owner=bullet?CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID()):nullptr;
    CCharacter* target=bullet?bullet->GetTarget():nullptr;CSpell* skill=Learned(owner,1218);
    if(!skill || !target)return mrcFalse;
    const int rune=bullet->GetSpellRuneSlot();const ExtraParam* p=bullet->GetSpellExParam();
    if(!after)
    {
        const int distance=static_cast<int>(g_Max(g_Abs(owner->GetX()-target->GetX()),g_Abs(owner->GetY()-target->GetY()))/GRID_WIDTH);
        int flat=rune==3?p->m_nX[distance>=6?3:distance>=3?2:1]:p->m_nX[0];
        int coefficient=rune==3?p->m_nX[0]:p->m_nX[1];
        if(owner->GetFirstAura(12061) && target->GetObjType()==otNpc && !target->GetHostID())
            coefficient=rune==0?p->m_nX[2]:rune==2?p->m_nX[3]:cqyh::class_skill::Extra(1218,bullet->GetSpellLevel(),rune,5);
        bullet->SetX(flat+bullet->GetX()*coefficient/RATE_MAX);
        return mrcTrue;
    }
    if(bullet->GetEffectValue()<=0)return mrcFalse;
    Add(target,owner,skill,12180,2000);
    if(rune && owner->GetFirstAura(12060))
    {
        ExtraParam slow=*p;const int percent=rune==1?p->m_nX[3]:30;
        slow.m_nX[0]=((target->GetAttr(catWalkSpeed)*percent+99)/100)*63;
        slow.m_nX[1]=((target->GetAttr(catRunSpeed)*percent+99)/100)*63;
        if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(12182))
            target->AppendAura(data,owner,owner->GetObjID(),&slow,CONVERT_TIME(rune==1?p->m_nX[2]:2000),0,1218,skill->GetLevel());
    }
    return mrcTrue;
}
int CloudDamage(CBullet* bullet)
{
    CCharacter* owner=bullet?CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID()):nullptr;
    CCharacter* target=bullet?bullet->GetTarget():nullptr;
    if(!Learned(owner,1210) || !target)return mrcFalse;
    const ExtraParam* params=bullet->GetSpellExParam();
    const bool monster=target->GetObjType()==otNpc && !target->GetHostID();
    const int flat=bullet->GetSpellID()==1604 && monster?params->m_nX[2]:params->m_nX[1];
    bullet->SetX(flat+bullet->GetX()*params->m_nX[0]/RATE_MAX);return mrcTrue;
}
int Accurate(CCharacter* owner,CCharacter* target,int current)
{
    CSpell* skill=Learned(owner,1201);
    // WS gives no separate quantity for the monster-only accuracy rune.
    // Explicit rank-scaled reconstruction, private roll only; never player.
    if(skill && skill->GetRuneSlot()==2 && cqyh::class_skill::HasMonsterFamily(target,0,true))
        current+=skill->GetExParam()->m_nX[0]*10;
    return current;
}
void Incoming(CBullet* bullet)
{
    if(!bullet || bullet->GetEffectValue()<=0)return;
    CCharacter* target=bullet->GetTarget();
    CCharacter* caster=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    if(!target || !caster)return;
    if(bullet->GetSpellID()==1218 && target->GetFirstAura(12180))
        bullet->SetEffectValue(bullet->GetEffectValue()/2);
    for(int id=12090;id<=12093;++id)if(CAuraInstance* armor=target->GetFirstAura(id))
    {
        if(caster->GetObjType()==otNpc && caster->GetHostID()==0)
            bullet->SetEffectValue(bullet->GetEffectValue()*g_Max<INT64>(0,RATE_MAX+armor->GetExtraParam()->m_nX[2])/RATE_MAX);
        break;
    }
    const int attack=bullet->GetSpellAttr(satAttackType);
    if((attack==spatPhy || attack==spatStab || attack==spatArchery) && target->GetObjType()==otNpc && !target->GetHostID())
        if(CAuraInstance* exposed=target->GetFirstAura(12033))
            bullet->SetEffectValue(bullet->GetEffectValue()*(100+g_Max(0,exposed->GetExtraParam()->m_nX[0]))/100);
    if((attack!=spatPhy && attack!=spatStab) || g_Max(g_Abs(caster->GetX()-target->GetX()),g_Abs(caster->GetY()-target->GetY()))>GRID_WIDTH)return;
    // Reference C_01 marks only these Spear attacks as parryable. Proximity
    // alone must not turn a Roar/projectile/landing field into a melee attack.
    if(Learned(caster,1200))
        switch(bullet->GetSpellID())
        {
        case 1200:case 1204:case 1219:case 1600:case 1601:
        case 12140:case 12141:case 12142:case 12143:break;
        default:return;
        }
    if(caster->GetObjType()==otRole && static_cast<CRole*>(caster)->GetClass()==clsWarrior)
        switch(bullet->GetSpellID())
        {
        // Reference C_01 CanParry: ground fields, Heavenly dash and
        // enhanced-charge damage are not ordinary parryable sword hits.
        case 1030:case 1430:case 1431:case 1432:case 1433:case 1434:
        case 1435:case 1437:case 1451:case 10323:case 10362:
        case 14310:case 14311:case 14315:case 14317:break;
        default:return;
        }
    for(int id=12130;id<=12133;++id)if(CAuraInstance* stance=target->GetFirstAura(id))
    {
        bullet->SetEffectValue(bullet->GetEffectValue()*g_Min<INT64>(RATE_MAX,g_Max(0,stance->GetExtraParam()->m_nX[1]))/RATE_MAX);
        if(id==12132)target->ChangeHp(stance->GetExtraParam()->m_nX[2],cdrSpell);
        break;
    }
}
int OnHit(CBullet* bullet,int family)
{
    if(!bullet || (family!=1201 && bullet->GetEffectValue()<=0))return mrcFalse;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    CSpell* skill=Learned(owner,family==12103?1210:family);
    if(!skill || !target || owner->IsDead())return mrcFalse;
    const int rune=skill->GetRuneSlot();
    if(family==1203)
    {
        if(bullet->GetSpellID()!=1600 && bullet->GetSpellID()!=1601)return mrcFalse;
        if(rune==1 && g_Random(RATE_MAX)<cqyh::class_skill::Extra(bullet->GetSpellID(),bullet->GetSpellLevel(),rune,5))
        {
            ExtraParam p=*bullet->GetSpellExParam();p.m_nX[0]=p.m_nX[2];
            if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(12032))target->AppendAura(data,owner,owner->GetObjID(),&p,CONVERT_TIME(5000),0,1203,skill->GetLevel());
        }
        if(rune==2 && target->GetObjType()==otNpc && !target->GetHostID())
        {
            ExtraParam p=*bullet->GetSpellExParam();p.m_nX[0]=p.m_nX[2];
            if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(12033))target->AppendAura(data,owner,owner->GetObjID(),&p,CONVERT_TIME(5000),0,1203,skill->GetLevel());
        }
        return mrcTrue;
    }
    if(family==1204)
        return rune==2 && Add(owner,owner,skill,12045,skill->GetExParam()->m_nX[2])?mrcTrue:mrcFalse;
    if(family==1208)
    {
        if(bullet->GetSpellID()!=1602)return mrcFalse;
        if(rune==1 && !target->IsDead())
        {
            CSpell* hook=Learned(owner,1205);if(!hook)return mrcFalse;
            const int id=Owned(target,12051,owner->GetObjID())?12051:12050;
            Add(target,owner,hook,id,5000);
        }
        if(rune==3)
            if(CSpell* child=CSpellConfig::GetInstance().FindSpellTemplate(12080,skill->GetLevel(),0))
                return owner->CastInstantSpell(owner,child,target,target->GetX(),target->GetY(),target->GetZ())==errSuccess?mrcTrue:mrcFalse;
        return mrcTrue;
    }
    if(family==1210 || family==12103)
    {
        if(target->IsDead())return mrcFalse;
        if(family==12103)
        {
            ExtraParam slow=*skill->GetExParam();slow.m_nX[0]=188;slow.m_nX[1]=188;
            if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(12182))target->AppendAura(data,owner,owner->GetObjID(),&slow,CONVERT_TIME(2000),0,1210,skill->GetLevel());
        }
        if(bullet->GetSpellID()==1604 && target->GetObjType()==otNpc && !target->GetHostID() && cqyh::class_skill::NpcQuality(target)<6)Add(target,owner,skill,49160,3000);
        if(rune==2)
        {
            if(CAuraInstance* old=Owned(target,12103,owner->GetObjID()))target->RemoveAura(old,TRUE);
            ExtraParam p=*skill->GetExParam();p.m_nX[0]=-g_Min(g_Max(0,target->GetAttr(catAgility)),skill->GetLevel()+2);
            if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(12103))target->AppendAura(data,owner,owner->GetObjID(),&p,CONVERT_TIME(5000),0,1210,skill->GetLevel());
        }
        return mrcTrue;
    }
    if(family==1304)
    {
        if(bullet->GetSpellID()!=1204)return mrcFalse;
        if(CAuraInstance* old=Owned(target,13040,owner->GetObjID()))target->RemoveAura(old,TRUE);
        ExtraParam params=*skill->GetExParam();
        const int low=target->GetAttr(catPhyDef),high=target->GetAttr(catMaxPhyDef);
        const int rate=g_Max<INT64>(0,RATE_MAX+params.m_nX[0]),flat=params.m_nX[1];
        params.m_nX[0]=g_Max(0,(low+flat)*rate/static_cast<int>(RATE_MAX))-low;
        params.m_nX[1]=g_Max(0,(high+flat)*rate/static_cast<int>(RATE_MAX))-high;
        if(CAura* data=CSpellConfig::GetInstance().FindAuraTemplate(13040))
            return target->AppendAura(data,owner,owner->GetObjID(),&params,CONVERT_TIME(3000),0,1304,skill->GetLevel())?mrcTrue:mrcFalse;
        return mrcFalse;
    }
    if(family==1214)
    {
        const int attack=bullet->GetSpellID();
        if(attack!=1200 && attack!=1600 && attack!=1601)return mrcFalse;
        const UINT32 main=static_cast<CRole*>(owner)->GetClientUploadTargetID();
        if(main && main!=target->GetObjID())return mrcFalse;
        CAuraInstance* state=Owned(owner,12140+rune,owner->GetObjID());
        if(!state)return mrcFalse;
        const UINT32 event=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1214);
        if(!owner->GetCoolDown().CheckReady(event))return mrcFalse;
        CSpell* child=CSpellConfig::GetInstance().FindSpellTemplate(12140+rune,skill->GetLevel(),0);
        if(!child)return mrcFalse;
        INT32 interval=1;owner->AddCooldown(event,interval);
        owner->ReduceAuraStack(state,1);
        if(owner->CastInstantSpell(owner,child,target,target->GetX(),target->GetY(),target->GetZ())!=errSuccess)return mrcFalse;
        if(rune==2 && !target->IsDead())
        {
            CAuraInstance* wound=Owned(target,12050,owner->GetObjID());
            if(!wound)wound=Owned(target,12051,owner->GetObjID());
            if(wound && wound->GetStackCount()>=5)
            {
                target->RemoveAura(wound,TRUE);
                if(CSpell* burst=CSpellConfig::GetInstance().FindSpellTemplate(12144,skill->GetLevel(),0))
                    owner->CastInstantSpell(owner,burst,target,target->GetX(),target->GetY(),target->GetZ());
            }
        }
        if(rune==3 && g_Random(RATE_MAX)<child->GetExParam()->m_nX[2])
        {
            INT32 delta=-CONVERT_TIME(2000);owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL,1214),delta);
            for(int i=0;i<skill->GetData()->m_nCdGrpCount;++i)
            {delta=-CONVERT_TIME(2000);owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_GROUP,skill->GetData()->m_CdGrp[i].m_nCdGrpID),delta);}
        }
        return mrcTrue;
    }
    if(family==1201)
    {
        if(bullet->GetBulletType()!=betDamage || rune!=1 || target->GetHp()<=0 || !cqyh::class_skill::HasMonsterFamily(target,0,true)
            || cqyh::class_skill::NpcQuality(target)>=6 || g_Random(RATE_MAX)>=skill->GetExParam()->m_nX[1])return mrcFalse;
        bullet->SetEffectValue(target->GetHp());return mrcTrue;
    }
    if(family!=1205 || target->IsDead())return mrcFalse;
    const int wound=rune==2?12051:12050;
    if(g_Random(RATE_MAX)<skill->GetExParam()->m_nX[0])
    {
        int stacks=1;
        CSpell* enhanced=Learned(owner,1305);
        if(enhanced && !owner->GetFirstAura(13050) && g_Random(RATE_MAX)<enhanced->GetExParam()->m_nX[2])
        {
            stacks=2;Add(owner,owner,enhanced,13050,5000);
        }
        if(CAuraInstance* previous=Owned(target,wound==12050?12051:12050,owner->GetObjID()))
        {
            stacks=g_Min(5,previous->GetStackCount()+stacks);target->RemoveAura(previous,TRUE);
        }
        Add(target,owner,skill,wound,skill->GetExParam()->m_nX[1],stacks);
    }
    CAuraInstance* state=Owned(target,12050,owner->GetObjID());
    if(!state)state=Owned(target,12051,owner->GetObjID());
    const UINT32 event=MakeCoolDownID(COOLDOWN_SPELL_EVENT_TRIGGER,1205);
    if(rune==4 && target->GetObjType()==otRole && state && state->GetStackCount()>=5 && owner->GetCoolDown().CheckReady(event))
    {
        INT32 interval=CONVERT_TIME(1000);owner->AddCooldown(event,interval);
        owner->ChangeHp(skill->GetExParam()->m_nX[2],cdrSpell);Add(owner,owner,skill,12052,1000);
    }
    return state?mrcTrue:mrcFalse;
}
void Outgoing(CBullet* bullet)
{
    if(!bullet || bullet->GetEffectValue()<=0)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();CSpell* skill=Learned(owner,1305);
    if(!skill || !target || owner->GetFirstAura(13051))return;
    CAuraInstance* wound=Owned(target,12050,owner->GetObjID());
    if(!wound)wound=Owned(target,12051,owner->GetObjID());
    if(!wound || wound->GetStackCount()<5 || g_Random(RATE_MAX)>=skill->GetExParam()->m_nX[2])return;
    // NativeX2flat andX3chance interpretation; area bonus is halved.
    bullet->SetEffectValue(bullet->GetEffectValue()+skill->GetExParam()->m_nX[1]/(bullet->GetSpellAttr(satMaxTargetCount)>1?2:1));
    Add(owner,owner,skill,13051,1000);
}
void OnLethalDamage(CBullet* bullet)
{
    if(!bullet || bullet->GetSpellID()==1200)return;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(bullet->GetCasterID());
    CCharacter* target=bullet->GetTarget();
    if(bullet->GetSpellID()==1602 && bullet->GetSpellRuneSlot()==2 && target && target->IsDead() && target->GetHp()<=0)
        if(CSpell* dragon=Learned(owner,1208))
        {
            const int ms=g_Max(0,bullet->GetSpellExParam()->m_nX[2]);
            INT32 delta=-CONVERT_TIME(ms);owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_SPELL,1208),delta);
            for(int i=0;i<dragon->GetData()->m_nCdGrpCount;++i)
            {delta=-CONVERT_TIME(ms);owner->ChangeCooldown(MakeCoolDownID(COOLDOWN_GROUP,dragon->GetData()->m_CdGrp[i].m_nCdGrpID),delta);}
        }
    CSpell* skill=Learned(owner,1201);
    if(!skill || owner->IsDead() || skill->GetRuneSlot()!=3 || !target || !target->IsDead() || target->GetHp()>0)return;
    if(g_Random(RATE_MAX)<skill->GetExParam()->m_nX[2])owner->ChangeHp(skill->GetExParam()->m_nX[1],cdrSpell);
}
}}
