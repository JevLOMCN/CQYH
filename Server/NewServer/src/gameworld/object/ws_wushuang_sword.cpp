#include "stdafx.h"
#include "ws_wushuang_sword.h"
#include "ws_wushuang_sword_nodes.generated.h"
#include "role.h"
#include "npc.h"
#include "npc_data.h"
#include "npc_pattern.h"
#include "region.h"
#include "scene.h"
#include "game_world.h"
#include "spell_config.h"
#include "spell.h"
#include "spell_bullet.h"
#include "spell_instance.h"
#include "ai_processor.h"
#include "quest_list.h"
#include "aura.h"
#include "aura_instance.h"
#include <array>
#include <map>
#include <string>
#include <sstream>
#include <fstream>
#include <vector>
#include <algorithm>

namespace cqyh::wushuang_sword {
namespace {
struct Settings {bool valid=false;int enabled=0,growth=0,lifetime=0,halfChance=0,halfRadius=0,halfTargets=0,fullChance=0,fullRadius=0,fullTargets=0,defense=0,defenseMs=0,share=0;};
const Settings& Config(){
    static const Settings c=[](){Settings c;std::ifstream f(std::string(CGameWorld::GetInstance().GetConfigPath())+"/setting/ws_wushuang_sword.txt");std::string line,key,extra;unsigned seen=0;
        if(!f){ERR("WP sword configuration missing; summon disabled");return c;}
        while(std::getline(f,line)){if(line.empty()||line[0]=='#')continue;std::istringstream s(line);if(!(s>>key))continue;int v=0;unsigned bit=0;int* out=nullptr;
            if(key=="Enabled"){bit=1;out=&c.enabled;}else if(key=="GrowthPerLevelBP"){bit=2;out=&c.growth;}else if(key=="LifetimeMs"){bit=4;out=&c.lifetime;}
            else if(key=="HalfChanceBP"){bit=8;out=&c.halfChance;}else if(key=="HalfRadiusGrids"){bit=16;out=&c.halfRadius;}else if(key=="HalfTargets"){bit=32;out=&c.halfTargets;}
            else if(key=="FullChanceBP"){bit=64;out=&c.fullChance;}else if(key=="FullRadiusGrids"){bit=128;out=&c.fullRadius;}else if(key=="FullTargets"){bit=256;out=&c.fullTargets;}
            else if(key=="DefenseFlat"){bit=512;out=&c.defense;}else if(key=="DefenseDurationMs"){bit=1024;out=&c.defenseMs;}else if(key=="ShareBP"){bit=2048;out=&c.share;}
            else {ERR("WP sword unknown configuration key; summon disabled");return Settings{};}
            if(seen&bit||!(s>>v)||s>>extra){ERR("WP sword malformed configuration; summon disabled");return Settings{};}*out=v;seen|=bit;
        }
        if(seen!=4095||c.enabled<0||c.enabled>1||c.growth<0||c.growth>10000||c.lifetime<1000||c.lifetime>3600000||c.halfChance<0||c.halfChance>10000||c.fullChance<0||c.fullChance>10000||c.halfRadius<1||c.halfRadius>10||c.fullRadius<1||c.fullRadius>10||c.halfTargets<1||c.halfTargets>32||c.fullTargets<1||c.fullTargets>32||c.defense<0||c.defense>10000||c.defenseMs<1000||c.defenseMs>60000||c.share<0||c.share>10000){ERR("WP sword invalid bounds; summon disabled");return Settings{};}
        c.valid=true;return c;
    }();return c;
}
struct State {CRole* owner{};unsigned session{};CNpc* pet{};unsigned petID{};CScene* scene{};int level=0;INT64 expires=0,next=0,nextScan=0,nextMove=0;unsigned target{};INT64 moveX=0,moveY=0;};
struct Debuff {CRole* owner{};unsigned session{};CCharacter* target{};unsigned targetID{},instance{},petID{};CScene* scene{};};
// Process-lifetime registries avoid cross-TU destructor order during shutdown.
auto& states=*new std::map<unsigned,State>();
auto& debuffs=*new std::vector<Debuff>();
bool Owner(const State& s){return s.owner&&CGameWorld::GetInstance().FindValidRole(s.owner->GetObjID())==s.owner&&s.owner->GetSessionID()==s.session&&s.owner->GetState()==rsPlaying&&!s.owner->IsLoading()&&!s.owner->IsDead()&&s.owner->GetScene()==s.scene;}
CNpc* Pet(const State& s){auto* p=CGameWorld::GetInstance().FindNpc(s.petID);return p==s.pet&&p&&p->GetHostID()==s.owner->GetObjID()&&p->GetScene()==s.scene&&!p->IsDeleteSelf()&&!p->IsDead()&&p->GetHp()>0?p:nullptr;}
void ClearDebuffs(CRole* owner){
    std::vector<Debuff> remove;for(auto i=debuffs.begin();i!=debuffs.end();)if(i->owner==owner){remove.push_back(*i);i=debuffs.erase(i);}else ++i;
    for(const auto& d:remove){auto* t=CGameWorld::GetInstance().FindValidCharacter(d.targetID);if(t!=d.target||!t||t->GetScene()!=d.scene)continue;auto* a=t->GetAura(d.instance);if(a&&a->GetID()==48900&&a->GetFromObjID()==d.petID)t->RemoveAura(a,FALSE);}
}
void Remove(CRole* owner){if(!owner)return;const auto i=states.find(owner->GetObjID());State s{};bool found=false;if(i!=states.end()&&i->second.owner==owner){s=i->second;found=true;states.erase(i);}ClearDebuffs(owner);if(found)if(auto* pet=CGameWorld::GetInstance().FindNpc(s.petID);pet==s.pet&&pet&&pet->GetHostID()==owner->GetObjID()&&!pet->IsDeleteSelf())pet->DeleteSelf();}
bool Enemy(const State& s,CNpc* p,CCharacter* t,CSpell* attack){
    if(!t||!attack||t==p||t==s.owner||t->IsDead()||t->IsDeleteSelf()||t->GetScene()!=s.scene||!s.owner->CanAttack(t))return false;
    if(g_Abs(t->GetX()-s.owner->GetX())>20*GRID_WIDTH||g_Abs(t->GetY()-s.owner->GetY())>20*GRID_WIDTH)return false;
    return p->CheckTarget(t,attack->GetAttr(satTargetObjType),attack->GetAttr(satTargetRelationship),attack->GetAttr(satTargetStance),attack->GetAttr(satTargetDeadLimit),attack->GetAttr(satTargetCheckNode))==errSuccess;
}
void CleanupDebuffs(CRole* owner){for(auto i=debuffs.begin();i!=debuffs.end();){if(i->owner!=owner){++i;continue;}auto* t=CGameWorld::GetInstance().FindValidCharacter(i->targetID);auto* a=t==i->target&&t&&t->GetScene()==i->scene?t->GetAura(i->instance):nullptr;if(!a||a->NeedRemove()||a->GetID()!=48900||a->GetFromObjID()!=i->petID)i=debuffs.erase(i);else ++i;}}
}
bool Ready(){
    const auto& c=Config();if(!c.valid||!c.enabled)return false;
    for(int id:{2499,2956,2957,2958}){const auto* n=CDataManager<NPC_DATA>::GetInstance().GetData(id);if(!n||n->nPatternID!=2499||n->nAIID!=data::AI||n->bProfit)return false;}
    for(int id:{4890,48900,48901,48902}){auto* s=CSpellConfig::GetInstance().FindSpellTemplate(id,1,0);if(!s||s->GetAttr(satOnCast)!=data::Scan||s->GetAttr(satAfterEffect)!=data::Bullet||s->GetAttr(satAttackType)!=spatPhy)return false;}
    const auto* p=CDataManager<NPC_PATTERN_DATA>::GetInstance().GetData(2499);if(!p||p->nAttrListA[catMaxHp]<=0)return false;
    auto* a=CSpellConfig::GetInstance().FindAuraTemplate(48900);return a&&a->GetAttr(aatOnAppend)==data::Defense;
}
bool Cast(CRole* role,int level){
    if(!Ready()||!role||level<1||level>30||role->GetState()!=rsPlaying||role->IsLoading()||role->IsDead()||!role->GetScene()||!role->GetQuestList().IsQuestCompleted(2008))return false;
    const auto& c=Config();auto* scene=role->GetScene();CNpc* pet=nullptr;const int id=level>=30?2958:level>=20?2957:level>=10?2956:2499;
    for(int offset=0;offset<8&&!pet;++offset){const int d=(role->GetFaceDirection()*8/MAX_DIRECTION_COUNT+offset)%8;const auto x=role->GetX()+g_nAdjacentX[d]*GRID_WIDTH,y=role->GetY()+g_nAdjacentY[d]*GRID_WIDTH;const ZONE_DATA* z=nullptr;const GRID_DATA* g=nullptr;if(!scene->GetLowerGrid(x,y,role->GetZ()+GRID_WIDTH,z,g)||!g||g->bBlockMove||g->bOutOfPoly)continue;pet=scene->SpawnNpc(id,x,y,g->uHighLayer*GRID_LAYER_HEIGHT,role->GetFaceDirection(),role->GetObjID(),nullptr);}
    if(!pet)return false;
    pet->SetIsSummoned(TRUE);pet->SetGenerateDrop(FALSE);pet->SetHighestSpellLevel(1);
    // JumpToHost uses the processor follow ID, not the NPC ownership field.
    if(auto* ai=pet->GetAIProcessor())ai->SetFollowParam(role->GetObjID(),0,-GRID_WIDTH,TRUE);
    if(pet->GetHostID()!=role->GetObjID() || !pet->GetSpellBook().GetMainSpell(48902)){
        pet->DeleteSelf();return false;
    }
    const INT64 factor=10000+INT64(level-1)*c.growth;
    for(int a:{catPhyAtk,catMaxPhyAtk,catPhyDef,catMaxPhyDef,catMagDef,catMaxMagDef,catMaxHp}){const INT64 value=INT64(pet->GetAttrList().GetAttrA(a))*factor/10000;pet->GetAttrList().SetAttrA(pet,a,int((std::min)(value,INT64(2000000000))));}
    pet->ChangeHp(pet->GetAttr(catMaxHp)-pet->GetHp(),cdrRecovery);
    pet->GetAttrList().SetAttrA(pet,catWalkSpeed,role->GetAttr(catWalkSpeed));pet->GetAttrList().SetAttrA(pet,catRunSpeed,role->GetAttr(catRunSpeed));pet->SetCanRun(TRUE);pet->SetAlwaysRun(TRUE);
    // Admit the replacement only after a real, walkable, native spawn succeeds.
    Remove(role);const INT64 now=CGameWorld::GetInstance().GetGameFrame();states[role->GetObjID()]={role,role->GetSessionID(),pet,pet->GetObjID(),scene,level,now+CONVERT_TIME(c.lifetime),now,now,now,0,0,0};
    return true;
}
void Forget(CRole* role){Remove(role);}
void Tick(CRole* role){
    if(!role)return;auto i=states.find(role->GetObjID());if(i==states.end()||i->second.owner!=role)return;State s=i->second;auto* pet=Pet(s);const INT64 now=CGameWorld::GetInstance().GetGameFrame();
    if(!Owner(s)||!pet||now>=s.expires){Remove(role);return;}
    if(now<s.next)return;i->second.next=now+CONVERT_TIME(250);CleanupDebuffs(role);
    auto* base=pet->GetSpellBook().GetMainSpell(48902);if(!base){Remove(role);return;}
    if(!pet->GetRegion())return; // A same-scene relocation may be between regions.
    if(g_Abs(pet->GetX()-role->GetX())>20*GRID_WIDTH||g_Abs(pet->GetY()-role->GetY())>20*GRID_WIDTH){
        i->second.target=0;
        if(now>=s.nextMove&&!pet->IsCasting()&&pet->GetAIProcessor()){
            i->second.nextMove=now+CONVERT_TIME(500);
            pet->GetAIProcessor()->JumpToHost();
        }
        return;
    }
    if(role->GetPetState()==psIdle){i->second.target=0;if(!pet->IsCasting()&&pet->CanActiveMove()&&pet->GetMoveState()!=CMS_STAND)pet->Stand(FALSE);return;}
    CCharacter* target=nullptr;if(role->GetLastTargetTimer()+TARGET_WASHOUT_TIME>=CGameWorld::GetInstance().GetGameTime())target=CGameWorld::GetInstance().FindValidCharacter(role->GetLastTargetID());
    if(!Enemy(s,pet,target,base))target=CGameWorld::GetInstance().FindValidCharacter(s.target);if(!Enemy(s,pet,target,base))target=nullptr;
    if(!target&&now>=s.nextScan){i->second.nextScan=now+CONVERT_TIME(500);INT64 nearest=INT64(8*GRID_WIDTH)*8*GRID_WIDTH;auto visit=[&](CNpc* t)->BOOL{if(!t||t->GetHostID()||t->IsPet()||t->IsSummoned()||t->NeverBeHit()||!Enemy(s,pet,t,base))return TRUE;const auto dx=t->GetX()-pet->GetX(),dy=t->GetY()-pet->GetY();const INT64 distance=dx*dx+dy*dy;if(distance<=nearest){nearest=distance;target=t;}return TRUE;};auto region=[&](CRegion* r)->BOOL{return r->TraverseNpc(visit);};pet->GetRegion()->Traverse9Region(region);}
    i->second.target=target?target->GetObjID():0;if(pet->IsCasting()||pet->GetPendingSpell())return;
    if(target){
        const auto& c=Config();int spellID=48902,mode=0;
        // Roll only at melee distance. Self-centred full moon must not
        // replace pursuit with an empty attack on the caster's own square.
        const bool adjacent=g_Abs(target->GetX()/GRID_WIDTH-pet->GetX()/GRID_WIDTH)<=1 &&
                            g_Abs(target->GetY()/GRID_WIDTH-pet->GetY()/GRID_WIDTH)<=1;
        if(adjacent&&s.level>=30&&g_Random(10000)<c.fullChance){spellID=48901;mode=2;}else if(adjacent&&s.level>=10&&s.level<30&&g_Random(10000)<c.halfChance){spellID=48900;mode=1;}
        auto* original=pet->GetSpellBook().GetMainSpell(spellID);if(!original)return;CSpellCopy copy;original->CopyTo(&copy);
        // The client plays 4890 during wind-up and the selected child on impact.
        auto* action=CSpellConfig::GetInstance().FindSpellTemplate(4890,1,0);
        if(!action)return;
        copy.SetAttr(satPrepareTimeMin,action->GetAttr(satPrepareTimeMin));
        copy.SetAttr(satPrepareType,action->GetAttr(satPrepareType));
        copy.SetAttr(satLockType,mode==2?spltSelfPos:spltObject);
        if(mode){
            // Client 48900: U grid; 48901: odd-width rectangle on self.
            copy.SetAttr(satRangeType,mode==1?sprtGridU:sprtGridRect);
            copy.SetAttr(satRangeParam1,mode==1?c.halfRadius:2*c.fullRadius+1);
            copy.SetAttr(satRangeParam2,0);copy.SetAttr(satRangeParam3,0);
            copy.SetAttr(satMaxTargetCount,mode==1?c.halfTargets:c.fullTargets);
        }
        pet->RotateTo(g_GetDirection(pet->GetX(),pet->GetY(),target->GetX(),target->GetY()),0);
        const int result=mode==2 ? pet->CastSpell(&copy,nullptr,pet->GetX(),pet->GetY(),pet->GetZ())
                                 : pet->CastSpell(&copy,target,target->GetX(),target->GetY(),target->GetZ());
        if((result==errSpellOutOfRange||result==errSpellObstacled)&&pet->CanActiveMove()&&now>=s.nextMove){const bool moving=pet->GetMoveState()==CMS_RUN||pet->GetMoveState()==CMS_WALK||pet->GetMoveState()==CMS_MOVE;if(!moving||target->GetX()/GRID_WIDTH!=s.moveX/GRID_WIDTH||target->GetY()/GRID_WIDTH!=s.moveY/GRID_WIDTH)pet->MoveTo(target->GetX(),target->GetY());if(auto again=states.find(role->GetObjID());again!=states.end()&&again->second.petID==s.petID){again->second.moveX=target->GetX();again->second.moveY=target->GetY();again->second.nextMove=now+CONVERT_TIME(500);}}
    }else if(g_Abs(pet->GetX()-role->GetX())>2*GRID_WIDTH||g_Abs(pet->GetY()-role->GetY())>2*GRID_WIDTH){
        if(pet->CanActiveMove()&&now>=s.nextMove){const bool moving=pet->GetMoveState()==CMS_RUN||pet->GetMoveState()==CMS_WALK||pet->GetMoveState()==CMS_MOVE;if(!moving||role->GetX()/GRID_WIDTH!=s.moveX/GRID_WIDTH||role->GetY()/GRID_WIDTH!=s.moveY/GRID_WIDTH)pet->MoveTo(role->GetX(),role->GetY());i->second.moveX=role->GetX();i->second.moveY=role->GetY();i->second.nextMove=now+CONVERT_TIME(500);}
    }
}
void Applied(CBullet* bullet,CCharacter* caster,int actualDamage){
    if(!bullet||!caster||caster->GetObjType()!=otNpc||actualDamage<=0||bullet->GetBulletType()!=betDamage)return;
    const int id=bullet->GetSpellID();if(id!=4890&&id!=48900&&id!=48901&&id!=48902)return;
    auto* pet=static_cast<CNpc*>(caster);auto* owner=CGameWorld::GetInstance().FindValidRole(pet->GetHostID());if(!owner)return;auto i=states.find(owner->GetObjID());if(i==states.end()||i->second.owner!=owner||i->second.level<20||Pet(i->second)!=pet||!Owner(i->second))return;
    auto* target=bullet->GetTarget();const auto& c=Config();if(!target||target->IsDead()||target->GetScene()!=pet->GetScene()||!owner->CanAttack(target)||!c.defense)return;
    auto* source=CSpellConfig::GetInstance().FindAuraTemplate(48900);if(!source)return;CAura local;source->CopyTo(&local);local.SetAttr(aatDuration,c.defenseMs);local.SetAttr(aatInterval,c.defenseMs);local.SetAttr(aatSaveToDB,0);ExtraParam ex{};ex.m_nX[0]=-c.defense;
    auto* aura=target->AppendAura(&local,pet,pet->GetObjID(),&ex,CONVERT_TIME(c.defenseMs),1,4890,1);if(!aura)return;
    // Native substitute/refresh policy rolls back the previous exact amount.
    CleanupDebuffs(owner);const auto present=std::find_if(debuffs.begin(),debuffs.end(),[&](const Debuff& d){return d.targetID==target->GetObjID()&&d.instance==aura->GetInstanceID();});if(present==debuffs.end())debuffs.push_back({owner,owner->GetSessionID(),target,target->GetObjID(),aura->GetInstanceID(),pet->GetObjID(),target->GetScene()});
}
int Incoming(CRole* role,int damage){
    if(!role||damage<=0)return damage;auto i=states.find(role->GetObjID());if(i==states.end()||i->second.owner!=role||i->second.level<30||!Owner(i->second))return damage;const State s=i->second;auto* pet=Pet(s);if(!pet||CGameWorld::GetInstance().GetGameFrame()>=s.expires)return damage;
    const int wanted=int(INT64(damage)*Config().share/10000);const int share=(std::min)(wanted,pet->GetHp());if(share<=0)return damage;const int taken=pet->ChangeHp(-share,cdrSpell);const int actual=(std::clamp)(taken,0,share);if(pet->IsDead()||pet->GetHp()<=0)Remove(role);return damage-actual;
}
}
