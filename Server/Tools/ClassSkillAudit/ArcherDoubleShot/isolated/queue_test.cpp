
#include <cstdint>
#include <map>
#include <vector>
#include <cstdio>
#include "archer_double_shot.h"
#include "double_shot_policy.h"
using UINT32=std::uint32_t;
enum {otRole=0,otNpc=1,clsArcher=3};
class CSpell {public:int id,rank;int GetID(){return id;}int GetLevel(){return rank;}};
struct Call {UINT32 owner,target,frame;int spell,rank;};
static std::vector<Call> calls;
static UINT32 frame=0;
class CCharacter {public:
    UINT32 id;bool dead=false;int type=otRole;const void* scene=(void*)1;
    bool IsDead(){return dead;}int GetObjType(){return type;}UINT32 GetObjID(){return id;}
    const void* GetScene(){return scene;}int GetX(){return 64;}int GetY(){return 64;}int GetZ(){return 0;}
    int CastInstantSpell(CCharacter*,CSpell* s,CCharacter* t,int,int,int){calls.push_back({id,t->id,frame,s->id,s->rank});return 1;}
};
struct CRole:CCharacter {int job=clsArcher;int GetClass(){return job;}};
class CBullet {public:int root;UINT32 owner;CCharacter* target;int GetSpellID(){return root;}UINT32 GetCasterID(){return owner;}CCharacter* GetTarget(){return target;}};
struct CGameWorld {
    std::map<UINT32,CCharacter*> actors;
    static CGameWorld& GetInstance(){static CGameWorld w;return w;}
    UINT32 GetGameFrame(){return frame;}
    CCharacter* FindValidCharacter(UINT32 id){auto i=actors.find(id);return i==actors.end()?nullptr:i->second;}
};
struct CSpellConfig {
    std::vector<CSpell> spells;
    static CSpellConfig& GetInstance(){static CSpellConfig c;return c;}
    CSpell* FindTriggeredSpellTemplate(int id,int rank,int){for(auto& s:spells)if(s.id==id&&s.rank==rank)return &s;return nullptr;}
};

