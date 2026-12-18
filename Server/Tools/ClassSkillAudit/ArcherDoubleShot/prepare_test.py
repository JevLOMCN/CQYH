"""Compile actual queue source with isolated game interfaces; no WS/server build."""
from pathlib import Path
HERE=Path(__file__).resolve().parent


def main():
    source=(HERE/'archer_double_shot.cpp').read_text(encoding='utf8')
    source='\n'.join(line for line in source.splitlines() if not line.startswith('#include'))
    fixture=r'''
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
'''
    tests=r'''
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
'''
    out=HERE/'isolated';out.mkdir(exist_ok=True)
    (out/'queue_test.cpp').write_text(fixture+source+tests,encoding='utf8')


if __name__=='__main__':main()