namespace cqyh { namespace archer_double_shot {
#ifndef _ROBOT
namespace {
struct Shot
{
    UINT32 target;
    UINT32 due;
    const void* scene;
    int skill;
    int rank;
};
using Queue=std::map<UINT32,std::vector<Shot>>;
Queue& Pending(){static Queue pending;return pending;}
bool Archer(CCharacter* owner)
{
    return owner && owner->GetObjType()==otRole
        && static_cast<CRole*>(owner)->GetClass()==clsArcher;
}
}

bool TryQueue(CBullet* source,CSpell* child)
{
    if(!source || !child || !IsSecondArrow(source->GetSpellID(),child->GetID()))return false;
    CCharacter* owner=CGameWorld::GetInstance().FindValidCharacter(source->GetCasterID());
    if(!Archer(owner))return false; // Preserve every unrelated native subspell.
    CCharacter* target=source->GetTarget();
    if(owner->IsDead() || !target || target->IsDead() || !owner->GetScene()
        || owner->GetScene()!=target->GetScene())return true;
    Pending()[owner->GetObjID()].push_back({target->GetObjID(),
        static_cast<UINT32>(CGameWorld::GetInstance().GetGameFrame())+DelayFrames,owner->GetScene(),
        child->GetID(),child->GetLevel()});
    return true;
}

void Tick(CCharacter* owner)
{
    if(!Archer(owner))return;
    auto it=Pending().find(owner->GetObjID());
    if(it==Pending().end())return;
    const UINT32 now=static_cast<UINT32>(CGameWorld::GetInstance().GetGameFrame());
    std::vector<Shot> due;
    auto& shots=it->second;
    for(auto shot=shots.begin();shot!=shots.end();)
    {
        if(owner->IsDead() || owner->GetScene()!=shot->scene)
            shot=shots.erase(shot);
        else if(Ready(now,shot->due))
        {due.push_back(*shot);shot=shots.erase(shot);}
        else ++shot;
    }
    if(shots.empty())Pending().erase(it);
    // Remove jobs before dispatch: reentrant native events cannot duplicate a shot.
    for(const Shot& shot:due)
    {
        CCharacter* target=CGameWorld::GetInstance().FindValidCharacter(shot.target);
        if(owner->IsDead() || !target || target->IsDead() || owner->GetScene()!=shot.scene
            || target->GetScene()!=owner->GetScene())continue;
        CSpell* spell=CSpellConfig::GetInstance().FindTriggeredSpellTemplate(shot.skill,shot.rank,0);
        if(!spell)continue;
        // Native preparation + Cast notification + target-bearing real bullet.
        // Never add HP changes, fabricate a second hit, or replace an active cast.
        owner->CastInstantSpell(owner,spell,target,target->GetX(),target->GetY(),target->GetZ());
    }
}

void Cancel(CCharacter* owner)
{if(owner)Pending().erase(owner->GetObjID());}
#else
bool TryQueue(CBullet*,CSpell*){return false;}
void Tick(CCharacter*){}
void Cancel(CCharacter*){}
#endif
}}
int main(){int checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line%d\n",__LINE__);return 1;}}while(0)
using namespace cqyh::archer_double_shot;
CRole owner,target,other;owner.id=1;target.id=2;other.id=3;
auto& world=CGameWorld::GetInstance();world.actors={{1,&owner},{2,&target},{3,&other}};
auto& config=CSpellConfig::GetInstance();
for(int child=20430;child<=20433;++child)for(int rank=0;rank<4;++rank)config.spells.push_back({child,rank});
for(int child=20430;child<=20433;++child)for(int rank=0;rank<4;++rank){
    Cancel(&owner);calls.clear();frame=100;CBullet hit{2041,1,&target};CSpell s{child,rank};
    CHECK(TryQueue(&hit,&s));CHECK(calls.empty());
    for(frame=100;frame<100+DelayFrames;++frame){Tick(&owner);CHECK(calls.empty());}
    Tick(&owner);CHECK(calls.size()==1);CHECK(calls[0].frame==100+DelayFrames);
    CHECK(calls[0].owner==1&&calls[0].target==2&&calls[0].spell==child&&calls[0].rank==rank);
    Tick(&owner);++frame;Tick(&owner);CHECK(calls.size()==1);
}
CSpell s{20430,0};CBullet hit{2041,1,&target};
for(int mode=0;mode<5;++mode){
    calls.clear();frame=200;CHECK(TryQueue(&hit,&s));
    if(mode==0)Cancel(&owner);if(mode==1)owner.dead=true;if(mode==2)target.dead=true;
    if(mode==3)owner.scene=(void*)2;if(mode==4)world.actors.erase(2);
    frame=203;Tick(&owner);CHECK(calls.empty());Cancel(&owner);
    owner.dead=target.dead=false;owner.scene=(void*)1;world.actors[2]=&target;
    // UnInit/cancel prevents a later live object at this owner's ID inheriting work.
    frame=210;Tick(&owner);CHECK(calls.empty());
}
calls.clear();frame=300;CHECK(TryQueue(&hit,&s));
CBullet hit2{2041,3,&target};frame=301;CHECK(TryQueue(&hit2,&s));
frame=300+DelayFrames;Tick(&owner);Tick(&other);CHECK(calls.size()==1&&calls[0].owner==1);
frame=301+DelayFrames;Tick(&other);CHECK(calls.size()==2&&calls[1].owner==3);
CBullet unrelated{2059,1,&target};CHECK(!TryQueue(&unrelated,&s));
CSpell focus{20511,0};CHECK(!TryQueue(&hit,&focus));
owner.job=0;CHECK(!TryQueue(&hit,&s));owner.job=clsArcher;
CHECK(!Ready(0xfffffffeu,1u));CHECK(Ready(1u,1u));CHECK(Ready(2u,1u));
std::printf("{\"success\":true,\"checks\":%d,\"ws_verified\":false,\"gui_verified\":false}\n",checks);return 0;}
